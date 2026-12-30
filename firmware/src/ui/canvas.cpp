#include "ui/canvas.h"

#include <string.h>

#include <algorithm>

const Text MORE = {"+%d more", "ещё %d"};
const Text HUMIDITY = {"humidity %d%%", "влажность %d%%"};

static const char *const DAYS_EN[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
static const char *const DAYS_RU[] = {"Понедельник", "Вторник", "Среда", "Четверг", "Пятница", "Суббота", "Воскресенье"};
static const char *const SHORT_EN[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char *const SHORT_RU[] = {"Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"};
static const char *const MONTHS_EN[] = {"January", "February", "March", "April", "May", "June", "July", "August",
                                        "September", "October", "November", "December"};
static const char *const MONTHS_RU[] = {"января", "февраля", "марта", "апреля", "мая", "июня", "июля", "августа",
                                        "сентября", "октября", "ноября", "декабря"};

// --- text ------------------------------------------------------------------

static uint32_t nextCode(const char *&p) {
    uint8_t c = *p++;
    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    uint32_t code = more == 3 ? c & 0x07 : more == 2 ? c & 0x0F : more == 1 ? c & 0x1F : c;
    while (more-- && (*p & 0xC0) == 0x80) code = code << 6 | (*p++ & 0x3F);
    return code;
}

// Characters the font lacks, such as emoji, are left out.
static const Glyph *find(const Font &font, uint32_t code) {
    const Glyph *end = font.glyphs + font.count;
    const Glyph *g = std::lower_bound(font.glyphs, end, code, [](const Glyph &a, uint32_t c) { return a.code < c; });
    return g != end && g->code == code ? g : nullptr;
}

int textWidth(const std::string &str, const Font &font) {
    int w = 0;
    for (const char *p = str.c_str(); *p;) {
        const Glyph *g = find(font, nextCode(p));
        if (g) w += g->advance;
    }
    return (w + 8) / 16;
}

static std::string fit(std::string str, const Font &font, int width) {
    if (textWidth(str, font) <= width) return str;
    while (!str.empty()) {
        while (!str.empty() && (str.back() & 0xC0) == 0x80) str.pop_back();     // the tail of a UTF-8 character
        if (!str.empty()) str.pop_back();
        while (!str.empty() && str.back() == ' ') str.pop_back();
        if (textWidth(str + "…", font) <= width) break;
    }
    return str + "…";
}

bool twoLines(const std::string &str, const Font &font, int width, std::string &a, std::string &b) {
    if (textWidth(str, font) <= width) return false;
    for (size_t at = str.rfind(' '); at != std::string::npos && at > 0; at = str.rfind(' ', at - 1)) {
        a = str.substr(0, at);
        if (textWidth(a, font) <= width) {
            b = str.substr(at + 1);
            return true;
        }
    }
    return false;
}

// The dark theme turns the finished frame around. Thin light letters lose more on
// black than thin black ones on white, so there their edges get more ink.
static const uint8_t DARK_INK[16] = {0, 3, 5, 6, 7, 8, 9, 9, 10, 11, 12, 12, 13, 14, 14, 15};

int Canvas::text(int x, int y, const std::string &str, const Font &font, int level, bool right, int width) {
    // The bar at the bottom is white in the dark theme, and nothing is gray there.
    if (options.dark && level == GRAY) level = DARK_GRAY;
    std::string shown = width ? fit(str, font, width) : str;
    int w = textWidth(shown, font);
    int pen = (right ? x - w : x) * 16;
    for (const char *p = shown.c_str(); *p;) {
        const Glyph *g = find(font, nextCode(p));
        if (!g) continue;
        int gx = (pen + 8) / 16 + g->left, gy = y - g->top;
        const uint8_t *src = font.pixels + g->offset;
        for (int i = 0; i < g->width * g->height; i++) {
            int ink = i & 1 ? src[i / 2] >> 4 : src[i / 2] & 15;
            int xx = gx + i % g->width, yy = gy + i / g->width;
            if (!ink || xx < 0 || xx >= W || yy < 0 || yy >= floor) continue;
            uint8_t &cell = px[(yy * W + xx) / 2];
            int shift = xx & 1 ? 4 : 0, under = cell >> shift & 15;
            if (options.dark && level < under) ink = DARK_INK[ink];
            int v = (under * (15 - ink) + level * ink + 7) / 15;
            cell = (cell & (0xF0 >> shift)) | v << shift;
        }
        pen += g->advance;
    }
    return w;
}

// --- shapes: x1 and y1 are outside --------------------------------------------

static void fillImage(uint8_t *px, int stride, int x0, int y0, int x1, int y1, int level) {
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            uint8_t &cell = px[y * stride + x / 2];
            cell = x & 1 ? (cell & 0x0F) | level << 4 : (cell & 0xF0) | level;
        }
    }
}

