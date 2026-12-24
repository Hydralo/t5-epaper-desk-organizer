#pragma once
#include <Arduino.h>

#include "state.h"

constexpr char VERSION[] = "1.0.0";

struct Settings {
    String ssid, password;
    String server, token;                           // Home Assistant: http://host:port
    bool rotated = false;                           // mounted with the pin header down
    String zone;                                    // see offsetAt() in state.h
    String city;                                    // its name, empty: the zone of the phone
    Options options;
    // Home Assistant is optional: the clock runs without it.
    bool complete() const { return !ssid.isEmpty() && !zone.isEmpty(); }
    bool homeAssistant() const { return !server.isEmpty() && !token.isEmpty(); }
};

Settings loadSettings();
void saveSettings(const Settings &s);
void eraseSettings();                               // wipes the flash they were in
