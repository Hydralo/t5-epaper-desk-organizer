#pragma once
#include <Arduino.h>

struct Settings {
    String ssid, password;
    String server, token;                           // Home Assistant: http://host:port
    bool rotated = false;                           // mounted with the pin header down
    bool complete() const { return !ssid.isEmpty() && !server.isEmpty() && !token.isEmpty(); }
};

Settings loadSettings();
void saveSettings(const Settings &s);
