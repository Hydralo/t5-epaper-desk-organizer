#include "setup/setup_portal.h"

#include <ArduinoJson.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <qrcode.h>

#include <memory>

#include "board/board.h"
#include "board/guard.h"
#include "board/progress.h"
#include "board/updater.h"
#include "board/vault.h"
#include "core/journal.h"
#include "setup/setup_page.h"
#include "ui/sample.h"

static constexpr char NETWORK[] = "Desk-Organizer";
static constexpr uint32_t TIMEOUT_MS = 15 * 60 * 1000;        // enough to make an app password meanwhile
static constexpr size_t JOURNAL_LINES = 100;
static constexpr int REFRESH_CHOICES[] = {5, 10, 15, 30, 60};        // minutes
static constexpr int HOME_CHOICES[] = {3, 15, 60, 0};                // 0: never
static constexpr int MAIL_CHOICES[] = {10, 15, 30, 60, 120};

static String escape(String s) {
    s.replace("&", "&amp;");
    s.replace("<", "&lt;");
    s.replace("\"", "&quot;");
    return s;
}

template <size_t N>
static String minuteOptions(const int (&choices)[N], int chosen) {
    String options;
    for (int minutes : choices) options += "<option value=" + String(minutes) + (minutes == chosen ? " selected>" : ">") + (minutes ? String(minutes) + " minutes" : String("Never"));
    return options;
}

// For the script on the page: the key, the name and the switch of each, and
// whether it has more to say in a wide place.
static String widgets() {
    String out = "[";
    for (const Widget *w : WIDGETS) {
        const char *name = "";
        for (const Switch &s : SWITCHES) if (s.on == w->on) name = s.name;
        out += String(out.length() > 1 ? "," : "") + "['" + w->key + "','" + w->name.en + "','" + name + "'," + (w->spreads ? "1]" : "0]");
    }
    return out + "]";
}

// For the script on the page. Without the passwords.
static String mailboxes(const Settings &s) {
    JsonDocument doc;
    JsonArray list = doc.to<JsonArray>();
    for (const MailAccount &m : s.mail) {
        JsonObject o = list.add<JsonObject>();
        o["name"] = m.name;
        o["address"] = m.address;
        o["server"] = m.server;
        o["saved"] = !m.password.isEmpty();
    }
    String out;
    serializeJson(doc, out);
    out.replace("<", "\\u003c");                    // or it could end the script
    return out;
}

static String clockValue(int minutes) {
    char text[12];
    snprintf(text, sizeof(text), "%02d:%02d", minutes / 60 % 24, minutes % 60);
    return text;
}

// The newest first. The code before the text is for a report of a fault.
static String journal(const Settings &s) {
    String out;
    for (const Entry &e : Journal::read(JOURNAL_LINES)) {
        char time[24] = "no time yet";
        if (e.at) {
            const Minutes at = e.at / 60 + offsetAt(s.zone.c_str(), e.at);
            const Date d = dateOf(at);
            snprintf(time, sizeof(time), "%04d-%02d-%02d %02d:%02d", d.year, d.month, d.day, at % DAY / 60, at % 60);
        }
        out += String("<li><small>") + time + "</small>" + describe(e).c_str();
    }
    return out.isEmpty() ? "<li>Nothing yet." : out;
}

// Changes with every start of the page. Another page that is open in the same
// browser could send forms to the board too, but it does not know this.
static String pageKey;

static String whyOpen() {
    return Vault::hasKey() ? "the chip has a key, but a test of it failed." : "the chip has no key for that, and none could be written.";
}

