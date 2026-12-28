#pragma once
#include <functional>

#include "ui/widgets/widget.h"

// One for each of WIDGETS in screen.cpp, in the same order, between the two of the screen itself.
enum Page { PAGE_MAIN, PAGE_CALENDAR, PAGE_PRINTER, PAGE_MAIL, PAGE_WEATHER, PAGE_CLAUDE,
            PAGE_NOTICES,                       // the last one, so it is to the left of the main page
            PAGE_COUNT };

// How the main page can be divided. A place is a column or half of one.
struct Layout {
    static constexpr int PLACES = 3;
    const char *key;                        // in Options::main, never changes
    struct { int column, width; } places[PLACES];      // two in one column share it. No width: no such place
};
constexpr int LAYOUTS = 5;
extern const Layout LAYOUT[LAYOUTS];

constexpr int WIDGET_COUNT = PAGE_NOTICES - 1;
extern const Widget *const WIDGETS[WIDGET_COUNT];

// Draws one page into a frame. Knows nothing about the board, so the same code
// runs on a computer: see tools/preview.cpp.
class Screen : public View {
public:
    using View::View;

    int battery = -1;                       // percent, -1: runs on a cable
    bool asleep = false;                    // the pause at night, and nobody is there
    bool connected = true;                  // is there anything set up but the clock?
    bool caseButtons = false;               // three of them, or the one on the board
    bool oldScript = false;                 // claude_usage.sh on the computer needs an update
    bool notEncrypted = false;              // the saved passwords are not, and that will not change by itself
    std::string problem;                    // why the data is old, if it is
    std::string updateProblem;              // why a new version was not installed
    Notices notices;                        // what has happened
    int part = 0;                           // which part of a long list of notices

    NoticeSet problems() const;             // that there are now
    bool hasUnread(Page page) const;        // then this page has a bar at the bottom
    NoticeSet toldBy(Page page) const;      // the notices of its widget: the page itself says so
    int parts() const;                      // of the list of notices, 0: there are none
    NoticeSet onPart() const;               // which ones `part` shows
    bool has(Page page) const;
    std::vector<Page> order() const;        // of all pages, with something to show or not              // is there anything to show on it?
    // Below the clock on the main page, from left to right.
    struct Column {
        int width;                          // the whole page has 6
        std::vector<const Widget *> stack;  // one, or two that share it
        int at;                             // where it begins, also of 6
    };
    std::vector<Column> columns() const;
    Clock draw(Page page);                  // returns where the clock is, if there is one

    // What the board is doing, on the whole screen.
    void drawMessage(Icon icon, const std::string &title, const std::string &text);

    // What the board can do without a phone. The button walks through it.
    enum Choice { INSTALL, REFRESH, SETUP, DARK, NIGHT, LANGUAGE, ROTATED, TURN_OFF, BACK, CHOICE_COUNT };
    struct Menu {
        std::string version, newVersion;    // no new one: ""
        Minutes fetchedAt = NEVER;
        bool rotated = false;
        bool busy = false;                  // fetching new data
        Choice selected = INSTALL;

        // With a button that chooses at once, pressing it twice must not install anything.
        void begin(bool caseButtons) { selected = newVersion.empty() || caseButtons ? REFRESH : INSTALL; }
        void next() { move(1); }
        void previous() { move(-1); }
        void move(int step);
    };
    void drawMenu(const Menu &menu);
    void drawOff();                         // stays while the board is turned off

    // How far an update is. `mood` picks one of the remarks, any number will do.
    void drawInstall(const std::string &version, int percent, unsigned mood);

    // The first minutes of a new version, or after the settings were saved.
    struct Start {
        std::string version;                // the new one, or ""
        std::string network;
        bool joined = false;
        const Text *getting = nullptr;      // what it asks for at the moment
        std::string problem;
        int minutes = 0;                    // left to try again if there is a problem, 0: it has given up for now
    };
    void drawStart(const Start &start);

    // How to join the board's own network; `qr` tells which modules are black.
    void drawSetup(const std::string &network, const std::string &password, const std::string &address,
                   int qrSize, const std::function<bool(int x, int y)> &qr);

private:
    struct Item;
    std::vector<Item> items() const;        // the notices, the most urgent first
    std::vector<Item> unread(Page page) const;
    void tell(Notice what, int value, Told &out) const;
    void unreadBar(Page page);
    void foot(Page current);
    std::vector<Column> chosenColumns(const Layout &layout, const std::string &names) const;
    std::vector<Column> nightColumns() const;
    std::vector<Column> freeColumns() const;
    void spread(std::vector<Column> &list) const;
    Clock mainPage();
    void noticesPage();
};
