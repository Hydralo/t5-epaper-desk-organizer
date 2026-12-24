#pragma once
#include <Arduino.h>

struct Settings {
    String ssid, password;
    String server, token;                           // Home Assistant: http://host:port
    bool rotated = false;                           // mounted with the pin header down
    String zone;                                    // see offsetAt() in state.h
    // Home Assistant is optional: the clock runs without it.
    bool complete() const { return !ssid.isEmpty() && !zone.isEmpty(); }
    bool homeAssistant() const { return !server.isEmpty() && !token.isEmpty(); }
};

Settings loadSettings();
void saveSettings(const Settings &s);
