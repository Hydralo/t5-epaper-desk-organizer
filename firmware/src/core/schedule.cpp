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

bool Schedule::asleep(const Options &options, Minutes now) const {
    return options.isNight(now) && (now >= awakeUntil || awakeUntil > now + AWAKE);     // the latter if the clock was wrong
}

bool Schedule::fetchDue(Minutes now) {
    if (page != PAGE_MAIN && now < quietUntil) return false;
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
    open(next, screen.options, now);
}

void Schedule::open(Page next, const Options &options, Minutes now) {
    page = next;
    back = PAGE_MAIN;
    quietUntil = now + READING;
    pageUntil = page == PAGE_NOTICES ? quietUntil : options.homeMinutes ? now + options.homeMinutes : NEVER;
}

void Schedule::openNotices(const Options &options, Minutes now) {
    const Page from = page;
    const Minutes until = pageUntil;
    open(PAGE_NOTICES, options, now);
    back = from;
    backUntil = until;
}

void Schedule::leave(const Screen &screen, Minutes now) {
    if (asleep(screen.options, now)) {
        page = back = PAGE_MAIN;
        return;
    }
    auto over = [&] { return page != PAGE_MAIN && ((pageUntil != NEVER && now >= pageUntil) || !screen.has(page)); };
    if (!over()) return;
    if (page == PAGE_NOTICES) {
        page = back;
        pageUntil = backUntil;
        back = PAGE_MAIN;
    }
    if (over()) page = PAGE_MAIN;
}

Schedule::Draw Schedule::toDraw(const State &s, Minutes now) const {
    const bool sleeps = asleep(s.options, now);
    if (drawnAt == NEVER || page != drawnPage || sleeps != drawnAsleep || drawnAt > now) return ALL;
    // Even without new data: events end, and a full redraw
    // cleans up what the partial ones leave behind. It blinks, so rarely at night.
    int every = sleeps ? 60 : s.options.refreshMinutes;
    // The date changes at midnight, and AM to PM at noon.
    int day = s.options.hours12 ? DAY / 2 : DAY;
    if (now - drawnAt >= every || now / day != drawnAt / day) return ALL;
    return now != clockAt ? CLOCK : NOTHING;
}

void Schedule::drawn(const State &s, Minutes now, const Clock &shown) {
    drawnAt = clockAt = now;
    clock = shown;
    drawnPage = page;
    drawnAsleep = asleep(s.options, now);
}

Minutes Schedule::wakeAt(Minutes now) const { return now + 1; }
