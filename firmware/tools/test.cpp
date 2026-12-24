// Checks the parts that do not need the board. See README for how to run.
#include <stdio.h>
#include <string.h>

#include "../src/schedule.h"

static int failed = 0;
#define CHECK(x) ((x) ? (void)0 : (void)(failed++, printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x)))

static uint8_t frame[FRAME_BYTES], other[FRAME_BYTES];

static const char DATA[] = R"({"state":"ok","attributes":{"errors":["mail"],"printer":{"status":"printing","percent":71,"done_at":"2026-12-22T16:05:00-05:00"},
    "claude":{"limits":null,"attention":null},"mail":{"accounts":[{"name":"A","unread":null}]},
    "calendar":[{"start":"2026-12-22","end":"2026-12-23","title":"День"},
                {"start":"2026-12-22T09:00:00-05:00","end":"2026-12-22T10:00:00-05:00","title":"Past"}]}})";

static const char SPOOLS[] = R"({"state":"ok","attributes":{"printer":{"nozzle":220,"bed":55,"ams":[
    {"name":"AMS 2 Pro","humidity":18,"drying":95,"slots":[{"type":"PLA","color":"#FFFFFFFF","name":"White","remain":83,"grams":830,"active":true},
                {"type":"PETG","color":"000000","remain":null},{"type":"ABS","color":"?"},{}]},
    {"name":"Nothing","slots":[]}]}}})";

static Minutes at(const char *iso) { return parseTime(iso); }

static void testState() {
    State s;
    CHECK(!parseState("<html>", s) && !parseState("[]", s) && !parseState("", s));
    CHECK(parseState(R"({"state":"unavailable","attributes":{}})", s) && !s.ready);
    CHECK(parseState(DATA, s) && s.ready && s.mailError && !s.printerError);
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
    Options o;
    CHECK(o.isNight(at("2026-12-22T23:00")) && o.isNight(at("2026-12-22T06:59")) && !o.isNight(at("2026-12-22T07:00")));
    o.nightEnd = o.nightStart;
    CHECK(!o.isNight(at("2026-12-22T23:00")));
    CHECK(parseClock("23:05") == 23 * 60 + 5 && parseClock("24:00") == -1 && parseClock("") == -1);

    // Blocks that are switched off leave nothing behind, not even their errors.
    State off;
    off.options.printer = off.options.calendar = off.options.mail = false;
    CHECK(parseState(DATA, off) && !off.options.printer && off.printer.status == Printer::NONE);
    CHECK(off.calendar.empty() && off.mail.empty() && !off.mailError);
}

// Any number of units and slots must stay inside the frame (run with -fsanitize=address).
static void testSpools() {
    State s;
    Minutes now = at("2026-12-22T14:20");
    CHECK(parseState(SPOOLS, s) && s.printer.status == Printer::NONE && s.printer.chamber == -1 && s.printer.bed == 55);
    CHECK(s.printer.ams.size() == 1 && s.printer.ams[0].slots.size() == 4 && s.printer.ams[0].temperature == -1);
    const std::vector<Slot> slots = s.printer.ams[0].slots;
    CHECK(slots[0].shade == 15 && slots[0].active && slots[0].remain == 83 && slots[0].grams == 830);
    CHECK(slots[1].shade == 0 && slots[1].remain == -1 && slots[1].grams == -1 && slots[2].shade == 15 && slots[3].type.empty());
    // Spools have a page even when nothing is printed, but no place on the main page.
    CHECK(Screen(frame, s, now).has(PAGE_PRINTER));
    Screen(frame, s, now).draw(PAGE_MAIN);
    s.printer.ams.clear();
    CHECK(!Screen(other, s, now).has(PAGE_PRINTER));

    for (int status = Printer::NONE; status <= Printer::FAILED; status++) {
        s.printer.status = (Printer::Status)status;
        for (size_t units = 0; units < 14; units++) {
            for (size_t count : {1, 2, 4, 7, 9}) {
                Ams unit{"AMS with a long name", 100, 50, 1000, {}};
                for (size_t i = 0; i < count; i++) unit.slots.push_back(slots[i % 4]);
                s.printer.ams.assign(units, unit);
                Screen(frame, s, now).draw(PAGE_PRINTER);
            }
        }
    }
}