// The value of a {{name}} in setup_page.h.
static String value(const String &name, const Settings &s, const String &networks, const String &error) {
    const Options &o = s.options;
    auto checked = [](bool on) { return on ? " checked" : ""; };
    auto saved = [](const String &secret) { return secret.isEmpty() ? "" : "saved, leave empty to keep"; };
    for (const Switch &w : SWITCHES) {
        if (name == w.name) return !(o.*w.on) ? "" : w.box ? " checked" : " selected";
    }
    if (name == "error") return error.isEmpty() ? "" : "<p role=alert><b>" + escape(error) + "</b></p>";
    if (name == "networks") return networks;
    if (name == "ssid") return escape(s.ssid);
    if (name == "password") return saved(s.password);
    if (name == "server") return escape(s.server);
    if (name == "computer") return escape(s.computer);
    if (name == "token") return saved(s.token);
    if (name == "weather") return escape(s.weather);
    if (name == "city") return escape(s.city);
    if (name == "zone") return escape(s.zone);
    if (name == "day") return o.night ? "" : " hidden";
    if (name == "from") return clockValue(o.nightStart);
    if (name == "to") return clockValue(o.nightEnd);
    if (name == "main") return escape(o.main.c_str());
    if (name == "pages") return escape(o.pages.c_str());
    if (name == "widgets") return widgets();
    if (name == "rotated") return checked(s.rotated);
    if (name == "version") return VERSION;
    if (name == "key") return pageKey;
    if (name == "journal") return journal(s);
    if (name == "safety") return s.unreadable ? "cannot be decrypted" : s.encrypted ? "encrypted" : s.exposed ? "not encrypted" : "nothing saved yet";
    if (name == "stored") {
        if (s.unreadable) return "The saved passwords cannot be decrypted. Enter them again and save.";
        if (s.encrypted) return String("Your passwords and the token are encrypted, with a key inside the chip.") + (s.exposed ? " An older copy that is not gets wiped soon." : "");
        if (s.exposed) return "The Wi-Fi password and the token are not encrypted: " + whyOpen() + " So this board keeps no mail passwords.";
        return "Your passwords and the token will be encrypted. The first save writes a key for that into the chip, once and for good. It does not get in the way of other firmware.";
    }
    if (name == "upgrade") {
        String latest = Updater::available();
        if (latest.isEmpty()) return "";
        return "<form method=post action=\"/upgrade?key=" + pageKey + "\" class=news><b>Version " + escape(latest) +
               " is out</b><small>This is " + VERSION + ". The settings stay. If the new version does not work, the board "
               "goes back to this one by itself.</small><button>Install " + escape(latest) + "</button></form>";
    }
    if (name == "address") return WiFi.softAPIP().toString();
    if (name == "refresh") {
        return minuteOptions(REFRESH_CHOICES, o.refreshMinutes);
    }
    if (name == "home_after") return minuteOptions(HOME_CHOICES, o.homeMinutes);
    if (name == "mail_every") return minuteOptions(MAIL_CHOICES, s.mailMinutes);
    if (name == "mail_titles") return checked(s.mailTitles);
    if (name == "mail_quiet") return checked(s.mailQuiet);
    if (name == "mail_max") return String(MAX_MAILBOXES);
    if (name == "mail_domains") return mailDomains();
    if (name == "mailboxes") return mailboxes(s);
    log_e("no value for %s", name.c_str());
    return "";
}

static String page(const Settings &s, const String &networks, const String &error) {
    String out;
    out.reserve(sizeof(SETUP_PAGE) + 2000);
    const char *at = SETUP_PAGE;
    while (const char *open = strstr(at, "{{")) {
        const char *close = strstr(open, "}}");
        out.concat(at, open - at);
        String name;
        name.concat(open + 2, close - open - 2);
        out += value(name, s, networks, error);
        at = close + 2;
    }
    return out + at;
}

static String note(const String &text) {
    return "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'>"
           "<title>Desk organizer</title><style>:root{color-scheme:light dark}body{font:17px/1.4 system-ui;"
           "max-width:420px;margin:24px auto;padding:0 20px}button{font:inherit;padding:12px 20px}</style>" + text;
}

// The mailboxes of the form, `known` are the earlier ones. Returns what is wrong.
static String readMailboxes(WebServer &web, const std::vector<const Settings *> &known, Settings &s) {
    String error;
    for (int i = 0; i < MAX_MAILBOXES && web.hasArg("address" + String(i)); i++) {
        const String n(i);
        MailAccount m;
        m.address = web.arg("address" + n);
        m.password = web.arg("secret" + n);
        m.name = web.arg("label" + n);
        m.server = web.arg("imap" + n);
        for (String *text : {&m.address, &m.name, &m.server}) text->trim();
        m.password.replace(" ", "");                // Google shows them in groups of four
        m.address.toLowerCase();
        m.server.toLowerCase();
        std::string server = mailServer(m.address.c_str());
        if (!server.empty()) m.server = server.c_str();
        if (m.name.isEmpty()) m.name = m.address.substring(0, m.address.indexOf('@'));
        // Only for the same server: another one must not get the saved password.
        for (const Settings *k : known) {
            for (const MailAccount &old : k->mail) {
                if (m.password.isEmpty() && old.address == m.address && old.server == m.server) m.password = old.password;
            }
        }
        String wrong = mailRefuses(m.address.c_str()).c_str();
        if (wrong.isEmpty() && m.server.isEmpty()) wrong = "Enter the mail server";
        if (wrong.isEmpty() && m.password.isEmpty()) wrong = "Enter the app password";
        if (error.isEmpty() && !wrong.isEmpty()) error = m.address + ": " + wrong;
        s.mail.push_back(m);
    }
    // Without a word, a mailbox with nothing unread would look like one that does not work.
    const std::vector<MailAccount> &before = known.back()->mail;
    s.mailNew = known.back()->mailNew || s.mail.size() != before.size();
    for (size_t i = 0; !s.mailNew && i < s.mail.size(); i++) {
        s.mailNew = s.mail[i].address != before[i].address || s.mail[i].password != before[i].password || s.mail[i].server != before[i].server;
    }
    s.mailTitles = web.hasArg("mail_titles");
    s.mailQuiet = web.hasArg("mail_quiet");
    for (int minutes : MAIL_CHOICES) {
        if (web.arg("mail_every").toInt() == minutes) s.mailMinutes = minutes;
    }
    return error;
}

