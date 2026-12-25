#pragma once
#include "ui/screen.h"

// How a source of data is doing. Each is asked, and given up on, on its own.
// Survives deep sleep, so there are no pointers in it.
struct Feed {
    Minutes askedAt = NEVER;                // NEVER: ask as soon as possible
    int failures = 0;                       // in a row
    int code = 0;                           // of the last failure, for the journal
    char problem[80] = "";                  // the same for the screen

    void asked(Minutes now, bool ok);
    Minutes next(int interval) const;       // when it wants to be asked again
    // Is it time? With another source coming `every` minutes, take the nearest
    // occasion: the radio is on anyway.
    bool due(Minutes now, int interval, int every) const;
};

// Decides what to do at each wake-up. Pure logic, tested in tools/test.cpp.
struct Schedule {
    Minutes fetchAt = 0;                    // when to ask for new data
    Page page = PAGE_MAIN;
    Minutes pageUntil = 0;                  // then back to the main page

    // What is on the screen now.
    Minutes drawnAt = NEVER;                // whole screen
    Minutes clockAt = NEVER;                // the digits
    Clock clock{0, 0, 0, false};
    Page drawnPage = PAGE_MAIN;

    static constexpr int PAGE_MINUTES = 3;  // any other page than the main one

    enum Draw { NOTHING, CLOCK, ALL };

    bool fetchDue(Minutes now);
    void fetched(const State &s, Minutes now, Minutes next);    // `next`: when the first source wants to be asked again
    void turnPage(const Screen &screen, Minutes now, int step = 1);     // -1: back
    Draw toDraw(const State &s, Minutes now) const;
    void drawn(Minutes now, const Clock &shown);
    Minutes wakeAt(Minutes now) const;
};