// Moving the dots must give the same digits as drawing the page again.
static void testClock() {
    for (bool hours12 : {false, true}) {
        State s;
        s.options.hours12 = hours12;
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
}

static void testZone() {
    const char *zone = "-300 1773039600:-240 1793599200:-300";
    CHECK(offsetAt("", 1) == 0 && offsetAt("330", 1) == 330);
    CHECK(offsetAt(zone, 1773039599) == -300 && offsetAt(zone, 1773039600) == -240);
    CHECK(offsetAt(zone, 1793599199) == -240 && offsetAt(zone, 1900000000) == -300);
}

struct Count { int fetches = 0, full = 0, clock = 0, wakes = 0; };

static Count run(Schedule &p, const State &s, Minutes from, Minutes to, bool online, bool homeAssistant = true) {
    Count n;
    for (Minutes now = from; now < to; now = p.wakeAt(now)) {
        n.wakes++;
        if (p.fetchDue(now)) {
            n.fetches++;
            p.fetched(s, now, online, homeAssistant);
        }
        switch (p.toDraw(s, now)) {
            case Schedule::ALL: n.full++; p.drawn(now, Screen(frame, s, now).draw(p.page)); break;
            case Schedule::CLOCK: n.clock++; p.clockAt = now; break;
            default: break;
        }
        CHECK(p.wakeAt(now) > now);
        CHECK(p.clockAt == now || p.page != PAGE_MAIN);     // the time is never old
    }
    return n;
}

static void testSchedule() {
    State s;
    parseState(DATA, s);
    Schedule p;
    // Every 10 minutes from 7 to 23, then the radio rests and the clock goes on.
    Count day = run(p, s, at("2026-12-22T07:00"), at("2026-12-23T07:00"), true);
    CHECK(day.fetches == 16 * 6 && day.wakes == DAY && day.full < 16 * 6 + 10);
    CHECK(p.fetchAt == at("2026-12-23T07:00"));

    // AM turns into PM at noon, whatever the refresh rate.
    State usa = s;
    usa.options.hours12 = true;
    Schedule noon;
    noon.drawn(at("2026-12-22T11:59"), Clock{0, 0, 1, true});
    CHECK(noon.toDraw(usa, at("2026-12-22T12:00")) == Schedule::ALL && noon.toDraw(s, at("2026-12-22T12:00")) == Schedule::CLOCK);

    run(p, s, at("2026-12-23T07:00"), at("2026-12-23T10:00"), false);
    CHECK(p.failures > 8);
    run(p, s, at("2026-12-23T10:00"), at("2026-12-23T11:30"), true);
    CHECK(p.failures == 0);

    // Without Home Assistant: Wi-Fi once a day, for the time.
    Schedule alone;
    CHECK(run(alone, State(), at("2026-12-22T07:00"), at("2026-12-25T07:00"), true, false).fetches == 3);

    // Pages: main, calendar, printer, main. Claude has nothing to show.
    Minutes now = at("2026-12-23T11:31");
    State today = s;
    today.calendar[0].start += DAY;
    today.calendar[0].end += DAY;
    Screen screen(frame, today, now);
    p.turnPage(screen, now);
    CHECK(p.page == PAGE_CALENDAR && p.toDraw(today, now) == Schedule::ALL && !p.fetchDue(now + 1));
    p.turnPage(screen, now);
    CHECK(p.page == PAGE_PRINTER);
    p.drawn(now, screen.draw(p.page));
    CHECK(p.toDraw(today, now + 1) == Schedule::NOTHING);
    now = p.wakeAt(now);
    p.fetchDue(now);
    CHECK(p.page == PAGE_MAIN && p.toDraw(today, now) == Schedule::ALL);

    // Nothing but the clock: a press asks for fresh data.
    State empty;
    Schedule q;
    q.fetchAt = now + 9;
    q.turnPage(Screen(frame, empty, now), now);
    CHECK(q.page == PAGE_MAIN && q.fetchDue(now) && q.toDraw(empty, now) == Schedule::ALL);
}

int main() {
    testState();
    testSpools();
    testClock();
    testZone();
    testSchedule();
    puts(failed ? "FAILED" : "OK");
    return failed != 0;
}
