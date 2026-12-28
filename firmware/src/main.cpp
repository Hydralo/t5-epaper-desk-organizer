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

#include <memory>

#include "board/board.h"
#include "board/guard.h"
#include "board/link.h"
#include "board/progress.h"
#include "board/updater.h"
#include "board/vault.h"
#include "core/journal.h"
#include "core/notices.h"
#include "core/schedule.h"
#include "core/settings.h"
#include "data/mail.h"
#include "setup/setup_portal.h"

static constexpr char SENSOR[] = "sensor.desk_organizer";
static constexpr uint32_t WIFI_TIMEOUT_MS = 15000;
static constexpr size_t MAX_DATA = 3000;
static constexpr int WEATHER_MINUTES = 30;          // it changes slowly, and each request costs battery

// Survive deep sleep, but not a reset or a power cut.
RTC_DATA_ATTR static char home[MAX_DATA];           // the last answer of Home Assistant, see packState()
RTC_DATA_ATTR static uint16_t homeSize = 0;         // 0: none yet
static constexpr Schedule FRESH_SCHEDULE;           // constexpr, or each wake-up would reset it
static constexpr Weather NO_WEATHER;
RTC_DATA_ATTR static Weather weather = NO_WEATHER;
static constexpr Letters NO_LETTERS;
RTC_DATA_ATTR static Letters letters = NO_LETTERS;
RTC_DATA_ATTR static Usage usage = NO_USAGE;
static constexpr Sessions NO_SESSIONS;
RTC_DATA_ATTR static Sessions sessions = NO_SESSIONS;
RTC_DATA_ATTR static bool computerRefuses = false;  // it does not know this board
RTC_DATA_ATTR static bool computerSilent = false;   // it has stopped to answer
RTC_DATA_ATTR static uint32_t computerIp = 0;       // where it was found last
RTC_DATA_ATTR static uint16_t computerPort = 0;
RTC_DATA_ATTR static uint8_t mailFailures[MAX_MAILBOXES];       // in a row
static constexpr Feed NEW_FEED;
RTC_DATA_ATTR static Feed wifi = NEW_FEED, homeAssistant = NEW_FEED, sky = NEW_FEED, mail = NEW_FEED, claude = NEW_FEED;
static constexpr Notices NO_NOTICES;
RTC_DATA_ATTR static Notices notices = NO_NOTICES;
RTC_DATA_ATTR static uint8_t noticePart = 0;        // see Screen::part
RTC_DATA_ATTR static char updateProblem[60];
RTC_DATA_ATTR static uint32_t updateCheckedAt = 0;  // UTC
RTC_DATA_ATTR static uint32_t clockSetAt = 0;       // UTC
RTC_DATA_ATTR static Schedule schedule = FRESH_SCHEDULE;
RTC_DATA_ATTR static Minutes fetchedAt = NEVER;     // the last time all went well
RTC_DATA_ATTR static bool lowBatteryShown = false;
RTC_DATA_ATTR static bool turnedOff = false;        // in the menu, until a button is pressed. RST turns it on too
RTC_DATA_ATTR static bool oldScript = false;        // of Claude, on the computer
RTC_DATA_ATTR static bool notEncrypted = false;     // it has tried and could not
RTC_DATA_ATTR static float volts = 0;
RTC_DATA_ATTR static int32_t channel = 0;           // of the last network used,
RTC_DATA_ATTR static uint8_t bssid[6];              // to skip the Wi-Fi scan

// The 8 KB of Arduino are not enough. An encrypted connection takes 4 of them,
// and the one after RST, a press and the menu began with the other 4 in use.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

static Settings settings;
static State state;                                 // `home` and the rest, for the screen
static bool online = false;                         // the last fetch got into the Wi-Fi
static volatile uint8_t wifiReason = 0;             // why the router was not joined

static int faultCode = 0;                           // what went wrong last, for the journal: see faultText()
static int strength = 0;                            // of the network that did not work, without the minus
static String fail(int code, const String &text) {
    faultCode = code;
    return text;
}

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
    strength = best < 0 ? 0 : -WiFi.RSSI(best);
    if (best < 0) {
        if (!reason) reason = WIFI_REASON_NO_AP_FOUND;
        error = "No 2.4 GHz network " + settings.ssid;
    } else {
        // Routers answer a wrong password with various codes, so always hint at it.
        error = "Cannot join " + settings.ssid + "\nCheck the password";
    }
    // For a bug report: reason, signal, security (3 = WPA2, 4 = WPA/WPA2, 6 = WPA3, 7 = WPA2/WPA3).
    error += " (" + String(reason);
    if (best >= 0) error += ", " + String(WiFi.RSSI(best)) + " dBm, sec " + String(WiFi.encryptionType(best));
    WiFi.scanDelete();
    return fail(reason, error + ")");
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

// The first line without the details in brackets, for the bar at the bottom.
static String brief(const String &error) {
    int details = error.indexOf(" (");
    String out = details < 0 ? error : error.substring(0, details);
    out.replace("\n", ". ");
    return out;
}

