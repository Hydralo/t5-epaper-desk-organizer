#include "journal.h"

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

int versionCode(const std::string &version) {
    int major = 0, minor = 0, patch = 0;
    if (sscanf(version.c_str(), "%4d.%2d.%2d", &major, &minor, &patch) != 3) return 0;
    return major * 10000 + minor * 100 + patch;
}

static std::string versionName(int code) {
    if (!code) return "a version from a file";
    char text[40];
    snprintf(text, sizeof(text), "version %d.%d.%d", code / 10000, code / 100 % 100, code % 100);
    return text;
}

// As in mail.cpp. The order is in the flash: only add at the end.
static const char *const MAIL_REASONS[] = {
    "another fault", "does not answer", "password was refused", "broke off", "refused", "talks too much",
    "only Latin letters", "no inbox", "cannot search", "cannot read"};

int mailReason(const std::string &error) {
    for (int i = 1; i < (int)(sizeof(MAIL_REASONS) / sizeof(MAIL_REASONS[0])); i++) {
        if (error.find(MAIL_REASONS[i]) != std::string::npos) return i;
    }
    return 0;
}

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

std::string describe(const Entry &e) {
    static const char *const SOURCES[] = {"Wi-Fi", "Home Assistant", "The weather service", "The time server"};
    char text[100];
    const int a = e.a, b = e.b;
    switch (e.event) {
        case STARTED: snprintf(text, sizeof(text), "Start of %s: %s (%d)", versionName(b).c_str(), startReason(a), a); break;
        case HUNG: return "It hung and was restarted";
        case CRASHED: snprintf(text, sizeof(text), "The crash was at 0x%08x", (unsigned)b); break;
        case SAFE_MODE: snprintf(text, sizeof(text), "Safe mode after %d failed starts", a); break;
        case FETCH_FAILED: snprintf(text, sizeof(text), "%s failed, code %d", a >= 0 && a < 4 ? SOURCES[a] : "A source", b); break;
        case FETCH_WORKS: snprintf(text, sizeof(text), "New data again after %d failed tries", a); break;
        case MAIL_FAILED: {
            const bool known = b >= 0 && b < (int)(sizeof(MAIL_REASONS) / sizeof(MAIL_REASONS[0]));
            snprintf(text, sizeof(text), "Mailbox %d failed: %s", a, MAIL_REASONS[known ? b : 0]);
            break;
        }
        case MAIL_WORKS_AGAIN: snprintf(text, sizeof(text), "Mailbox %d works again", a); break;
        case INSTALLED: return "Installed " + versionName(b);
        case NOT_INSTALLED: return "Could not install " + versionName(b);
        case WENT_BACK: return "Went back from " + versionName(b);
        case BATTERY_EMPTY: snprintf(text, sizeof(text), "The battery is empty, %d mV", a); break;
        case SETTINGS_SAVED: return "Settings saved";
        case KEY_WRITTEN: snprintf(text, sizeof(text), "A key was written into the chip, %d slots are free", a); break;
        case NO_KEY: snprintf(text, sizeof(text), "No key in the chip, code %d", b); break;
        case SECRETS_UNREADABLE: return "The saved passwords cannot be decrypted";
        case NO_CLOCK_CHIP: return "The clock chip does not answer";
        default: snprintf(text, sizeof(text), "Event %d (%d, %d)", e.event, a, b);
    }
    return text;
}