void Canvas::fill(int x0, int y0, int x1, int y1, int level) {
    fillImage(px, W / 2, std::max(x0, 0), std::max(y0, 0), std::min(x1, W), std::min(y1, floor), level);
}

void Canvas::frameRect(int x0, int y0, int x1, int y1, int width) {
    fill(x0, y0, x1, y0 + width, BLACK);
    fill(x0, y1 - width, x1, y1, BLACK);
    fill(x0, y0, x0 + width, y1, BLACK);
    fill(x1 - width, y0, x1, y1, BLACK);
}

// A cell of a clock, a big number or an icon. Big ones leave a gap.
static int cellSize(int pitch) { return pitch - pitch / 9; }

void Canvas::icon(int x, int y, Icon icon, int pitch, int level) {
    if (options.dark && level == GRAY) level = DARK_GRAY;
    int size = cellSize(pitch);
    for (int r = 0; r < ICON_CELLS; r++) {
        for (int c = 0; c < ICON_CELLS; c++) {
            if (ICONS[icon][r][c] == '#') fill(x + c * pitch, y + r * pitch, x + c * pitch + size, y + r * pitch + size, level);
        }
    }
}

// Rounded to whole cells, but the first one means "more than nothing" and the last one "all".
void Canvas::bar(int x0, int y, int x1, int percent, int height, int cells, bool inverted) {
    const int gap = 3, room = x1 - x0 + gap;
    percent = std::min(std::max(percent, 0), 100);
    int full = percent == 0 ? 0 : percent == 100 ? cells : std::min(std::max((percent * cells + 50) / 100, 1), cells - 1);
    for (int i = 0; i < cells; i++) {
        int level = i < full ? (inverted ? WHITE : BLACK) : (inverted ? GRAY : LIGHT);
        fill(x0 + room * i / cells, y, x0 + room * (i + 1) / cells - gap, y + height, level);
    }
}

// The line above a block: what it is, and on the right what matters about it.
void Canvas::heading(int y, Span c, Icon what, const std::string &name, const std::string &note, bool strong) {
    int room = c.x1 - c.x0 - 34;
    if (!note.empty()) room -= text(c.x1, y, note, strong ? bold24 : medium24, strong ? BLACK : GRAY, true) + 10;
    if (room >= -10) icon(c.x0, y - 21, what, 2);
    // "done at Wed 10:05 PM" leaves no place for the name; the icon tells enough.
    if (textWidth(name, medium24) <= room) text(c.x0 + 34, y, name, medium24, GRAY);
}

// The same for a whole page.
void Canvas::title(Icon what, const std::string &name, const std::string &note, bool strong) {
    int w = 0;
    if (face.pitch) {
        w = 25 * face.pitch;
        face = clock(face.pitch, W - M - w, 32);
        w += 28;
    }
    w += text(W - M - w, 70, note, strong ? bold26 : medium26, strong ? BLACK : GRAY, true);
    icon(M, 30, what, 4);
    text(M + 66, 70, name, bold44, BLACK, false, W - 2 * M - 66 - w - 24);
    fill(M, 99, W - M + 1, 101, BLACK);
}

// --- words -----------------------------------------------------------------

int hour12(Minutes at) { return (at % DAY / 60 + 11) % 12 + 1; }

const char *half(Minutes at) { return at % DAY < DAY / 2 ? "AM" : "PM"; }

std::string Canvas::clockText(Minutes at) const {
    if (options.hours12) return format("%d:%02d %s", hour12(at), at % 60, half(at));
    return format("%02d:%02d", at % DAY / 60, at % 60);
}

// For the narrow column of times in the calendar: 4:05p.
std::string Canvas::shortClock(Minutes at) const {
    if (options.hours12) return format("%d:%02d%c", hour12(at), at % 60, at % DAY < DAY / 2 ? 'a' : 'p');
    return clockText(at);
}

std::string Canvas::weekday(Minutes at) const {
    int day = dateOf(at).weekday;
    return (options.russian ? DAYS_RU : DAYS_EN)[day];
}

std::string Canvas::shortWeekday(Minutes at) const {
    // Not SHORT_EN[dateOf(at).weekday] in one go: g++ 13 miscompiles that.
    int day = dateOf(at).weekday;
    return (options.russian ? SHORT_RU : SHORT_EN)[day];
}

