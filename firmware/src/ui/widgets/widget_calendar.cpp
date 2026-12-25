#include "ui/widgets/widget.h"

#include <algorithm>

static const Text TODAY = {"Today", "Сегодня"};
static const Text TOMORROW = {"Tomorrow", "Завтра"};
static const Text ALL_DAY = {"all day", "день"};
static const Text CALENDAR = {"Calendar", "Календарь"};
static const Text NOTHING = {"Nothing planned", "Ничего не запланировано"};
static const Text ALSO_TOMORROW = {"tomorrow %d", "завтра %d"};

using Events = std::vector<const Event *>;

// What is left of a day: whole-day events first, then by time.
static Events eventsOn(const View &v, Minutes at) {
    Minutes day = at / DAY * DAY;
    Events out;
    for (const Event &e : v.s.calendar) {
        bool shown = e.allDay ? e.start <= day && day < e.end : e.start / DAY * DAY == day && e.end > v.now;
        if (shown) out.push_back(&e);
    }
    std::stable_sort(out.begin(), out.end(), [](const Event *a, const Event *b) {
        return a->allDay != b->allDay ? a->allDay : a->start < b->start;
    });
    return out;
}

// When an event ends: a time, or the weekday if that is more than a day later.
static std::string endText(const View &v, const Event &e) {
    return e.end - e.start <= DAY ? v.shortClock(e.end) : v.shortWeekday(e.end);
}

// Rows of events from `y` down. Returns the baseline of the last row, or -1 if
// not all of them fit; then the last row says how many are left.
// A wide column has the end of an event beside its start. In a narrow one it
// takes a second line, as a long title does: with `roomy` for every event,
// without it only for the current one, to tell why that is black.
static int eventRows(View &v, int y, int bottom, Span c, const Events &events, bool roomy, bool live, bool paint) {
    const int step = 40, line = 32;
    const bool wide = c.x1 - c.x0 > 400;
    const int times = !wide ? 92 : v.options.hours12 ? 190 : 172, width = c.x1 - c.x0 - times - 4;
    for (size_t i = 0; i < events.size(); i++) {
        const Event &e = *events[i];
        bool now_ = live && !e.allDay && e.start <= v.now && v.now < e.end;
        bool ends = !e.allDay && e.end > e.start;
        std::string a = e.title, b;
        bool second = (roomy || (now_ && !wide)) && (twoLines(e.title, medium26, width, a, b) || (ends && !wide));
        bool last = i + 1 == events.size();
        if (y + step + second * line + (last ? 0 : step) > bottom) {
            // One more row may still fit if it is the last.
            if (paint) v.text(c.x0, y + step, format(v.t(MORE), (int)(events.size() - i)), medium24, GRAY);
            return -1;
        }
        y += step;
        int below = y + second * line;
        if (paint) {
            int ink = now_ ? WHITE : BLACK, soft = now_ ? WHITE : GRAY;
            if (now_) v.fill(c.x0 - 8, y - 29, c.x1 + 1, below + 10, BLACK);
            int w = v.text(c.x0, y, e.allDay ? v.t(ALL_DAY) : v.shortClock(e.start), e.allDay ? medium24 : bold26, ink);
            if (ends && wide) v.text(c.x0 + w, y, "–" + endText(v, e), medium24, soft);
            if (ends && !wide && second) v.text(c.x0, below, endText(v, e), medium24, soft);
            v.text(c.x0 + times, y, a, medium26, ink, false, width);
            v.text(c.x0 + times, below, b, medium26, ink, false, width);
        }
        y = below;
    }
    return y;
}

