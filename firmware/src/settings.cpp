#include "settings.h"

#include <Preferences.h>

Settings loadSettings() {
    Settings s;
    Preferences p;
    if (p.begin("organizer", true)) {
        s.ssid = p.getString("ssid");
        s.password = p.getString("password");
        s.server = p.getString("server");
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
    p.end();
}
