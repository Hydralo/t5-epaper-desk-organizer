// Checks the parts that do not need the board. See README for how to run.
#include <stdio.h>
#include <string.h>

#include "../src/schedule.h"

static int failed = 0;
#define CHECK(x) ((x) ? (void)0 : (void)(failed++, printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x)))

static uint8_t frame[FRAME_BYTES], other[FRAME_BYTES];

static const char DATA[] = R"({"state":"ok","attributes":{"utc_offset":-300,"refresh_minutes":10,"night":["23:00","07:00"],
    "lang":"ru","errors":["mail"],"printer":{"status":"printing","percent":71,"done_at":"2026-12-22T16:05:00-05:00"},
    "claude":{"limits":null,"attention":null},"mail":{"accounts":[{"name":"A","unread":null}]},
    "calendar":[{"start":"2026-12-22","end":"2026-12-23","title":"День"},
                {"start":"2026-12-22T09:00:00-05:00","end":"2026-12-22T10:00:00-05:00","title":"Past"}]}})";

static Minutes at(const char *iso) { return parseTime(iso); }

static void testState() {
    State s;
    CHECK(!parseState("<html>", s) && !parseState("[]", s) && !parseState("", s));
    CHECK(parseState(R"({"state":"unavailable","attributes":{}})", s) && !s.ready);
    CHECK(parseState(DATA, s) && s.ready && s.utcOffset == -300 && s.russian && s.mailError && !s.printerError);
    CHECK(s.printer.doneAt == at("2026-12-22T16:05") && s.mail[0].unread == -1 && !s.hasLimits && !s.waiting);
    CHECK(s.calendar.size() == 2 && s.calendar[0].allDay && !s.calendar[1].allDay);
    CHECK(at("unknown") == NEVER && at("") == NEVER && parseTime(nullptr) == NEVER && at("2026-13-01") == NEVER);
    for (Minutes day = at("2024-02-27"); day < at("2028-03-02"); day += DAY) {
        Date d = dateOf(day);
        char iso[16];
        snprintf(iso, sizeof(iso), "%04d-%02d-%02d", d.year, d.month, d.day);
        CHECK(parseTime(iso) == day);
    }
    CHECK(dateOf(at("2026-12-24")).weekday == 3);
    CHECK(s.isNight(at("2026-12-22T23:00")) && s.isNight(at("2026-12-22T06:59")) && !s.isNight(at("2026-12-22T07:00")));
}

// Moving the dots must give the same digits as drawing the page again.
static void testClock() {
    State s;
    for (Minutes t = at("2026-12-22T00:00"); t < at("2026-12-23T00:00"); t++) {
        Clock c = Screen(frame, s, t).draw(PAGE_MAIN);
        Screen(other, s, t + 1).draw(PAGE_MAIN);
        std::vector<uint8_t> off(c.width() / 2 * c.height()), on(off.size());
        Screen::clockDots(off.data(), c, t, t + 1);
        Screen::clockDots(on.data(), c, t + 1, t);
        for (int y = 0; y < c.height(); y++) {
            uint8_t *row = frame + (c.y + y) * W / 2 + c.x / 2;
            for (int x = 0; x < c.width() / 2; x++) {
                int i = y * c.width() / 2 + x;
                row[x] = (row[x] | (uint8_t)~off[i]) & on[i];
            }
            CHECK(!memcmp(row, other + (row - frame), c.width() / 2));
        }
    }
}

struct Count { int fetches = 0, full = 0, clock = 0, wakes = 0; };

static Count run(Schedule &p, const State &s, Minutes from, Minutes to, bool online) {
    Count n;
    for (Minutes now = from; now < to; now = p.wakeAt(s, now)) {
        n.wakes++;
        if (p.fetchDue(s, now)) {
            n.fetches++;
            p.fetched(s, now, online);
        }
        switch (p.toDraw(s, now)) {
            case Schedule::ALL: n.full++; p.drawn(s, now, Screen(frame, s, now).draw(p.page)); break;
            case Schedule::CLOCK: n.clock++; p.clockAt = now; break;
            default: break;
        }
        CHECK(p.wakeAt(s, now) > now);
        // Whoever looks at the screen sees the right time, or none at night.
        CHECK(p.clockAt == now || p.drawnNight || p.page != PAGE_MAIN);
        CHECK(p.drawnNight == s.isNight(now) || p.page != PAGE_MAIN);
    }
    return n;
}

static void testSchedule() {
    State s;
    parseState(DATA, s);
    Schedule p;
    Count day = run(p, s, at("2026-12-22T07:00"), at("2026-12-23T07:00"), true);
    CHECK(day.fetches == 16 * 6 + 1 && day.full == 16 * 6 + 1 && day.wakes == 16 * 60 + 1);

    Count off = run(p, s, at("2026-12-23T07:00"), at("2026-12-23T10:00"), false);
    CHECK(p.offline() && off.full == 18 && off.fetches >= 9 && off.fetches <= 11);
    run(p, s, at("2026-12-23T10:00"), at("2026-12-23T11:30"), true);
    CHECK(!p.offline());

    // Pages: main, calendar, printer, main. Claude has nothing to show.
    Minutes now = at("2026-12-23T11:31");
    State today = s;
    today.calendar[0].start += DAY;
    today.calendar[0].end += DAY;
    Screen screen(frame, today, now);
    p.turnPage(screen, now);
    CHECK(p.page == PAGE_CALENDAR && p.toDraw(today, now) == Schedule::ALL && !p.fetchDue(today, now + 1));
    p.turnPage(screen, now);
    CHECK(p.page == PAGE_PRINTER);
    p.drawn(today, now, screen.draw(p.page));
    CHECK(p.toDraw(today, now + 1) == Schedule::NOTHING);
    now = p.wakeAt(today, now);
    p.fetchDue(today, now);
    CHECK(p.page == PAGE_MAIN && p.toDraw(today, now) == Schedule::ALL);

    // Nothing but the clock: a press asks for fresh data.
    State empty;
    Schedule q;
    q.fetchAt = now + 9;
    q.turnPage(Screen(frame, empty, now), now);
    CHECK(q.page == PAGE_MAIN && q.fetchDue(empty, now));

    // A page opened at night gives way to the night page.
    Schedule r;
    run(r, s, at("2026-12-22T22:50"), at("2026-12-22T23:30"), true);
    now = at("2026-12-23T01:00");
    r.turnPage(Screen(frame, s, now), now);
    CHECK(r.page == PAGE_PRINTER);
    run(r, s, now, now + 60, true);
    CHECK(r.drawnNight && r.page == PAGE_MAIN);
}

int main() {
    testState();
    testClock();
    testSchedule();
    puts(failed ? "FAILED" : "OK");
    return failed != 0;
}
