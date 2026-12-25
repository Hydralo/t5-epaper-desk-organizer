#include "settings.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <nvs_flash.h>

#include "journal.h"
#include "vault.h"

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
        o.russian = p.getBool("russian", o.russian);
        o.hours12 = p.getBool("hours12", o.hours12);
        o.fahrenheit = p.getBool("fahrenheit", o.fahrenheit);
        o.refreshMinutes = p.getInt("refresh", o.refreshMinutes);
        o.nightStart = p.getInt("night_from", o.nightStart);
        o.nightEnd = p.getInt("night_to", o.nightEnd);
        o.night = p.getBool("night", o.nightStart != o.nightEnd);
        if (o.nightStart == o.nightEnd) {           // how 0.1.0 noted that there is no night
            o.nightStart = Options().nightStart;
            o.nightEnd = Options().nightEnd;
        }
        o.dark = p.getBool("dark", o.dark);
        o.calendar = p.getBool("calendar", o.calendar);
        o.printer = p.getBool("printer", o.printer);
        o.mail = p.getBool("mail", o.mail);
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
    Preferences p;
    p.begin("organizer", false);
    std::vector<uint8_t> sealed;
    if (!s.unreadable) sealed = Vault::seal(pack(s));
    if (s.unreadable) {
        // Leave them alone: next time it may work, and there is nothing to write instead.
    } else if (!sealed.empty()) {
        // Old open ones stay until hideExposed(): removing them here would not wipe them.
        if (p.putBytes("secrets", sealed.data(), sealed.size()) != sealed.size()) error = "No room for the passwords";
    } else if (!s.mail.empty()) {
        error = "This chip cannot encrypt, so it does not keep mail passwords. Remove the mailboxes";
    } else {
        p.remove("secrets");
        p.putString("password", s.password);
        p.putString("token", s.token);
    }
    p.putString("ssid", s.ssid);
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
    p.putBool("russian", o.russian);
    p.putBool("hours12", o.hours12);
    p.putBool("fahrenheit", o.fahrenheit);
    p.putInt("refresh", o.refreshMinutes);
    p.putInt("night_from", o.nightStart);
    p.putInt("night_to", o.nightEnd);
    p.putBool("night", o.night);
    p.putBool("dark", o.dark);
    p.putBool("calendar", o.calendar);
    p.putBool("printer", o.printer);
    p.putBool("mail", o.mail);
    p.end();
    return error;
}

void hideExposed(Settings &s) {
    if (!Vault::hasKey() || Vault::seal(pack(s)).empty()) return;       // first be sure that it works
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
