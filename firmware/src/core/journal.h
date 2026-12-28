#pragma once
#include <stdint.h>

#include <functional>
#include <string>
#include <vector>

// What happened to the board, for finding faults later. It survives a restart and
// a power cut. An entry has no room for text, only for a code and numbers, so no
// password, name, address or subject can ever get into it.
//
// Pure logic, tested in tools/test.cpp. The numbers of the events are in the
// flash of every board: only add new ones at the end.
enum Incident : uint8_t {
    STARTED,                                // a: esp_reset_reason_t, b: version
    HUNG,                                   // the guard restarted it
    CRASHED,                                // b: address in the program
    SAFE_MODE,                              // a: failed starts in a row
    FETCH_FAILED,                           // a: Source, b: code of HTTP or of Wi-Fi
    FETCH_WORKS,                            // a: tries that failed before, b: Source + 1, 0: before 0.3.1
    MAIL_FAILED,                            // a: number of the mailbox, b: see mailReason()
    MAIL_WORKS_AGAIN,                       // a: number of the mailbox
    INSTALLED,                              // b: version, 0: from a file
    NOT_INSTALLED,                          // a: see installReason(), 0: before 0.15.1, b: version, 0: from a file
    WENT_BACK,                              // b: version that did not work, 0: from a file
    BATTERY_EMPTY,                          // a: millivolts
    SETTINGS_SAVED,
    KEY_WRITTEN,                            // a: free slots left in the chip
    NO_KEY,                                 // b: esp_err_t, 0: too few free slots
    SECRETS_UNREADABLE,
    NO_CLOCK_CHIP,
    DOWNLOAD_BROKE,                         // a: strength of the Wi-Fi in dBm, b: percent + 256 * (Break or code of HTTP)
};

enum Break : uint8_t { SILENT = 1, HUNG_UP = 2 };         // no code of HTTP is that small

enum Source : uint8_t { FROM_WIFI, FROM_HOME, FROM_WEATHER, FROM_TIME, FROM_COMPUTER };

struct Entry {
    uint32_t number;                        // counts on for ever
    uint32_t at;                            // UTC, 0: not known
    Incident event;
    uint8_t check;                          // of all the rest
    int16_t a;
    int32_t b;
};
static_assert(sizeof(Entry) == 16, "the layout in the flash");

// A few sectors of flash, written round and round: when one is full, the oldest
// is erased and used again.
struct JournalFlash {
    static constexpr int SECTOR = 4096, SECTORS = 4;
    std::function<bool(int at, void *to, int size)> read;
    std::function<bool(int at, const void *from, int size)> write;
    std::function<bool(int at)> erase;      // the sector that begins there
};

void addEntry(const JournalFlash &flash, uint32_t at, Incident event, int a, int b);
std::vector<Entry> lastEntries(const JournalFlash &flash, size_t most);     // the newest first
std::string describe(const Entry &entry);

// Which of the known faults this is. Of the text itself nothing is kept.
int mailReason(const std::string &error);
int installReason(const std::string &error);

// On the board.
namespace Journal {
void write(Incident event, int a = 0, int b = 0);
std::vector<Entry> read(size_t most);
void clear();
}
