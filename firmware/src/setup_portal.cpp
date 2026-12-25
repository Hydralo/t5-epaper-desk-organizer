#include "setup_portal.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <qrcode.h>

#include <memory>

#include "board.h"
#include "progress.h"
#include "setup_page.h"
#include "updater.h"

static constexpr char NETWORK[] = "Desk-Organizer";
static constexpr uint32_t TIMEOUT_MS = 10 * 60 * 1000;
static constexpr int REFRESH_CHOICES[] = {5, 10, 15, 30, 60};        // minutes

static String escape(String s) {
    s.replace("&", "&amp;");
    s.replace("<", "&lt;");
    s.replace("\"", "&quot;");
    return s;
}

static String clockValue(int minutes) {
    char text[12];
    snprintf(text, sizeof(text), "%02d:%02d", minutes / 60 % 24, minutes % 60);
    return text;
}

// The value of a {{name}} in setup_page.h.
static String value(const String &name, const Settings &s, const String &networks, const String &error) {
    const Options &o = s.options;
    auto checked = [](bool on) { return on ? " checked" : ""; };
    auto selected = [](bool on) { return on ? " selected" : ""; };
    auto saved = [](const String &secret) { return secret.isEmpty() ? "" : "saved, leave empty to keep"; };
    if (name == "error") return error.isEmpty() ? "" : "<p role=alert><b>" + escape(error) + "</b></p>";
    if (name == "networks") return networks;
    if (name == "ssid") return escape(s.ssid);
    if (name == "password") return saved(s.password);
    if (name == "server") return escape(s.server);
    if (name == "token") return saved(s.token);
    if (name == "weather") return escape(s.weather);
    if (name == "fahrenheit") return selected(o.fahrenheit);
    if (name == "city") return escape(s.city);
    if (name == "zone") return escape(s.zone);
    if (name == "hours12") return selected(o.hours12);
    if (name == "russian") return selected(o.russian);
    if (name == "dark") return selected(o.dark);
    if (name == "night") return checked(o.night);
    if (name == "day") return o.night ? "" : " hidden";
    if (name == "from") return clockValue(o.nightStart);
    if (name == "to") return clockValue(o.nightEnd);
    if (name == "calendar") return checked(o.calendar);
    if (name == "printer") return checked(o.printer);
    if (name == "mail") return checked(o.mail);
    if (name == "rotated") return checked(s.rotated);
    if (name == "version") return VERSION;
    if (name == "upgrade") {
        String latest = Updater::available();
        if (latest.isEmpty()) return "";
        return "<form method=post action=/upgrade><fieldset><legend>New version</legend><small>Version " + escape(latest) +
               " is on GitHub, this is " + VERSION + ". The settings stay. If the new version does not work, the board "
               "goes back to this one by itself.</small><button>Install " + escape(latest) + "</button></fieldset></form>";
    }
    if (name == "address") return WiFi.softAPIP().toString();
    if (name == "refresh") {
        String options;
        for (int minutes : REFRESH_CHOICES) {
            options += "<option value=" + String(minutes) + selected(minutes == o.refreshMinutes) + ">" + minutes + " minutes";
        }
        return options;
    }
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

// Reads the form. What was left empty comes from `current`; returns what is wrong.
static String readForm(WebServer &web, const Settings &current, Settings &s) {
    s.ssid = web.arg("ssid");
    s.password = web.arg("password");
    s.server = web.arg("server");
    s.token = web.arg("token");
    s.zone = web.arg("zone");
    s.city = web.arg("city");
    s.rotated = web.hasArg("rotated");
    s.caseButtons = current.caseButtons;
    s.weather = web.arg("weather");
    s.weather.trim();
    if (s.weather == current.weather) s.place = current.place;
    s.server.trim();
    s.token.trim();
    s.server.toLowerCase();
    while (s.server.endsWith("/")) s.server.remove(s.server.length() - 1);
    if (s.password.isEmpty() && s.ssid == current.ssid) s.password = current.password;
    // Only for the same address: another one must not get the saved token.
    if (s.token.isEmpty() && s.server == current.server) s.token = current.token;

    Options &o = s.options;
    o.russian = web.arg("lang") == "ru";
    o.fahrenheit = web.arg("degrees") == "F";
    o.hours12 = web.arg("hours") == "12";
    for (int minutes : REFRESH_CHOICES) {
        if (web.arg("refresh").toInt() == minutes) o.refreshMinutes = minutes;
    }
    o.calendar = web.hasArg("calendar");
    o.printer = web.hasArg("printer");
    o.mail = web.hasArg("mail");
    o.dark = web.arg("theme") == "dark";
    int from = parseClock(web.arg("from").c_str()), to = parseClock(web.arg("to").c_str());
    o.night = web.hasArg("night");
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
    return "";
}

// The board changes over only after the whole file has been checked.
static void receiveFirmware(HTTPUpload &upload, int size, const Options &options, String &error) {
    static std::unique_ptr<Progress> progress;
    switch (upload.status) {
        case UPLOAD_FILE_START:
            Updater::abandon();                     // an earlier try that failed
            error = "";
            progress.reset(new Progress("", options));
            break;
        case UPLOAD_FILE_WRITE:
            if (error.isEmpty()) error = Updater::write(upload.buf, upload.currentSize, upload.totalSize == 0);
            // The size is that of the whole form, a little more than the file.
            if (error.isEmpty() && size > 0) progress->show(min<int64_t>(int64_t(upload.totalSize + upload.currentSize) * 100 / size, 99));
            break;
        case UPLOAD_FILE_END:
            if (error.isEmpty()) {
                progress->show(100);
                error = Updater::finish();
            }
            progress.reset();
            break;
        default:
            progress.reset();
            Updater::abandon();
            error = "The file did not arrive completely";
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

void runSetupPortal(const Settings &current) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.disconnect();
    String networks;
    int found = WiFi.scanNetworks();
    for (int i = 0; i < found; i++) networks += "<option value=\"" + escape(WiFi.SSID(i)) + "\">";
    WiFi.scanDelete();

    // New on every start and visible only on the screen: the home Wi-Fi
    // password is about to travel over this network.
    char password[9];
    snprintf(password, sizeof(password), "%08u", (unsigned)(esp_random() % 100000000));
    WiFi.mode(WIFI_AP);
    WiFi.softAP(NETWORK, password);
    IPAddress ip = WiFi.softAPIP();
    showSetup(password, "http://" + ip.toString());

    DNSServer dns;
    dns.start(53, "*", ip);                         // phones open the page by themselves
    WebServer web(80);
    bool done = false;
    web.on("/save", HTTP_POST, [&] {
        Settings s;
        String error = readForm(web, current, s);
        if (!error.isEmpty()) {
            web.send(400, "text/html", page(s, networks, error));
            return;
        }
        saveSettings(s);
        web.send(200, "text/html", note("<p>Saved. Watch the screen: it shows the picture or what went wrong."));
        done = true;
    });
    String updateError = "No file";
    web.on("/update", HTTP_POST, [&] {
        if (!updateError.isEmpty()) {
            showSetup(password, "http://" + ip.toString());
            web.send(400, "text/html", page(current, networks, "Not updated. " + updateError));
            return;
        }
        web.send(200, "text/html", note("<p><b>Sent.</b> The board restarts and tries the new version. Watch the screen: it says how it went."));
        done = true;
    }, [&] {
        receiveFirmware(web.upload(), web.clientContentLength(), current.options, updateError);
        if (web.upload().status == UPLOAD_FILE_ABORTED) showSetup(password, "http://" + ip.toString());
    });
    web.on("/upgrade", HTTP_POST, [&] {
        Updater::request();
        web.send(200, "text/html", note("<p>The board joins your Wi-Fi and gets the new version. That takes a minute or two: "
                                        "watch the screen, and leave the cable in if there is one."));
        done = true;
    });
    bool erase = false;
    web.on("/erase", HTTP_POST, [&] {
        if (!web.hasArg("sure")) {
            web.send(200, "text/html", note("<p><b>Erase the Wi-Fi password, the token and all settings?</b><p>The board will open this setup again."
                                            "<form method=post action=/erase><button name=sure value=1>Erase</button></form><p><a href=/>Cancel</a>"));
            return;
        }
        web.send(200, "text/html", note("<p>Erased."));
        done = erase = true;
    });
    web.onNotFound([&] { web.send(200, "text/html", page(current, networks, "")); });
    web.begin();

    Updater::confirm();                             // whoever sees this page can install another version
    uint32_t start = millis();
    while (!done && millis() - start < TIMEOUT_MS) {
        dns.processNextRequest();
        web.handleClient();
        delay(2);
    }
    if (done) {
        delay(1000);                                // let the answer reach the phone
        if (erase) {
            WiFi.mode(WIFI_OFF);
            eraseSettings();
        }
        ESP.restart();
    }
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
}
