// Desk organizer firmware.
//
// Every minute the board wakes up and moves the digits of the clock. Every ten
// minutes it asks for fresh data and draws the whole screen. The rest of the
// time it sleeps. The weather and mail come from the internet, the calendar, the
// printer and more mail from one sensor of Home Assistant. All are optional.
//
// The button of the board (GPIO21) does everything: a press shows the next page,
// holding it for 3 s opens a menu. Three more for a case are optional: back,
// menu and forward, all with a short press. See board.cpp for the pins.

#include <Arduino.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_core_dump.h>
#include <esp_rom_sys.h>
#include <esp_sleep.h>
#include <esp_sntp.h>
#include <soc/reset_reasons.h>

#include "board.h"
#include "mail.h"
#include "progress.h"
#include "schedule.h"
#include "settings.h"
#include "setup_portal.h"
#include "updater.h"
#include "vault.h"

static constexpr char SENSOR[] = "sensor.desk_organizer";
static constexpr uint32_t WIFI_TIMEOUT_MS = 15000;
static constexpr size_t MAX_DATA = 6000;
static constexpr int WEATHER_MINUTES = 30;          // it changes slowly, and each request costs battery

// Survive deep sleep, but not a reset or a power cut.
RTC_DATA_ATTR static char data[MAX_DATA + 1];       // the last answer of Home Assistant, JSON
static constexpr Schedule FRESH_SCHEDULE;           // constexpr, or each wake-up would reset it
static constexpr Weather NO_WEATHER;
RTC_DATA_ATTR static Weather weather = NO_WEATHER;
static constexpr Letters NO_LETTERS;
RTC_DATA_ATTR static Letters letters = NO_LETTERS;
RTC_DATA_ATTR static uint8_t mailFailures[MAX_MAILBOXES];       // in a row
RTC_DATA_ATTR static char mailProblem[80];
RTC_DATA_ATTR static char problem[100];             // the last fetch failed because of this
RTC_DATA_ATTR static Screen::News news = Screen::NO_NEWS;       // until a button is pressed
RTC_DATA_ATTR static char newsText[100];
RTC_DATA_ATTR static uint32_t newsSince = 0;                    // 0 until the clock is set
RTC_DATA_ATTR static uint32_t updateCheckedAt = 0;  // UTC
RTC_DATA_ATTR static uint32_t clockSetAt = 0;       // UTC
RTC_DATA_ATTR static Schedule schedule = FRESH_SCHEDULE;
RTC_DATA_ATTR static Minutes fetchedAt = NEVER;     // the last time all went well
RTC_DATA_ATTR static bool lowBatteryShown = false;
RTC_DATA_ATTR static float volts = 0;
RTC_DATA_ATTR static int32_t channel = 0;           // of the last network used,
RTC_DATA_ATTR static uint8_t bssid[6];              // to skip the Wi-Fi scan

static Settings settings;
static State state;                                 // `data`, parsed
static bool online = false;                         // the last fetch got into the Wi-Fi
static volatile uint8_t wifiReason = 0;             // why the router was not joined

// Says what the board itself sees of the network, not just that it failed.
static String wifiError() {
    uint8_t reason = wifiReason;
    WiFi.disconnect();
    int found = WiFi.scanNetworks();
    int best = -1;
    for (int i = 0; i < found; i++) {
        if (WiFi.SSID(i) == settings.ssid && (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best))) best = i;
    }
    String error;
    if (best < 0) {
        error = "No 2.4 GHz network " + settings.ssid;
    } else {
        // Routers answer a wrong password with various codes, so always hint at it.
        error = "Cannot join " + settings.ssid + "\nCheck the password";
    }
    // For a bug report: reason, signal, security (3 = WPA2, 4 = WPA/WPA2, 6 = WPA3, 7 = WPA2/WPA3).
    error += " (" + String(reason);
    if (best >= 0) error += ", " + String(WiFi.RSSI(best)) + " dBm, sec " + String(WiFi.encryptionType(best));
    WiFi.scanDelete();
    return error + ")";
}

