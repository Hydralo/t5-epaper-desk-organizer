#include "core/settings.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <nvs_flash.h>

#include "board/vault.h"
#include "core/journal.h"

const Switch SWITCHES[SWITCH_COUNT] = {
    {"russian", &Options::russian, false}, {"hours12", &Options::hours12, false}, {"fahrenheit", &Options::fahrenheit, false},
    {"dark", &Options::dark, true}, {"night", &Options::night, true},
    {"calendar", &Options::calendar, true}, {"printer", &Options::printer, true}, {"mail", &Options::mail, true},
    {"show_weather", &Options::weather, true}, {"show_claude", &Options::limits, true}, {"claude", &Options::claude, false},
    {"claude_news", &Options::claudeNews, true}, {"claude_names", &Options::claudeNames, true},
};

// Whatever this version does not know stays, for the newer one that wrote it:
// the owner may go back and forth between them.
static String pack(const Settings &s) {
    JsonDocument doc;
    if (deserializeJson(doc, s.sealed) || !doc.is<JsonObject>()) doc.clear();
    doc.remove("mail");
    doc["password"] = s.password;
    doc["token"] = s.token;
    for (const MailAccount &m : s.mail) {
        JsonObject o = doc["mail"].add<JsonObject>();
        o["name"] = m.name;
        o["address"] = m.address;
        o["password"] = m.password;
        o["server"] = m.server;
    }
    String out;
    serializeJson(doc, out);
    return out;
}

static void unpack(const String &json, Settings &s) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return;
    s.sealed = json;
    s.password = doc["password"] | "";
    s.token = doc["token"] | "";
    for (JsonObject o : doc["mail"].as<JsonArray>()) {
        MailAccount m;
        m.name = o["name"] | "";
        m.address = o["address"] | "";
        m.password = o["password"] | "";
        m.server = o["server"] | "";
        s.mail.push_back(m);
    }
}

Settings loadSettings() {
    Settings s;
    Preferences p;
    if (p.begin("organizer", true)) {
        s.ssid = p.getString("ssid");
        s.server = p.getString("server");
        std::vector<uint8_t> sealed(p.getBytesLength("secrets"));
        if (!sealed.empty()) {
            p.getBytes("secrets", sealed.data(), sealed.size());
            String json = Vault::open(sealed);
            s.unreadable = json.isEmpty();
            s.encrypted = !s.unreadable;
            unpack(json, s);
        } else {                                    // from before 0.2.0, or without a key in the chip
            s.password = p.getString("password");
            s.token = p.getString("token");
        }
        s.exposed = p.isKey("password") || p.isKey("token");
        s.mailMinutes = p.getInt("mail_every", s.mailMinutes);
        s.mailQuiet = p.getBool("mail_quiet", s.mailQuiet);
        s.mailTitles = p.getBool("mail_titles", s.mailTitles);
        s.zone = p.getString("zone");
        s.city = p.getString("city");
        s.weather = p.getString("weather");
        s.place = {p.getString("place").c_str(), p.getFloat("latitude"), p.getFloat("longitude")};
        s.rotated = p.getBool("rotated");
        s.caseButtons = p.getBool("case");
        s.mailNew = p.getBool("mail_new", true);
        Options &o = s.options;
        for (const Switch &w : SWITCHES) o.*w.on = p.getBool(w.name, o.*w.on);
        o.main = p.getString("main").c_str();
        o.pages = p.getString("pages").c_str();
        s.computer = p.getString("computer");
        o.refreshMinutes = p.getInt("refresh", o.refreshMinutes);
        o.homeMinutes = p.getInt("home_after", o.homeMinutes);
        o.nightStart = p.getInt("night_from", o.nightStart);
        o.nightEnd = p.getInt("night_to", o.nightEnd);
        o.night = p.getBool("night", o.nightStart != o.nightEnd);
        if (o.nightStart == o.nightEnd) {           // how 0.1.0 noted that there is no night
            o.nightStart = Options().nightStart;
            o.nightEnd = Options().nightEnd;
        }
        p.end();
    }
    return s;
}