// Reads the form. What was left empty comes from the last try, `draft`, or from
// what is saved, `current`. Returns what is wrong.
static String readForm(WebServer &web, const Settings &current, const Settings &draft, Settings &s) {
    s.ssid = web.arg("ssid");
    s.password = web.arg("password");
    s.server = web.arg("server");
    s.token = web.arg("token");
    s.zone = web.arg("zone");
    s.city = web.arg("city");
    s.rotated = web.hasArg("rotated");
    s.caseButtons = current.caseButtons;
    s.encrypted = current.encrypted;
    s.exposed = current.exposed;
    s.sealed = current.sealed;
    s.computer = web.arg("computer");
    s.computer.trim();
    s.computer.toLowerCase();
    s.computer.replace("http://", "");
    if (s.computer.indexOf('/') >= 0) s.computer.remove(s.computer.indexOf('/'));
    s.weather = web.arg("weather");
    s.weather.trim();
    if (s.weather == current.weather) s.place = current.place;
    s.server.trim();
    s.token.trim();
    s.server.toLowerCase();
    while (s.server.endsWith("/")) s.server.remove(s.server.length() - 1);
    for (const Settings *known : {&draft, &current}) {
        if (s.password.isEmpty() && s.ssid == known->ssid) s.password = known->password;
        // Only for the same address: another one must not get the saved token.
        if (s.token.isEmpty() && s.server == known->server) s.token = known->token;
    }
    const String mailError = readMailboxes(web, {&draft, &current}, s);

    Options &o = s.options;
    for (const Switch &w : SWITCHES) if (w.box) o.*w.on = web.hasArg(w.name);
    o.main = web.arg("main").substring(0, 100).c_str();
    o.pages = web.arg("pages").substring(0, 100).c_str();
    o.russian = web.arg("lang") == "ru";
    o.fahrenheit = web.arg("degrees") == "F";
    o.hours12 = web.arg("hours") == "12";
    o.claude = web.arg("claude") == "computer";
    for (int minutes : REFRESH_CHOICES) {
        if (web.arg("refresh").toInt() == minutes) o.refreshMinutes = minutes;
    }
    for (int minutes : HOME_CHOICES) {
        if (web.arg("home_after") == String(minutes)) o.homeMinutes = minutes;
    }
    int from = parseClock(web.arg("from").c_str()), to = parseClock(web.arg("to").c_str());
    if (from >= 0 && to >= 0 && from != to) {
        o.nightStart = from;
        o.nightEnd = to;
    } else if (o.night) {
        return "Enter when the night begins and ends";
    }

    if (s.ssid.isEmpty()) return "Enter the Wi-Fi name";
    if (s.zone.isEmpty()) return "Open this page in a browser with JavaScript: it sets the time zone";
    if (!s.server.isEmpty() && !s.server.startsWith("http://")) return "The address must start with http://";
    if (s.token.isEmpty() && !s.server.isEmpty() && !current.token.isEmpty()) {
        return "The address is new: enter the token again, or clear the address to go without Home Assistant";
    }
    return mailError;
}

