#include "schedule.h"

static constexpr int PAGE_MINUTES = 3;

static Minutes nightEnds(const State &s, Minutes now) {
    Minutes end = now / DAY * DAY + s.nightEnd;
    return end > now ? end : end + DAY;
}

bool Schedule::fetchDue(Minutes now) {
    if (page != PAGE_MAIN && now >= pageUntil) page = PAGE_MAIN;
    if (page != PAGE_MAIN) return false;            // do not disturb who is reading
    return now >= fetchAt || fetchAt > now + 2 * DAY;   // the latter if the clock was wrong
}

void Schedule::fetched(const State &s, Minutes now, bool ok, bool homeAssistant) {
    failures = ok ? 0 : failures + 1;
    if (!ok) fetchAt = now + (failures == 1 ? 2 : failures < 8 ? 10 : 60);
    else if (!homeAssistant) fetchAt = now + DAY;   // only to set the clock
    else fetchAt = now + s.refreshMinutes;
    // At night the radio is off, but the clock goes on.
    if (homeAssistant && s.isNight(fetchAt)) fetchAt = nightEnds(s, fetchAt);
}

// The next page that has something to show; with none, asks for fresh data.
void Schedule::turnPage(const Screen &screen, Minutes now) {
    Page next = page;
    do next = (Page)((next + 1) % PAGE_COUNT);
    while (!screen.has(next));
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
    // Even without new data: events end, the date changes, and a full redraw
    // cleans up what the partial ones leave behind. It blinks, so rarely at night.
    int every = s.isNight(now) ? 60 : s.refreshMinutes;
    if (now - drawnAt >= every || now / DAY != drawnAt / DAY) return ALL;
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