static bool connectWifi() {
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);      // the strongest access point, not the first one
    wifiReason = 0;
    if (channel) WiFi.begin(settings.ssid.c_str(), settings.password.c_str(), channel, bssid);
    else WiFi.begin(settings.ssid.c_str(), settings.password.c_str());

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        uint32_t waited = millis() - start;
        if (waited > WIFI_TIMEOUT_MS) {
            channel = 0;
            return false;
        }
        if (channel && waited > 5000) {             // the router may have moved
            channel = 0;
            WiFi.disconnect();
            WiFi.begin(settings.ssid.c_str(), settings.password.c_str());
        }
        delay(20);
    }
    channel = WiFi.channel();
    memcpy(bssid, WiFi.BSSID(), sizeof(bssid));
    return true;
}

// --- time ------------------------------------------------------------------

static uint32_t localSeconds() {
    uint32_t utc = Board::clock();
    return utc ? utc + offsetAt(settings.zone.c_str(), utc) * 60 : 0;
}

// Sleep may end a moment early: 14:19:58 already counts as 14:20.
static Minutes localNow() { return (localSeconds() + 2) / 60; }

// "Thu, 24 Dec 2026 16:50:00 GMT", in every HTTP answer.
static uint32_t parseHttpDate(const String &text) {
    static const char MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    int day, year, hour, minute, second;
    char month[4];
    if (sscanf(text.c_str(), "%*3s, %2d %3s %4d %2d:%2d:%2d", &day, month, &year, &hour, &minute, &second) != 6) return 0;
    const char *found = strstr(MONTHS, month);
    if (!found) return 0;
    char iso[64];
    snprintf(iso, sizeof(iso), "%04d-%02d-%02dT%02d:%02d", year, (int)(found - MONTHS) / 3 + 1, day, hour, minute);
    Minutes m = parseTime(iso);
    return m == NEVER ? 0 : m * 60u + second;
}

static void setClock(uint32_t utc) {
    Board::setClock(utc);
    clockSetAt = utc;
}

// Asks a time server on the internet.
static bool syncClock() {
    sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
    configTime(0, 0, "pool.ntp.org", "time.google.com");
    bool ok = false;
    for (uint32_t start = millis(); !ok && millis() - start < 10000; delay(20)) {
        ok = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED;
    }
    sntp_stop();
    if (ok) setClock(time(nullptr));
    return ok;
}

// --- data ------------------------------------------------------------------

// The router does not know names such as homeassistant.local: ask the network.
static String resolveLocal(const String &server) {
    int from = server.indexOf("://") + 3, end = server.indexOf(".local", from);
    if (end < 0 || !MDNS.begin("desk-organizer")) return server;
    IPAddress ip = MDNS.queryHost(server.substring(from, end), 3000);
    MDNS.end();
    return ip == IPAddress() ? server : server.substring(0, from) + ip.toString() + server.substring(end + 6);
}

// Reads the sensor. Returns an error to show, or "" if all is well; the old
// data stays in place after an error.
static String download() {
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(10000);
    if (!http.begin(resolveLocal(settings.server) + "/api/states/" + SENSOR)) return "Bad Home Assistant address";
    const char *wanted[] = {"Date"};
    http.collectHeaders(wanted, 1);
    http.addHeader("Authorization", "Bearer " + settings.token);

    int code = http.GET();
    String body = code == HTTP_CODE_OK ? http.getString() : "";
    uint32_t utc = parseHttpDate(http.header("Date"));
    http.end();

    if (code < 0) return "Home Assistant does not answer";
    if (code == HTTP_CODE_UNAUTHORIZED) return "Home Assistant refused the token";
    if (code == HTTP_CODE_NOT_FOUND) return String("no ") + SENSOR + " in Home Assistant";
    if (code != HTTP_CODE_OK) return "Home Assistant error " + String(code);
    if (body.length() > MAX_DATA) return "Too much data: " + String(body.length()) + " bytes";
    State fresh = state;
    if (!parseState(body.c_str(), fresh)) return "Home Assistant sent no JSON";
    if (!fresh.ready) return String(SENSOR) + " is not ready yet";

    memcpy(data, body.c_str(), body.length() + 1);
    state = fresh;
    if (utc) setClock(utc);
    return "";
}

// GET over HTTPS. The answer is empty if there is none.
static String getPublic(const String &url) {
    WiFiClientSecure tls;
    tls.setCACertBundle(CERTIFICATES);
    tls.setHandshakeTimeout(10);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(10000);
    http.useHTTP10(true);                           // no chunks
    if (!http.begin(tls, url)) return "";
    const char *wanted[] = {"Date"};
    http.collectHeaders(wanted, 1);
    int code = http.GET();
    String body = code == HTTP_CODE_OK ? http.getString() : "";
    uint32_t utc = parseHttpDate(http.header("Date"));
    http.end();
    if (code != HTTP_CODE_OK) log_w("%s: %d", url.substring(0, url.indexOf('?')).c_str(), code);
    else if (utc) setClock(utc);
    return body;
}