// The board changes over only after the whole file has been checked.
static void receiveFirmware(HTTPUpload &upload, int size, const Options &options, String &error) {
    static std::unique_ptr<Progress> progress;
    switch (upload.status) {
        case UPLOAD_FILE_START:
            Updater::abandon();                     // an earlier try that failed
            Updater::confirm();                     // it goes over the version before this one, so there is no way back
            error = "";
            progress.reset(new Progress("", options));
            break;
        case UPLOAD_FILE_WRITE:
            if (error.isEmpty()) error = Updater::write(upload.buf, upload.currentSize, upload.totalSize == 0);
            Guard::feed();
            // The size is that of the whole form, a little more than the file.
            if (error.isEmpty() && size > 0) progress->show(min<int64_t>(int64_t(upload.totalSize + upload.currentSize) * 100 / size, 99));
            break;
        case UPLOAD_FILE_END:
            if (error.isEmpty()) {
                progress->show(100);
                error = Updater::finish();
            }
            if (!error.isEmpty()) Journal::write(NOT_INSTALLED, installReason(error.c_str()));
            progress.reset();
            break;
        default:
            progress.reset();
            Updater::abandon();
            error = "The file did not arrive completely";
            Journal::write(NOT_INSTALLED, installReason(error.c_str()));
    }
}

// Draws the network as a QR code that phone cameras understand.
static void showSetup(const String &password, const String &address) {
    static String shownPassword, shownAddress;      // the QR library passes no context
    shownPassword = password;
    shownAddress = address;
    esp_qrcode_config_t config = ESP_QRCODE_CONFIG_DEFAULT();
    config.display_func = [](esp_qrcode_handle_t code) {
        State none;
        none.options.dark = Board::dark;
        Screen(Board::frame(), none, 0).drawSetup(
            NETWORK, shownPassword.c_str(), shownAddress.c_str(), esp_qrcode_get_size(code),
            [code](int x, int y) { return esp_qrcode_get_module(code, x, y); });
        Board::show();
    };
    if (esp_qrcode_generate(&config, (String("WIFI:T:WPA;S:") + NETWORK + ";P:" + password + ";;").c_str()) != ESP_OK) {
        Board::message(ICON_GEAR, "Setup", String("1. Join the Wi-Fi ") + NETWORK + "\n    password " + password + "\n2. Open " + address);
    }
}

// Without the characters that look alike. Twelve are too many to try out, even
// for someone who has recorded how the phone joined.
static String randomText(int length) {
    static const char LETTERS[] = "23456789abcdefghjkmnpqrstuvwxyz";
    String out;
    while (length--) out += LETTERS[esp_random() % (sizeof(LETTERS) - 1)];
    return out;
}

// The main page as it would look with what is chosen in the form right now.
static void sendPicture(WebServer &web, State shown, Minutes now) {
    shown.options.main = web.arg("main").substring(0, 100).c_str();
    shown.options.russian = web.arg("lang") == "ru";
    shown.options.hours12 = web.arg("hours") == "12";
    shown.options.dark = web.hasArg("dark");
    for (const Switch &s : SWITCHES) {
        for (const Widget *w : WIDGETS) if (s.on == w->on) shown.options.*s.on = web.hasArg(s.name);
    }
    leaveOut(shown);
    if (now == NEVER) now = parseTime("2026-12-22T14:20");      // the clock is not set yet
    addSamples(shown, now);
    std::unique_ptr<uint8_t, decltype(&free)> frame(static_cast<uint8_t *>(ps_malloc(FRAME_BYTES)), free);
    if (!frame) return web.send(500, "text/plain", "");
    Screen(frame.get(), shown, now).draw(PAGE_MAIN);
    toBitmap(frame.get());
    uint8_t header[BITMAP_HEADER];
    bitmapHeader(header, shown.options.dark);
    web.sendHeader("Cache-Control", "no-store");
    web.setContentLength(BITMAP_HEADER + FRAME_BYTES);
    web.send(200, "image/bmp", "");
    web.client().write(header, BITMAP_HEADER);
    constexpr int PIECE = 8192;
    for (int at = 0; at < FRAME_BYTES && web.client().connected(); at += PIECE) {
        web.client().write(frame.get() + at, min(PIECE, FRAME_BYTES - at));
        Guard::feed();
    }
}

