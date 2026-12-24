#include "screen.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>

static constexpr int M = 28;                        // margin, leaves room for the bezel
static constexpr int LEFT0 = M, LEFT1 = 484;        // clock, printer, Claude
static constexpr int RIGHT0 = 528, RIGHT1 = W - M;  // agenda
static constexpr int BAND_H = 92;                   // "Claude is waiting" strip
static constexpr int BLACK = 0, GRAY = 4, LIGHT = 11, WHITE = 15;

enum { TODAY, TOMORROW, ALL_DAY, MORE, PRINTER, PREPARING, PAUSED, FAILED, FINISHED, DONE_AT, LAYER, SESSION, WEEK,
       RESETS, NO_DATA, SINCE, WAITING, BATTERY, NIGHT, OFFLINE, NOTHING };

static const char *const EN[] = {
    "Today", "Tomorrow", "all day", "+%d more", "Printer", "Preparing", "Paused", "Print failed", "Print finished",
    "done at %s", "layer %d of %d", "Claude 5h", "Week", "resets %s", "No data", "since %s",
    "Claude is waiting for you", "Battery %d%%", "Back at %s", "offline", "Nothing planned"};
static const char *const RU[] = {
    "Сегодня", "Завтра", "день", "ещё %d", "Принтер", "Подготовка", "Пауза", "Ошибка печати", "Печать готова",
    "готово в %s", "слой %d из %d", "Claude 5ч", "Неделя", "сброс %s", "Нет данных", "с %s",
    "Claude ждёт тебя", "Батарея %d%%", "Вернусь в %s", "нет связи", "Ничего не запланировано"};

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

void Screen::rule(int y, Span span) { fill(span.x0, y - 1, span.x1 + 1, y + 1, LIGHT); }

void Screen::bar(int x0, int y, int x1, int percent, int height) {
    frameRect(x0, y, x1 + 1, y + height, 2);
    int end = x0 + (x1 - x0) * std::min(std::max(percent, 0), 100) / 100;
    if (end > x0) fill(x0, y, end + 1, y + height, BLACK);
}

// --- words -----------------------------------------------------------------

const char *Screen::t(int id) const { return (s.russian ? RU : EN)[id]; }

std::string Screen::clockText(Minutes at) const { return format("%02d:%02d", at % DAY / 60, at % 60); }

std::string Screen::date(Minutes day, bool shortDay) const {
    Date d = dateOf(day);
    const char *const *names = s.russian ? (shortDay ? SHORT_RU : DAYS_RU) : (shortDay ? SHORT_EN : DAYS_EN);
    return format("%s, %d %s", names[d.weekday], d.day, (s.russian ? MONTHS_RU : MONTHS_EN)[d.month - 1]);
}

// A time, with the weekday if it is not today.
std::string Screen::when(Minutes at) const {
    if (at / DAY == now / DAY) return clockText(at);
    // Not SHORT_EN[dateOf(at).weekday] in one go: g++ 13 miscompiles that.
    int weekday = dateOf(at).weekday;
    return std::string((s.russian ? SHORT_RU : SHORT_EN)[weekday]) + " " + clockText(at);
}

// --- clock -----------------------------------------------------------------

