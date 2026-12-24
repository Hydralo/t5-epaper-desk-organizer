#include "schedule.h"

static constexpr int PAGE_MINUTES = 3;

static Minutes nightEnds(const State &s, Minutes now) {
    Minutes end = now / DAY * DAY + s.nightEnd;
    return end > now ? end : end + DAY;
}

bool Schedule::fetchDue(const State &s, Minutes now) {
    if (page != PAGE_MAIN && now >= pageUntil) page = PAGE_MAIN;
    if (page != PAGE_MAIN) return false;            // do not disturb who is reading
    if (s.isNight(now) && !drawnNight) return true; // the night page stays for hours: draw it from fresh data
    return now >= fetchAt || fetchAt > now + DAY;   // the latter if the clock was wrong
}

void Schedule::fetched(const State &s, Minutes now, bool ok) {
    failures = ok ? 0 : failures + 1;
    if (s.isNight(now)) fetchAt = nightEnds(s, now);
    else fetchAt = now + (ok ? s.refreshMinutes : failures == 1 ? 2 : failures < 8 ? 10 : 60);
}

// The next page that has something to show; with none, asks for fresh data.
void Schedule::turnPage(const Screen &screen, Minutes now) {
    Page next = page;
    do next = (Page)((next + 1) % PAGE_COUNT);
    while (!screen.has(next));
    if (next == page) fetchAt = now;
    page = next;
    pageUntil = now + PAGE_MINUTES;
}

Schedule::Draw Schedule::toDraw(const State &s, Minutes now) const {
    if (drawnAt == NEVER || page != drawnPage || drawnAt > now) return ALL;
    if (page != PAGE_MAIN) return NOTHING;
    if (s.isNight(now) != drawnNight) return ALL;
    if (drawnNight) return NOTHING;
    // Even without new data: events end, the date changes, and a full redraw
    // cleans up what the partial ones leave behind.
    if (now - drawnAt >= s.refreshMinutes || now / DAY != drawnAt / DAY) return ALL;
    return now != clockAt ? CLOCK : NOTHING;
}

void Schedule::drawn(const State &s, Minutes now, const Clock &shown) {
    drawnAt = clockAt = now;
    clock = shown;
    drawnPage = page;
    drawnNight = page == PAGE_MAIN && s.isNight(now);
}

Minutes Schedule::wakeAt(const State &s, Minutes now) const {
    if (page != PAGE_MAIN) return pageUntil > now ? pageUntil : now + 1;
    return drawnNight ? nightEnds(s, now) : now + 1;
}