void runSetupPortal(const Settings &current, const State &known, Minutes now) {
    Guard::doing(SETTING_UP);
    WiFi.mode(WIFI_AP_STA);
    WiFi.disconnect();
    String networks;
    int found = WiFi.scanNetworks();
    for (int i = 0; i < found; i++) networks += "<option value=\"" + escape(WiFi.SSID(i)) + "\">";
    WiFi.scanDelete();

    // New on every start and visible only on the screen: the home Wi-Fi
    // password is about to travel over this network.
    WiFi.mode(WIFI_AP);                             // its noise makes the numbers random
    const String password = randomText(12);
    pageKey = randomText(20);
    if (!WiFi.softAP(NETWORK, password.c_str())) Journal::write(TROUBLE, NO_SETUP_WIFI);
    IPAddress ip = WiFi.softAPIP();
    showSetup(password, "http://" + ip.toString());

    DNSServer dns;
    dns.start(53, "*", ip);                         // phones open the page by themselves
    WebServer web(80);
    bool done = false;
    Settings draft = current;
    auto home = [&] {
        web.sendHeader("Location", "http://" + ip.toString() + "/");
        web.send(302, "text/plain", "");
    };
    // The name matters too: here every name leads to the board, so a page from
    // the internet could pass for this one and read the key.
    auto ours = [&] { return web.hostHeader() == ip.toString(); };
    auto refuse = [&] { web.send(403, "text/html", note("<p role=alert>This page is out of date, nothing was changed.<p><a href=/>Open it again</a>")); };
    auto allowed = [&] { return ours() && web.arg("key") == pageKey; };
    web.on("/picture", HTTP_GET, [&] {
        if (!ours()) return home();
        sendPicture(web, known, now);
    });
    web.on("/save", HTTP_POST, [&] {
        if (!allowed()) return refuse();
        Settings s;
        String error = readForm(web, current, draft, s);
        if (error.isEmpty()) error = saveSettings(s);
        if (!error.isEmpty()) {
            draft = s;
            web.send(400, "text/html", page(s, networks, error));
            return;
        }
        Journal::write(SETTINGS_SAVED);
        const Settings now = loadSettings();        // what is really in the flash
        web.send(200, "text/html", note((now.exposed && !now.encrypted ? "<p role=alert><b>Saved, but the Wi-Fi password and the token are not encrypted:</b> " + whyOpen() : String("<p>Saved.")) +
                                        "<p>Watch the screen: it shows the picture or what went wrong."));
        done = true;
    });
    String updateError = "No file";
    web.on("/update", HTTP_POST, [&] {
        if (!allowed()) return refuse();
        if (!updateError.isEmpty()) {
            showSetup(password, "http://" + ip.toString());
            web.send(400, "text/html", page(draft, networks, "Not updated. " + updateError));
            return;
        }
        web.send(200, "text/html", note("<p><b>Sent.</b> The board restarts and tries the new version. Watch the screen: it says how it went."));
        done = true;
    }, [&] {
        if (!allowed()) return;
        receiveFirmware(web.upload(), web.clientContentLength(), current.options, updateError);
        if (web.upload().status == UPLOAD_FILE_ABORTED) showSetup(password, "http://" + ip.toString());
    });
    web.on("/upgrade", HTTP_POST, [&] {
        if (!allowed()) return refuse();
        Updater::request();
        web.send(200, "text/html", note("<p>The board joins your Wi-Fi and gets the new version. That takes a minute or two: "
                                        "watch the screen, and leave the cable in if there is one."));
        done = true;
    });
    bool erase = false;
    web.on("/erase", HTTP_POST, [&] {
        if (!allowed()) return refuse();
        if (!web.hasArg("sure")) {
            web.send(200, "text/html", note("<p><b>Erase all passwords and settings?</b><p>The board will open this setup again."
                                            "<form method=post action=\"/erase?key=" + pageKey + "\"><button name=sure value=1>Erase</button></form><p><a href=/>Cancel</a>"));
            return;
        }
        web.send(200, "text/html", note("<p>Erased."));
        done = erase = true;
    });
    web.onNotFound([&] {
        if (!ours()) return home();                 // a phone looking for the internet
        web.send(200, "text/html", page(draft, networks, ""));
    });
    web.begin();

    uint32_t start = millis();
    while (!done && millis() - start < TIMEOUT_MS) {
        dns.processNextRequest();
        web.handleClient();
        Guard::feed();
        delay(2);
    }
    if (done) {
        // The restart must not bring the version before back: it was this page that got us here.
        Updater::confirm();
        Guard::allWell();
        delay(1000);                                // let the answer reach the phone
        if (erase) {
            WiFi.mode(WIFI_OFF);
            eraseSettings();
            Journal::clear();
        }
        ESP.restart();
    }
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
}