// 5x7 dots, a row per number, the left dot in the highest bit.
static const uint8_t DIGITS[10][7] = {
    {14, 17, 17, 17, 17, 17, 14}, {4, 12, 4, 4, 4, 4, 14},     {14, 17, 1, 6, 8, 16, 31},  {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},     {31, 16, 30, 1, 1, 17, 14},  {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
    {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
};

static bool dot(Minutes at, int column, int row) {
    if (column == 12) return row == 2 || row == 4;                  // the colon
    int place = column < 12 ? column / 6 : 2 + (column - 14) / 6;
    int x = column < 12 ? column % 6 : (column - 14) % 6;
    if (column == 13 || x == 5) return false;
    int hour = at % DAY / 60, minute = at % 60;
    int digit = place == 0 ? hour / 10 : place == 1 ? hour % 10 : place == 2 ? minute / 10 : minute % 10;
    return DIGITS[digit][row] >> (4 - x) & 1;
}

Clock Screen::clock(int pitch) {
    int size = pitch - pitch / 9;
    for (int c = 0; c < 25; c++) {
        for (int r = 0; r < 7; r++) {
            int x = M + c * pitch, y = M + r * pitch;
            if (dot(now, c, r)) fill(x, y, x + size, y + size, BLACK);
        }
    }
    return {M, M, pitch};
}

bool Screen::clockDots(uint8_t *image, const Clock &clock, Minutes shown, Minutes other) {
    int size = clock.pitch - clock.pitch / 9, stride = clock.width() / 2;
    memset(image, 0xFF, stride * clock.height());
    bool any = false;
    for (int c = 0; c < 25; c++) {
        for (int r = 0; r < 7; r++) {
            if (!dot(shown, c, r) || dot(other, c, r)) continue;
            int x = c * clock.pitch, y = r * clock.pitch;
            fillImage(image, stride, x, y, x + size, y + size, BLACK);
            any = true;
        }
    }
    return any;
}

// --- blocks ----------------------------------------------------------------

int Screen::lowBattery(int right, int y) {
    return battery < 0 || battery > 20 ? 0 : text(right, y, format(t(BATTERY), battery), bold24, BLACK, true);
}

// "offline" and "Battery 15%" side by side; returns the space taken.
int Screen::status(int right, int y) {
    int w = lowBattery(right, y);
    if (offline) w += (w ? 24 : 0) + text(right - (w ? w + 24 : 0), y, t(OFFLINE), bold24, BLACK, true);
    return w;
}

std::vector<Screen::Block> Screen::blocks() const {
    std::vector<Block> out;
    if (s.printerError) out.push_back({4, &Screen::printerNoData});
    else if (s.printer.status == Printer::PRINTING || s.printer.status == Printer::PAUSED) out.push_back({62, &Screen::printing});
    else if (s.printer.status != Printer::NONE) out.push_back({40, &Screen::printEnded});
    if (s.claudeError) out.push_back({4, &Screen::claudeNoData});
    else if (s.hasLimits) out.push_back({62, &Screen::limits});
    return out;
}

void Screen::noData(int y, Span span, const char *name) {
    text(span.x0, y, name, bold28);
    text(span.x1, y, t(NO_DATA), medium26, GRAY, true);
}

void Screen::printerNoData(int y, Span span) { noData(y, span, t(PRINTER)); }
void Screen::claudeNoData(int y, Span span) { noData(y, span, "Claude"); }

void Screen::printing(int y, Span span) {
    const Printer &p = s.printer;
    int w = text(span.x1, y, format("%d%%", p.percent), bold30, BLACK, true);
    text(span.x0, y, p.job.empty() ? t(PRINTER) : p.job, bold28, BLACK, false, span.x1 - span.x0 - w - 16);
    bar(span.x0, y + 14, span.x1, p.percent);
    if (p.status == Printer::PAUSED) text(span.x0, y + 62, t(PAUSED), bold24);
    else text(span.x0, y + 62, p.doneAt == NEVER ? t(PREPARING) : format(t(DONE_AT), when(p.doneAt).c_str()), medium24);
    if (p.layer && p.layers) text(span.x1, y + 62, format(t(LAYER), p.layer, p.layers), medium24, GRAY, true);
}

void Screen::printEnded(int y, Span span) {
    text(span.x0, y, t(PRINTER), bold28);
    text(span.x1, y, t(s.printer.status == Printer::FAILED ? FAILED : FINISHED), bold26, BLACK, true);
    text(span.x0, y + 40, s.printer.job, medium24, GRAY, false, span.x1 - span.x0);
}

void Screen::limits(int y, Span span) {
    const int gap = 24, half = (span.x1 - span.x0 - gap) / 2;
    const Limit *both[] = {&s.session, &s.week};
    for (int i = 0; i < 2; i++) {
        int x = span.x0 + i * (half + gap);
        text(x, y, t(i ? WEEK : SESSION), bold26);
        text(x + half, y, format("%d%%", both[i]->percent), bold26, BLACK, true);
        bar(x, y + 14, x + half, both[i]->percent);
        if (both[i]->resetsAt != NEVER) {
            text(x, y + 62, format(t(RESETS), when(both[i]->resetsAt).c_str()), medium24, GRAY, false, half);
        }
    }
}

// Black strip along the bottom, only while Claude needs an answer.
void Screen::attention() {
    int top = H - BAND_H;
    fill(0, top, W, H, BLACK);
    text(M, top + 40, t(WAITING), bold30, WHITE);
    if (s.waitingSince != NEVER) {
        text(W - M, top + 40, format(t(SINCE), when(s.waitingSince).c_str()), medium26, WHITE, true);
    }
    std::string line = s.waitingProject.empty() ? s.waitingMessage : s.waitingProject + ": " + s.waitingMessage;
    text(M, top + 74, line, medium24, WHITE, false, W - 2 * M);
}

int Screen::mailWidth(const Mail &box) const { return textWidth(box.name, medium26) + 8 + textWidth(box.count, bold28); }

// Mailboxes with new mail, wrapped to at most `limit` lines.
Screen::MailLines Screen::mailLines(int width, size_t limit) const {
    if (s.mailError) return {{{"", "–"}}};
    std::vector<Mail> boxes;
    for (const Mailbox &m : s.mail) {
        if (!m.unread) continue;
        boxes.push_back({fit(m.name, medium26, 180), m.unread < 0 ? "–" : m.unread < 1000 ? format("%d", m.unread) : "999+"});
    }
    MailLines lines;
    int x = width;
    for (size_t n = 0; n < boxes.size(); n++) {
        int w = mailWidth(boxes[n]);
        if (x + w > width) {
            if (lines.size() == limit) {
                // The rest becomes "+N"; if even that does not fit, it takes
                // the place of the last mailbox shown.
                if (x + 40 > width) {
                    lines.back().pop_back();
                    n--;
                }
                lines.back().push_back({format("+%d", (int)(boxes.size() - n)), ""});
                break;
            }
            lines.emplace_back();
            x = 46;
        }
        lines.back().push_back(boxes[n]);
        x += w + 24;
    }
    return lines;
}

void Screen::mail(int x, int y, const MailLines &lines) {
    frameRect(x, y - 22, x + 33, y + 1, 3);
    for (int i = 0; i <= 15; i++) {                 // the flap of the envelope
        int fy = y - 21 + i * 12 / 15;
        fill(x + 1 + i, fy, x + 3 + i, fy + 3, BLACK);
        fill(x + 30 - i, fy, x + 32 - i, fy + 3, BLACK);
    }
    for (const auto &line : lines) {
        int at = x + 46;
        for (const Mail &box : line) {
            int w = box.name.empty() ? 0 : text(at, y, box.name, medium26) + 8;
            text(at + w, y, box.count, bold28);
            at += mailWidth(box) + 24;
        }
        y += 38;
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

void Screen::agenda(int bottom) {
    const int x0 = RIGHT0, x1 = RIGHT1, step = 40, column = 96;
    int y = M + 24;
    if (s.calendarError) {
        text(x0, y, t(TODAY), bold28);
        text(x0, y + 44, t(NO_DATA), medium26, GRAY);
        return;
    }
    Events days[] = {eventsOn(now), eventsOn(now + DAY)};
    int today = days[0].size(), tomorrow = days[1].size();
    // Rows that fit under the headings; tomorrow always keeps two of them.
    int rows = (bottom - y - 12 - (today && tomorrow ? 60 : 0)) / step;
    int first = std::min(today, rows - std::min(tomorrow, 2));
    int spare = rows - today - tomorrow;            // lines nobody needs let long titles wrap
    for (int d = 0; d < 2; d++) {
        const Events &events = days[d];
        if (events.empty()) continue;
        int count = events.size(), room = d ? rows - first : first;
        text(x0, y, t(d ? TOMORROW : TODAY), bold28);
        y += 12;
        fill(x0, y - 1, x1 + 1, y + 1, BLACK);
        int shown = count <= room ? count : room - 1;
        for (int i = 0; i < shown; i++) {
            const Event &e = *events[i];
            y += step;
            std::string a = e.title, b;
            bool wrapped = spare > 0 && twoLines(e.title, medium26, x1 - x0 - column - 8, a, b);
            spare -= wrapped;
            bool live = !e.allDay && e.start <= now && now < e.end;
            if (live) fill(x0, y - 31, x1 + 1, y + 7 + (wrapped ? 32 : 0), BLACK);
            int ink = live ? WHITE : BLACK;
            text(x0 + (live ? 8 : 0), y - 3, e.allDay ? t(ALL_DAY) : clockText(e.start), e.allDay ? medium24 : bold26, ink);
            text(x0 + column, y - 3, a, medium26, ink, false, x1 - x0 - column - 8);
            if (wrapped) {
                y += 32;
                text(x0 + column, y - 3, b, medium26, ink, false, x1 - x0 - column - 8);
            }
        }
        if (shown < count) {
            y += step;
            text(x0, y - 3, format(t(MORE), count - shown), medium26, GRAY);
        }
        y += 50;
    }
}

// Large rows across the whole screen, for the night page.
void Screen::eventList(int y, int bottom, const Events &events) {
    const int step = 54;
    int room = (bottom - y) / step, count = events.size();
    int shown = count <= room ? count : room - 1;
    for (int i = 0; i < shown; i++) {
        const Event &e = *events[i];
        y += step;
        text(M, y, e.allDay ? t(ALL_DAY) : clockText(e.start), e.allDay ? medium32 : bold32);
        text(M + 136, y, e.title, medium32, BLACK, false, W - 2 * M - 136);
    }
    if (shown < count) text(M, y + step, format(t(MORE), count - shown), medium32, GRAY);
}

// --- pages -----------------------------------------------------------------

bool Screen::has(Page page) const {
    switch (page) {
        case PAGE_CALENDAR: return !eventsOn(now).empty() || !eventsOn(now + DAY).empty();
        case PAGE_PRINTER: return s.printer.status != Printer::NONE;
        case PAGE_CLAUDE: return s.hasLimits || s.waiting;
        default: return page == PAGE_MAIN;
    }
}

Clock Screen::draw(Page page) {
    memset(px, 0xFF, FRAME_BYTES);
    Clock none{0, 0, 0};
    switch (page) {
        case PAGE_CALENDAR: return calendarPage(), none;
        case PAGE_PRINTER: return printerPage(), none;
        case PAGE_CLAUDE: return claudePage(), none;
        default: break;
    }
    if (s.isNight(now)) return nightPage(), none;
    return mainPage();
}

Clock Screen::mainPage() {
    bool agendaShown = s.calendarError || has(PAGE_CALENDAR);
    Clock clock = agendaShown ? twoColumns() : wide();
    if (s.waiting) attention();
    return clock;
}

// Clock and blocks on the left, agenda and mail on the right.
Clock Screen::twoColumns() {
    const Span left{LEFT0, LEFT1}, right{RIGHT0, RIGHT1};
    int bottom = s.waiting ? H - BAND_H - 8 : H - M;
    Clock face = clock((LEFT1 - LEFT0) / 25);

    // What the blocks do not use goes into the gaps, up to a limit.
    std::vector<Block> list = blocks();
    int used = 200;
    for (const Block &b : list) used += 57 + b.height;
    int gap = std::min(20, (bottom - used) / (1 + 2 * (int)list.size()));
    int y = 200 + gap;
    int offlineWidth = offline ? text(LEFT1, y, t(OFFLINE), bold24, BLACK, true) + 16 : 0;
    bool tight = textWidth(date(now), bold30) > LEFT1 - LEFT0 - offlineWidth;
    text(LEFT0, y, date(now, tight), bold30);
    for (const Block &b : list) {
        y += 20 + gap;
        rule(y, left);
        y += 37 + gap;
        (this->*b.draw)(y, left);
        y += b.height;
    }

    MailLines lines = mailLines(RIGHT1 - RIGHT0, 2);
    if (!lines.empty()) {
        int top = bottom - 6 - 38 * ((int)lines.size() - 1);
        mail(RIGHT0, top, lines);
        rule(top - 38, right);
        bottom = top - 44;
    }
    agenda(bottom - 2);
    lowBattery(RIGHT1, M + 24);
    return face;
}

// No agenda: a clock across the screen, blocks side by side below.
Clock Screen::wide() {
    const Span span{M, W - M};
    std::vector<Block> list = blocks();
    Clock face = clock(s.waiting && !list.empty() ? 28 : 36);
    int y = M + face.height() + 58;
    int x = M + text(M, y, date(now), bold30) + 40;
    int right = span.x1 - status(span.x1, y);
    MailLines lines = mailLines(right - 32 - x, 1);
    if (!lines.empty()) mail(x, y, lines);
    if (list.empty()) return face;
    y += 24;
    rule(y, span);
    y += 44;
    const int gap = 32, n = list.size(), width = (span.x1 - span.x0 - gap * (n - 1)) / n;
    for (int i = 0; i < n; i++) {
        int x0 = span.x0 + i * (width + gap);
        (this->*list[i].draw)(y, {x0, x0 + width});
    }
    return face;
}

// Stays all night: no clock, it would freeze.
void Screen::nightPage() {
    // After midnight the day ahead is already today.
    Minutes ahead = now % DAY < 12 * 60 ? now : now + DAY;
    text(M, 76, date(ahead), bold44);
    text(W - M, 76, format(t(NIGHT), clockText(s.nightEnd).c_str()), medium26, GRAY, true);
    fill(M, 99, W - M + 1, 101, BLACK);
    eventList(100, H - M, eventsOn(ahead));
}

// Both days side by side, with room for long titles.
void Screen::calendarPage() {
    const int step = 42, line = 32, column = 92, bottom = H - M;
    const Span columns[] = {{LEFT0, LEFT1 - 8}, {RIGHT0 - 24, RIGHT1}};
    for (int d = 0; d < 2; d++) {
        const Span c = columns[d];
        int width = c.x1 - c.x0 - column, y = 116;
        text(c.x0, 64, t(d ? TOMORROW : TODAY), bold44);
        text(c.x0, 100, date(now + d * DAY), medium26, GRAY);
        fill(c.x0, y - 1, c.x1 + 1, y + 1, BLACK);
        Events events = eventsOn(now + d * DAY);
        if (events.empty()) text(c.x0, y + step, t(NOTHING), medium26, GRAY);
        for (size_t i = 0; i < events.size(); i++) {
            const Event &e = *events[i];
            std::string a = e.title, b;
            bool wrapped = twoLines(e.title, medium26, width, a, b);
            bool last = i + 1 == events.size();
            // Every row but the last must leave a line for "+N more".
            if (y + step + wrapped * line + (last ? 0 : step) > bottom) {
                text(c.x0, y + step, format(t(MORE), (int)(events.size() - i)), medium26, GRAY);
                break;
            }
            y += step;
            text(c.x0, y, e.allDay ? t(ALL_DAY) : clockText(e.start), e.allDay ? medium24 : bold26);
            text(c.x0 + column, y, a, medium26, BLACK, false, width);
            if (wrapped) text(c.x0 + column, y += line, b, medium26, BLACK, false, width);
        }
    }
}

void Screen::printerPage() {
    const Printer &p = s.printer;
    bool ended = p.status == Printer::FINISHED || p.status == Printer::FAILED;
    text(M, 76, p.job.empty() ? t(PRINTER) : p.job, bold44, BLACK, false, W - 2 * M);
    fill(M, 99, W - M + 1, 101, BLACK);
    if (ended) {
        text(M, 180, t(p.status == Printer::FAILED ? FAILED : FINISHED), bold44);
        return;
    }
    text(M, 260, format("%d%%", p.percent), bold120);
    std::string note = p.status == Printer::PAUSED ? t(PAUSED)
                     : p.doneAt == NEVER ? t(PREPARING) : format(t(DONE_AT), when(p.doneAt).c_str());
    text(W - M, 260, note, bold44, BLACK, true);
    bar(M, 310, W - M, p.percent, 48);
    if (p.layer && p.layers) text(M, 420, format(t(LAYER), p.layer, p.layers), medium32, GRAY);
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
    if (s.waiting) attention();
}
