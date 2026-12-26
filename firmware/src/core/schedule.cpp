#include "core/schedule.h"

#include <algorithm>

static Minutes nightEnds(const State &s, Minutes now) {
    Minutes end = now / DAY * DAY + s.options.nightEnd;
    return end > now ? end : end + DAY;
}

// After a failure soon again, then less and less often.
static int pauseAfter(int failures) { return failures == 1 ? 2 : failures < 8 ? 10 : 60; }

void Feed::asked(Minutes now, bool ok) {
    askedAt = now;
    failures = ok ? 0 : failures + 1;
    if (ok) problem[0] = 0;
}

Minutes Feed::next(int interval) const {
    return askedAt == NEVER ? 0 : askedAt + (failures ? pauseAfter(failures) : interval);
}

bool Feed::due(Minutes now, int interval, int every) const {
    const int early = std::min(every, failures ? pauseAfter(failures) : every) / 2;
    return askedAt == NEVER || askedAt > now || next(interval) <= now + early;
}

bool Schedule::fetchDue(Minutes now) {
    if (page != PAGE_MAIN && now >= pageUntil) page = PAGE_MAIN;
    if (page != PAGE_MAIN) return false;            // do not disturb who is reading
    return now >= fetchAt || fetchAt > now + 2 * DAY;   // the latter if the clock was wrong
}

void Schedule::fetched(const State &s, Minutes now, Minutes next) {
    fetchAt = std::max(next, now + 1);
    // At night the radio is off, but the clock goes on.
    if (s.options.isNight(fetchAt)) fetchAt = nightEnds(s, fetchAt);
}

// The next page that has something to show; with none, asks for fresh data.
void Schedule::turnPage(const Screen &screen, Minutes now, int step) {
    const std::vector<Page> order = screen.order();
    size_t at = std::find(order.begin(), order.end(), page) - order.begin();
    do at = (at + order.size() + step) % order.size();
    while (!screen.has(order[at]));
    const Page next = order[at];
    if (next == page) {
        fetchAt = now;
        drawnAt = NEVER;                            // the blink shows that the press was noticed
    }
    page = next;
    pageUntil = now + PAGE_MINUTES;
}

Schedule::Draw Schedule::toDraw(const State &s, Minutes now) const {
    if (drawnAt == NEVER || page != drawnPage || drawnAt > now) return ALL;
    if (page != PAGE_MAIN) return NOTHING;
    // Even without new data: events end, and a full redraw
    // cleans up what the partial ones leave behind. It blinks, so rarely at night.
    int every = s.options.isNight(now) ? 60 : s.options.refreshMinutes;
    // The date changes at midnight, and AM to PM at noon.
    int day = s.options.hours12 ? DAY / 2 : DAY;
    if (now - drawnAt >= every || now / day != drawnAt / day) return ALL;
    return now != clockAt ? CLOCK : NOTHING;
}

void Schedule::drawn(Minutes now, const Clock &shown) {
    drawnAt = clockAt = now;
    clock = shown;
    drawnPage = page;
}

Minutes Schedule::wakeAt(Minutes now) const {
    return page != PAGE_MAIN && pageUntil > now ? pageUntil : now + 1;
}