static bool weatherDue(Minutes now) {
    if (weather.fahrenheit != settings.options.fahrenheit) return true;
    return !weather.known(now) || weather.at > now || now - weather.at >= WEATHER_MINUTES;
}

// Returns an error to show, or "". An old forecast stays until it ends.
static String downloadWeather() {
    if (settings.place.name.empty()) {
        std::string query = settings.weather.c_str();
        String body = getPublic(String("https://geocoding-api.open-meteo.com") + placePath(query).c_str());
        if (body.isEmpty()) return "The weather service does not answer";
        if (!parsePlace(body.c_str(), query, settings.place)) return "No city \"" + settings.weather + "\" for the weather";
        savePlace(settings.place);
        state.place = settings.place.name;
    }
    String body = getPublic(String("https://api.open-meteo.com") + forecastPath(settings.place, settings.options.fahrenheit).c_str());
    if (body.isEmpty()) return "The weather service does not answer";
    // The clock may have been set only now, by that answer.
    if (!parseForecast(body.c_str(), localNow(), weather)) return "The weather service sent no forecast";
    state.weather = weather;
    return "";
}

static void tell(Screen::News what, const String &text) {
    news = what;
    strlcpy(newsText, text.c_str(), sizeof(newsText));
    newsSince = Board::clock();
}

// Worth reading, but not worth staying for long.
static bool goodNews() { return news == Screen::UPDATED || news == Screen::MAIL_WORKS; }

static bool mailDue() {
    const uint32_t now = Board::clock();
    return !letters.at || letters.at > now || now + 60 - letters.at >= settings.mailMinutes * 60u;
}

static String readMailbox(int box, Letters &out) {
    const MailAccount &m = settings.mail[box];
    WiFiClientSecure tls;
    tls.setCACertBundle(CERTIFICATES);
    tls.setHandshakeTimeout(10);
    if (!tls.connect(m.server.c_str(), 993, 5000)) return m.server + " does not answer";
    MailLink link;
    link.write = [&](const std::string &text) { return tls.write(reinterpret_cast<const uint8_t *>(text.data()), text.size()) == text.size(); };
    link.read = [&](char *to, int size) {
        for (uint32_t start = millis(); millis() - start < 10000; delay(5)) {
            int waiting = tls.available();
            if (waiting > 0) return tls.read(reinterpret_cast<uint8_t *>(to), min(waiting, size));
            if (waiting < 0 || !tls.connected()) break;
        }
        return 0;
    };
    const bool gmail = m.server == "imap.gmail.com";
    return readInbox(link, m.address.c_str(), m.password.c_str(), gmail && settings.mailPrimary, settings.mailTitles, box, out).c_str();
}

// `letters` in words that the screen understands.
static void showMail() {
    state.ownMail.clear();
    state.letters.clear();
    if (!settings.readsMail() || !letters.at) return;
    for (size_t i = 0; i < settings.mail.size(); i++) state.ownMail.push_back({settings.mail[i].name.c_str(), letters.unread[i]});
    for (int i = 0; i < letters.count; i++) {
        const Letters::Letter &l = letters.letters[i];
        if (l.box >= settings.mail.size()) continue;
        Minutes at = (l.at + offsetAt(settings.zone.c_str(), l.at) * 60) / 60;
        state.letters.push_back({at, l.from, l.subject, settings.mail[l.box].name.c_str()});
    }
}

