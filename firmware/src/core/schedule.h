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
    Minutes pageUntil = 0;                  // then back to the main page, NEVER: it stays
    Minutes quietUntil = 0;                 // somebody is reading this page
    Page back = PAGE_MAIN;                  // where the bar at the bottom was pressed, if the notices are open
    Minutes backUntil = 0;                  // pageUntil of that page

    Minutes awakeUntil = 0;                 // at night: somebody has pressed a button

    // What is on the screen now.
    Minutes drawnAt = NEVER;                // whole screen
    Minutes clockAt = NEVER;                // the digits
    Clock clock{0, 0, 0, false};
    Page drawnPage = PAGE_MAIN;
    bool drawnAsleep = false;

    static constexpr int READING = 3;       // minutes for one page
    static constexpr int AWAKE = 15;        // minutes after a press at night

    enum Draw { NOTHING, CLOCK, ALL };

    // At night the main page shows only what is still right in the morning, and
    // no other page stays, until somebody presses a button.
    bool asleep(const Options &options, Minutes now) const;
    void wake(Minutes now) { awakeUntil = now + AWAKE; }

    bool fetchDue(Minutes now);
    void fetched(const State &s, Minutes now, Minutes next);    // `next`: when the first source wants to be asked again
    void turnPage(const Screen &screen, Minutes now, int step = 1);     // -1: back
    void open(Page page, const Options &options, Minutes now);          // because of a press
    void openNotices(const Options &options, Minutes now);              // from the bar at the bottom
    void leave(const Screen &screen, Minutes now);                      // if the time is up or there is nothing to show any more
    Draw toDraw(const State &s, Minutes now) const;
    void drawn(const State &s, Minutes now, const Clock &shown);
    Minutes wakeAt(Minutes now) const;
};
