#pragma once
#include "screen.h"

// Decides what to do at each wake-up. Pure logic, tested in tools/test.cpp.
struct Schedule {
    Minutes fetchAt = 0;                    // when to ask Home Assistant again
    int failures = 0;                       // in a row
    Page page = PAGE_MAIN;
    Minutes pageUntil = 0;                  // then back to the main page

    // What is on the screen now.
    Minutes drawnAt = NEVER;                // whole screen
    Minutes clockAt = NEVER;                // the digits
    Clock clock{0, 0, 0};
    Page drawnPage = PAGE_MAIN;
    bool drawnNight = false;

    enum Draw { NOTHING, CLOCK, ALL };

    bool offline() const { return failures > 1; }   // one lost connection is not worth a word
    bool fetchDue(const State &s, Minutes now);
    void fetched(const State &s, Minutes now, bool ok);
    void turnPage(const Screen &screen, Minutes now);
    Draw toDraw(const State &s, Minutes now) const;
    void drawn(const State &s, Minutes now, const Clock &shown);
    Minutes wakeAt(const State &s, Minutes now) const;
};
