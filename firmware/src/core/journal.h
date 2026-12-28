#pragma once
#include <stdint.h>

#include <functional>
#include <string>
#include <vector>

// What happened to the board, for finding faults later. It survives a restart and
// a power cut. An entry has no room for text, only for a code and numbers, so no
// password, name, address or subject can ever get into it. But the cause must
// always be there, in words: an entry that only says that something failed is of
// no use to anybody.
//
// Pure logic, tested in tools/test.cpp. The numbers of the events are in the
// flash of every board: only add new ones at the end.
enum Incident : uint8_t {
    STARTED,                                // a: esp_reset_reason_t + 256 * Step, b: version
    HUNG,                                   // the guard restarted it, a: Step
    CRASHED,                                // a: 1 + cause of the processor, 0: not known, b: address in the program
    SAFE_MODE,                              // a: failed starts in a row
    FETCH_FAILED,                           // a: Source, b: see faultText()
    FETCH_WORKS,                            // a: tries that failed before, b: Source + 1, 0: before 0.3.1
    MAIL_FAILED,                            // a: number of the mailbox, b: mailReason() + 256 * mailCode() or Fault
    MAIL_WORKS_AGAIN,                       // a: number of the mailbox
    INSTALLED,                              // b: version, 0: from a file
    NOT_INSTALLED,                          // a: installReason(), 0: before 0.15.1, b: version, 0: from a file
    WENT_BACK,                              // a: Undone, b: version that did not work, 0: from a file
    BATTERY_EMPTY,                          // a: millivolts
    SETTINGS_SAVED,
    KEY_WRITTEN,                            // a: free slots left in the chip
    NO_KEY,                                 // b: esp_err_t, 0: too few free slots, -1: no radio, so no random numbers
    SECRETS_UNREADABLE,                     // a: 1: there is no key in the chip, 2: they do not fit the key
    NO_CLOCK_CHIP,                          // a: error of the bus, see Wire, 100: it has lost power
    DOWNLOAD_BROKE,                         // a: strength of the Wi-Fi in dBm, b: percent + 256 * (Break or a code as in faultText())
    TROUBLE,                                // a: Part, b: number of the pin or bytes left
    TURNED,                                 // in the menu, a: 0: off, 1: on again
};

enum Break : uint8_t { SILENT = 1, HUNG_UP = 2 };         // no code of HTTP is that small

enum Source : uint8_t { FROM_WIFI, FROM_HOME, FROM_WEATHER, FROM_TIME, FROM_COMPUTER, FROM_UPDATES, FROM_SCRIPT };

// What the code of HTTP does not tell. Not below 10: until 0.15.1 those had other meanings.
enum Fault : uint8_t {
    BROKE_OFF = 10, NOT_JSON, NOT_READY, TOO_MUCH, BAD_ADDRESS, NO_NAME, NO_SUCH_CITY, NO_FORECAST, NOT_FOUND, NOT_UNDERSTOOD, NO_RELEASE,
};

// What the board was doing. In this order in the flash.
enum Step : uint8_t {
    NOTHING, JOINING, ASKING_HOME, ASKING_WEATHER, ASKING_COMPUTER, ASKING_MAIL, ASKING_TIME, ASKING_UPDATES, DRAWING, SETTING_UP, UPDATING, WATCHING_CLAUDE,
};

enum Undone : uint8_t { NO_WIFI = 1, NO_TIME = 2, DIED = 3 };

enum Part : uint8_t { NO_PICTURE = 1, NO_SETUP_WIFI, NO_ROOM, NO_ENCRYPTION, NOT_SAVED, NOT_ENCRYPTED, BUTTON_STUCK, STACK_TIGHT };

constexpr int BY_ITSELF = 100;                      // in CRASHED: no fault of the processor, the program has stopped itself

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
int mailCode(const std::string &error);     // what the server says about it in brackets, see RFC 5530
int installReason(const std::string &error);

// Why a source failed. The code is that of HTTP, below zero that of HTTPClient or
// of mbedTLS, or a Fault. For the Wi-Fi it is wifi_err_reason_t + 65536 * strength
// of the network, without the minus, 0: not seen.
std::string faultText(int source, int code);

// On the board.
namespace Journal {
void write(Incident event, int a = 0, int b = 0);
std::vector<Entry> read(size_t most);
void clear();
}
