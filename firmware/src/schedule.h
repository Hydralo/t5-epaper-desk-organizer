#pragma once
#include "screen.h"

// Decides what to do at each wake-up. Pure logic, tested in tools/test.cpp.
struct Schedule {
    Minutes fetchAt = 0;                    // when to ask for new data
    int failures = 0;                       // in a row
    Page page = PAGE_MAIN;
    Minutes pageUntil = 0;                  // then back to the main page

    // What is on the screen now.
    Minutes drawnAt = NEVER;                // whole screen
    Minutes clockAt = NEVER;                // the digits
    Clock clock{0, 0, 0, false};
    Page drawnPage = PAGE_MAIN;

    static constexpr int PAGE_MINUTES = 3;  // any other page than the main one

    enum Draw { NOTHING, CLOCK, ALL };

    // Is it time for a source that was last read at `at`? With another one coming
    // `every` minutes, take the nearest occasion: the radio is on anyway.
    static bool due(Minutes at, Minutes now, int interval, int every);

    bool fetchDue(Minutes now);
    void fetched(const State &s, Minutes now, bool ok, int every);     // in minutes
    void turnPage(const Screen &screen, Minutes now, int step = 1);     // -1: back
    Draw toDraw(const State &s, Minutes now) const;
    void drawn(Minutes now, const Clock &shown);
    Minutes wakeAt(Minutes now) const;
};
