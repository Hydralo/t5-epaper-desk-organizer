#pragma once
#include "core/notices.h"
#include "ui/canvas.h"

// What a widget draws with and what it may look at.
struct View : Canvas {
    const State &s;
    std::string mailProblem;                // which mailbox fails and why

    View(uint8_t *frame, const State &state, Minutes now) : Canvas(frame, state.options, now), s(state) {}
};

// The height of a block, see below.
constexpr int HALF = 128;

// One thing that the organizer shows: a block on the main page, a page of its
// own, and what it has to tell. A widget only looks at the State. Where that
// comes from is none of its business, see SUPPLIERS in main.cpp.
//
// To add one: a file like widget_mail.cpp, a line in screen.h for its page and
// one in WIDGETS in screen.cpp. The main page, the order of the pages, the bar
// at the bottom and the list of notifications take care of themselves. So does
// the line below SYSTEM_LINE: nothing that a widget draws gets there.
//
// A block has to do with any of these sizes, the smallest says only the most
// important thing and a larger one adds to it:
//   half        a third of the screen wide and HALF high
//   a column    a third wide and twice as high
//   more        two or three columns wide, only if it `spreads`
struct Widget {
    // Where it goes if the owner has not chosen a layout.
    enum Place {
        WIDE,                               // the first column
        STAND_IN,                           // the same, if nobody else wants it
        COLUMN,                             // one of the others
        UNDER,                              // shares the last one if the first is taken
    };

    // null: it has no such thing. Only the names, the block and the page are a must.
    const char *key;                        // in the settings, never changes
    Text name;
    Place place;
    bool Options::*on;                      // does the owner want it at all?
    bool (*hasBlock)(const View &);         // is there anything to show on the main page?
    void (*block)(View &, int top, int bottom, Span);
    bool (*spreads)(const View &);          // has it more to say in two columns than in one? null: never
    bool untilMorning;                      // is it still right hours later? Then it is there at night too
    void (*corner)(View &, int x, int y);          // something small under the date
    bool (*hasPage)(const View &);
    void (*page)(View &);
    bool State::*silent;                    // its source in Home Assistant does not answer
    NoticeSet (*problems)(const View &);    // that there are now
    // Puts one of its notices into words. False if it is not one of its own. Its
    // page has to say the same: there is no bar about it at the bottom of that one.
    bool (*tell)(const View &, Notice, int value, Told &);
};

extern const Widget CALENDAR_WIDGET, PRINTER_WIDGET, MAIL_WIDGET, WEATHER_WIDGET, CLAUDE_WIDGET;
