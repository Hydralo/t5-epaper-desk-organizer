#pragma once
#include <stdint.h>

#include <functional>
#include <string>
#include <vector>

// Unread mail straight from the mail server, over IMAP. Only reads: nothing is
// marked as seen. Knows nothing about the board: tools/test.cpp plays the server.

constexpr int MAX_MAILBOXES = 5;

// The newest unread messages of all mailboxes, small enough to survive deep sleep.
struct Letters {
    static constexpr int COUNT = 5;
    struct Letter {
        uint32_t at;                        // when it came, UTC
        uint8_t box;                        // which of the mailboxes
        char from[52], subject[124];        // UTF-8
    };
    uint32_t at = 0;                        // when they were asked for, UTC; 0: never
    int16_t unread[MAX_MAILBOXES] = {};     // -1: this mailbox does not answer
    uint8_t count = 0;
    Letter letters[COUNT] = {};             // the newest first

    void add(const Letter &letter);         // if it is among the newest
    bool looksLike(const Letters &other) const;     // whenever they were asked for
};

struct MailLink {
    std::function<int(char *, int)> read;   // how many bytes came, 0 or less: no more
    std::function<bool(const std::string &)> write;
};

extern const char WRONG_PASSWORD[];

// Reads the inbox and adds its newest unread messages to `out`. With `quiet`,
// Gmail leaves out what it has sorted into Promotions and Social. Returns what went wrong, or "".
std::string readInbox(const MailLink &link, const std::string &user, const std::string &password, bool quiet,
                      bool titles, uint8_t box, Letters &out);

// The server for an address. Empty if it has to be asked for.
std::string mailServer(const std::string &address);
const char *mailDomains();                  // the ones it knows, separated by spaces
// Why this address cannot work, or "".
std::string mailRefuses(const std::string &address);

// "=?UTF-8?B?...?=" and the like, as plain UTF-8.
std::string decodeHeader(const std::string &raw);
