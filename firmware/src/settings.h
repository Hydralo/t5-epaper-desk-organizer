#pragma once
#include <Arduino.h>

#include "state.h"

struct Settings {
    String ssid, password;
    String server, token;                           // Home Assistant: http://host:port
    bool rotated = false;                           // mounted with the pin header down
    String zone;                                    // see offsetAt() in state.h
    String city;                                    // its name, empty: the zone of the phone
    String weather;                                 // the city for it as typed, empty: no weather
    Place place;                                    // the same as found on the map, no name: not looked up yet
    bool caseButtons = false;                       // the last press was on one of them
    Options options;
    // Only Wi-Fi and the zone are needed: the clock runs without the rest.
    bool complete() const { return !ssid.isEmpty() && !zone.isEmpty(); }
    bool homeAssistant() const { return !server.isEmpty() && !token.isEmpty(); }
};

Settings loadSettings();
void saveSettings(const Settings &s);
void savePlace(const Place &place);
void saveCaseButtons(bool on);
void eraseSettings();                               // wipes the flash they were in