// The next events, today's or else tomorrow's, a line for each.
static void small(View &v, int y, int bottom, Span c, const Events (&days)[2]) {
    const bool today = !days[0].empty();
    const Events &events = days[!today];
    if (events.empty()) return;
    auto title = [&](int base, const Event &e, int x, int ink) {
        const int times = v.text(x, base, e.allDay ? v.t(ALL_DAY) : v.shortClock(e.start), e.allDay ? medium24 : bold26, ink);
        const int from = x == c.x0 ? std::max(times + 12, 92) : times + 12;
        v.text(x + from, base, e.title, medium26, ink, false, c.x1 - x - from);
    };
    if (bottom - y < ONE_LINE) {
        v.icon(c.x0, y + 19, today ? ICON_TODAY : ICON_TOMORROW, 2);
        return title(y + 40, *events[0], c.x0 + 34, BLACK);
    }
    const size_t rows = 2;
    std::string note;
    if (events.size() > rows) note = format(v.t(MORE), static_cast<int>(events.size() - rows));
    else if (today && !days[1].empty()) note = format(v.t(ALSO_TOMORROW), static_cast<int>(days[1].size()));
    v.heading(y + 40, c, today ? ICON_TODAY : ICON_TOMORROW, v.t(today ? TODAY : TOMORROW), note);
    for (size_t i = 0; i < rows && i < events.size(); i++) {
        const Event &e = *events[i];
        const int base = y + 80 + 40 * static_cast<int>(i);
        const bool now = today && !e.allDay && e.start <= v.now && v.now < e.end;
        if (now) v.fill(c.x0 - 8, base - 29, c.x1 + 1, base + 10, BLACK);
        title(base, e, c.x0, now ? WHITE : BLACK);
    }
}

// The more room the other blocks leave, the more of it the calendar uses.
static void block(View &v, int y, int bottom, Span c) {
    Events days[] = {eventsOn(v, v.now), eventsOn(v, v.now + DAY)};
    if (bottom - y <= HALF) return small(v, y, bottom, c, days);
    const int head = 40, day = 52;
    bool both = !days[0].empty() && !days[1].empty();

    if (!both || c.x1 - c.x0 > COLUMN) {
        int width = both ? (c.x1 - c.x0 - GAP) / 2 : c.x1 - c.x0, x = c.x0;
        for (int d = 0; d < 2; d++) {
            if (days[d].empty()) continue;
            Span part{x, x + width};
            v.heading(y + head, part, d ? ICON_TOMORROW : ICON_TODAY, v.t(d ? TOMORROW : TODAY));
            bool roomy = eventRows(v, y + head, bottom, part, days[d], true, true, false) >= 0;
            eventRows(v, y + head, bottom, part, days[d], roomy, true, true);
            x += width + GAP;
        }
        return;
    }

    // Both days in one column: second lines only if everything fits.
    int first = y + head;
    int end = eventRows(v, first, bottom, c, days[0], true, true, false);
    bool roomy = end >= 0 && eventRows(v, end + day, bottom, c, days[1], true, true, false) >= 0;
    if (!roomy) end = eventRows(v, first, bottom, c, days[0], false, true, false);
    // Tomorrow needs room for its heading and an event, not only for "+N more".
    bool fits = end >= 0 && end + day + 40 * std::min((int)days[1].size(), 2) <= bottom;
    v.heading(first, c, ICON_TODAY, v.t(TODAY), fits ? "" : format(v.t(ALSO_TOMORROW), (int)days[1].size()));
    eventRows(v, first, bottom, c, days[0], roomy, true, true);
    if (!fits) return;
    v.heading(end + day, c, ICON_TOMORROW, v.t(TOMORROW));
    eventRows(v, end + day, bottom, c, days[1], roomy, true, true);
}

// Both days side by side, with room for long titles.
static void page(View &v) {
    const int middle = 16, y = 140;
    v.title(ICON_TODAY, v.t(CALENDAR), v.weekday(v.now) + ", " + v.date(v.now));
    v.fill(W / 2 - 1, 120, W / 2 + 1, 492, LIGHT);
    const Span columns[] = {{M, W / 2 - middle}, {W / 2 + middle, W - M}};
    for (int d = 0; d < 2; d++) {
        const Span c = columns[d];
        v.heading(y, c, d ? ICON_TOMORROW : ICON_TODAY, v.t(d ? TOMORROW : TODAY));
        Events events = eventsOn(v, v.now + d * DAY);
        if (events.empty()) v.text(c.x0, y + 44, v.t(NOTHING), medium26, GRAY);
        else eventRows(v, y + 4, 496, c, events, eventRows(v, y + 4, 496, c, events, true, !d, false) >= 0, !d, true);
    }
}

static bool there(const View &v) { return !eventsOn(v, v.now).empty() || !eventsOn(v, v.now + DAY).empty(); }

const Widget CALENDAR_WIDGET = {
    .key = "calendar",
    .name = CALENDAR,
    .place = Widget::WIDE,
    .on = &Options::calendar,
    .hasBlock = there,
    .block = block,
    .spreads = [](const View &) { return true; },
    .corner = nullptr,
    .hasPage = there,
    .page = page,
    .silent = &State::calendarError,
    .problems = nullptr,
    .tell = nullptr,
};
