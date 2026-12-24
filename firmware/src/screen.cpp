#include "screen.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>

static constexpr int M = 28;                        // margin, leaves room for the bezel
static constexpr int GAP = 32, COLUMN = (W - 2 * M - 2 * GAP) / 3;
static constexpr int DOTS_Y = 519;
static constexpr int TOAST_Y = TOAST.y, TOAST_H = TOAST.h;
static constexpr int BLACK = 0, GRAY = 4, LIGHT = 11, WHITE = 15;

enum { TODAY, TOMORROW, ALL_DAY, MORE, PRINTER, PREPARING, PAUSED, FAILED, FINISHED, DONE_AT, LAYER, SESSION, WEEK,
       RESETS, CALENDAR, MAIL, NOTHING, WAITING, BATTERY, CHARGE, NO_HA, CONNECT_HA, NOT_UPDATED, NO_DATA,
       ALSO_TOMORROW, NOT_PRINTING, EMPTY, NOZZLE, BED, CHAMBER, HUMIDITY, DRYING,
       HOLDER, GRAMS };

static const char *const EN[] = {
    "Today", "Tomorrow", "all day", "+%d more", "Printer", "Preparing", "Paused", "Print failed", "Print finished",
    "done at %s", "layer %d of %d", "5 hours", "Week", "resets %s", "Calendar", "Mail", "Nothing planned",
    "Claude is waiting", "Battery %d%%", "connect a charger", "No Home Assistant", "hold the button for 3 s to connect it",
    "Not updated", "No data", "tomorrow %d", "not printing", "empty", "nozzle %d°", "bed %d°", "chamber %d°",
    "humidity %d%%", "drying, %d:%02d left", "External", "%d g"};
static const char *const RU[] = {
    "Сегодня", "Завтра", "день", "ещё %d", "Принтер", "Подготовка", "Пауза", "Ошибка печати", "Печать готова",
    "готово в %s", "слой %d из %d", "5 часов", "Неделя", "сброс %s", "Календарь", "Почта", "Ничего не запланировано",
    "Claude ждёт", "Батарея %d%%", "подключи зарядку", "Нет Home Assistant", "держи кнопку 3 с, чтобы подключить",
    "Нет обновления", "Нет данных", "завтра %d", "не печатает", "пусто", "сопло %d°", "стол %d°", "камера %d°",
    "влажность %d%%", "сушка, ещё %d:%02d", "Внешняя", "%d г"};