static void putPlace(Preferences &p, const Place &place) {
    p.putString("place", place.name.c_str());
    p.putFloat("latitude", place.latitude);
    p.putFloat("longitude", place.longitude);
}

void savePlace(const Place &place) {
    Preferences p;
    p.begin("organizer", false);
    putPlace(p, place);
    p.end();
}

void saveCaseButtons(bool on) {
    Preferences p;
    p.begin("organizer", false);
    p.putBool("case", on);
    p.end();
}

void saveMailNew(bool on) {
    Preferences p;
    p.begin("organizer", false);
    p.putBool("mail_new", on);
    p.end();
}

String saveSettings(const Settings &s) {
    String error;
    int trouble = 0;
    Preferences p;
    p.begin("organizer", false);
    std::vector<uint8_t> sealed;
    if (!s.unreadable) sealed = Vault::seal(pack(s));
    if (s.unreadable) {
        // Leave them alone: next time it may work, and there is nothing to write instead.
    } else if (!sealed.empty()) {
        // Old open ones stay until hideExposed(): removing them here would not wipe them.
        if (p.putBytes("secrets", sealed.data(), sealed.size()) != sealed.size()) {
            error = "No room for the passwords";
            trouble = NO_ROOM;
        }
    } else if (!s.mail.empty()) {
        error = "This chip cannot encrypt, so it does not keep mail passwords. Remove the mailboxes";
        trouble = NO_ENCRYPTION;
    } else {
        p.remove("secrets");
        p.putString("password", s.password);
        p.putString("token", s.token);
    }
    if (!p.putString("ssid", s.ssid) && !s.ssid.isEmpty() && error.isEmpty()) {
        error = "The flash did not take the settings";
        trouble = NOT_SAVED;
    }
    p.putString("server", s.server);
    p.putInt("mail_every", s.mailMinutes);
    p.putBool("mail_new", s.mailNew);
    p.putBool("mail_quiet", s.mailQuiet);
    p.putBool("mail_titles", s.mailTitles);
    p.putString("zone", s.zone);
    p.putString("city", s.city);
    p.putString("weather", s.weather);
    putPlace(p, s.place);
    p.putBool("rotated", s.rotated);
    const Options &o = s.options;
    for (const Switch &w : SWITCHES) p.putBool(w.name, o.*w.on);
    p.putString("main", o.main.c_str());
    p.putString("pages", o.pages.c_str());
    p.putString("computer", s.computer);
    p.putInt("refresh", o.refreshMinutes);
    p.putInt("home_after", o.homeMinutes);
    p.putInt("night_from", o.nightStart);
    p.putInt("night_to", o.nightEnd);
    p.end();
    if (trouble) Journal::write(TROUBLE, trouble);
    return error;
}

// Without a key in the chip it is a random one that lasts until everything is erased.
String badge() {
    String out = Vault::badge();
    if (!out.isEmpty()) return out;
    Preferences p;
    p.begin("organizer", false);
    out = p.getString("badge");
    if (out.length() == 64) return out;
    out = "";
    for (int i = 0; i < 8; i++) {                   // Wi-Fi is on, which makes the numbers random
        char piece[9];
        snprintf(piece, sizeof(piece), "%08x", (unsigned)esp_random());
        out += piece;
    }
    p.putString("badge", out);
    return out;
}

void hideExposed(Settings &s) {
    if (!Vault::hasKey()) return;                   // the journal has the reason
    if (Vault::seal(pack(s)).empty()) {             // first be sure that it works
        RTC_DATA_ATTR static bool noted = false;
        if (!noted) Journal::write(TROUBLE, NOT_ENCRYPTED);
        noted = true;
        return;
    }
    eraseSettings();
    nvs_flash_init();
    s.exposed = false;
    saveSettings(s);
}

// Removing the keys would only mark them as deleted: the password and the token
// could still be read from the flash.
void eraseSettings() {
    nvs_flash_deinit();
    nvs_flash_erase();
}
