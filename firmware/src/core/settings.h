#pragma once
#include <Arduino.h>

#include "data/mail.h"
#include "data/state.h"

struct MailAccount {
    String name;                                    // on the screen
    String address, password;                       // an app password, never the real one
    String server;
};

struct Settings {
    String ssid, password;
    String server, token;                           // Home Assistant: http://host:port
    bool rotated = false;                           // mounted with the pin header down
    String zone;                                    // see offsetAt() in state.h
    String city;                                    // its name, empty: the zone of the phone
    String weather;                                 // the city for it as typed, empty: no weather
    Place place;                                    // the same as found on the map, no name: not looked up yet
    std::vector<MailAccount> mail;                  // MAX_MAILBOXES at most
    int mailMinutes = 30;                           // how often to look into them
    bool mailQuiet = false;                         // Gmail: without promotions and social mail
    bool mailTitles = true;                         // who wrote and about what, not only how many
    bool mailNew = false;                           // the mailboxes have changed: say once that they work
    bool unreadable = false;                        // the saved passwords cannot be decrypted
    bool encrypted = false;                         // the saved passwords are, and could be decrypted
    bool exposed = false;                           // some are in the flash as they are: from before 0.2.0, or it could not encrypt
    bool caseButtons = false;                       // the last press was on one of them
    String sealed;                                  // the encrypted part as it was, with what a newer version put there
    String computer;                                // that knows the limits of Claude, empty: look for it
    Options options;
    // Only Wi-Fi and the zone are needed: the clock runs without the rest.
    bool complete() const { return !ssid.isEmpty() && !zone.isEmpty(); }
    bool homeAssistant() const { return !server.isEmpty() && !token.isEmpty(); }
    bool readsClaude() const { return options.limits && (options.claude || homeAssistant()); }
    bool readsWeather() const { return options.weather && !weather.isEmpty(); }
    bool readsMail() const { return options.mail && !mail.empty(); }
};

// What is only on or off: the name in the flash and in setup_page.h. A new one
// needs a line in SWITCHES and a box on that page.
struct Switch {
    const char *name;
    bool Options::*on;
    bool box;                                       // to tick on the page, not one of two choices in a list
};
constexpr int SWITCH_COUNT = 13;
extern const Switch SWITCHES[SWITCH_COUNT];

Settings loadSettings();
// The passwords and the token are encrypted, see vault.h. The first time this
// writes a key into the chip. Returns what went wrong, or "".
String saveSettings(const Settings &s);
String badge();                                     // what the computer knows this board by
void hideExposed(Settings &s);                      // wipes the flash and saves again. Only with Wi-Fi off
void savePlace(const Place &place);
void saveCaseButtons(bool on);
void saveMailNew(bool on);
void eraseSettings();                               // wipes the flash they were in
