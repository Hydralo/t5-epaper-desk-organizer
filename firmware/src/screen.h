#pragma once
#include <functional>

#include "fonts.h"
#include "notices.h"
#include "state.h"

constexpr int W = 960, H = 540;
constexpr int FRAME_BYTES = W / 2 * H;      // two pixels per byte, the left one in the low half

enum Page { PAGE_MAIN, PAGE_CALENDAR, PAGE_PRINTER, PAGE_MAIL, PAGE_WEATHER, PAGE_CLAUDE,
            PAGE_NOTICES,                       // the last one, so it is to the left of the main page
            PAGE_COUNT };

struct Area { int x, y, w, h; };
constexpr Area TOAST{28, 446, W - 56, 56};

struct Clock {
    int x, y, pitch;                        // pitch 0: no clock on this page
    bool hours12;
    int width() const { return 25 * pitch; }
    int height() const { return 7 * pitch; }
};

// Draws one page into a frame. Knows nothing about the board, so the same code
// runs on a computer: see tools/preview.cpp.
class Screen {
public:
    Screen(uint8_t *frame, const State &state, Minutes now) : px(frame), s(state), now(now) {}

    int battery = -1;                       // percent, -1: runs on a cable
    bool connected = true;                  // is there anything set up but the clock?
    bool caseButtons = false;               // three of them, or the one on the board
    std::string problem;                    // why the data is old, if it is
    std::string mailProblem;                // which mailbox fails and why
    std::string updateProblem;              // why a new version was not installed
    Notices notices;                        // what has happened
    int part = 0;                           // which part of a long list of notices

    NoticeSet problems() const;             // that there are now
    bool hasUnread() const;                 // then the main page has a bar at the bottom
    int parts() const;                      // of the list of notices, 0: there are none
    NoticeSet onPart() const;               // which ones `part` shows
    bool has(Page page) const;              // is there anything to show on it?
    Clock draw(Page page);                  // returns where the clock is, if there is one

    // The black bar at the bottom, on the place TOAST in the frame.
    struct Toast {
        std::string title, text, time;
        Icon icon;
        Toast(std::string title = "", std::string text = "", std::string time = "", Icon icon = ICON_ALERT)
            : title(title), text(text), time(time), icon(icon) {}
    };
    void drawToast(const Toast &toast);

    // What the board is doing, on the whole screen.
    void drawMessage(Icon icon, const std::string &title, const std::string &text);

    // What the board can do without a phone. The button walks through it.
    enum Choice { INSTALL, REFRESH, SETUP, DARK, NIGHT, LANGUAGE, ROTATED, BACK, CHOICE_COUNT };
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

    // How far an update is. `mood` picks one of the remarks, any number will do.
    void drawInstall(const std::string &version, int percent, unsigned mood);

    // How to join the board's own network; `qr` tells which modules are black.
    void drawSetup(const std::string &network, const std::string &password, const std::string &address,
                   int qrSize, const std::function<bool(int x, int y)> &qr);

    // Dots of a clock that are black at `shown` but not at `other`, as an image
    // of clock.width() x clock.height(). False if there are none.
    static bool clockDots(uint8_t *image, const Clock &clock, Minutes shown, Minutes other);

private:
    struct Span { int x0, x1; };
    struct Mail { std::string name, count; };
    using Block = int (Screen::*)(int top, int bottom, Span);     // returns where it ends
    using Events = std::vector<const Event *>;

    uint8_t *px;
    const State &s;
    Minutes now;

    void fill(int x0, int y0, int x1, int y1, int level);
    void frameRect(int x0, int y0, int x1, int y1, int width);
    int text(int x, int y, const std::string &str, const Font &font, int level = 0, bool right = false, int width = 0);
    void icon(int x, int y, Icon icon, int pitch, int level = 0);
    void bar(int x0, int y, int x1, int percent, int height = 16, int cells = 20, bool inverted = false);
    void number(int x, int y, const std::string &str, int pitch);
    void heading(int y, Span span, Icon icon, const std::string &name, const std::string &note = "", bool strong = false);
    void title(Icon icon, const std::string &name, const std::string &note = "", bool strong = false);

    const char *t(int id) const;
    std::string weekday(Minutes at) const;
    std::string shortWeekday(Minutes at) const;
    std::string date(Minutes at) const;
    std::string when(Minutes at) const;
    std::string clockText(Minutes at) const;
    std::string shortClock(Minutes at) const;
    std::string endText(const Event &e) const;

    Clock clock(int pitch);
    int calendar(int top, int bottom, Span span);
    int printer(int top, int bottom, Span span);
    int limits(int top, int bottom, Span span);
    int mail(int top, int bottom, Span span);
    int forecast(int top, int bottom, Span span);
    void weatherNow(int x, int y);
    int eventRows(int y, int bottom, Span span, const Events &events, bool roomy, bool live, bool paint);
    Events eventsOn(Minutes day) const;
    std::vector<Mailbox> mailboxes() const;
    std::vector<Mail> newMail() const;
    struct Item;
    std::vector<Item> items() const;        // the notices, the most urgent first
    Toast toast() const;
    void foot(Page current);

    Clock mainPage();
    void calendarPage();
    void printerPage();
    void spools(int top, int bottom);
    void spool(int x0, int y0, int x1, int y1, const Slot &slot);
    void mailPage();
    void weatherPage();
    void noticesPage();
    void claudePage();
};