static const char *const DAYS_EN[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
static const char *const DAYS_RU[] = {"Понедельник", "Вторник", "Среда", "Четверг", "Пятница", "Суббота", "Воскресенье"};
static const char *const SHORT_EN[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char *const SHORT_RU[] = {"Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"};
static const char *const MONTHS_EN[] = {"January", "February", "March", "April", "May", "June", "July", "August",
                                        "September", "October", "November", "December"};
static const char *const MONTHS_RU[] = {"января", "февраля", "марта", "апреля", "мая", "июня", "июля", "августа",
                                        "сентября", "октября", "ноября", "декабря"};

template <typename... Args>
static std::string format(const char *pattern, Args... args) {
    char out[96];
    snprintf(out, sizeof(out), pattern, args...);
    return out;
}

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

static int textWidth(const std::string &str, const Font &font) {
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

// Splits at a space so that the first line fits; false if one line is enough
// or there is no good place.
static bool twoLines(const std::string &str, const Font &font, int width, std::string &a, std::string &b) {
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

int Screen::text(int x, int y, const std::string &str, const Font &font, int level, bool right, int width) {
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
            if (!ink || xx < 0 || xx >= W || yy < 0 || yy >= H) continue;
            uint8_t &cell = px[(yy * W + xx) / 2];
            int shift = xx & 1 ? 4 : 0, under = cell >> shift & 15;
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

void Screen::fill(int x0, int y0, int x1, int y1, int level) {
    fillImage(px, W / 2, std::max(x0, 0), std::max(y0, 0), std::min(x1, W), std::min(y1, H), level);
}

void Screen::frameRect(int x0, int y0, int x1, int y1, int width) {
    fill(x0, y0, x1, y0 + width, BLACK);
    fill(x0, y1 - width, x1, y1, BLACK);
    fill(x0, y0, x0 + width, y1, BLACK);
    fill(x1 - width, y0, x1, y1, BLACK);
}

void Screen::bar(int x0, int y, int x1, int percent, int height) {
    frameRect(x0, y, x1 + 1, y + height, 2);
    int end = x0 + (x1 - x0) * std::min(std::max(percent, 0), 100) / 100;
    if (end > x0) fill(x0, y, end + 1, y + height, BLACK);
}

// --- words -----------------------------------------------------------------

const char *Screen::t(int id) const { return (s.options.russian ? RU : EN)[id]; }

static int hour12(Minutes at) { return (at % DAY / 60 + 11) % 12 + 1; }

static const char *half(Minutes at) { return at % DAY < DAY / 2 ? "AM" : "PM"; }

std::string Screen::clockText(Minutes at) const {
    if (s.options.hours12) return format("%d:%02d %s", hour12(at), at % 60, half(at));
    return format("%02d:%02d", at % DAY / 60, at % 60);
}

// For the narrow column of times in the calendar: 4:05p.
std::string Screen::shortClock(Minutes at) const {
    if (s.options.hours12) return format("%d:%02d%c", hour12(at), at % 60, at % DAY < DAY / 2 ? 'a' : 'p');
    return clockText(at);
}

std::string Screen::weekday(Minutes at) const {
    int day = dateOf(at).weekday;
    return (s.options.russian ? DAYS_RU : DAYS_EN)[day];
}

std::string Screen::shortWeekday(Minutes at) const {
    // Not SHORT_EN[dateOf(at).weekday] in one go: g++ 13 miscompiles that.
    int day = dateOf(at).weekday;
    return (s.options.russian ? SHORT_RU : SHORT_EN)[day];
}

std::string Screen::date(Minutes at) const {
    Date d = dateOf(at);
    return format("%d %s", d.day, (s.options.russian ? MONTHS_RU : MONTHS_EN)[d.month - 1]);
}

// A time, with the weekday if it is not today.
std::string Screen::when(Minutes at) const {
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

Clock Screen::clock(int pitch) {
    int size = pitch - pitch / 9;
    for (int c = 0; c < 25; c++) {
        for (int r = 0; r < 7; r++) {
            int x = M + c * pitch, y = M + r * pitch;
            if (dot(now, s.options.hours12, c, r)) fill(x, y, x + size, y + size, BLACK);
        }
    }
    return {M, M, pitch, s.options.hours12};
}

bool Screen::clockDots(uint8_t *image, const Clock &clock, Minutes shown, Minutes other) {
    int size = clock.pitch - clock.pitch / 9, stride = clock.width() / 2;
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

// --- blocks of the main page: only what has something to say ------------------

std::vector<Screen::Block> Screen::blocks() const {
    std::vector<Block> out;
    if (has(PAGE_CALENDAR)) out.push_back(&Screen::calendar);
    if (s.printer.status != Printer::NONE) out.push_back(&Screen::printer);
    if (s.hasLimits) out.push_back(&Screen::limits);
    return out;
}

// When an event ends: a time, or the weekday if that is more than a day later.
std::string Screen::endText(const Event &e) const {
    return e.end - e.start <= DAY ? shortClock(e.end) : shortWeekday(e.end);
}

// Rows of events from `y` down. Returns the baseline of the last row, or -1 if
// not all of them fit; then the last row says how many are left.
// A wide column has the end of an event beside its start. In a narrow one it
// takes a second line, as a long title does: with `roomy` for every event,
// without it only for the current one, to tell why that is black.
int Screen::eventRows(int y, int bottom, Span c, const Events &events, bool roomy, bool live, bool paint) {
    const int step = 40, line = 32;
    const bool wide = c.x1 - c.x0 > 400;
    const int times = !wide ? 92 : s.options.hours12 ? 190 : 172, width = c.x1 - c.x0 - times - 4;
    for (size_t i = 0; i < events.size(); i++) {
        const Event &e = *events[i];
        bool now_ = live && !e.allDay && e.start <= now && now < e.end;
        bool ends = !e.allDay && e.end > e.start;
        std::string a = e.title, b;
        bool second = (roomy || (now_ && !wide)) && (twoLines(e.title, medium26, width, a, b) || (ends && !wide));
        bool last = i + 1 == events.size();
        if (y + step + second * line + (last ? 0 : step) > bottom) {
            // One more row may still fit if it is the last.
            if (paint) text(c.x0, y + step, format(t(MORE), (int)(events.size() - i)), medium24, GRAY);
            return -1;
        }
        y += step;
        int below = y + second * line;
        if (paint) {
            int ink = now_ ? WHITE : BLACK, soft = now_ ? WHITE : GRAY;
            if (now_) fill(c.x0 - 8, y - 29, c.x1 + 1, below + 10, BLACK);
            int w = text(c.x0, y, e.allDay ? t(ALL_DAY) : shortClock(e.start), e.allDay ? medium24 : bold26, ink);
            if (ends && wide) text(c.x0 + w, y, "–" + endText(e), medium24, soft);
            if (ends && !wide && second) text(c.x0, below, endText(e), medium24, soft);
            text(c.x0 + times, y, a, medium26, ink, false, width);
            text(c.x0 + times, below, b, medium26, ink, false, width);
        }
        y = below;
    }
    return y;
}

// The more room the other blocks leave, the more of it the calendar uses.
void Screen::calendar(int y, int bottom, Span c) {
    Events days[] = {eventsOn(now), eventsOn(now + DAY)};
    const int heading = 40, day = 52;
    bool both = !days[0].empty() && !days[1].empty();

    if (!both || c.x1 - c.x0 > COLUMN) {
        int width = both ? (c.x1 - c.x0 - GAP) / 2 : c.x1 - c.x0, x = c.x0;
        for (int d = 0; d < 2; d++) {
            if (days[d].empty()) continue;
            Span part{x, x + width};
            text(x, y + heading, t(d ? TOMORROW : TODAY), medium24, GRAY);
            bool roomy = eventRows(y + heading, bottom, part, days[d], true, true, false) >= 0;
            eventRows(y + heading, bottom, part, days[d], roomy, true, true);
            x += width + GAP;
        }
        return;
    }

    // Both days in one column: second lines only if everything fits.
    int first = y + heading;
    int end = eventRows(first, bottom, c, days[0], true, true, false);
    bool roomy = end >= 0 && eventRows(end + day, bottom, c, days[1], true, true, false) >= 0;
    if (!roomy) end = eventRows(first, bottom, c, days[0], false, true, false);
    text(c.x0, first, t(TODAY), medium24, GRAY);
    eventRows(first, bottom, c, days[0], roomy, true, true);
    // Tomorrow needs room for its heading and an event, not only for "+N more".
    if (end >= 0 && end + day + 40 * std::min((int)days[1].size(), 2) <= bottom) {
        text(c.x0, end + day, t(TOMORROW), medium24, GRAY);
        eventRows(end + day, bottom, c, days[1], roomy, true, true);
    } else {
        text(c.x1, first, format(t(ALSO_TOMORROW), (int)days[1].size()), medium24, GRAY, true);
    }
}

void Screen::printer(int y, int bottom, Span c) {
    const Printer &p = s.printer;
    if (p.status == Printer::FINISHED || p.status == Printer::FAILED) {
        text(c.x0, y + 40, t(PRINTER), medium24, GRAY);
        text(c.x0, y + 80, t(p.status == Printer::FAILED ? FAILED : FINISHED), bold28);
        text(c.x0, y + 120, p.job, medium26, BLACK, false, c.x1 - c.x0);
        return;
    }
    std::string note = p.status == Printer::PAUSED ? t(PAUSED)
                     : p.doneAt == NEVER ? t(PREPARING) : format(t(DONE_AT), when(p.doneAt).c_str());
    int room = c.x1 - c.x0 - 12;
    room -= text(c.x1, y + 40, note, p.status == Printer::PAUSED ? bold24 : medium24, p.status == Printer::PAUSED ? BLACK : GRAY, true);
    // "done at Wed 10:05 PM" takes the whole line.
    if (textWidth(t(PRINTER), medium24) <= room) text(c.x0, y + 40, t(PRINTER), medium24, GRAY);
    int w = text(c.x1, y + 80, format("%d%%", p.percent), bold28, BLACK, true);
    text(c.x0, y + 80, p.job.empty() ? t(PRINTER) : p.job, medium26, BLACK, false, c.x1 - c.x0 - w - 16);
    bar(c.x0, y + 96, c.x1, p.percent);
    if (p.layer && p.layers && y + 148 <= bottom) {
        text(c.x0, y + 148, format(t(LAYER), p.layer, p.layers), medium24, GRAY);
    }
}

void Screen::limits(int y, int bottom, Span c) {
    const Limit *both[] = {&s.session, &s.week};
    bool wide = c.x1 - c.x0 > COLUMN;
    int half = (c.x1 - c.x0 - GAP) / 2;
    text(c.x0, y + 40, "Claude", medium24, GRAY);
    for (int i = 0; i < 2; i++) {
        int x0 = wide ? c.x0 + i * (half + GAP) : c.x0, x1 = wide ? x0 + half : c.x1;
        int at = y + 80 + (wide ? 0 : i * 68);
        text(x0, at, t(i ? WEEK : SESSION), medium26);
        text(x1, at, format("%d%%", both[i]->percent), bold28, BLACK, true);
        bar(x0, at + 16, x1, both[i]->percent, i && !wide ? 14 : 17);
        if (both[i]->resetsAt == NEVER) continue;
        // The 5 hours end within a day: the time alone is clear, and with a weekday it would not fit.
        Minutes reset = both[i]->resetsAt;
        std::string resets = format(t(RESETS), (i ? when(reset) : clockText(reset)).c_str());
        if (wide && at + 68 <= bottom) text(x0, at + 68, resets, medium24, GRAY, false, half);
        if (!wide && !i) text(c.x1, y + 40, resets, medium24, GRAY, true);
    }
}

// --- mail ------------------------------------------------------------------

std::vector<Screen::Mail> Screen::newMail() const {
    std::vector<Mail> out;
    for (const Mailbox &m : s.mail) {
        if (m.unread) out.push_back({m.name, m.unread < 0 ? "–" : m.unread < 1000 ? format("%d", m.unread) : "999+"});
    }
    return out;
}

// Two mailboxes under the date, and how many more have new mail.
void Screen::mailColumn(int y, Span c) {
    std::vector<Mail> boxes = newMail();
    if (boxes.empty()) return;
    text(c.x0, y, t(MAIL), medium24, GRAY);
    if (boxes.size() > 2) text(c.x1, y, format("+%d", (int)boxes.size() - 2), medium24, GRAY, true);
    for (size_t i = 0; i < boxes.size() && i < 2; i++) {
        y += 34;
        int w = text(c.x1, y, boxes[i].count, bold26, BLACK, true);
        text(c.x0, y, boxes[i].name, medium26, BLACK, false, c.x1 - c.x0 - w - 12);
    }
}

// The same in one line, against the right edge or the left one.
void Screen::mailLine(int y, Span c, bool left) {
    std::vector<Mail> boxes = newMail();
    auto width = [](const Mail &m) { return textWidth(m.name, medium26) + 8 + textWidth(m.count, bold28); };
    size_t fits = 0;
    int used = 60;                                  // for "+N"
    for (Mail &m : boxes) m.name = fit(m.name, medium26, 180);
    while (fits < boxes.size() && used + width(boxes[fits]) <= c.x1 - c.x0) used += width(boxes[fits++]) + 24;
    int x = left ? c.x0 + used - 24 - (fits < boxes.size() ? 0 : 60) : c.x1;
    if (fits < boxes.size()) x -= text(x, y, format("+%d", (int)(boxes.size() - fits)), medium26, GRAY, true) + 24;
    while (fits--) {
        text(x, y, boxes[fits].count, bold28, BLACK, true);
        x -= width(boxes[fits]);
        text(x, y, boxes[fits].name, medium26);
        x -= 24;
    }
}

// --- agenda ----------------------------------------------------------------

// What is left of a day: whole-day events first, then by time.
Screen::Events Screen::eventsOn(Minutes at) const {
    Minutes day = at / DAY * DAY;
    Events out;
    for (const Event &e : s.calendar) {
        bool shown = e.allDay ? e.start <= day && day < e.end : e.start / DAY * DAY == day && e.end > now;
        if (shown) out.push_back(&e);
    }
    std::stable_sort(out.begin(), out.end(), [](const Event *a, const Event *b) {
        return a->allDay != b->allDay ? a->allDay : a->start < b->start;
    });
    return out;
}

// --- toast and page dots ---------------------------------------------------

// What the owner should know or do. One at a time, the most urgent first.
Screen::Toast Screen::toast() const {
    if (s.waiting) {
        std::string what = s.waitingProject.empty() ? s.waitingMessage : s.waitingProject + ": " + s.waitingMessage;
        return {t(WAITING), what, s.waitingSince == NEVER ? "" : when(s.waitingSince)};
    }
    if (battery >= 0 && battery <= 20) return {format(t(BATTERY), battery), t(CHARGE), ""};
    if (!homeAssistant) return {t(NO_HA), t(CONNECT_HA), ""};
    if (!problem.empty()) return {t(NOT_UPDATED), problem, ""};
    std::string silent;
    const std::pair<bool, const char *> sources[] = {
        {s.calendarError, t(CALENDAR)}, {s.printerError, t(PRINTER)}, {s.mailError, t(MAIL)}, {s.claudeError, "Claude"}};
    for (const auto &source : sources) {
        if (source.first) silent += (silent.empty() ? "" : ", ") + std::string(source.second);
    }
    if (!silent.empty()) return {t(NO_DATA), silent, ""};
    return {};
}

void Screen::drawToast(const Toast &toast) {
    const int x0 = TOAST.x, x1 = TOAST.x + TOAST.w, y = TOAST_Y + 37;
    fill(x0, TOAST_Y, x1, TOAST_Y + TOAST_H, WHITE);
    fill(x0 + 4, TOAST_Y, x1 - 4, TOAST_Y + TOAST_H, BLACK);
    fill(x0, TOAST_Y + 4, x1, TOAST_Y + TOAST_H - 4, BLACK);
    fill(x0 + 1, TOAST_Y + 1, x1 - 1, TOAST_Y + TOAST_H - 1, BLACK);
    int x = x0 + 20, right = x1 - 20;
    x += text(x, y, toast.title, bold26, WHITE) + 16;
    if (!toast.time.empty()) right -= text(right, y, toast.time, medium26, WHITE, true) + 16;
    text(x, y, toast.text, medium26, WHITE, false, right - x);
}

void Screen::pageDots(Page current) {
    std::vector<Page> pages;
    for (int p = 0; p < PAGE_COUNT; p++) {
        if (p == current || has((Page)p)) pages.push_back((Page)p);
    }
    if (pages.size() < 2) return;
    int x = W / 2 - (pages.size() - 1) * 13;
    for (Page p : pages) {
        for (int dy = -6; dy <= 6; dy++) {
            for (int dx = -6; dx <= 6; dx++) {
                int d = dx * dx + dy * dy;
                if (d <= 32 && (p == current || d >= 14)) fill(x + dx, DOTS_Y + dy, x + dx + 1, DOTS_Y + dy + 1, BLACK);
            }
        }
        x += 26;
    }
}

// --- pages -----------------------------------------------------------------

bool Screen::has(Page page) const {
    switch (page) {
        case PAGE_CALENDAR: return !eventsOn(now).empty() || !eventsOn(now + DAY).empty();
        case PAGE_PRINTER: return s.printer.status != Printer::NONE || !s.printer.ams.empty();
        case PAGE_CLAUDE: return s.hasLimits || s.waiting;
        default: return page == PAGE_MAIN;
    }
}

Clock Screen::draw(Page page) {
    memset(px, 0xFF, FRAME_BYTES);
    pageDots(page);
    Clock none{0, 0, 0, false};
    switch (page) {
        case PAGE_CALENDAR: return calendarPage(), none;
        case PAGE_PRINTER: return printerPage(), none;
        case PAGE_CLAUDE: return claudePage(), none;
        default: return mainPage();
    }
}

// The clock is always there, the rest comes and goes.
Clock Screen::mainPage() {
    Toast note = toast();
    if (!note.title.empty()) drawToast(note);
    std::vector<Block> list = blocks();

    if (list.empty()) {
        Clock face = clock(36);
        int x = M + text(M, 346, weekday(now) + ", " + date(now), bold44);
        // Several mailboxes do not fit beside the date.
        if (s.options.hours12) text(W - M, 346, half(now), bold44, BLACK, true);
        if (newMail().size() < 2 && !s.options.hours12) mailLine(346, {x + 40, W - M}, false);
        else mailLine(406, {M, W - M}, true);
        return face;
    }

    Clock face = clock(26);
    const Span side{M + 25 * 26 + 28, W - M};
    int room = side.x1 - side.x0;
    if (s.options.hours12) room -= text(side.x1, 56, half(now), medium26, BLACK, true) + 10;
    std::string day = weekday(now);
    if (textWidth(day, bold32) > room) day = shortWeekday(now);
    text(side.x0, 56, day, bold32);
    text(side.x0, 96, date(now), medium32, BLACK, false, side.x1 - side.x0);
    mailColumn(142, side);

    const int top = 236, bottom = note.title.empty() ? 492 : TOAST_Y - 12;
    fill(M, top - 1, W - M + 1, top + 1, BLACK);
    // Three columns. With two blocks the calendar takes two of them, without
    // the calendar they get a half each.
    bool calendarFirst = has(PAGE_CALENDAR);
    int n = list.size(), x = M;
    for (int i = 0; i < n; i++) {
        int width = n == 1 ? W - 2 * M : n == 3 ? COLUMN : !calendarFirst ? (W - 2 * M - GAP) / 2 : i ? COLUMN : 2 * COLUMN + GAP;
        if (i) fill(x - GAP / 2 - 1, top + 20, x - GAP / 2 + 1, bottom, LIGHT);
        (this->*list[i])(top, bottom, {x, x + width});
        x += width + GAP;
    }
    return face;
}

// Both days side by side, with room for long titles.
void Screen::calendarPage() {
    const int middle = 16, y = 116;
    const Span columns[] = {{M, W / 2 - middle}, {W / 2 + middle, W - M}};
    for (int d = 0; d < 2; d++) {
        const Span c = columns[d];
        text(c.x0, 64, t(d ? TOMORROW : TODAY), bold44);
        text(c.x0, 100, weekday(now + d * DAY) + ", " + date(now + d * DAY), medium26, GRAY);
        fill(c.x0, y - 1, c.x1 + 1, y + 1, BLACK);
        Events events = eventsOn(now + d * DAY);
        if (events.empty()) text(c.x0, y + 44, t(NOTHING), medium26, GRAY);
        else eventRows(y + 4, 496, c, events, eventRows(y + 4, 496, c, events, true, false, false) >= 0, false, true);
    }
}

// One spool; the one in use is white on black, like the current event.
void Screen::spool(int x0, int y0, int x1, int y1, const Slot &slot) {
    const bool big = y1 - y0 >= 90;
    const int ink = slot.active ? WHITE : BLACK, paper = slot.active ? BLACK : WHITE, soft = slot.active ? WHITE : GRAY;
    const int pad = big ? 14 : 9, size = big ? 48 : 26, middle = big ? y0 + pad + size / 2 : (y0 + y1) / 2;
    if (slot.active) fill(x0, y0, x1, y1, BLACK);
    else frameRect(x0, y0, x1, y1, 2);
    if (slot.type.empty()) {
        text(x0 + pad, middle + 9, big ? t(EMPTY) : "–", medium26, soft);
        return;
    }

    int x = x0 + pad, y = middle - size / 2;
    fill(x, y, x + size, y + size, ink);
    fill(x + 2, y + 2, x + size - 2, y + size - 2, paper);
    fill(x + 4, y + 4, x + size - 4, y + size - 4, slot.shade);
    x += size + (big ? 12 : 8);
    int room = x1 - x - 8;
    std::string left = slot.remain >= 0 ? format("%d%%", slot.remain) : "";
    if (!big) {
        if (room > 120 && !left.empty()) room -= text(x1 - pad, middle + 9, left, medium24, soft, true) + 8;
        text(x, middle + 9, slot.type, bold24, ink, false, room);
        return;
    }
    text(x, y0 + pad + 21, slot.type, bold28, ink, false, room);
    text(x, y0 + pad + 48, slot.color, medium24, soft, false, room);
    if (slot.grams >= 0) text(x0 + pad, y1 - pad - 28, format(t(GRAMS), slot.grams), bold26, ink);
    if (left.empty()) return;
    y = y1 - pad - 14;
    x = x0 + pad;
    int end = x1 - pad - text(x1 - pad, y + 15, left, bold24, ink, true) - 12;
    fill(x, y, end, y + 14, ink);
    fill(x + 2, y + 2, end - 2, y + 12, paper);
    fill(x, y, x + (end - x) * std::min(slot.remain, 100) / 100, y + 14, ink);
}

// Units of any number and size: one gets big spools, more of them get a row each.
void Screen::spools(int top, int bottom) {
    const std::vector<Ams> &units = s.printer.ams;
    if (units.empty()) return;
    if (units.size() == 1 && units[0].slots.size() <= 4) {
        const Ams &unit = units[0];
        const int gap = 12, width = (W - 2 * M - 3 * gap) / 4;
        std::string air;
        if (unit.drying > 0) air = format(t(DRYING), unit.drying / 60, unit.drying % 60) + "    ";
        if (unit.humidity >= 0) air += format(t(HUMIDITY), unit.humidity) + "    ";
        if (unit.temperature >= 0) air += format("%d°", unit.temperature);
        text(M, top + 24, unit.name.empty() ? t(HOLDER) : unit.name, bold26);
        text(W - M, top + 24, air, medium24, GRAY, true);
        for (size_t i = 0; i < unit.slots.size(); i++) {
            int x = M + i * (width + gap);
            spool(x, top + 38, x + width, std::min(bottom, top + 188), unit.slots[i]);
        }
        return;
    }

    // A cabinet takes several rows. Units with one spool go last, two in a row.
    struct Row { const Ams *unit; size_t from, count; int x0, x1; };
    std::vector<Row> cells;
    std::vector<int> line;                          // of each cell
    const size_t most = 5;
    const int half = (W - 2 * M - 12) / 2;
    int lines = 0, singles = 0;
    for (const Ams &unit : units) {
        for (size_t from = 0; unit.slots.size() > 1 && from < unit.slots.size(); from += most) {
            cells.push_back({&unit, from, std::min(most, unit.slots.size() - from), M, W - M});
            line.push_back(lines++);
        }
    }
    for (const Ams &unit : units) {
        if (unit.slots.size() > 1) continue;
        int x = singles % 2 ? W - M - half : M;
        cells.push_back({&unit, 0, 1, x, x + half});
        line.push_back(lines + singles++ / 2);
    }
    lines += (singles + 1) / 2;

    // Rows get no lower than the text needs; what does not fit is left out.
    const int height = std::min(std::max((bottom - top) / lines, 40), 64), label = 220, gap = 8;
    for (size_t i = 0; i < cells.size(); i++) {
        const Row &r = cells[i];
        int y = top + line[i] * height, base = y + height / 2 + 5;
        if (y + height - gap > bottom) break;
        if (!r.from) {
            std::string humidity = r.unit->humidity >= 0 ? format("%d%%", r.unit->humidity) : "";
            int w = text(r.x0, base, r.unit->name.empty() ? t(HOLDER) : r.unit->name, bold24, BLACK, false, label - (humidity.empty() ? 12 : 72));
            text(r.x0 + w + 12, base, humidity, medium24, GRAY);
        }
        // The rows of a cabinet have cells of one width.
        int n = r.unit->slots.size() > most ? most : r.count, width = (r.x1 - r.x0 - label - (n - 1) * gap) / n;
        for (size_t k = 0; k < r.count; k++) {
            int x = r.x0 + label + k * (width + gap);
            spool(x, y, x + width, y + height - gap, r.unit->slots[r.from + k]);
        }
    }
}

void Screen::printerPage() {
    const Printer &p = s.printer;
    std::string heat;
    const std::pair<int, int> parts[] = {{NOZZLE, p.nozzle}, {BED, p.bed}, {CHAMBER, p.chamber}};
    for (const auto &part : parts) {
        if (part.second >= 0) heat += (heat.empty() ? "" : "    ") + format(t(part.first), part.second);
    }
    fill(M, 99, W - M + 1, 101, BLACK);

    if (p.status != Printer::PRINTING && p.status != Printer::PAUSED) {
        bool idle = p.status == Printer::NONE;
        const char *status = t(idle ? NOT_PRINTING : p.status == Printer::FAILED ? FAILED : FINISHED);
        int w = text(W - M, 76, status, idle ? medium32 : bold32, idle ? GRAY : BLACK, true);
        text(M, 76, idle || p.job.empty() ? t(PRINTER) : p.job, bold44, BLACK, false, W - 2 * M - w - 24);
        text(M, 148, heat, medium26, GRAY);
        spools(190, 496);
        return;
    }
    text(M, 76, p.job.empty() ? t(PRINTER) : p.job, bold44, BLACK, false, W - 2 * M);
    std::string note = p.status == Printer::PAUSED ? t(PAUSED)
                     : p.doneAt == NEVER ? t(PREPARING) : format(t(DONE_AT), when(p.doneAt).c_str());
    text(M, 212, format("%d%%", p.percent), bold120);
    text(W - M, 158, note, bold44, BLACK, true);
    if (p.layer && p.layers) text(W - M, 208, format(t(LAYER), p.layer, p.layers), medium26, GRAY, true);
    bar(M, 234, W - M, p.percent, 26);
    text(M, 294, heat, medium26, GRAY);
    spools(p.ams.size() == 1 ? 318 : 312, 500);
}

void Screen::claudePage() {
    text(M, 76, "Claude", bold44);
    fill(M, 99, W - M + 1, 101, BLACK);
    if (s.hasLimits) {
        const Limit *both[] = {&s.session, &s.week};
        for (int i = 0; i < 2; i++) {
            int y = 160 + i * 140;
            text(M, y, t(i ? WEEK : SESSION), bold32);
            text(W - M, y, format("%d%%", both[i]->percent), bold44, BLACK, true);
            bar(M, y + 18, W - M, both[i]->percent, 32);
            if (both[i]->resetsAt != NEVER) {
                text(M, y + 84, format(t(RESETS), when(both[i]->resetsAt).c_str()), medium26, GRAY);
            }
        }
    }
    if (s.waiting) drawToast(toast());
}

void Screen::drawSetup(const std::string &network, const std::string &password, const std::string &address,
                       int qrSize, const std::function<bool(int x, int y)> &qr) {
    memset(px, 0xFF, FRAME_BYTES);
    // Whole pixels per module, and the white border of 4 modules that scanners need.
    const int side = 420, module = side / (qrSize + 4), size = module * qrSize;
    const int left = W - 60 - size, top = (H - size) / 2;
    for (int y = 0; y < qrSize; y++) {
        for (int x = 0; x < qrSize; x++) {
            if (qr(x, y)) fill(left + x * module, top + y * module, left + (x + 1) * module, top + (y + 1) * module, BLACK);
        }
    }
    text(M, 100, "Setup", bold44);
    text(M, 176, "1. Scan the code with a phone", medium26);
    text(M, 212, "and join the network", medium26);
    text(M, 268, "2. The settings page opens", medium26);
    text(M, 304, "by itself", medium26);

    text(M, 386, "By hand", medium24, GRAY);
    const std::string lines[][2] = {{"Wi-Fi", network}, {"Password", password}, {"Page", address}};
    for (int i = 0; i < 3; i++) {
        text(M, 424 + i * 38, lines[i][0], medium26);
        text(M + 136, 424 + i * 38, lines[i][1], bold26);
    }
}
