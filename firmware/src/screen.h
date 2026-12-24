#pragma once
#include <functional>

#include "fonts.h"
#include "state.h"

constexpr int W = 960, H = 540;
constexpr int FRAME_BYTES = W / 2 * H;      // two pixels per byte, the left one in the low half

enum Page { PAGE_MAIN, PAGE_CALENDAR, PAGE_PRINTER, PAGE_CLAUDE, PAGE_COUNT };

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

    int battery = -1;                       // percent, shown when low
    bool homeAssistant = true;              // is it set up?
    std::string problem;                    // why the data is old, if it is

    bool has(Page page) const;              // is there anything to show on it?
    Clock draw(Page page);                  // returns where the clock is, if there is one

    // The black bar at the bottom, on the place TOAST in the frame.
    struct Toast { std::string title, text, time; };
    void drawToast(const Toast &toast);

    // How to join the board's own network; `qr` tells which modules are black.
    void drawSetup(const std::string &network, const std::string &password, const std::string &address,
                   int qrSize, const std::function<bool(int x, int y)> &qr);

    // Dots of a clock that are black at `shown` but not at `other`, as an image
    // of clock.width() x clock.height(). False if there are none.
    static bool clockDots(uint8_t *image, const Clock &clock, Minutes shown, Minutes other);

private:
    struct Span { int x0, x1; };
    struct Mail { std::string name, count; };
    using Block = void (Screen::*)(int top, int bottom, Span);
    using Events = std::vector<const Event *>;

    uint8_t *px;
    const State &s;
    Minutes now;

    void fill(int x0, int y0, int x1, int y1, int level);
    void frameRect(int x0, int y0, int x1, int y1, int width);
    int text(int x, int y, const std::string &str, const Font &font, int level = 0, bool right = false, int width = 0);
    void bar(int x0, int y, int x1, int percent, int height = 17);

    const char *t(int id) const;
    std::string weekday(Minutes at) const;
    std::string shortWeekday(Minutes at) const;
    std::string date(Minutes at) const;
    std::string when(Minutes at) const;
    std::string clockText(Minutes at) const;
    std::string shortClock(Minutes at) const;
    std::string endText(const Event &e) const;

    Clock clock(int pitch);
    std::vector<Block> blocks() const;
    void calendar(int top, int bottom, Span span);
    void printer(int top, int bottom, Span span);
    void limits(int top, int bottom, Span span);
    int eventRows(int y, int bottom, Span span, const Events &events, bool roomy, bool live, bool paint);
    Events eventsOn(Minutes day) const;
    std::vector<Mail> newMail() const;
    void mailColumn(int y, Span span);
    void mailLine(int y, Span span, bool left);
    Toast toast() const;
    void pageDots(Page current);

    Clock mainPage();
    void calendarPage();
    void printerPage();
    void spools(int top, int bottom);
    void spool(int x0, int y0, int x1, int y1, const Slot &slot);
    void claudePage();
};
