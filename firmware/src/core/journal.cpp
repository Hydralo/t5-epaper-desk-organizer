#include "core/journal.h"

#include "core/version.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>

static constexpr int SIZE = sizeof(Entry), IN_SECTOR = JournalFlash::SECTOR / SIZE, PLACES = IN_SECTOR * JournalFlash::SECTORS;

static bool blank(const Entry &e) {
    const auto *bytes = reinterpret_cast<const uint8_t *>(&e);
    return std::all_of(bytes, bytes + SIZE, [](uint8_t b) { return b == 0xFF; });
}

static uint8_t checkOf(Entry e) {
    e.check = 0;
    const auto *bytes = reinterpret_cast<const uint8_t *>(&e);
    uint8_t crc = 0x5A;
    for (int i = 0; i < SIZE; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++) crc = crc << 1 ^ (crc & 0x80 ? 0x07 : 0);
    }
    return crc;
}

// Other firmware may have left something here, and the power may have gone in the
// middle of an entry.
static bool valid(const Entry &e) {
    return e.number < 1 << 24 && (!e.at || (e.at > 1700000000 && e.at < 4200000000)) && e.check == checkOf(e);
}

static std::vector<Entry> readAll(const JournalFlash &flash) {
    std::vector<Entry> all(PLACES);
    if (!flash.read(0, all.data(), PLACES * SIZE)) all.clear();
    return all;
}

void addEntry(const JournalFlash &flash, uint32_t at, Incident event, int a, int b) {
    const std::vector<Entry> all = readAll(flash);
    if (all.empty()) return;
    int last = -1;
    for (int i = 0; i < PLACES; i++) {
        if (valid(all[i]) && (last < 0 || all[i].number > all[last].number)) last = i;
    }
    int place = (last + 1) % PLACES;
    // The power may have gone while something was written here: go to the next sector.
    if (place % IN_SECTOR && !blank(all[place])) place = (place / IN_SECTOR + 1) * IN_SECTOR % PLACES;
    if (place % IN_SECTOR == 0) {
        const auto from = all.begin() + place;
        if (!std::all_of(from, from + IN_SECTOR, blank) && !flash.erase(place * SIZE)) return;
    }
    Entry e = {last < 0 ? 0 : all[last].number + 1, at, event, 0, (int16_t)a, b};
    e.check = checkOf(e);
    flash.write(place * SIZE, &e, SIZE);
}

std::vector<Entry> lastEntries(const JournalFlash &flash, size_t most) {
    std::vector<Entry> all = readAll(flash);
    all.erase(std::remove_if(all.begin(), all.end(), [](const Entry &e) { return !valid(e); }), all.end());
    std::sort(all.begin(), all.end(), [](const Entry &a, const Entry &b) { return a.number > b.number; });
    if (all.size() > most) all.resize(most);
    return all;
}

static std::string versionName(int code) { return code ? "version " + versionText(code) : "a version from a file"; }

// As in mail.cpp. The order is in the flash: only add at the end.
static const char *const MAIL_REASONS[] = {
    "another fault", "does not answer", "password was refused", "broke off", "refused", "talks too much",
    "only Latin letters", "no inbox", "cannot search", "cannot read", "cannot sign in"};

// The same. RFC 5530.
static const char *const MAIL_CODES[] = {
    "", "UNAVAILABLE", "AUTHENTICATIONFAILED", "AUTHORIZATIONFAILED", "EXPIRED", "PRIVACYREQUIRED", "CONTACTADMIN", "NOPERM",
    "INUSE", "SERVERBUG", "CLIENTBUG", "LIMIT", "OVERQUOTA", "NONEXISTENT", "ALERT", "WEBALERT", "THROTTLED"};

// Parts of the texts in main.cpp, updater.cpp, setup_portal.cpp, download.cpp and of
// Update in the Arduino core. The order is in the flash: only add at the end.
static const char *const INSTALL_REASONS[] = {
    "", "another fault", "Charge the battery", "No Wi-Fi", "GitHub does not answer", "connection broke",
    "not an update for the board", "did not arrive completely", "Not Enough Space", "Flash Write Failed",
    "Flash Erase Failed", "Flash Read Failed", "Could Not Activate",
    "Wrong Magic Byte", "Partition Could Not", "Bad Size", "Aborted"};

template <int COUNT>
static int find(const char *const (&reasons)[COUNT], const std::string &error, int otherwise) {
    for (int i = otherwise + 1; i < COUNT; i++) {
        if (error.find(reasons[i]) != std::string::npos) return i;
    }
    return otherwise;
}

template <int COUNT>
static const char *reason(const char *const (&reasons)[COUNT], int i) { return reasons[i >= 0 && i < COUNT ? i : 0]; }