// A mailbox that does not answer once keeps what is known about it.
static void downloadMail() {
    static Letters fresh, before;                   // not on the stack, TLS needs that
    String problems;
    fresh = NO_LETTERS;
    fresh.at = Board::clock();
    for (size_t i = 0; i < settings.mail.size(); i++) {
        before = fresh;
        String error = readMailbox(i, fresh);
        if (error.isEmpty()) {
            mailFailures[i] = 0;
            continue;
        }
        log_w("mailbox %d: %s", (int)i + 1, error.c_str());
        fresh = before;
        if (mailFailures[i] < 255) mailFailures[i]++;
        if (error == WRONG_PASSWORD || mailFailures[i] > 1 || !letters.at) {
            fresh.unread[i] = -1;
            if (problems.isEmpty()) problems = settings.mail[i].name + ": " + error;
            continue;
        }
        fresh.unread[i] = letters.unread[i];
        for (int k = 0; k < letters.count; k++) if (letters.letters[k].box == i) fresh.add(letters.letters[k]);
    }
    strlcpy(mailProblem, problems.c_str(), sizeof(mailProblem));
    letters = fresh;
    showMail();
    if (settings.mailNew && problems.isEmpty() && news == Screen::NO_NEWS) {
        int unread = 0;
        for (size_t i = 0; i < settings.mail.size(); i++) unread += letters.unread[i];
        tell(Screen::MAIL_WORKS, String(unread));
        settings.mailNew = false;
        saveMailNew(false);
    }
}

// Once a day. If it fails, there is always tomorrow.
static void checkForUpdate() {
    uint32_t now = Board::clock();
    if (!now || (updateCheckedAt && now - updateCheckedAt < 24 * 3600)) return;
    updateCheckedAt = now;
    String body = getPublic(String("https://api.github.com/repos/") + REPOSITORY + "/releases?per_page=3");
    std::string latest = latestRelease(body.c_str());
    if (latest.empty()) return;
    Updater::noteLatest(latest.c_str());
    if (Updater::worthNews() && news == Screen::NO_NEWS) tell(Screen::NEW_VERSION, Updater::available());
}

// The clock, the battery and the data. Returns what went wrong, in several
// lines, and keeps a short version for the toast.
static String fetch() {
    // The battery pin shares its converter with the radio: read it first.
    volts = Board::batteryVolts();
    Board::rest();
    uint32_t before = clockSetAt;
    String error;
    online = connectWifi();
    if (online) {
        if (goodNews()) {                           // it has been read by now, or nobody is there to read it
            news = Screen::NO_NEWS;
            schedule.drawnAt = NEVER;
        }
        if (settings.homeAssistant()) error = download();
        if (settings.weather.length() && weatherDue(localNow())) {
            String sky = downloadWeather();
            if (error.isEmpty()) error = sky;
        }
        uint32_t now = Board::clock();
        if (!now || now - clockSetAt > 24 * 3600) {
            if (!syncClock() && !now) error = "Cannot get the time from the internet";
        }
        if (settings.readsMail() && Board::clock() && mailDue()) downloadMail();
        checkForUpdate();
    } else {
        error = wifiError();
    }
    // The radio is the biggest consumer: off before the slow screen update.
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    if (clockSetAt != before && !Board::saveClock()) log_w("no clock chip");
    if (!error.isEmpty()) log_w("%s", error.c_str());

    int details = error.indexOf(" (");
    String brief = details < 0 ? error : error.substring(0, details);
    brief.replace("\n", ". ");
    strlcpy(problem, brief.c_str(), sizeof(problem));
    int every = DAY;                                // with nothing to ask for, only to set the clock
    if (settings.homeAssistant()) every = settings.options.refreshMinutes;
    if (settings.weather.length()) every = min(every, max(settings.options.refreshMinutes, WEATHER_MINUTES));
    if (settings.readsMail()) every = min(every, settings.mailMinutes);
    if (Board::clock() && error.isEmpty()) fetchedAt = localNow();
    if (Board::clock()) schedule.fetched(state, localNow(), error.isEmpty(), every);
    log_i("fetched at %d, next at %d, failures %d", localNow(), schedule.fetchAt, schedule.failures);
    return error;
}

// --- screen ----------------------------------------------------------------

// How an update went is worth a day. A new version stays until a button is pressed.
static void dropOldNews() {
    uint32_t now = Board::clock();
    if (!now || news == Screen::NO_NEWS || news == Screen::NEW_VERSION) return;
    if (!newsSince) newsSince = now;
    if (now - newsSince >= (goodNews() ? 3600 : 24 * 3600)) news = Screen::NO_NEWS;
}

static Screen screen(Minutes now) {
    dropOldNews();
    Screen out(Board::frame(), state, now);
    out.battery = Board::batteryPercent(volts);
    out.news = news;
    out.newsText = newsText;
    out.caseButtons = settings.caseButtons;
    out.connected = settings.homeAssistant() || settings.weather.length() || settings.readsMail();
    // One lost connection is not worth a word, unless there is no data at all.
    if (schedule.failures > 1 || (settings.homeAssistant() && !data[0])) out.problem = problem;
    else if (settings.readsMail()) out.problem = mailProblem;
    return out;
}

