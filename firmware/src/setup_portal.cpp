#include "setup_portal.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <qrcode.h>

#include "board.h"

static constexpr char NETWORK[] = "Desk-Organizer";
static constexpr uint32_t TIMEOUT_MS = 10 * 60 * 1000;

// The phone knows its time zone: note every change of the offset for 15 years.
static constexpr char ZONE_SCRIPT[] = R"(<script>{
let H=36e5,o=t=>-new Date(t).getTimezoneOffset(),t=Math.floor(Date.now()/H)*H,p=o(t),s=''+p;
for(let e=t+15*8766*H;t<e;t+=24*H)if(o(t+24*H)!=p){let u=t;while(o(u)==p)u+=H/4;p=o(u);s+=' '+u/1000+':'+p}
z.value=s}</script>)";

static String escape(String s) {
    s.replace("&", "&amp;");
    s.replace("<", "&lt;");
    s.replace("\"", "&quot;");
    return s;
}

static String page(const Settings &s, const String &networks, const String &error) {
    return String("<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'>"
                  "<title>Desk organizer</title><style>body{font:17px system-ui;max-width:420px;margin:24px auto;"
                  "padding:0 16px}label{display:block;margin:16px 0}input,button{font:inherit;width:100%;padding:10px;"
                  "box-sizing:border-box}</style><h1>Desk organizer</h1>") +
           (error.isEmpty() ? "" : "<p><b>" + escape(error) + "</b></p>") +
           "<form method=post action=/save>"
           "<label>Wi-Fi name (2.4 GHz)<input name=ssid list=n required autocapitalize=none autocorrect=off maxlength=32 value=\"" + escape(s.ssid) + "\"></label>"
           "<datalist id=n>" + networks + "</datalist>"
           "<label>Wi-Fi password<input name=password id=p type=password autocomplete=off maxlength=63 placeholder=\"" +
           (s.password.isEmpty() ? "" : "leave empty to keep the saved one") + "\"></label>"
           "<label><input type=checkbox style='width:auto' onclick=\"p.type=this.checked?'text':'password'\"> show password</label>"
           "<p>Home Assistant is optional: without it the screen shows only the clock.</p>"
           "<label>Home Assistant address<input name=server type=url autocapitalize=none autocorrect=off placeholder=\"http://192.168.1.10:8123\" value=\"" +
           escape(s.server) + "\"></label>"
           "<label>Home Assistant token<input name=token type=password autocomplete=off maxlength=1000 placeholder=\"" +
           (s.token.isEmpty() ? "" : "leave empty to keep the saved one") + "\"></label>"
           "<label><input type=checkbox name=rotated style='width:auto'" + (s.rotated ? " checked" : "") +
           "> turn the picture upside down</label><input type=hidden name=zone id=z value=\"" + escape(s.zone) +
           "\"><button>Save</button></form>" + ZONE_SCRIPT;
}

// Draws the network as a QR code that phone cameras understand.
static void showSetup(const String &password, const String &address) {
    static String shownPassword, shownAddress;      // the QR library passes no context
    shownPassword = password;
    shownAddress = address;
    esp_qrcode_config_t config = ESP_QRCODE_CONFIG_DEFAULT();
    config.display_func = [](esp_qrcode_handle_t code) {
        State none;
        Screen(Board::frame(), none, 0).drawSetup(
            NETWORK, shownPassword.c_str(), shownAddress.c_str(), esp_qrcode_get_size(code),
            [code](int x, int y) { return esp_qrcode_get_module(code, x, y); });
        Board::show();
    };
    if (esp_qrcode_generate(&config, (String("WIFI:T:WPA;S:") + NETWORK + ";P:" + password + ";;").c_str()) != ESP_OK) {
        Board::message("Setup", String("1. Join Wi-Fi ") + NETWORK, "    password " + password, "2. Open " + address);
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
    bool saved = false;
    web.on("/save", HTTP_POST, [&] {
        Settings s;
        s.ssid = web.arg("ssid");
        s.password = web.arg("password");
        s.server = web.arg("server");
        s.token = web.arg("token");
        s.zone = web.arg("zone");
        s.rotated = web.hasArg("rotated");
        s.server.trim();
        s.token.trim();
        s.server.toLowerCase();
        while (s.server.endsWith("/")) s.server.remove(s.server.length() - 1);
        if (s.password.isEmpty() && s.ssid == current.ssid) s.password = current.password;
        // Only for the same address: another one must not get the saved token.
        if (s.token.isEmpty() && s.server == current.server) s.token = current.token;
        String error = s.ssid.isEmpty() ? "Enter the Wi-Fi name"
                     : s.zone.isEmpty() ? "Open this page in a browser with JavaScript: it sets the time zone"
                     : !s.server.isEmpty() && !s.server.startsWith("http://") ? "The address must start with http://"
                     : s.token.isEmpty() && !s.server.isEmpty() && !current.token.isEmpty()
                           ? "The address is new: enter the token again, or clear the address to go without Home Assistant" : "";
        if (!error.isEmpty()) {
            web.send(400, "text/html", page(s, networks, error));
            return;
        }
        saveSettings(s);
        web.send(200, "text/html", "<meta charset=utf-8><p>Saved. Watch the screen: it shows the picture or what went wrong.");
        saved = true;
    });
    web.onNotFound([&] { web.send(200, "text/html", page(current, networks, "")); });
    web.begin();

    uint32_t start = millis();
    while (!saved && millis() - start < TIMEOUT_MS) {
        dns.processNextRequest();
        web.handleClient();
        delay(2);
    }
    if (saved) {
        delay(1000);                                // let the answer reach the phone
        ESP.restart();
    }
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
}