int mailReason(const std::string &error) { return find(MAIL_REASONS, error, 0); }
int mailCode(const std::string &error) {
    const size_t open = error.find('[');
    return open == std::string::npos ? 0 : find(MAIL_CODES, error.substr(open), 0);
}
int installReason(const std::string &error) { return find(INSTALL_REASONS, error, 1); }

// See esp_reset_reason_t.
static const char *startReason(int reason) {
    switch (reason) {
        case 1: return "power on or RST";
        case 3: return "restart by itself";
        case 4: return "crash";
        case 5: case 6: case 7: return "stopped by the watchdog";
        case 9: return "the supply dipped";
        default: return "another reason";
    }
}

static const char *const STEPS[] = {
    "", "joining the Wi-Fi", "asking Home Assistant", "asking the weather service", "asking the computer with Claude", "reading the mail",
    "asking for the time", "looking for updates", "drawing on the screen", "showing the settings", "installing an update", "waiting for news of Claude"};

static std::string during(int step) { return *reason(STEPS, step) ? std::string(" while ") + reason(STEPS, step) : ""; }

// See wifi_err_reason_t.
static const char *wifiText(int code) {
    switch (code) {
        case 0: return "no answer from the router in time";
        case 2: case 202: return "the router refused the sign-in";
        case 3: case 6: case 7: case 9: return "the router has sent the board away";
        case 4: return "the router dropped it for being silent";
        case 5: return "the router has too many devices";
        case 15: case 204: return "the password is probably wrong";
        case 18: case 19: case 20: case 21: case 22: case 24: case 29: return "the router wants other encryption";
        case 39: case 200: return "the signal of the router was lost";
        case 201: return "the network was not found";
        case 203: case 205: case 208: return "the router did not let it in";
        default: return "the router gave a rare reason";
    }
}

static std::string linkText(int source, int code) {
    switch (code) {
        case BROKE_OFF: return "the answer did not arrive completely";
        case NOT_JSON: return "the answer is not JSON";
        case NOT_READY: return "its sensor has no data yet";
        case TOO_MUCH: return "too much data";
        case BAD_ADDRESS: return "the address is not valid";
        case NO_NAME: return "the name of the server was not found (DNS)";
        case NO_SUCH_CITY: return "it does not know the city";
        case NO_FORECAST: return "no forecast in the answer";
        case NOT_FOUND: return "it was not found in the network";
        case NOT_UNDERSTOOD: return "the answer makes no sense";
        case NO_RELEASE: return "no release in the answer";
        case -1: return "no connection to the server";
        case -2: case -3: return "the connection broke while asking";
        case -4: case -5: case -6: case -9: case -10: return "the connection was cut";
        case -7: return "that is not a web server";
        case -8: case -141: case -32512: return "not enough memory";
        case -11: return "no answer in time";
        case -9984: return "its certificate was refused";
        case 401: return "it refused the token";
        case 403: return source == FROM_COMPUTER ? "the board is not paired with it" : source == FROM_UPDATES ? "too many requests from this address" : "it refuses";
        case 404: return source == FROM_HOME ? "it has no sensor of the organizer" : "there is no such page";
        case 408: return "it got tired of waiting";
        case 429: return "too many requests";
    }
    if (code < -11) return "no secure connection";
    if (code >= 500 && code < 600) return "it has a fault of its own";
    return code >= 100 ? "an unexpected answer" : "";
}

std::string faultText(int source, int code) {
    if (source == FROM_WIFI) {
        const int strength = code >> 16;
        code &= 0xFFFF;
        return wifiText(code) + (" (" + std::to_string(code)) + (strength ? ", -" + std::to_string(strength) + " dBm)" : ")");
    }
    const std::string text = linkText(source, code);
    if (text.empty()) return "code " + std::to_string(code);        // before 0.15.2
    return code >= 100 || code < 0 ? text + " (" + std::to_string(code) + ")" : text;
}

static const char *crashText(int cause) {
    switch (cause) {
        case 0: return "an instruction that does not exist";
        case 2: case 20: return "it ran into memory without a program";
        case 6: return "a division by zero";
        case BY_ITSELF: return "a check of the program failed, often because the stack was full";
        case 9: case 28: case 29: return "it used a wrong address in memory";
        default: return "another cause";
    }
}

static const char *troubleText(int part) {
    switch (part) {
        case NO_PICTURE: return "No memory for the picture";
        case NO_SETUP_WIFI: return "The Wi-Fi for the settings did not start";
        case NO_ROOM: return "Not saved: no room for the passwords";
        case NO_ENCRYPTION: return "Not saved: the chip cannot encrypt mail passwords";
        case NOT_SAVED: return "Not saved: the flash did not take the settings";
        case NOT_ENCRYPTED: return "The passwords stay open: encrypting them did not work";
        case STACK_TIGHT: return "The stack is almost full";
        case BUTTON_STUCK: return "A button stays pressed, the board ignores it";
        default: return "Another fault";
    }
}