static void moveClock(Minutes now) {
    const Clock &c = schedule.clock;
    auto *image = static_cast<uint8_t *>(ps_malloc(c.width() / 2 * c.height()));
    if (!image) return;
    if (Screen::clockDots(image, c, schedule.clockAt, now)) Board::patch(image, c.x, c.y, c.width(), c.height(), true);
    if (Screen::clockDots(image, c, now, schedule.clockAt)) Board::patch(image, c.x, c.y, c.width(), c.height(), false);
    free(image);
    schedule.clockAt = now;
}

// Brings data and screen up to date. Needs the clock to be set.
static void update() {
    if (schedule.fetchDue(localNow())) fetch();
    Minutes now = localNow();
    switch (schedule.toDraw(state, now)) {
        case Schedule::ALL: {
            Clock clock = screen(now).draw(schedule.page);
            Board::show();
            schedule.drawn(now, clock);
            break;
        }
        case Schedule::CLOCK: moveClock(now); break;
        default: break;
    }
}

// Over whatever is on the screen, so that a restart does not wipe it.
static void showToast(const String &title, const String &text) {
    screen(0).drawToast({title.c_str(), text.c_str(), ""});
    Board::showPart(TOAST);
}

// --- button ----------------------------------------------------------------

// `pressedAt` in millis(). People count 3 s fast, so a little less is enough.
static bool heldLong(uint32_t pressedAt, uint32_t ms = 2500) {
    while (Board::buttonDown()) {
        if (millis() - pressedAt > ms) return true;
        delay(20);
    }
    Board::forgetPress();                           // this one is being handled
    return false;
}

static void waitForRelease() {
    for (uint32_t start = millis(); Board::buttonDown() && millis() - start < 10000;) delay(20);
    Board::forgetPress();
}

static void newsSeen() {
    if (news == Screen::NEW_VERSION) Updater::newsSeen();
    news = Screen::NO_NEWS;
}

[[noreturn]] static void setupPortal() {
    newsSeen();
    Board::message(ICON_GEAR, "Setup", "Starting, you can release the button.");
    runSetupPortal(settings);                       // restarts once saved
    Board::message(ICON_GEAR, "Setup is off", "Press the button to open it again.");
    schedule.drawnAt = NEVER;
    Board::sleep(settings.complete() ? 60 : 0);
}

static void applyOptions() {
    state.options = settings.options;
    Board::rotated = settings.rotated;
    Board::dark = settings.options.dark;
}

static void installUpdate(const String &version);

// The hints on the screen follow the button that was used last.
static void noteButton(Button button) {
    const bool ofCase = button != BOARD_BUTTON;
    if (ofCase == settings.caseButtons) return;
    settings.caseButtons = ofCase;
    saveCaseButtons(ofCase);
}

// Closes by itself after a minute.
static void runMenu() {
    newsSeen();
    Screen::Menu menu;
    menu.version = VERSION;
    menu.newVersion = Updater::available().c_str();
    menu.fetchedAt = fetchedAt;
    menu.rotated = settings.rotated;
    menu.begin(settings.caseButtons);
    auto *before = static_cast<uint8_t *>(ps_malloc(FRAME_BYTES));  // the menu as it is on the screen
    auto paint = [&](bool whole) {
        screen(localNow()).drawMenu(menu);
        if (!whole && before) Board::showChange(before);
        if (before) memcpy(before, Board::frame(), FRAME_BYTES);
        if (whole || !before) Board::show();
    };
    paint(true);
    if (!settings.caseButtons) waitForRelease();

    bool open = true;
    for (uint32_t start = millis(); open && millis() - start < 60000; delay(20)) {
        const Button button = Board::pressed();
        if (button == NO_BUTTON) continue;
        noteButton(button);
        bool chosen = button == SELECT_BUTTON;
        if (button == BOARD_BUTTON) chosen = heldLong(millis(), 800);
        else Board::forgetPress();
        if (!chosen) {
            button == PREVIOUS_BUTTON ? menu.previous() : menu.next();
            paint(false);
            start = millis();
            continue;
        }
        Options &o = settings.options;
        bool whole = true;
        switch (menu.selected) {
            case Screen::INSTALL:
                installUpdate(menu.newVersion.c_str());     // restarts, or tells why not
                open = false;
                break;
            case Screen::REFRESH:
                menu.busy = true;
                paint(false);
                schedule.fetchAt = localNow();
                schedule.failures = 1;                      // so that another one is shown
                weather.at = -1;
                if (letters.at) letters.at = 1;             // long ago
                updateCheckedAt = 0;
                open = false;
                break;
            case Screen::SETUP: free(before); setupPortal();
            case Screen::DARK: o.dark = !o.dark; break;
            case Screen::NIGHT:
                o.night = !o.night;
                schedule.fetchAt = localNow();
                whole = false;
                break;
            case Screen::LANGUAGE: o.russian = !o.russian; break;
            case Screen::ROTATED: settings.rotated = menu.rotated = !settings.rotated; break;
            default: open = false;
        }
        if (open) {
            String error = saveSettings(settings);
            if (!error.isEmpty()) log_e("%s", error.c_str());
            applyOptions();
            paint(whole);
        }
        if (button == BOARD_BUTTON) waitForRelease();
        start = millis();
    }
    free(before);
    schedule.page = PAGE_MAIN;
    schedule.drawnAt = NEVER;
    update();
}