std::string Canvas::date(Minutes at) const {
    Date d = dateOf(at);
    return format("%d %s", d.day, (options.russian ? MONTHS_RU : MONTHS_EN)[d.month - 1]);
}

// A time, with the weekday if it is not today.
std::string Canvas::when(Minutes at) const {
    if (at / DAY == now / DAY) return clockText(at);
    return shortWeekday(at) + " " + clockText(at);
}

// --- clock -----------------------------------------------------------------

// 5x7 dots, a row per number, the left dot in the highest bit.
static const uint8_t DIGITS[10][7] = {
    {14, 17, 17, 17, 17, 17, 14}, {4, 12, 4, 4, 4, 4, 14},     {14, 17, 1, 6, 8, 16, 31},  {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},     {31, 16, 30, 1, 1, 17, 14},  {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
    {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
};

static const uint8_t PERCENT[7] = {24, 25, 2, 4, 8, 19, 3};

// A number in the digits of the clock, with a minus, % and ° (write it as 'o').
void Canvas::number(int x, int y, const std::string &str, int pitch) {
    int size = cellSize(pitch);
    auto put = [&](int c, int r) { fill(x + c * pitch, y + r * pitch, x + c * pitch + size, y + r * pitch + size, BLACK); };
    for (char ch : str) {
        if (ch == '-') {
            for (int c = 0; c < 3; c++) put(c, 3);
        } else if (ch == 'o') {
            for (int i = 0; i < 9; i++) if (i != 4) put(i % 3, i / 3);
        } else {
            const uint8_t *rows = ch == '%' ? PERCENT : DIGITS[ch - '0'];
            for (int i = 0; i < 35; i++) if (rows[i / 5] >> (4 - i % 5) & 1) put(i % 5, i / 5);
        }
        x += (ch == '-' || ch == 'o' ? 4 : 6) * pitch;
    }
}

static bool dot(Minutes at, bool hours12, int column, int row) {
    if (column == 12) return row == 2 || row == 4;                  // the colon
    int place = column < 12 ? column / 6 : 2 + (column - 14) / 6;
    int x = column < 12 ? column % 6 : (column - 14) % 6;
    if (column == 13 || x == 5) return false;
    int hour = hours12 ? hour12(at) : at % DAY / 60, minute = at % 60;
    if (hours12 && place == 0 && hour < 10) return false;           // 4:05, not 04:05
    int digit = place == 0 ? hour / 10 : place == 1 ? hour % 10 : place == 2 ? minute / 10 : minute % 10;
    return DIGITS[digit][row] >> (4 - x) & 1;
}

Clock Canvas::clock(int pitch, int left, int top) {
    int size = cellSize(pitch);
    for (int c = 0; c < 25; c++) {
        for (int r = 0; r < 7; r++) {
            int x = left + c * pitch, y = top + r * pitch;
            if (dot(now, options.hours12, c, r)) fill(x, y, x + size, y + size, BLACK);
        }
    }
    return {left, top, pitch, options.hours12};
}

bool Canvas::clockDots(uint8_t *image, const Clock &clock, Minutes shown, Minutes other) {
    int size = cellSize(clock.pitch), stride = clock.width() / 2;
    memset(image, 0xFF, stride * clock.height());
    bool any = false;
    for (int c = 0; c < 25; c++) {
        for (int r = 0; r < 7; r++) {
            if (!dot(shown, clock.hours12, c, r) || dot(other, clock.hours12, c, r)) continue;
            int x = c * clock.pitch, y = r * clock.pitch;
            fillImage(image, stride, x, y, x + size, y + size, BLACK);
            any = true;
        }
    }
    return any;
}

// --- the bar at the bottom ---------------------------------------------------

void Canvas::drawToast(const Told &toast, const std::string &time) {
    const int x0 = M, x1 = W - M, top = TOAST.y + 8, bottom = TOAST.y + TOAST.h, y = top + 37;
    fill(TOAST.x, TOAST.y, TOAST.x + TOAST.w, bottom, WHITE);
    fill(x0 + 4, top, x1 - 4, bottom, BLACK);
    fill(x0, top + 4, x1, bottom - 4, BLACK);
    fill(x0 + 1, top + 1, x1 - 1, bottom - 1, BLACK);
    icon(x0 + 16, top + 16, toast.icon, 2, WHITE);
    int x = x0 + 54, right = x1 - 20;
    x += text(x, y, toast.title, bold26, WHITE) + 16;
    if (!time.empty()) right -= text(right, y, time, medium26, WHITE, true) + 16;
    text(x, y, toast.text, medium26, WHITE, false, right - x);
}