std::string describe(const Entry &e) {
    static const char *const SOURCES[] = {"Wi-Fi", "Home Assistant", "The weather service", "The time server", "The computer with Claude",
                                          "The search for updates", "The sensor of Claude in Home Assistant"};
    auto source = [](int i) { return i >= 0 && i < 7 ? SOURCES[i] : "A source"; };
    char text[160];
    const int a = e.a, b = e.b;
    switch (e.event) {
        case STARTED: snprintf(text, sizeof(text), "Start of %s: %s%s (%d)", versionName(b).c_str(), startReason(a & 0xFF), during(a >> 8).c_str(), a & 0xFF); break;
        case HUNG: return "It hung" + during(a) + " and was restarted";
        case CRASHED:
            if (a) snprintf(text, sizeof(text), "The crash was at 0x%08x: %s (%d)", (unsigned)b, crashText(a - 1), a - 1);
            else snprintf(text, sizeof(text), b ? "The crash was at 0x%08x" : "The crash left no details", (unsigned)b);
            break;
        case SAFE_MODE: snprintf(text, sizeof(text), "Safe mode after %d failed starts, see the entries before", a); break;
        case FETCH_FAILED: snprintf(text, sizeof(text), "%s failed: %s", source(a), faultText(a, b).c_str()); break;
        case FETCH_WORKS: snprintf(text, sizeof(text), "%s works again after %d failed %s", source(b - 1), a, a == 1 ? "try" : "tries"); break;
        case MAIL_FAILED: {
            const int code = b >> 8;                // of the server from 100 on
            std::string why = code >= 100 ? std::string("it says ") + reason(MAIL_CODES, code - 100) : code ? faultText(-1, code) : "";
            snprintf(text, sizeof(text), "Mailbox %d failed: %s%s%s", a, reason(MAIL_REASONS, b & 0xFF), why.empty() ? "" : ", ", why.c_str());
            break;
        }
        case MAIL_WORKS_AGAIN: snprintf(text, sizeof(text), "Mailbox %d works again", a); break;
        case INSTALLED: return "Installed " + versionName(b);
        case NOT_INSTALLED: return "Could not install " + versionName(b) + (a ? std::string(": ") + reason(INSTALL_REASONS, a) : "");
        case WENT_BACK: return "Went back from " + versionName(b) + (a == NO_WIFI ? ": it could not join the Wi-Fi" : a == NO_TIME ? ": it could not get the time" : a == DIED ? ": it stopped before it was ready" : "");
        case BATTERY_EMPTY: snprintf(text, sizeof(text), "The battery is empty, %d mV", a); break;
        case SETTINGS_SAVED: return "Settings saved";
        case KEY_WRITTEN: snprintf(text, sizeof(text), "A key was written into the chip, %d slots are free", a); break;
        case NO_KEY:
            if (b > 0) snprintf(text, sizeof(text), "No key in the chip: it refused to be written (%d)", b);
            else return b ? "No key in the chip: no random numbers, the radio did not start" : "No key in the chip: too few slots are free";
            break;
        case SECRETS_UNREADABLE: return std::string("The saved passwords cannot be decrypted") + (a == 1 ? ": there is no key in the chip" : a == 2 ? ": they are damaged or from another board" : "");
        case NO_CLOCK_CHIP:
            if (a == 100) return "The clock chip had lost power";
            snprintf(text, sizeof(text), "The clock chip does not answer: %s (%d)", a == 5 ? "the bus is blocked" : a == 2 ? "it is not there" : "the bus had a fault", a);
            break;
        case TURNED: return a ? "Turned on with a button" : "Turned off in the menu";
        case TROUBLE: return troubleText(a) + (a == BUTTON_STUCK ? " (GPIO" + std::to_string(b) + ")" : a == STACK_TIGHT ? ", " + std::to_string(b) + " bytes left" : "");
        case DOWNLOAD_BROKE: {
            const int why = b >> 8;
            const std::string cause = why == SILENT ? "GitHub went silent" : why == HUNG_UP ? "the connection was cut" : faultText(FROM_UPDATES, why);
            snprintf(text, sizeof(text), "The download stopped at %d%%: %s, Wi-Fi %d dBm", b & 0xFF, cause.c_str(), a);
            break;
        }
        default: snprintf(text, sizeof(text), "Event %d (%d, %d)", e.event, a, b);
    }
    return text;
}