// Notes how it went. The same failure again is no news for the journal. The text
// may name the network or a server, so only the screen gets it.
static String noted(Feed &feed, Source source, const String &error) {
    const int before = feed.failures, code = feed.code;
    feed.asked(localNow(), error.isEmpty());
    if (error.isEmpty()) {
        if (before) Journal::write(FETCH_WORKS, before, source + 1);
        return error;
    }
    strlcpy(feed.problem, brief(error).c_str(), sizeof(feed.problem));
    feed.code = faultCode;
    if (!before || code != faultCode) Journal::write(FETCH_FAILED, source, source == FROM_WIFI ? faultCode + (strength << 16) : faultCode);
    return error;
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

// Instead of HTTPClient::getString(), which waits for ever if the other side
// falls silent. Empty if not all of it came.
static String readBody(HTTPClient &http) {
    constexpr int MOST = 200000;
    const int size = http.getSize();                // -1: until the other side hangs up
    if (size > MOST) return "";
    WiFiClient *from = http.getStreamPtr();
    if (!from) return "";                           // it has hung up already
    String body;
    char piece[512];
    for (uint32_t start = millis(); (int)body.length() != size;) {
        if (millis() - start > 20000 || (int)body.length() > MOST) return "";
        const int waiting = from->available();
        const int got = waiting > 0 ? from->read(reinterpret_cast<uint8_t *>(piece), min(waiting, (int)sizeof(piece))) : 0;
        if (got > 0) body.concat(piece, got);
        else if (!from->connected()) break;
        else delay(5);
    }
    return size < 0 || (int)body.length() == size ? body : "";
}

// Reads the sensor. Returns an error to show, or "" if all is well; the old
// data stays in place after an error.
static String download() {
    Guard::feed();
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(10000);
    if (!http.begin(resolveLocal(settings.server) + "/api/states/" + SENSOR)) return fail(BAD_ADDRESS, "Bad Home Assistant address");
    http.useHTTP10(true);                           // no chunks, for readBody()
    const char *wanted[] = {"Date"};
    http.collectHeaders(wanted, 1);
    http.addHeader("Authorization", "Bearer " + settings.token);

    int code = http.GET();
    String body = code == HTTP_CODE_OK ? readBody(http) : "";
    uint32_t utc = parseHttpDate(http.header("Date"));
    http.end();

    if (code < 0) return fail(code, "Home Assistant does not answer");
    if (code == HTTP_CODE_UNAUTHORIZED) return fail(code, "Home Assistant refused the token");
    if (code == HTTP_CODE_NOT_FOUND) return fail(code, String("no ") + SENSOR + " in Home Assistant");
    if (code != HTTP_CODE_OK) return fail(code, "Home Assistant error " + String(code));
    if (body.isEmpty()) return fail(BROKE_OFF, "Home Assistant broke off");
    State fresh;                                    // with all blocks, one may be switched on later
    if (!parseState(body.c_str(), fresh)) return fail(NOT_JSON, "Home Assistant sent no JSON");
    if (!fresh.ready) return fail(NOT_READY, String(SENSOR) + " is not ready yet");

    const std::string packed = packState(fresh, MAX_DATA);
    if (packed.empty() || !unpackState(packed, state)) return fail(TOO_MUCH, "Too much data from Home Assistant");
    memcpy(home, packed.data(), packed.size());
    homeSize = packed.size();
    if (utc) setClock(utc);
    schedule.drawnAt = NEVER;
    notices.watch(state.printer, localNow());
    return "";
}

constexpr int COMPUTER_PORT = 8765;                 // the same as in claude_usage.sh
static const char BADGE[] = "X-Desk-Organizer";     // the same

// Takes over what the computer says.
static bool heardFrom(const char *answer) {
    const Sessions before = sessions;
    const Minutes now = localNow();
    if (!parseUsage(answer, offsetAt(settings.zone.c_str(), Board::clock()), usage, sessions, now)) return false;
    computerSilent = computerRefuses = false;
    oldScript = sessions.script < SCRIPT;
    state.ownUsage = usage;
    state.sessions = sessions;
    if (!settings.options.claudeNews) return true;
    notices.watch(before, sessions, now);
    const bool visible = schedule.page != PAGE_NOTICES;     // the bar is on every other page
    if (visible && !(sessions.looksLike(before) && sessions.wait(now) == before.wait(now))) schedule.drawnAt = NEVER;
    // On the main page the list can wait for the next data: the whole screen blinks each time.
    if (schedule.page == PAGE_CLAUDE && !sessions.sameList(before)) schedule.drawnAt = NEVER;
    return true;
}

static String homeHost;                             // the address of Home Assistant without names of the local network

// Reads what Home Assistant has heard from the computer. Its absence is no
// failure: not everybody has Claude. False if there was no answer.
static bool askHomeAboutClaude() {
    Guard::feed();
    faultCode = BAD_ADDRESS;
    if (homeHost.isEmpty()) homeHost = resolveLocal(settings.server);
    HTTPClient http;
    http.setConnectTimeout(2000);
    http.setTimeout(3000);
    if (!http.begin(homeHost + "/api/states/" + SENSOR + "_claude")) return false;
    http.useHTTP10(true);                           // no chunks, for readBody()
    http.addHeader("Authorization", "Bearer " + settings.token);
    const int code = http.GET();
    const String body = code == HTTP_CODE_OK ? readBody(http) : "";
    http.end();
    if (code < 0) homeHost = "";
    faultCode = code == HTTP_CODE_OK ? BROKE_OFF : code;
    if (code != HTTP_CODE_NOT_FOUND && body.isEmpty()) return false;
    if (heardFrom(body.c_str())) return true;
    oldScript = leftByOldScript(body.c_str());
    state.ownUsage = usage = NO_USAGE;
    state.sessions = sessions = NO_SESSIONS;
    return true;
}

static String computerHost;                         // the last one that answered, with its port

static bool askComputer(const String &host) {
    Guard::feed();
    faultCode = BAD_ADDRESS;
    HTTPClient http;
    http.setConnectTimeout(2000);
    http.setTimeout(5000);
    if (!http.begin("http://" + host + "/")) return false;
    http.useHTTP10(true);                           // no chunks, for readBody()
    http.addHeader(BADGE, badge());
    const int code = http.GET();
    const String body = code == HTTP_CODE_OK ? readBody(http) : "";
    http.end();
    computerRefuses = code == HTTP_CODE_FORBIDDEN;
    faultCode = code != HTTP_CODE_OK ? code : body.isEmpty() ? BROKE_OFF : NOT_UNDERSTOOD;
    if (!heardFrom(body.c_str())) return false;
    computerHost = host;
    return true;
}

// It announces itself the way printers do.
static bool findComputer() {
    faultCode = NOT_FOUND;
    if (!MDNS.begin("desk-organizer")) return false;
    const bool found = MDNS.queryService("desk-organizer", "tcp") > 0 && MDNS.IP(0) != IPAddress();
    if (found) {
        computerIp = MDNS.IP(0);
        computerPort = MDNS.port(0);
    }
    MDNS.end();
    return found;
}

static String chosenComputer() {
    const String host = resolveLocal("http://" + settings.computer).substring(7);
    return host.indexOf(':') < 0 ? host + ":" + COMPUTER_PORT : host;
}

static String foundComputer() { return IPAddress(computerIp).toString() + ":" + computerPort; }

// How much of the limits of Claude is used. The computer may be asleep, which is
// no failure: for a day the numbers of before will do.
static String downloadUsage() {
    if (!settings.options.claude) {
        if (homeAssistant.failures) return "";      // the same server
        RTC_DATA_ATTR static uint8_t failures = 0;
        if (askHomeAboutClaude()) {
            if (failures) Journal::write(FETCH_WORKS, failures, FROM_SCRIPT + 1);
            failures = 0;
        } else {
            if (!failures) Journal::write(FETCH_FAILED, FROM_SCRIPT, faultCode);
            if (failures < 255) failures++;
        }
        return "";
    }
    const Minutes now = localNow();
    bool got;
    faultCode = NOT_FOUND;
    if (settings.computer.length()) {
        got = askComputer(chosenComputer());
    } else {
        auto ask = [] { return askComputer(foundComputer()); };
        got = computerIp && ask();
        // The search takes seconds, so not each time.
        const bool patient = claude.askedAt != NEVER && usage.known && now - usage.at < 60;
        if (!got && !patient && !computerRefuses) got = findComputer() && ask();
    }
    // It would not change by itself, so do not wait until the numbers are old.
    if (computerRefuses) return fail(HTTP_CODE_FORBIDDEN, "Run claude_usage.sh pair on the computer");
    if (got || usage.fresh(now)) return "";
    return fail(faultCode, "No computer with the limits of Claude");
}

// GET over HTTPS. The answer is empty if there is none, then faultCode says why.
static String getPublic(const String &url) {
    Guard::feed();
    WiFiClientSecure tls;
    tls.setCACertBundle(CERTIFICATES);
    tls.setHandshakeTimeout(10);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(10000);
    http.useHTTP10(true);                           // no chunks
    faultCode = BAD_ADDRESS;
    if (!http.begin(tls, url)) return "";
    const char *wanted[] = {"Date"};
    http.collectHeaders(wanted, 1);
    const int code = linkFault(http.GET(), tls);
    String body = code == HTTP_CODE_OK ? readBody(http) : "";
    uint32_t utc = parseHttpDate(http.header("Date"));
    http.end();
    faultCode = code == HTTP_CODE_OK ? BROKE_OFF : code;
    if (code != HTTP_CODE_OK) log_w("%s: %d", url.substring(0, url.indexOf('?')).c_str(), code);
    else if (utc) setClock(utc);
    return body;
}

// Returns an error to show, or "". An old forecast stays until it ends.
static String downloadWeather() {
    if (settings.place.name.empty()) {
        std::string query = settings.weather.c_str();
        String body = getPublic(String("https://geocoding-api.open-meteo.com") + placePath(query).c_str());
        if (body.isEmpty()) return fail(faultCode, "The weather service does not answer");
        if (!parsePlace(body.c_str(), query, settings.place)) return fail(NO_SUCH_CITY, "No city \"" + settings.weather + "\" for the weather");
        savePlace(settings.place);
        state.place = settings.place.name;
    }
    String body = getPublic(String("https://api.open-meteo.com") + forecastPath(settings.place, settings.options.fahrenheit).c_str());
    if (body.isEmpty()) return fail(faultCode, "The weather service does not answer");
    // The clock may have been set only now, by that answer.
    if (!parseForecast(body.c_str(), localNow(), weather)) return fail(NO_FORECAST, "The weather service sent no forecast");
    state.weather = weather;
    return "";
}

static void tell(Notice what, int value = 0) {
    notices.add(what, Board::clock() ? localNow() : NEVER, value);
    schedule.drawnAt = NEVER;
}

static String readMailbox(int box, Letters &out) {
    Guard::feed();
    const uint32_t begun = millis();
    const MailAccount &m = settings.mail[box];
    WiFiClientSecure tls;
    tls.setCACertBundle(CERTIFICATES);
    tls.setHandshakeTimeout(10);
    faultCode = 0;
    if (!tls.connect(m.server.c_str(), 993, 5000)) return fail(linkFault(-1, tls), m.server + " does not answer");
    MailLink link;
    link.write = [&](const std::string &text) { return tls.write(reinterpret_cast<const uint8_t *>(text.data()), text.size()) == text.size(); };
    link.read = [&](char *to, int size) {
        // A minute for all of it, however slowly it drips.
        for (uint32_t start = millis(); millis() - start < 10000 && millis() - begun < 60000; delay(5)) {
            int waiting = tls.available();
            if (waiting > 0) return tls.read(reinterpret_cast<uint8_t *>(to), min(waiting, size));
            if (waiting < 0 || !tls.connected()) break;
        }
        return 0;
    };
    const bool gmail = m.server == "imap.gmail.com";
    return readInbox(link, m.address.c_str(), m.password.c_str(), gmail && settings.mailQuiet, settings.mailTitles, box, out).c_str();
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
    bool again = false;
    fresh = NO_LETTERS;
    fresh.at = Board::clock();
    for (size_t i = 0; i < settings.mail.size(); i++) {
        before = fresh;
        String error = readMailbox(i, fresh);
        if (error.isEmpty()) {
            if (mailFailures[i]) Journal::write(MAIL_WORKS_AGAIN, i + 1);
            mailFailures[i] = 0;
            continue;
        }
        fresh = before;
        if (mailFailures[i] < 255) mailFailures[i]++;
        const int code = mailCode(error.c_str()), why = mailReason(error.c_str()) + (code ? 100 + code : faultCode) * 256;
        RTC_DATA_ATTR static int noted[MAX_MAILBOXES];
        if (mailFailures[i] == 1 || why != noted[i]) Journal::write(MAIL_FAILED, i + 1, why);
        noted[i] = why;
        // Once more soon, then with the others. But too many wrong passwords would lock the mailbox.
        if (error != WRONG_PASSWORD && mailFailures[i] == 1) again = true;
        if (error == WRONG_PASSWORD || mailFailures[i] > 1 || !letters.at) {
            fresh.unread[i] = -1;
            if (problems.isEmpty()) problems = settings.mail[i].name + ": " + error;
            continue;
        }
        fresh.unread[i] = letters.unread[i];
        for (int k = 0; k < letters.count; k++) if (letters.letters[k].box == i) fresh.add(letters.letters[k]);
    }
    if (!fresh.looksLike(letters) || problems != mail.problem) schedule.drawnAt = NEVER;
    mail.asked(localNow(), !again);
    strlcpy(mail.problem, problems.c_str(), sizeof(mail.problem));
    letters = fresh;
    showMail();
    if (settings.mailNew && problems.isEmpty()) {
        int unread = 0;
        for (size_t i = 0; i < settings.mail.size(); i++) unread += letters.unread[i];
        tell(Notice::MAIL_WORKS, unread);
        settings.mailNew = false;
        saveMailNew(false);
    }
}

static StartPage *starting = nullptr;               // while that is on the screen

static void showGetting(const Text &what) {
    if (!starting) return;
    starting->start.joined = true;
    starting->start.problem = "";
    starting->start.getting = &what;
    starting->show();
}

static bool updateAsked = false;                    // in the menu: then say how it went, whatever it is

// Once a day. If it fails, there is always tomorrow.
static void checkForUpdate() {
    uint32_t now = Board::clock();
    if (!now || (updateCheckedAt && now - updateCheckedAt < 24 * 3600)) return;
    updateCheckedAt = now;
    static const Text UPDATES = {"updates", "обновления"};
    showGetting(UPDATES);
    const bool asked = updateAsked;
    updateAsked = false;
    String body = getPublic(String("https://api.github.com/repos/") + REPOSITORY + "/releases?per_page=3");
    std::string latest = latestRelease(body.c_str());
    if (latest.empty()) {
        Journal::write(FETCH_FAILED, FROM_UPDATES, body.isEmpty() ? faultCode : NO_RELEASE);
        if (asked) tell(Notice::CHECKED, 0);
        return;
    }
    Updater::noteLatest(latest.c_str());
    if (asked && Updater::available().isEmpty()) tell(Notice::CHECKED, versionCode(VERSION));
    if ((Updater::worthNews() || (asked && !Updater::available().isEmpty())) && !notices.has(Notice::NEW_VERSION)) tell(Notice::NEW_VERSION, versionCode(Updater::available().c_str()));
}

static void checkBattery();

// Where the data comes from. Each has its own pace and its own failures, and all
// share one trip to the network. What the data looks like is up to the widgets.
struct Supplier {
    Text name;
    Step step;                                      // for the journal
    Feed &feed;
    bool (*wanted)();                               // is it set up?
    int (*minutes)();                               // how often to ask
    bool (*useless)();                              // what is known is of no use any more
    bool needsClock;
    String (*read)();                               // returns an error to show, or ""
};

// On a cable there is nothing to save. But not every minute: each time the data
// has changed, the whole screen blinks.
static int orOnCable(int minutes) {
    constexpr int CABLE_MINUTES = 5;
    return Board::batteryPercent(volts) < 0 ? min(minutes, CABLE_MINUTES) : minutes;
}

static const Supplier SUPPLIERS[] = {
    {{"Home Assistant", "Home Assistant"}, ASKING_HOME, homeAssistant, [] { return settings.homeAssistant(); }, [] { return orOnCable(settings.options.refreshMinutes); },
     [] { return false; }, false,
     [] { return noted(homeAssistant, FROM_HOME, download()); }},
    {{"weather", "погода"}, ASKING_WEATHER, sky, [] { return settings.readsWeather(); }, [] { return max(settings.options.refreshMinutes, WEATHER_MINUTES); },
     [] { return weather.fahrenheit != settings.options.fahrenheit || !weather.known(localNow()); }, false,
     [] { return noted(sky, FROM_WEATHER, downloadWeather()); }},
    {{"Claude", "Claude"}, ASKING_COMPUTER, claude, [] { return settings.readsClaude(); }, [] { return orOnCable(settings.options.refreshMinutes); },
     [] { return false; }, true,
     [] { return noted(claude, FROM_COMPUTER, downloadUsage()); }},
    // Each mailbox has its own failures, so it takes care of them itself.
    {{"mail", "почта"}, ASKING_MAIL, mail, [] { return settings.readsMail(); }, [] { return orOnCable(settings.mailMinutes); },
     [] { return false; }, true,
     [] { return downloadMail(), String(); }},
};

// Everything, however fresh it is.
static void askAll() {
    schedule.fetchAt = localNow();
    for (const Supplier &from : SUPPLIERS) from.feed.askedAt = NEVER;
}

// How often to go online: as often as the most eager one wants. With nothing to
// ask for once a day, to set the clock.
static int fetchInterval() {
    int every = DAY;
    for (const Supplier &from : SUPPLIERS) if (from.wanted()) every = min(every, from.minutes());
    return every;
}

// When the first of them wants to be asked again.
static Minutes nextFetch() {
    if (wifi.failures) return wifi.next(0);
    Minutes next = localNow() + DAY;
    for (const Supplier &from : SUPPLIERS) if (from.wanted()) next = min(next, from.feed.next(from.minutes()));
    return next;
}

// Once a day, or if the time is not known at all. Usually an answer of somebody
// else has set it already.
static String keepClock() {
    const uint32_t now = Board::clock();
    if (now && now - clockSetAt <= 24 * 3600) return "";
    RTC_DATA_ATTR static uint8_t failures = 0;
    if (syncClock()) {
        if (failures) Journal::write(FETCH_WORKS, failures, FROM_TIME + 1);
        failures = 0;
        return "";
    }
    if (!failures) Journal::write(FETCH_FAILED, FROM_TIME, HTTPC_ERROR_READ_TIMEOUT);
    if (failures < 255) failures++;
    return now ? "" : fail(HTTPC_ERROR_READ_TIMEOUT, "Cannot get the time from the internet");
}

// The clock, the battery and the data. Returns what went wrong, in several
// lines.
static String fetch() {
    // The battery pin shares its converter with the radio: read it first.
    volts = Board::batteryVolts();
    Board::rest();
    checkBattery();                                 // the radio would only finish it off
    Guard::feed();
    Guard::doing(JOINING);
    const int every = fetchInterval();
    uint32_t before = clockSetAt;
    String error;
    online = connectWifi();
    if (online) {
        for (Notice good : {Notice::UPDATED, Notice::CHECKED, Notice::MAIL_WORKS}) {     // worth reading, but not worth staying for long
            if (notices.has(good)) schedule.drawnAt = NEVER;
            notices.forget(good);
        }
        noted(wifi, FROM_WIFI, "");
        for (const Supplier &from : SUPPLIERS) {
            if (from.needsClock && from.wanted() && !Board::clock()) keepClock();
            if (!from.wanted() || (from.needsClock && !Board::clock())) continue;
            const bool useless = from.useless() && !from.feed.failures;
            if (!useless && !from.feed.due(localNow(), from.minutes(), every)) continue;
            Guard::doing(from.step);
            showGetting(from.name);
            const String failed = from.read();
            if (error.isEmpty()) error = failed;
        }
        Guard::doing(ASKING_TIME);
        const String timeless = keepClock();
        if (!timeless.isEmpty()) error = timeless;
        Guard::doing(ASKING_UPDATES);
        checkForUpdate();
    } else {
        error = noted(wifi, FROM_WIFI, wifiError());
    }
    // The radio is the biggest consumer: off before the slow screen update.
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    if (clockSetAt != before) {
        if (const int fault = Board::saveClock()) Journal::write(NO_CLOCK_CHIP, fault);
    }
    Guard::doing(NOTHING);

    if (Board::clock() && error.isEmpty()) fetchedAt = localNow();
    if (Board::clock()) schedule.fetched(state, localNow(), nextFetch());
    log_i("fetched at %d, next at %d", localNow(), schedule.fetchAt);
    return error;
}

// --- screen ----------------------------------------------------------------

static Screen screen(Minutes now) {
    Screen out(Board::frame(), state, now);
    out.battery = Board::batteryPercent(volts);
    out.notices = notices;
    out.asleep = schedule.asleep(state.options, now);
    out.part = noticePart;
    out.updateProblem = updateProblem;
    out.caseButtons = settings.caseButtons;
    out.notEncrypted = notEncrypted;
    out.oldScript = oldScript && settings.readsClaude();
    out.connected = settings.homeAssistant() || settings.readsWeather() || settings.readsMail() || settings.options.asksComputer();
    // One lost connection is not worth a word, unless there is no data at all.
    const int bearable = settings.homeAssistant() && !homeSize ? 0 : 1;
    for (const Feed *feed : {&wifi, &homeAssistant, &sky, &claude}) {
        if (feed->failures > (feed == &claude && computerRefuses ? 0 : bearable) && out.problem.empty()) out.problem = feed->problem;
    }
    if (settings.readsMail()) out.mailProblem = mail.problem;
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

static void versionSeen() {
    if (!notices.has(Notice::NEW_VERSION)) return;
    Updater::newsSeen();
    notices.forget(Notice::NEW_VERSION);
}

// The list of notices is not on the screen any more: what was read in it is over.
static void forgetRead() {
    if (notices.read & bitOf(Notice::NEW_VERSION)) versionSeen();
    notices.dropRead();
    NoticeSet now = screen(localNow()).problems();
    const int percent = Board::batteryPercent(volts);
    if (percent >= 0 && percent < 30) now |= bitOf(Notice::LOW_BATTERY);     // it wavers around the limit
    notices.problemsNow(now);
}

// Brings data and screen up to date. Needs the clock to be set.
static void leavePage() {
    // Called many times a second on a cable, but nothing is over before something is to be drawn.
    if (schedule.page != PAGE_MAIN && schedule.toDraw(state, localNow()) != Schedule::NOTHING) schedule.leave(screen(localNow()), localNow());
}

static void update() {
    leavePage();
    if (schedule.fetchDue(localNow())) fetch();
    Minutes now = localNow();
    leavePage();                                    // it may have been about something that is over
    switch (schedule.toDraw(state, now)) {
        case Schedule::ALL: {
            if (schedule.page != PAGE_NOTICES) forgetRead();
            Screen shown = screen(now);
            Clock clock = shown.draw(schedule.page);
            Board::show();
            if (schedule.page == PAGE_NOTICES) notices.read |= shown.onPart();
            schedule.drawn(state, now, clock);
            break;
        }
        case Schedule::CLOCK: moveClock(now); break;
        default: break;
    }
}

// Over whatever is on the screen, so that a restart does not wipe it.
static void showToast(const String &title, const String &text) {
    Told told;
    told.title = title.c_str();
    told.text = text.c_str();
    screen(0).drawToast(told);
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

[[noreturn]] static void setupPortal() {
    versionSeen();                                  // it is offered there
    Board::message(ICON_GEAR, "Setup", "Starting, you can release the button.");
    runSetupPortal(settings, state, Board::clock() ? localNow() : NEVER);    // restarts once saved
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
// Only a button wakes it again. The clock chip goes on, the settings stay.
[[noreturn]] static void turnOff() {
    Journal::write(TURNED, 0);
    Screen out = screen(NEVER);
    out.drawOff();
    Board::show();
    waitForRelease();
    turnedOff = true;
    schedule.drawnAt = NEVER;
    Guard::allWell();
    Board::sleep(0);
}

static void runMenu() {
    versionSeen();                                  // it is the first line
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
        Guard::feed();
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
                // After a restart, as from the settings page: there is the most memory.
                Board::message(ICON_DOWNLOAD, "Installing", "Starting, you can release the button.");
                waitForRelease();                   // held during a restart it would open the settings
                Updater::request();
                Guard::allWell();
                ESP.restart();
                break;
            case Screen::REFRESH:
                menu.busy = true;
                paint(false);
                askAll();
                for (Feed *feed : {&wifi, &homeAssistant, &sky}) feed->failures = max(feed->failures, 1);   // so that another one is shown
                updateCheckedAt = 0;
                updateAsked = true;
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
            case Screen::TURN_OFF: turnOff();
            default: open = false;
        }
        if (open) {
            saveSettings(settings);
            applyOptions();
            paint(whole);
        }
        if (button == BOARD_BUTTON) waitForRelease();
        start = millis();
    }
    free(before);
    schedule.open(schedule.page == PAGE_NOTICES ? schedule.back : schedule.page, settings.options, localNow());
    if (updateAsked) schedule.quietUntil = 0;       // new data was asked for
    schedule.drawnAt = NEVER;
    update();
}

// Without the time there is nothing but setup, and a version on trial that
// cannot join the Wi-Fi may need another password.
static void openMenu() {
    starting = nullptr;
    if (!Board::clock() || Updater::onTrial()) setupPortal();
    runMenu();
}

static void turnPage(int step) {
    noticePart = 0;
    schedule.turnPage(screen(localNow()), localNow(), step);
    if (schedule.fetchDue(localNow())) askAll();    // there is no other page
    log_i("button: page %d", (int)schedule.page);
    update();
}

// The same page again, or the one that was just opened.
static void drawAgain(int part = 0) {
    schedule.drawnAt = NEVER;
    noticePart = part;
    update();
}

// Whoever presses a button has seen what the page on the screen says. Without a
// press nobody knows, so it is told again on the next page.
static void seen() {
    if (Board::clock() && schedule.page == schedule.drawnPage) notices.read |= screen(localNow()).toldBy(schedule.page);
}

// `held` only matters for the button of the board. While there is a bar at the
// bottom, a press opens the notices. From there it goes on to the rest of them
// and then back. While the board is starting there are no pages, only setup.
// At night the first press only wakes: the page of the day, then with new data.
static void act(Button button, bool held) {
    noteButton(button);
    if (button != BOARD_BUTTON) Board::forgetPress();
    seen();
    const bool arrow = button == PREVIOUS_BUTTON || button == NEXT_BUTTON;
    const int step = button == PREVIOUS_BUTTON ? -1 : 1;
    const bool noPages = !Board::clock() || starting;
    const bool slept = !noPages && schedule.asleep(settings.options, localNow());
    if (!noPages) schedule.wake(localNow());
    if (slept && !held) {
        schedule.open(PAGE_MAIN, settings.options, localNow());
        drawAgain();
        askAll();
        update();
        return;
    }
    if (slept) askAll();                            // when the menu is closed
    if (held || (noPages && button == SELECT_BUTTON)) {
        openMenu();
    } else if (noPages) {
        return;
    } else if (schedule.drawnPage == PAGE_NOTICES && schedule.page == PAGE_NOTICES) {
        const int part = noticePart + step;
        if (part >= 0 && part < screen(localNow()).parts()) {
            schedule.quietUntil = schedule.pageUntil = localNow() + Schedule::READING;
            drawAgain(part);
        } else if (step > 0) {
            schedule.open(schedule.back, settings.options, localNow());
            drawAgain();
        } else {
            turnPage(step);
        }
    } else if (!arrow && schedule.page == schedule.drawnPage && screen(localNow()).hasUnread(schedule.page)) {
        schedule.openNotices(settings.options, localNow());
        drawAgain();
    } else if (button == SELECT_BUTTON) {
        openMenu();
    } else {
        turnPage(step);
    }
    seen();
}

// Stays awake for `ms` or 10 s after the last press.
static void waitForButton(uint32_t ms) {
    for (uint32_t start = millis(); millis() - start < ms; delay(20)) {
        Guard::feed();
        const Button button = Board::pressed();
        if (button != NO_BUTTON) {
            act(button, button == BOARD_BUTTON && heldLong(millis()));
            if (Board::clock() && !starting) {
                start = millis();
                ms = 10000;
            }
        }
        if (Board::clock() && !starting) update();
        Board::rest();
    }
}

// --- news ------------------------------------------------------------------

// Asks for news of Claude. The computer answers when there are some, or after
// less than a minute, so this does not wait for it.
struct NewsLine {
    WiFiClient line;
    String answer;
    uint32_t askedAt = 0, notBefore = 0;            // millis()
    bool asked = false;
    int failures = 0;                               // in a row

    void hangUp() {
        line.stop();
        answer = "";
        asked = false;
    }
    void pause(uint32_t ms) { notBefore = millis() + ms; }

    void ask() {
        if (computerHost.isEmpty()) computerHost = settings.computer.length() ? chosenComputer() : foundComputer();
        const int colon = computerHost.lastIndexOf(':');
        const String host = computerHost.substring(0, colon);
        asked = true;
        askedAt = millis();
        if (!line.connect(host.c_str(), computerHost.substring(colon + 1).toInt(), 2000)) return;
        line.print("GET /?news=" + String(sessions.news) + " HTTP/1.1\r\nHost: " + host + "\r\n" + BADGE + ": " + badge() + "\r\nConnection: close\r\n\r\n");
    }

    // Home Assistant does not hold an answer back, so ask again and again.
    void askHome() {
        if ((int32_t)(millis() - notBefore) < 0) return;
        failures = askHomeAboutClaude() ? 0 : failures + 1;
        pause(15000);
    }

    void listen() {
        if (!settings.options.claude) return askHome();
        if (!asked) {
            if ((int32_t)(millis() - notBefore) >= 0) ask();
            return;
        }
        char piece[256];
        while (line.available() > 0) {
            const int got = line.read(reinterpret_cast<uint8_t *>(piece), sizeof(piece));
            if (got <= 0) break;
            answer.concat(piece, got);
        }
        const bool tooMuch = answer.length() > 8000, tooLong = millis() - askedAt > 65000;
        if (line.connected() && !tooMuch && !tooLong) return;
        const int body = answer.indexOf("\r\n\r\n");
        const uint32_t before = sessions.news;
        const bool good = body > 0 && !tooMuch && heardFrom(answer.c_str() + body + 4);
        if (answer.startsWith("HTTP/1.1 403")) computerSilent = true;   // the next regular request tells
        const bool quick = millis() - askedAt < 10000;
        failures = good ? 0 : failures + 1;
        hangUp();
        if (!good) pause(5000);
        else if (quick && sessions.news == before) pause(10000);        // nobody holds the answer back
    }
};

static bool hearsNews() {
    const bool told = settings.options.claude ? sessions.news : sessions.at != NEVER;       // does somebody watch the sessions?
    return settings.readsClaude() && settings.options.claudeNews && told && !computerSilent
        && Board::batteryPercent(volts) < 0 && !settings.options.isNight(localNow());
}

// On a cable the board can afford to stay in the Wi-Fi. For the rest it does the
// same as when it wakes up each minute.
static void waitForNews() {
    if (!hearsNews()) return;
    Board::usbPort(false);                          // as after sleep
    NewsLine news;
    Guard::doing(WATCHING_CLAUDE);
    auto leave = [&] {                              // before everything else that needs the radio, or wants it off
        news.hangUp();
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    };
    for (; hearsNews(); delay(20)) {
        Guard::feed();
        if (Board::pressed() != NO_BUTTON) {
            leave();
            waitForButton(10000);
            continue;
        }
        if (schedule.fetchDue(localNow())) leave();
        update();
        Board::rest();
        if (WiFi.status() != WL_CONNECTED) {
            news.hangUp();
            if (!connectWifi()) news.failures++;
        } else {
            news.listen();
        }
        // It sleeps or has gone. The next regular request will tell.
        if (news.failures >= 3) computerSilent = true;
    }
    leave();
    Guard::doing(NOTHING);
}

// --- wake-ups --------------------------------------------------------------

// Without this a full stack looks like a crash at random. Says so before it comes to that.
static void noteStack() {
    constexpr int TIGHT = 2048;
    RTC_DATA_ATTR static int least = TIGHT;
    const int left = uxTaskGetStackHighWaterMark(nullptr);
    if (left < least) Journal::write(TROUBLE, STACK_TIGHT, least = left);
}

// The owner has asked for it, in the menu or on the settings page. Restarts if all is well.
static void installUpdate(const String &version) {
    Guard::doing(UPDATING);
    Progress progress(version, settings.options);
    String error;
    int percent = Board::batteryPercent(volts);
    if (percent >= 0 && percent < 20) error = "Charge the battery first";
    else if (!connectWifi()) error = "No Wi-Fi";
    else error = Updater::install(version, [&](int percent) { progress.show(percent); });
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    noteStack();
    if (error.isEmpty()) ESP.restart();
    Journal::write(NOT_INSTALLED, installReason(error.c_str()), versionCode(version.c_str()));
    strlcpy(updateProblem, error.c_str(), sizeof(updateProblem));
    tell(Notice::NOT_INSTALLED);
    Guard::doing(NOTHING);
}

// After power-on, RESET or setup somebody is watching. Without the time there is
// nothing new to show: say what is going on and keep trying.
static void firstRun(bool turnedOn) {
    constexpr uint32_t TRY_MS = 5 * 60000;
    StartPage page(settings.options);
    if (turnedOn || (esp_reset_reason() == ESP_RST_SW && !Guard::hung())) {   // or setup or an update has just ended, its page is still there
        if (Updater::onTrial()) page.start.version = VERSION;
        page.start.network = settings.ssid.c_str();
        page.show();
        starting = &page;
    } else {
        // Restarts that nobody asked for leave a trace here, see soc/reset_reasons.h.
        int why = esp_rom_get_reset_reason(0);
        showToast("Connecting", settings.ssid + (why == RESET_REASON_CHIP_POWER_ON ? "" : "  (restart " + String(why) + ")"));
    }
    String shown;
    for (uint32_t start = millis(); millis() - start < TRY_MS;) {
        String error = fetch();
        if (Board::clock()) schedule.wake(localNow());                  // somebody has switched it on
        // Whatever comes next, a page takes its place.
        if (Board::clock() && (online || !Updater::onTrial())) starting = nullptr;
        // A new version has to show that it can draw and be replaced by another one.
        if (Updater::onTrial() && online && Board::clock()) {
            tell(Notice::UPDATED, versionCode(VERSION));
            update();
            Updater::confirm();
        }
        if (Board::clock() && !Updater::onTrial()) {    // other problems go to the toast
            // Keep the USB port up for a minute, so that new firmware can be
            // uploaded without the BOOT button.
            waitForButton(60000);
            return;
        }
        error = brief(error);
        const uint32_t tried = millis() - start;
        if (starting) {
            page.start.joined = online;
            page.start.problem = error.c_str();
            page.start.minutes = tried < TRY_MS ? (TRY_MS - tried + 59999) / 60000 : 0;
            page.show();
        } else if (shown != error) {
            showToast("Hold the button for setup", error);
        }
        shown = error;
        waitForButton(15000);
    }
    if (starting && !Updater::onTrial()) {
        page.start.minutes = 0;
        page.show();
    }
    starting = nullptr;
}

static void checkBattery() {
    if (Board::batteryEmpty(volts)) volts = Board::batteryVolts();      // it may be charged by now
    if (Board::batteryEmpty(volts)) {
        // Below this a LiPo cell wears out. Look again in an hour.
        if (!lowBatteryShown) Journal::write(BATTERY_EMPTY, volts * 1000);
        if (!lowBatteryShown) Board::message(ICON_ALERT, "Battery is empty", "Connect a USB-C cable.");
        lowBatteryShown = true;
        schedule.drawnAt = NEVER;
        Board::sleep(3600);
    }
    lowBatteryShown = false;
}

static void noteStart() {
    const esp_reset_reason_t reason = esp_reset_reason();
    const bool sudden = reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT || reason == ESP_RST_BROWNOUT;
    Journal::write(STARTED, reason + (sudden ? Guard::wasDoing() * 256 : 0), versionCode(VERSION));
    if (Guard::hung()) Journal::write(HUNG, Guard::wasDoing());
    if (reason != ESP_RST_PANIC && reason != ESP_RST_INT_WDT && reason != ESP_RST_TASK_WDT) return;
    std::unique_ptr<esp_core_dump_summary_t> crash(new esp_core_dump_summary_t());
    const bool known = esp_core_dump_get_summary(crash.get()) == ESP_OK;
    // A watchdog has no cause of the processor, and neither has a check of the program itself.
    const uint32_t why = known ? crash->ex_info.exc_cause : 0;
    Journal::write(CRASHED, !known || reason != ESP_RST_PANIC ? 0 : why < 64 ? why + 1 : 1 + BY_ITSELF, known ? crash->exc_pc : 0);
    esp_core_dump_image_erase();                    // the rest of it may hold a password
}

// It has failed again and again. Leaves the network and the data alone, so that
// the settings can be reached, and tries once more after an hour.
static void safeMode(esp_sleep_wakeup_cause_t cause) {
    if (cause == ESP_SLEEP_WAKEUP_TIMER) return Guard::tryOnceMore();
    if (cause == ESP_SLEEP_WAKEUP_EXT1) setupPortal();
    Journal::write(SAFE_MODE, Guard::badStarts());
    Board::message(ICON_ALERT, "Something keeps failing", "Press the button for the settings. There you can install\nanother version or see the journal, under About.\nWithout that the board tries again in an hour.");
    schedule.drawnAt = NEVER;
    Board::forgetPress();
    for (uint32_t start = millis(); millis() - start < 60000; delay(20)) {
        Guard::feed();
        if (Board::pressed() != NO_BUTTON) setupPortal();
    }
    Board::sleep(3600);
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
    Guard::begin();
    if (cause == ESP_SLEEP_WAKEUP_UNDEFINED) noteStart();
    if (turnedOff && cause == ESP_SLEEP_WAKEUP_TIMER) Board::sleep(0);       // a button was stuck, look again
    const bool turnedOn = turnedOff;
    turnedOff = false;
    if (turnedOn) Journal::write(TURNED, 1);
    Updater::begin();
    settings = loadSettings();
    if (settings.unreadable && cause == ESP_SLEEP_WAKEUP_UNDEFINED) Journal::write(SECRETS_UNREADABLE, Vault::hasKey() ? 2 : 1);
    if (settings.exposed && cause == ESP_SLEEP_WAKEUP_TIMER && !Updater::onTrial() && !Board::batteryEmpty(volts)) {
        // Not on trial: the version before could not read them any more. The key
        // needs the radio and the wiping must not have it on, so one after the other.
        if (!Vault::hasKey() && Vault::ready()) Board::sleep(1);
        hideExposed(settings);
        notEncrypted = settings.exposed;
        if (!notEncrypted) updateCheckedAt = 0;
    }
    applyOptions();
    showMail();
    if (settings.readsWeather()) state.weather = weather;
    if (settings.readsClaude()) {
        state.ownUsage = usage;
        state.sessions = sessions;
    }
    state.place = settings.place.name;
    if (!Board::frame()) {
        Journal::write(TROUBLE, NO_PICTURE);
        Board::sleep(3600);
    }
    if (cause == ESP_SLEEP_WAKEUP_UNDEFINED) volts = Board::batteryVolts();     // not known after a restart
    checkBattery();
    const Button woken = Board::wokenBy();              // so the press began before millis() did
    if (!settings.complete()) setupPortal();
    // Before anything that may be the reason for the trouble.
    if (cause == ESP_SLEEP_WAKEUP_UNDEFINED && Board::buttonDown() && heldLong(0)) setupPortal();
    if (Guard::helpless()) safeMode(cause);
    const bool held = !turnedOn && woken == BOARD_BUTTON && heldLong(0);

    if (homeSize) unpackState(std::string(home, homeSize), state);

    if (cause == ESP_SLEEP_WAKEUP_UNDEFINED) {
        String undone = Updater::takeUndone(), version = Updater::takeRequest();
        if (!undone.isEmpty()) tell(Notice::WENT_BACK, versionCode(undone.c_str()));
        if (!version.isEmpty()) installUpdate(version);
    }

    bool brownout = esp_rom_get_reset_reason(0) == RESET_REASON_SYS_BROWN_OUT;
    if (cause == ESP_SLEEP_WAKEUP_UNDEFINED && !(brownout && Board::clock())) {
        firstRun(false);                            // after a dip of the supply just go on
        if (Updater::onTrial()) Updater::undo(online ? NO_TIME : NO_WIFI);
    } else if (turnedOn) {
        Board::forgetPress();                       // that one was for this
        schedule.open(PAGE_MAIN, settings.options, localNow());
        askAll();                                   // what it knows may be weeks old
        firstRun(true);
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
    Guard::allWell();
    waitForNews();

    noteStack();
    int32_t left = schedule.wakeAt(localNow()) * 60 - (int32_t)localSeconds();
    Board::sleep(left > 1 ? left : 1);
}

void loop() {}
