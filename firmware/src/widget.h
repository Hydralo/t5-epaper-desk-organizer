#pragma once
#include "canvas.h"
#include "notices.h"

// What a widget draws with and what it may look at.
struct View : Canvas {
    const State &s;
    std::string mailProblem;                // which mailbox fails and why

    View(uint8_t *frame, const State &state, Minutes now) : Canvas(frame, state.options, now), s(state) {}
};

// One thing that the organizer shows: a block on the main page, a page of its
// own, and what it has to tell. A widget only looks at the State. Where that
// comes from is none of its business, see SUPPLIERS in main.cpp.
//
// To add one: a file like widget_mail.cpp, a line in screen.h for its page and
// one in WIDGETS in screen.cpp. The main page, the order of the pages, the bar
// at the bottom and the list of notifications take care of themselves.
struct Widget {
    enum Place {
        WIDE,                               // the first column, or two of them if there is room
        STAND_IN,                           // the same, if nobody else wants it
        COLUMN,                             // one of the others
        UNDER,                              // below the last column if it has room, or else a column
    };

    // null: it has no such thing. Only the name, the block and the page are a must.
    Text name;
    Place place;
    bool (*hasBlock)(const View &);         // is there anything to show on the main page?
    int (*block)(View &, int top, int bottom, Span);        // returns where it ends
    int (*height)(const View &);            // only UNDER: with everything. It must also do with 40
    void (*corner)(View &, int x, int y);          // something small under the date
    bool (*hasPage)(const View &);
    void (*page)(View &);
    bool State::*silent;                    // its source in Home Assistant does not answer
    NoticeSet (*problems)(const View &);    // that there are now
    // Puts one of its notices into words. False if it is not one of its own.
    bool (*tell)(const View &, Notice, int value, Told &);
};

extern const Widget CALENDAR_WIDGET, PRINTER_WIDGET, MAIL_WIDGET, WEATHER_WIDGET, CLAUDE_WIDGET;
