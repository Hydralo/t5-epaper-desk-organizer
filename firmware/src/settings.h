#pragma once
#include <Arduino.h>

struct Settings {
    String ssid, password, server;                  // server: http://host:port
    bool complete() const { return !ssid.isEmpty() && !server.isEmpty(); }
};

Settings loadSettings();
void saveSettings(const Settings &s);
