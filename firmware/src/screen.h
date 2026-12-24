#pragma once
#include "fonts.h"
#include "state.h"

constexpr int W = 960, H = 540;
constexpr int FRAME_BYTES = W / 2 * H;      // two pixels per byte, the left one in the low half

enum Page { PAGE_MAIN, PAGE_CALENDAR, PAGE_PRINTER, PAGE_CLAUDE, PAGE_COUNT };

struct Clock {
    int x, y, pitch;                        // pitch 0: no clock on this page
    int width() const { return 25 * pitch; }
    int height() const { return 7 * pitch; }
};

// Draws one page into a frame. Knows nothing about the board, so the same code
// runs on a computer: see tools/preview.cpp.
class Screen {
public:
    Screen(uint8_t *frame, const State &state, Minutes now) : px(frame), s(state), now(now) {}

    int battery = -1;                       // percent, shown when low
    bool offline = false;

    bool has(Page page) const;              // is there anything to show on it?
    Clock draw(Page page);                  // at night the main page is another one

    // Dots of a clock that are black at `shown` but not at `other`, as an image
    // of clock.width() x clock.height(). False if there are none.
    static bool clockDots(uint8_t *image, const Clock &clock, Minutes shown, Minutes other);

private:
    struct Span { int x0, x1; };
    struct Block { int height; void (Screen::*draw)(int, Span); };
    struct Mail { std::string name, count; };
    using MailLines = std::vector<std::vector<Mail>>;
    using Events = std::vector<const Event *>;

    uint8_t *px;
    const State &s;
    Minutes now;

    void fill(int x0, int y0, int x1, int y1, int level);
    void frameRect(int x0, int y0, int x1, int y1, int width);
    int text(int x, int y, const std::string &str, const Font &font, int level = 0, bool right = false, int width = 0);
    void rule(int y, Span span);
    void bar(int x0, int y, int x1, int percent, int height = 17);

    const char *t(int id) const;
    std::string date(Minutes day, bool shortDay = false) const;
    std::string when(Minutes at) const;
    std::string clockText(Minutes at) const;

    Clock clock(int pitch);
    int lowBattery(int right, int y);
    int status(int right, int y);
    std::vector<Block> blocks() const;
    void printing(int y, Span span);
    void printEnded(int y, Span span);
    void printerNoData(int y, Span span);
    void claudeNoData(int y, Span span);
    void noData(int y, Span span, const char *name);
    void limits(int y, Span span);
    void attention();
    MailLines mailLines(int width, size_t limit) const;
    int mailWidth(const Mail &box) const;
    void mail(int x, int y, const MailLines &lines);
    Events eventsOn(Minutes day) const;
    void agenda(int bottom);
    void eventList(int y, int bottom, const Events &events);

    Clock mainPage();
    Clock twoColumns();
    Clock wide();
    void nightPage();
    void calendarPage();
    void printerPage();
    void claudePage();
};
