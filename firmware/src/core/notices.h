#pragma once
#include "data/state.h"

// What the owner should know, the most urgent first. A problem is there as long
// as it lasts. An event has happened once and is over when it has been read.
enum class Notice : uint8_t {
    PRINT_STOPS, CLAUDE_WAITS, LOW_BATTERY, OLD_DATA, NO_ANSWER, MAIL_FAILS, NOT_ENCRYPTED, OLD_SCRIPT, SESSION_LIMIT, WEEK_LIMIT,                  // problems
    PRINT_FAILED, NOT_INSTALLED, WENT_BACK, PRINT_DONE, CLAUDE_DONE, NEW_VERSION, UPDATED, CHECKED, MAIL_WORKS,                   // events
    ONLY_CLOCK,                                                                                             // no hurry
    COUNT
};

using NoticeSet = uint32_t;                         // a bit for each
static_assert(static_cast<int>(Notice::COUNT) < 32, "NoticeSet is too small");
constexpr NoticeSet bitOf(Notice n) { return NoticeSet(1) << static_cast<int>(n); }

// What is remembered of them, small enough to survive deep sleep. One event of a
// kind: a new one takes the place of the last.
struct Notices {
    static constexpr int FIRST = static_cast<int>(Notice::PRINT_FAILED), EVENTS = static_cast<int>(Notice::ONLY_CLOCK) - FIRST;
    NoticeSet there = 0;                            // events
    NoticeSet read = 0;                             // events and problems
    bool printing = false;
    Minutes at[EVENTS] = {};                        // NEVER: the clock was not set
    int32_t value[EVENTS] = {};                     // a version or how many unread, see Screen

    void add(Notice event, Minutes now, int value = 0);
    void forget(Notice event) { there &= ~bitOf(event); }
    bool has(Notice event) const { return there & bitOf(event); }
    void dropRead() { there &= ~read; }
    // A problem that has gone may be told again when it comes back.
    void problemsNow(NoticeSet problems);
    void watch(const Sessions &before, const Sessions &now, Minutes time);
    void watch(const Printer &printer, Minutes now);    // has a print ended?
};
