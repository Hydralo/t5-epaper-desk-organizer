#include "settings.h"

#include <Preferences.h>

Settings loadSettings() {
    Settings s;
    Preferences p;
    if (p.begin("organizer", true)) {
        s.ssid = p.getString("ssid");
        s.password = p.getString("password");
        s.server = p.getString("server");
        s.token = p.getString("token");
        s.zone = p.getString("zone");
        s.rotated = p.getBool("rotated");
        p.end();
    }
    return s;
}

void saveSettings(const Settings &s) {
    Preferences p;
    p.begin("organizer", false);
    p.putString("ssid", s.ssid);
    p.putString("password", s.password);
    p.putString("server", s.server);
    p.putString("token", s.token);
    p.putString("zone", s.zone);
    p.putBool("rotated", s.rotated);
    p.end();
}
