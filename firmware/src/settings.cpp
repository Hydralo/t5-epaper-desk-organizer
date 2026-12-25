#include "settings.h"

#include <Preferences.h>
#include <nvs_flash.h>

Settings loadSettings() {
    Settings s;
    Preferences p;
    if (p.begin("organizer", true)) {
        s.ssid = p.getString("ssid");
        s.password = p.getString("password");
        s.server = p.getString("server");
        s.token = p.getString("token");
        s.zone = p.getString("zone");
        s.city = p.getString("city");
        s.weather = p.getString("weather");
        s.place = {p.getString("place").c_str(), p.getFloat("latitude"), p.getFloat("longitude")};
        s.rotated = p.getBool("rotated");
        s.caseButtons = p.getBool("case");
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

void saveSettings(const Settings &s) {
    Preferences p;
    p.begin("organizer", false);
    p.putString("ssid", s.ssid);
    p.putString("password", s.password);
    p.putString("server", s.server);
    p.putString("token", s.token);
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
}

// Removing the keys would only mark them as deleted: the password and the token
// could still be read from the flash.
void eraseSettings() {
    nvs_flash_deinit();
    nvs_flash_erase();
}
