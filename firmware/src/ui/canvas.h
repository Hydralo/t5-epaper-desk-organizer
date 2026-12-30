#pragma once
#include <stdio.h>

#include <string>

#include "data/state.h"
#include "ui/fonts.h"

constexpr int W = 960, H = 540;
constexpr int FRAME_BYTES = W / 2 * H;      // two pixels per byte, the left one in the low half
constexpr int M = 28;                       // margin, leaves room for the bezel
constexpr int GAP = 32, COLUMN = (W - 2 * M - 2 * GAP) / 3;     // of the main page
constexpr int BLACK = 0, GRAY = 4, LIGHT = 11, WHITE = 15;
constexpr int DARK_GRAY = 2;                // for GRAY letters in the dark theme, where 4 is too faint

struct Area { int x, y, w, h; };
constexpr int SYSTEM_LINE = 502;            // from here down only the screen itself draws, see docs/design.md
constexpr int FOOT_Y = 519;                 // middle of the line with the pages and the power
constexpr int TITLE_CLOCK = 6;              // the pitch of the clock on every page but the main one
constexpr Area TOAST{0, 438, W, 64};        // with the white around it
struct Span { int x0, x1; };

struct Clock {
    int x, y, pitch;                        // pitch 0: no clock on this page
    bool hours12;
    int width() const { return 25 * pitch; }
    int height() const { return 7 * pitch; }
};

// The same in both languages.
struct Text { const char *en, *ru; };
extern const Text MORE, HUMIDITY;           // several widgets say this

// What a notification says.
struct Told {
    Icon icon = ICON_ALERT;
    std::string title, text;
    Minutes at = NEVER;
};

template <typename... Args>
std::string format(const char *pattern, Args... args) {
    char out[96];
    snprintf(out, sizeof(out), pattern, args...);
    return out;
}

int textWidth(const std::string &str, const Font &font);
// Splits at a space so that the first line fits; false if one line is enough
// or there is no good place.
bool twoLines(const std::string &str, const Font &font, int width, std::string &a, std::string &b);
int hour12(Minutes at);
const char *half(Minutes at);               // AM or PM

// The pen: everything on the screen is made of these, see docs/design.md. Knows
// nothing about the board, so the same code runs on a computer.
class Canvas {
public:
    Canvas(uint8_t *frame, const Options &options, Minutes now) : px(frame), options(options), now(now) {}

    uint8_t *px;
    const Options &options;
    Minutes now;
    // The clock of this page. A pitch asks title() for one, which then says where it is.
    Clock face{0, 0, 0, false};

    void fill(int x0, int y0, int x1, int y1, int level);
    void frameRect(int x0, int y0, int x1, int y1, int width);
    int text(int x, int y, const std::string &str, const Font &font, int level = 0, bool right = false, int width = 0);
    void icon(int x, int y, Icon icon, int pitch, int level = 0);
    void bar(int x0, int y, int x1, int percent, int height = 16, int cells = 20, bool inverted = false);
    void number(int x, int y, const std::string &str, int pitch);
    void heading(int y, Span span, Icon icon, const std::string &name, const std::string &note = "", bool strong = false);
    void title(Icon icon, const std::string &name, const std::string &note = "", bool strong = false);
    // `x` and `pitch` have to be even.
    Clock clock(int pitch, int x, int y);
    // The black bar at the bottom, on the place TOAST in the frame. The white
    // above it keeps it apart from whatever it lies on.
    void drawToast(const Told &told, const std::string &time = "");

    const char *t(const Text &text) const { return options.russian ? text.ru : text.en; }
    std::string weekday(Minutes at) const;
    std::string shortWeekday(Minutes at) const;
    std::string date(Minutes at) const;
    std::string when(Minutes at) const;
    std::string clockText(Minutes at) const;
    std::string shortClock(Minutes at) const;

    // Dots of a clock that are black at `shown` but not at `other`, as an image
    // of clock.width() x clock.height(). False if there are none.
    static bool clockDots(uint8_t *image, const Clock &clock, Minutes shown, Minutes other);

protected:
    int floor = H;                          // nothing is drawn from here down
};