// Without the time there is nothing but setup, and a version on trial that
// cannot join the Wi-Fi may need another password.
static void openMenu() {
    if (!Board::clock() || Updater::onTrial()) setupPortal();
    runMenu();
}

static void turnPage(int step) {
    newsSeen();
    schedule.turnPage(screen(localNow()), localNow(), step);
    log_i("button: page %d", (int)schedule.page);
    update();
}

static bool newsOnScreen() { return schedule.drawnPage == PAGE_MAIN && screen(localNow()).showsNews(); }

// `held` only matters for the button of the board. A press that hides a message
// does nothing else, as the message says. The arrows still turn the page. Before the clock is set there
// are no pages, only setup.
static void act(Button button, bool held) {
    noteButton(button);
    if (button != BOARD_BUTTON) Board::forgetPress();
    const bool hides = Board::clock() && button != PREVIOUS_BUTTON && button != NEXT_BUTTON && newsOnScreen();
    if (held || (button == SELECT_BUTTON && !hides)) {
        openMenu();
    } else if (!Board::clock()) {
        return;
    } else if (hides) {
        newsSeen();
        schedule.drawnAt = NEVER;
        update();
    } else {
        turnPage(button == PREVIOUS_BUTTON ? -1 : 1);
    }
}

// Stays awake for `ms` or 10 s after the last press.
static void waitForButton(uint32_t ms) {
    for (uint32_t start = millis(); millis() - start < ms; delay(20)) {
        const Button button = Board::pressed();
        if (button != NO_BUTTON) {
            act(button, button == BOARD_BUTTON && heldLong(millis()));
            if (Board::clock()) {
                start = millis();
                ms = 10000;
            }
        }
        if (Board::clock()) update();
        Board::rest();
    }
}

// --- wake-ups --------------------------------------------------------------

// The owner has asked for it, in the menu or on the settings page. Restarts if all is well.
static void installUpdate(const String &version) {
    Progress progress(version, settings.options);
    String error;
    int percent = Board::batteryPercent(volts);
    if (percent >= 0 && percent < 20) error = "Charge the battery first";
    else if (!connectWifi()) error = "No Wi-Fi";
    else error = Updater::install(version, [&](int percent) { progress.show(percent); });
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    if (error.isEmpty()) ESP.restart();
    log_w("%s", error.c_str());
    tell(Screen::UPDATE_FAILED, error);
    schedule.drawnAt = NEVER;
}

// After power-on, RESET or setup somebody is watching. Without the time there is
// nothing new to show: say what is going on and keep trying.
static void firstRun() {
    if (esp_reset_reason() == ESP_RST_SW) {         // setup has just ended, its page is still there
        if (Updater::onTrial()) Board::message(ICON_DOWNLOAD, "Trying the new version", "It has to join the Wi-Fi first.\nIf it cannot, the old version comes back.");
        else Board::message(ICON_WIFI, "Connecting", "Wi-Fi: " + settings.ssid);
    } else {
        // Restarts that nobody asked for leave a trace here, see soc/reset_reasons.h.
        int why = esp_rom_get_reset_reason(0);
        showToast("Connecting", settings.ssid + (why == RESET_REASON_CHIP_POWER_ON ? "" : "  (restart " + String(why) + ")"));
    }
    String shown;
    for (uint32_t start = millis(); millis() - start < 5 * 60000;) {
        String error = fetch();
        // A new version has to show that it can draw and be replaced by another one.
        if (Updater::onTrial() && online && Board::clock()) {
            tell(Screen::UPDATED, VERSION);
            update();
            Updater::confirm();
        }
        if (Board::clock() && !Updater::onTrial()) {    // other problems go to the toast
            // Keep the USB port up for a minute, so that new firmware can be
            // uploaded without the BOOT button.
            waitForButton(60000);
            return;
        }
        if (shown != problem) showToast("Hold the button for setup", problem);
        shown = problem;
        waitForButton(15000);
    }
}

static void checkBattery() {
    if (Board::batteryEmpty(volts)) volts = Board::batteryVolts();      // it may be charged by now
    if (Board::batteryEmpty(volts)) {
        // Below this a LiPo cell wears out. Look again in an hour.
        if (!lowBatteryShown) Board::message(ICON_ALERT, "Battery is empty", "Connect a USB-C cable.");
        lowBatteryShown = true;
        schedule.drawnAt = NEVER;
        Board::sleep(3600);
    }
    lowBatteryShown = false;
}

void setup() {
    auto cause = esp_sleep_get_wakeup_cause();
    // A program on the computer that opens the USB port restarts the board, so
    // the port is there only after RESET, for uploads and logs.
    bool usb = cause == ESP_SLEEP_WAKEUP_UNDEFINED;
    Board::usbPort(usb);
    if (usb) Serial.begin(115200);
    Board::begin();
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
        uint8_t reason = info.wifi_sta_disconnected.reason;
        if (reason != WIFI_REASON_ASSOC_LEAVE) wifiReason = reason;     // that one is us leaving
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

    log_i("wake cause %d, reset reason %d", (int)cause, (int)esp_rom_get_reset_reason(0));
    Updater::begin();
    settings = loadSettings();
    if (settings.exposed && cause == ESP_SLEEP_WAKEUP_TIMER && !Updater::onTrial() && !Board::batteryEmpty(volts)) {
        // Not on trial: the version before could not read them any more. The key
        // needs the radio and the wiping must not have it on, so one after the other.
        if (!Vault::hasKey() && Vault::ready()) Board::sleep(1);
        hideExposed(settings);
        updateCheckedAt = 0;
    }
    // What is written to the flash after a crash may hold a password.
    const esp_reset_reason_t reset = esp_reset_reason();
    if (reset == ESP_RST_PANIC || reset == ESP_RST_INT_WDT || reset == ESP_RST_TASK_WDT) esp_core_dump_image_erase();
    applyOptions();
    showMail();
    if (settings.weather.length()) state.weather = weather;
    state.place = settings.place.name;
    if (!Board::frame()) Board::sleep(3600);
    checkBattery();
    const Button woken = Board::wokenBy();              // so the press began before millis() did
    if (!settings.complete()) setupPortal();
    const bool held = woken == BOARD_BUTTON && heldLong(0);

    if (data[0]) parseState(data, state);

    if (cause == ESP_SLEEP_WAKEUP_UNDEFINED) {
        String undone = Updater::takeUndone(), version = Updater::takeRequest();
        if (!undone.isEmpty()) tell(Screen::UPDATE_UNDONE, undone);
        if (!version.isEmpty()) installUpdate(version);
    }

    bool brownout = esp_rom_get_reset_reason(0) == RESET_REASON_SYS_BROWN_OUT;
    if (cause == ESP_SLEEP_WAKEUP_UNDEFINED && !(brownout && Board::clock())) {
        firstRun();                                 // after a dip of the supply just go on
        if (Updater::onTrial()) Updater::undo();
    } else if (!Board::clock()) {
        if (held || woken == SELECT_BUTTON) act(woken, held);
        fetch();                                    // the error is on the screen already
    } else if (woken != NO_BUTTON) {
        act(woken, held);
        waitForButton(10000);
    }
    if (!Board::clock()) Board::sleep(10 * 60);
    update();
    if (Board::pressed() != NO_BUTTON) waitForButton(10000);  // pressed while the board was busy

    int32_t left = schedule.wakeAt(localNow()) * 60 - (int32_t)localSeconds();
    Board::sleep(left > 1 ? left : 1);
}

void loop() {}
