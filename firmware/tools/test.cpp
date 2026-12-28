// Checks the parts that do not need the board. See README for how to run.
#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "core/download.h"
#include "core/journal.h"
#include "data/mail.h"
#include "ui/sample.h"
#include "core/schedule.h"
#include "core/version.h"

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
    CHECK(s.printer.doneAt == at("2026-12-22T16:05") && s.mail[0].unread == -1 && !s.usage.known && !s.waiting);
    CHECK(s.calendar.size() == 2 && s.calendar[0].allDay && !s.calendar[1].allDay);
    CHECK(at("unknown") == NEVER && at("") == NEVER && parseTime(nullptr) == NEVER && at("2026-13-01") == NEVER);
    CHECK(at("9999-12-31T00:00") == NEVER && at("2026-12-22T24:00") == NEVER && at("2026-12-22T10:-5") == NEVER && at("2100-12-31T23:59") > 0);
    for (Minutes day = at("2024-02-27"); day < at("2028-03-02"); day += DAY) {
        Date d = dateOf(day);
        char iso[16];
        snprintf(iso, sizeof(iso), "%04d-%02d-%02d", d.year, d.month, d.day);
        CHECK(parseTime(iso) == day);
    }
    CHECK(dateOf(at("2026-12-24")).weekday == 3);
    Options o;
    CHECK(o.isNight(at("2026-12-22T23:00")) && o.isNight(at("2026-12-22T06:59")) && !o.isNight(at("2026-12-22T07:00")));
    o.night = false;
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
    for (bool hours12 : {false, true}) for (Page page : {PAGE_MAIN, PAGE_NOTICES}) {
        State s;
        s.options.hours12 = hours12;
        for (Minutes t = at("2026-12-22T00:00"); t < at("2026-12-23T00:00"); t++) {
            Clock c = Screen(frame, s, t).draw(page);
            Screen(other, s, t + 1).draw(page);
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

static Feed feed;                                   // the only source in run()

static Count run(Schedule &p, const State &s, Minutes from, Minutes to, bool online, int every = 10) {
    Count n;
    for (Minutes now = from; now < to; now = p.wakeAt(now)) {
        n.wakes++;
        if (p.fetchDue(now)) {
            n.fetches++;
            feed.asked(now, online);
            p.fetched(s, now, feed.next(every));
        }
        switch (p.toDraw(s, now)) {
            case Schedule::ALL: n.full++; p.drawn(s, now, Screen(frame, s, now).draw(p.page)); break;
            case Schedule::CLOCK: n.clock++; p.clockAt = now; break;
            default: break;
        }
        CHECK(p.wakeAt(now) > now);
        CHECK(p.clockAt == now);         // the time is never old
    }
    return n;
}

// When a page gives way to another one without a press.
static void testReturn(State s, Minutes now) {
    Screen screen(frame, s, now);
    Schedule p;
    p.fetchAt = now;
    for (int minutes : {3, 15, 60}) {
        s.options.homeMinutes = minutes;
        p.open(PAGE_PRINTER, s.options, now);
        CHECK(!p.fetchDue(now + 2) && p.fetchDue(now + 3));         // new data, as on the main page
        p.leave(screen, now + minutes - 1);
        CHECK(p.page == PAGE_PRINTER);
        p.leave(screen, now + minutes);
        CHECK(p.page == PAGE_MAIN);
    }
    s.options.homeMinutes = 0;
    p.open(PAGE_PRINTER, s.options, now);
    p.leave(screen, now + 30 * DAY);
    CHECK(p.page == PAGE_PRINTER);

    // The notices go back to where they were opened from.
    screen.problem = "no Wi-Fi";
    p.openNotices(s.options, now + 1);
    p.leave(screen, now + 3);
    CHECK(p.page == PAGE_NOTICES && p.back == PAGE_PRINTER);
    p.leave(screen, now + 4);
    CHECK(p.page == PAGE_PRINTER && p.back == PAGE_MAIN);
    p.openNotices(s.options, now + 4);
    screen.problem = "";                            // nothing left to tell
    p.leave(screen, now + 4);
    CHECK(p.page == PAGE_PRINTER);
    s.options.homeMinutes = 3;                      // and further, if the time of that page is up too
    p.open(PAGE_PRINTER, s.options, now);
    p.openNotices(s.options, now + 2);
    p.leave(screen, now + 5);
    CHECK(p.page == PAGE_MAIN);

    // Nothing left to show.
    s.options.homeMinutes = 0;
    p.open(PAGE_PRINTER, s.options, now);
    s.printer = Printer();
    CHECK(!screen.has(PAGE_PRINTER));
    p.leave(screen, now);
    CHECK(p.page == PAGE_MAIN);
}

// At night only a press brings the pages back, for a while.
static void testNight() {
    State s;
    parseState(DATA, s);
    s.calendar[0].start += DAY;
    s.calendar[0].end += DAY;
    s.options.homeMinutes = 0;
    const Minutes evening = at("2026-12-22T22:50"), night = at("2026-12-22T23:00"), late = at("2026-12-23T03:00");
    Schedule p;
    auto go = [&](Minutes now) {
        Screen screen(frame, s, now);
        p.leave(screen, now);
        const Schedule::Draw what = p.toDraw(s, now);
        p.drawn(s, now, Clock{0, 0, 1, false});
        return what;
    };
    p.open(PAGE_PRINTER, s.options, evening - 60);
    CHECK(go(night - 1) == Schedule::ALL && p.page == PAGE_PRINTER);
    CHECK(go(night) == Schedule::ALL && p.page == PAGE_MAIN && p.drawnAsleep);      // even if pages stay
    CHECK(go(night + 1) == Schedule::CLOCK && go(night + 59) == Schedule::CLOCK);
    p.drawnAt = night;
    CHECK(p.toDraw(s, night + 60) == Schedule::ALL);
    go(late);
    p.wake(late);
    p.open(PAGE_PRINTER, s.options, late);
    CHECK(go(late) == Schedule::ALL && p.page == PAGE_PRINTER && !p.drawnAsleep);
    CHECK(go(late + 14) != Schedule::NOTHING && p.page == PAGE_PRINTER);
    CHECK(go(late + 15) == Schedule::ALL && p.page == PAGE_MAIN && p.drawnAsleep);
    CHECK(go(at("2026-12-23T07:00")) == Schedule::ALL && !p.drawnAsleep);
    // Who has pressed just before the night is not interrupted.
    p.wake(evening);
    CHECK(!p.asleep(s.options, evening + 14) && p.asleep(s.options, evening + 15));
    p.awakeUntil = late + 9999;                     // the clock was wrong
    CHECK(p.asleep(s.options, late));
    s.options.night = false;
    CHECK(!p.asleep(s.options, late));

    // The main page at night: whoever is right until the morning takes all the room.
    State full;
    parseState(DATA, full);
    full.options.main = " calendar printer mail weather claude";
    addSamples(full, late);
    full.options.main = "wide-halves printer mail claude";
    auto names = [&](bool asleep) {
        Screen screen(frame, full, late);
        screen.asleep = asleep;
        screen.draw(PAGE_MAIN);
        std::string out;
        int end = 0;
        for (const auto &c : screen.columns()) {
            CHECK(c.at == end);
            end = c.at + c.width;
            for (const Widget *w : c.stack) out += w->key + std::to_string(c.width) + " ";
        }
        return out;
    };
    CHECK(names(false).find("printer") == 0 && names(true) == "calendar4 weather2 ");
    const Weather sky = full.weather;
    full.weather = Weather();
    CHECK(names(true) == "calendar6 ");
    full.calendar.clear();
    CHECK(names(true) == "");
    full.weather = sky;
    CHECK(names(true) == "weather6 ");
}

// The last line belongs to the screen: a widget cannot draw there.
static void testSystemLine() {
    struct Pen : Canvas {
        using Canvas::Canvas;
        using Canvas::floor;
    };
    State s;
    memset(frame, 0xFF, sizeof(frame));
    Pen pen(frame, s.options, 0);
    pen.floor = SYSTEM_LINE;
    pen.fill(0, 0, W, H, BLACK);
    pen.text(M, SYSTEM_LINE + 8, "gjpqy", bold44);
    pen.icon(M, SYSTEM_LINE - 10, ICON_MOON, 4);
    for (int i = 0; i < FRAME_BYTES; i++) CHECK(frame[i] == (i < SYSTEM_LINE * W / 2 ? 0 : 0xFF));

    // The same line on all pages but for the pages themselves in the middle.
    const Minutes now = at("2026-12-22T14:20");
    parseState(DATA, s);
    addSamples(s, now);
    for (int page = 0; page < PAGE_COUNT; page++) {
        Screen screen(frame, s, now);
        if (!screen.has((Page)page)) continue;
        screen.draw((Page)page);
        if (!page) memcpy(other, frame, sizeof(frame));
        for (int y = SYSTEM_LINE; y < H; y++) {
            CHECK(!memcmp(frame + y * W / 2, other + y * W / 2, 180) && !memcmp(frame + y * W / 2 + 300, other + y * W / 2 + 300, 180));
            for (int x = 0; x < 180; x++) CHECK(frame[y * W / 2 + x] == 0xFF);
        }
    }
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
    noon.drawn(usa, at("2026-12-22T11:59"), Clock{0, 0, 1, true});
    CHECK(noon.toDraw(usa, at("2026-12-22T12:00")) == Schedule::ALL && noon.toDraw(s, at("2026-12-22T12:00")) == Schedule::CLOCK);

    run(p, s, at("2026-12-23T07:00"), at("2026-12-23T10:00"), false);
    CHECK(feed.failures > 8);
    run(p, s, at("2026-12-23T10:00"), at("2026-12-23T11:30"), true);
    CHECK(feed.failures == 0);

    // Nothing to ask for: Wi-Fi once a day, for the time.
    Schedule alone;
    feed = Feed();
    CHECK(run(alone, State(), at("2026-12-22T07:00"), at("2026-12-25T07:00"), true, DAY).fetches == 3);

    // Pages: main, calendar, printer, main. Claude has nothing to show.
    Minutes now = at("2026-12-23T11:31");
    State today = s;
    today.waiting = today.calendarError = today.printerError = today.mailError = today.claudeError = false;
    today.calendar[0].start += DAY;
    today.calendar[0].end += DAY;
    Screen screen(frame, today, now);
    p.turnPage(screen, now);
    CHECK(p.page == PAGE_CALENDAR && p.toDraw(today, now) == Schedule::ALL && !p.fetchDue(now + 1));
    p.turnPage(screen, now);
    CHECK(p.page == PAGE_PRINTER);
    p.turnPage(screen, now, -1);
    CHECK(p.page == PAGE_CALENDAR);
    p.turnPage(screen, now, -1);
    p.turnPage(screen, now, -1);
    CHECK(p.page == PAGE_PRINTER);
    p.drawn(today, now, screen.draw(p.page));
    CHECK(p.toDraw(today, now) == Schedule::NOTHING && p.toDraw(today, now + 1) == Schedule::CLOCK);
    CHECK(p.wakeAt(now) == now + 1);
    p.leave(screen, now + 2);
    CHECK(p.page == PAGE_PRINTER);
    now += 3;
    p.leave(screen, now);
    CHECK(p.page == PAGE_MAIN && p.toDraw(today, now) == Schedule::ALL);
    testReturn(today, now);

    // The same in the order of the owner.
    today.options.pages = "printer calendar";
    for (Page page : {PAGE_PRINTER, PAGE_CALENDAR, PAGE_MAIN}) {
        p.turnPage(screen, now);
        CHECK(p.page == page);
    }

    // Nothing but the clock: a press asks for fresh data.
    State empty;
    Schedule q;
    q.fetchAt = now + 9;
    q.turnPage(Screen(frame, empty, now), now);
    CHECK(q.page == PAGE_MAIN && q.fetchDue(now) && q.toDraw(empty, now) == Schedule::ALL);
}

// The bar lies on top of any page, and changes nothing above it. None tells about its own page.
static void testBar() {
    const Minutes now = at("2026-12-22T14:20");
    State s;
    parseState(DATA, s);
    s.waiting = s.calendarError = s.printerError = s.mailError = s.claudeError = false;
    const size_t above = W / 2 * TOAST.y;
    for (Page page : {PAGE_MAIN, PAGE_CALENDAR, PAGE_PRINTER}) {
        Screen plain(other, s, now), told(frame, s, now);
        told.notices.add(Notice::NEW_VERSION, now, 300);
        CHECK(told.hasUnread(page) && !told.toldBy(page));
        const Clock c = plain.draw(page);
        told.draw(page);
        CHECK(c.pitch && c.x % 2 == 0 && c.pitch % 2 == 0);
        // The bell next to the dots of the pages is the only other thing that may differ.
        if (page != PAGE_MAIN) CHECK(!memcmp(frame, other, above));
        CHECK(memcmp(frame + above, other + above, sizeof(frame) - above));
    }
    // It brings the white line along, whoever draws it: the board also puts it over an old page.
    memset(frame, 0, sizeof(frame));
    Told told;
    told.title = "Connecting";
    Screen(frame, s, now).drawToast(told);
    for (int y = TOAST.y - 1; y < TOAST.y + 8; y++) {
        for (int x = 0; x < W; x++) CHECK((frame[(y * W + x) / 2] >> (x & 1 ? 4 : 0) & 15) == (y < TOAST.y ? 0 : 15));
    }
    CHECK(!frame[(TOAST.y + 8) * W / 2 + W / 4]);

    Screen own(frame, s, now);
    own.notices.add(Notice::PRINT_DONE, now);
    own.mailProblem = "x";
    CHECK(own.hasUnread(PAGE_PRINTER) && own.hasUnread(PAGE_MAIL) && own.hasUnread(PAGE_MAIN) && !own.hasUnread(PAGE_NOTICES));
    CHECK(own.toldBy(PAGE_PRINTER) == bitOf(Notice::PRINT_DONE) && own.toldBy(PAGE_MAIL) == bitOf(Notice::MAIL_FAILS));
    CHECK(!own.toldBy(PAGE_MAIN) && !own.toldBy(PAGE_NOTICES));
    own.notices.read |= own.toldBy(PAGE_MAIL);
    CHECK(!own.hasUnread(PAGE_PRINTER) && own.hasUnread(PAGE_MAIN));
}

static void testNotices() {
    const Minutes now = at("2026-12-22T14:20");
    State s;
    parseState(DATA, s);
    const State quiet = s;
    s.waiting = s.calendarError = s.printerError = s.mailError = s.claudeError = false;
    Screen screen(frame, s, now);
    CHECK(!screen.hasUnread(PAGE_MAIN) && !screen.has(PAGE_NOTICES) && screen.parts() == 0);

    // An event is over once it was read and the list closed, a problem lasts.
    Notices &n = screen.notices;
    n.add(Notice::UPDATED, now, 300);
    screen.problem = "no Wi-Fi";
    CHECK(screen.hasUnread(PAGE_MAIN) && screen.has(PAGE_NOTICES) && screen.parts() == 1);
    CHECK(screen.onPart() == (bitOf(Notice::UPDATED) | bitOf(Notice::OLD_DATA)));
    n.read |= screen.onPart();
    CHECK(!screen.hasUnread(PAGE_MAIN) && screen.has(PAGE_NOTICES));
    n.dropRead();
    n.problemsNow(screen.problems());
    CHECK(!n.has(Notice::UPDATED) && !screen.hasUnread(PAGE_MAIN) && screen.has(PAGE_NOTICES));
    screen.problem = "";                            // it goes and comes back
    n.problemsNow(screen.problems());
    CHECK(!screen.has(PAGE_NOTICES));
    screen.problem = "no Wi-Fi";
    CHECK(screen.hasUnread(PAGE_MAIN));

    // What was read once is told again if it happens again.
    n.add(Notice::NEW_VERSION, now, 300);
    n.read |= bitOf(Notice::NEW_VERSION);
    n.add(Notice::NEW_VERSION, now, 301);
    CHECK(!(n.read & bitOf(Notice::NEW_VERSION)));

    // A print that ended while the board looked, and one that had ended before.
    Notices p;
    Printer job;
    auto becomes = [&](Printer::Status status) { job.status = status; p.watch(job, now); };
    becomes(Printer::FINISHED);
    CHECK(!p.there);
    becomes(Printer::PRINTING);
    becomes(Printer::NONE);                         // Home Assistant restarts
    job.doneAt = now - 32;
    becomes(Printer::FINISHED);
    CHECK(p.has(Notice::PRINT_DONE) && p.at[(int)Notice::PRINT_DONE - Notices::FIRST] == now - 32);
    p.read |= bitOf(Notice::PRINT_DONE);
    p.dropRead();
    becomes(Printer::FINISHED);
    CHECK(!p.there);
    becomes(Printer::PAUSED);
    becomes(Printer::FAILED);
    CHECK(p.there == bitOf(Notice::PRINT_FAILED));

    // A print that stops is told as long as it does, with the reason if there is one.
    State stops;
    auto told = [&] { return bool(Screen(frame, stops, now).problems() & bitOf(Notice::PRINT_STOPS)); };
    stops.printer.status = Printer::PRINTING;
    CHECK(!told());
    stops.printer.error = "The filament ran out";
    CHECK(told());
    std::string packed = packState(stops, 8000);
    State again;
    CHECK(unpackState(packed, again) && again.printer.error == stops.printer.error);
    stops.printer.status = Printer::PAUSED;
    CHECK(told() && Screen(frame, stops, now).hasUnread(PAGE_MAIN) && !Screen(frame, stops, now).hasUnread(PAGE_PRINTER));
    stops.printer.error = "";
    CHECK(told());
    stops.printer.status = Printer::FAILED;         // that is an event
    stops.printer.error = "Cancelled";
    CHECK(!told());

    // Everything at once: each is on exactly one part, and all parts stay in the frame.
    State all = quiet;
    all.waiting = all.printerError = all.mailError = true;
    all.waitingMessage = std::string(200, 'W');
    all.printer.status = Printer::PAUSED;
    all.printer.error = std::string(160, 'W');
    all.usage = {true, {90, NEVER}, {100, now + DAY}, NEVER};
    for (int mix = 0; mix < 8; mix++) {
        all.options.russian = mix & 1;
        all.options.hours12 = mix & 2;
        Screen full(frame, all, now);
        full.caseButtons = mix & 4;
        full.connected = false;
        full.notEncrypted = full.oldScript = true;
        full.battery = 3;
        full.problem = full.mailProblem = full.updateProblem = std::string(120, 'M');
        for (int i = 0; i < Notices::EVENTS; i++) full.notices.add((Notice)(Notices::FIRST + i), mix & 4 ? now - i * DAY : NEVER, i % 2 * 9999);
        CHECK(full.parts() == ((int)Notice::COUNT + 3) / 4);
        NoticeSet seen = 0;
        for (full.part = 0; full.part < full.parts(); full.part++) {
            CHECK(!(seen & full.onPart()));
            seen |= full.onPart();
            full.draw(PAGE_NOTICES);
            full.notices.read |= full.onPart();
            full.draw(PAGE_NOTICES);
        }
        CHECK(seen == (1 << (int)Notice::COUNT) - 1 && !full.hasUnread(PAGE_MAIN));
        full.notices.read = 0;
        full.draw(PAGE_MAIN);
        full.draw(PAGE_CLAUDE);
    }

    // Somebody has words for each of them.
    for (int i = 0; i < (int)Notice::COUNT; i++) {
        State one;
        one.waiting = (Notice)i == Notice::CLAUDE_WAITS;
        one.printerError = (Notice)i == Notice::NO_ANSWER;
        if ((Notice)i == Notice::PRINT_STOPS) one.printer.status = Printer::PAUSED;
        Screen only(frame, one, now);
        if ((Notice)i == Notice::LOW_BATTERY) only.battery = 5;
        if ((Notice)i == Notice::OLD_DATA) only.problem = "x";
        only.notEncrypted = (Notice)i == Notice::NOT_ENCRYPTED;
        only.oldScript = (Notice)i == Notice::OLD_SCRIPT;
        if ((Notice)i == Notice::MAIL_FAILS) only.mailProblem = "x";
        if ((Notice)i == Notice::SESSION_LIMIT) one.usage = {true, {95, now + 60}, {89, NEVER}, NEVER};
        if ((Notice)i == Notice::WEEK_LIMIT) one.usage = {true, {95, now}, {90, NEVER}, NEVER};     // the 5 hours have ended
        only.connected = (Notice)i != Notice::ONLY_CLOCK;
        only.notices.add((Notice)i, now);
        CHECK(only.onPart() == bitOf((Notice)i));
        only.draw(PAGE_NOTICES);
        bool words = false;
        for (int y = 135; y < 160; y++) for (int x = 47; x < 80; x++) words = words || frame[y * W / 2 + x] != 0xFF;
        CHECK(words);
    }

    // The owner has another order. What is not in it comes after, and what is unknown does not matter.
    State own = quiet;
    own.options.pages = "mail nonsense printer mail";
    CHECK((Screen(frame, own, now).order() == std::vector<Page>{PAGE_MAIN, PAGE_MAIL, PAGE_PRINTER, PAGE_CALENDAR, PAGE_WEATHER, PAGE_CLAUDE, PAGE_NOTICES}));
    own.options.pages = "";
    CHECK((Screen(frame, own, now).order() == std::vector<Page>{PAGE_MAIN, PAGE_CALENDAR, PAGE_PRINTER, PAGE_MAIL, PAGE_WEATHER, PAGE_CLAUDE, PAGE_NOTICES}));

    // It is to the left of the main page.
    Schedule q;
    q.turnPage(screen, now, -1);
    CHECK(q.page == PAGE_NOTICES);
    q.turnPage(screen, now);
    CHECK(q.page == PAGE_MAIN);
}

// The limits of Claude come from a computer that may be asleep.
static void testLimits() {
    const Minutes now = at("2026-12-22T14:20");
    static uint8_t first[W * H / 2];
    auto same = [&](const char *a, const char *b, Page page) {
        State s;
        s.options.main = "whole claude";
        CHECK(parseState(a, s) && s.usage.known);
        Screen(first, s, now).draw(page);
        CHECK(parseState(b, s));
        Screen(frame, s, now).draw(page);
        return !memcmp(first, frame, sizeof(first));
    };
    for (Page page : {PAGE_MAIN, PAGE_CLAUDE}) {
        // The window has ended since the limits were read.
        CHECK(same(R"({"state":"ok","attributes":{"claude":{"limits":{"at":"2026-12-22T14:00","session":{"percent":42,"resets_at":"2026-12-22T14:20"},"week":{"percent":60,"resets_at":"2026-12-25T00:00"}}}}})",
                   R"({"state":"ok","attributes":{"claude":{"limits":{"session":{"percent":0,"resets_at":null},"week":{"percent":60,"resets_at":"2026-12-25T00:00"}}}}})", page));
        // A day later there are none.
        State s;
        s.usage = {true, {42, NEVER}, {60, NEVER}, now - DAY + 1};
        CHECK(Screen(frame, s, now).has(PAGE_CLAUDE) && !Screen(frame, s, now + 1).has(PAGE_CLAUDE));
        // Old ones say so.
        CHECK(!same(R"({"state":"ok","attributes":{"claude":{"limits":{"at":"2026-12-22T13:20","session":{"percent":42,"resets_at":null},"week":{"percent":60,"resets_at":null}}}}})",
                    R"({"state":"ok","attributes":{"claude":{"limits":{"at":"2026-12-22T13:21","session":{"percent":42,"resets_at":null},"week":{"percent":60,"resets_at":null}}}}})", page));
    }
}

// The same from a computer.
static void testUsage() {
    const char *ANSWER = R"({"at":"2026-12-22T19:10:05+00:00","session":{"percent":27,"resets_at":"2026-12-23T00:00:00+00:00"},"week":{"percent":54,"resets_at":null}})";
    State s;
    CHECK(parseUsage(ANSWER, -300, s.ownUsage, s.sessions, 0));
    CHECK(s.ownUsage.at == at("2026-12-22T14:10") && s.ownUsage.session.resetsAt == at("2026-12-22T19:00") && s.ownUsage.session.percent == 27);
    CHECK(s.ownUsage.week.percent == 54 && s.ownUsage.week.resetsAt == NEVER);
    for (const char *bad : {"", "[]", "{}", "<html>", R"({"session":{"percent":1},"week":{"percent":2}})", R"({"at":"2026-12-22T19:10","session":null,"week":{"percent":2}})"}) {
        CHECK(!parseUsage(bad, 0, s.ownUsage, s.sessions, 0) && s.ownUsage.week.percent == 54);
    }
    // And what its sessions want.
    CHECK(!s.sessions.news && !s.sessions.wait(0));
    const char *NEWS = R"({"at":"2026-12-22T19:10:05Z","session":{"percent":27,"resets_at":null},"week":{"percent":54,"resets_at":null},"claude":
        {"news":1798239650,"waiting":2,"project":"очень-длинное-название-папки-с-проектом","since":"2026-12-22T19:05:50Z","newest":"2026-12-22T19:09:10Z","done":{"project":"b","at":"2026-12-22T19:01:50Z"}}})";
    const Minutes now = at("2026-12-22T14:20");
    CHECK(parseUsage(NEWS, -300, s.ownUsage, s.sessions, now));
    Sessions &news = s.sessions;
    CHECK(news.news == 1798239650 && news.waiting == 2 && news.since == at("2026-12-22T14:05") && news.newest == at("2026-12-22T14:09"));
    CHECK(news.doneAt == at("2026-12-22T14:01") && std::string(news.doneProject) == "b");
    CHECK(std::string(news.project) == "очень-длинное-название-па");      // whole letters only
    CHECK(news.wait(now + 59) && !news.wait(now + 60));                 // the computer has gone
    CHECK(Screen(frame, s, now).problems() == (bitOf(Notice::CLAUDE_WAITS)) && Screen(frame, s, now).has(PAGE_CLAUDE));

    Notices notices;
    notices.watch(Sessions(), news, now);
    CHECK(notices.has(Notice::CLAUDE_DONE) && notices.at[(int)Notice::CLAUDE_DONE - Notices::FIRST] == news.doneAt);
    notices.read = bitOf(Notice::CLAUDE_WAITS) | bitOf(Notice::CLAUDE_DONE);
    notices.dropRead();
    Sessions later = news;
    notices.watch(news, later, now);
    CHECK(!notices.has(Notice::CLAUDE_DONE) && notices.read & bitOf(Notice::CLAUDE_WAITS));     // seen is seen
    later.waiting = 1;                                                                          // one was answered
    notices.watch(news, later, now);
    CHECK(notices.read & bitOf(Notice::CLAUDE_WAITS));
    later.newest++;
    CHECK(!later.looksLike(news));
    notices.watch(news, later, now);
    CHECK(!(notices.read & bitOf(Notice::CLAUDE_WAITS)));
    notices.watch(Sessions(), news, now);
    later.doneAt = NEVER;                                                                       // it goes on
    notices.watch(news, later, now);
    CHECK(!notices.has(Notice::CLAUDE_DONE));
    s.options.claudeNews = false;
    leaveOut(s);
    CHECK(!Screen(frame, s, now).problems() && s.sessions.waiting && s.ownUsage.known);     // the list stays
    s.options.claudeNews = true;

    // The same by way of Home Assistant, in local time. How old it is counts from when it was heard.
    const char *HOME = R"({"state":"2026-12-22T19:18:00+00:00","attributes":{"script":2,"heard":"2026-12-22T14:18:00.5-05:00","at":"2026-12-22T14:10:05-05:00",
        "session":{"percent":27,"resets_at":"2026-12-22T19:00:00-05:00"},"week":{"percent":54,"resets_at":null},
        "claude":{"waiting":1,"project":"a\nb","since":"2026-12-22T14:16:00-05:00","newest":"2026-12-22T14:16:00-05:00","done":null}}})";
    State h;
    CHECK(parseUsage(HOME, -300, h.ownUsage, h.sessions, now) && !leftByOldScript(HOME));
    CHECK(h.limits().session.percent == 27 && h.limits().session.resetsAt == at("2026-12-22T19:00") && h.limits().at == at("2026-12-22T14:10"));
    CHECK(h.sessions.script == 2 && h.sessions.since == at("2026-12-22T14:16") && h.sessions.doneAt == NEVER && std::string(h.sessions.project) == "a b");
    CHECK(h.sessions.wait(at("2026-12-22T15:17")) && !h.sessions.wait(at("2026-12-22T15:18")));
    // What the computer has sent, in UTC, and next to it what Home Assistant says in local time.
    const char *DATA3 = R"({"state":"x","attributes":{"script":3,"heard":"2026-12-22T14:18:00-05:00","session":{"percent":1},"week":{"percent":2},"data":{"script":3,"at":"2026-12-22T19:10:05Z",
        "session":{"percent":27,"resets_at":"2026-12-23T00:00:00Z"},"week":{"percent":54,"resets_at":null},"claude":{"waiting":1,"project":"aa","since":"2026-12-22T19:16:00Z","newest":"2026-12-22T19:16:00Z",
        "sessions":[{"is":"waiting","for":"permission","since":"2026-12-22T19:16:00Z","project":"aa"},{"is":"nonsense"},{"is":"busy","since":"2026-12-22T18:00:00Z"},{"is":"waiting","for":"x","project":7},
                    {"is":"done","since":5},{"is":"open"},{"is":"done"}]}}}})";
    CHECK(parseUsage(DATA3, -300, h.ownUsage, h.sessions, now) && !leftByOldScript(DATA3) && h.sessions.script == 3);
    CHECK(h.limits().session.percent == 27 && h.limits().session.resetsAt == at("2026-12-22T19:00") && h.sessions.at == at("2026-12-22T14:18"));
    const Session *list = h.sessions.list;
    CHECK(h.sessions.count == Sessions::MOST && list[0].is == Session::WAITS && list[0].waitsFor == Session::PERMISSION && list[0].since == at("2026-12-22T14:16") && std::string(list[0].project) == "aa");
    CHECK(list[1].is == Session::WORKS && list[1].since == at("2026-12-22T13:00") && !list[1].project[0] && list[2].waitsFor == Session::YOU && list[3].since == NEVER && list[4].is == Session::OPEN);
    Sessions other = h.sessions;
    CHECK(other.sameList(h.sessions));
    other.list[1].since++;
    CHECK(!other.sameList(h.sessions) && other.looksLike(h.sessions));
    other.count = 0;
    CHECK(!other.sameList(h.sessions));
    CHECK(parseUsage(R"({"attributes":{"script":2,"at":"2026-12-22T14:10","session":{"percent":1},"week":{"percent":2},"claude":null}})", 0, h.ownUsage, h.sessions, now));
    CHECK(h.sessions.at == NEVER && !h.sessions.wait(now));                                     // nobody watches the sessions
    const char *OLD = R"({"state":"x","attributes":{"session":{"percent":1,"resets_at":null},"week":{"percent":2,"resets_at":null}}})";
    CHECK(!parseUsage(OLD, 0, h.ownUsage, h.sessions, now) && leftByOldScript(OLD) && leftByOldScript(R"({"state":"unavailable","attributes":{"restored":true}})"));
    CHECK(!leftByOldScript("") && !leftByOldScript(R"({"state":"unknown","attributes":{}})"));

    // Only one of the two ways counts, and Home Assistant does not touch the other.
    s.usage = {true, {1, NEVER}, {2, NEVER}, NEVER};
    CHECK(s.limits().week.percent == 54);
    s.ownUsage.known = false;
    CHECK(s.limits().week.percent == 2);                                                        // of an older script
    s.options.claude = true;
    CHECK(!s.limits().known);
    s.ownUsage.known = true;
    CHECK(parseState(R"({"state":"ok","attributes":{}})", s) && s.limits().week.percent == 54 && !s.usage.known);
}

// What Home Assistant sent looks the same after deep sleep.
static void testPacking() {
    const Minutes now = at("2026-12-22T14:20");
    static uint8_t first[W * H / 2];
    for (const char *json : {DATA, SPOOLS}) {
        State s;
        CHECK(parseState(json, s));
        const std::string packed = packState(s, 3000);
        CHECK(!packed.empty() && packed.size() < strlen(json) / 2);
        State back;
        back.place = "Oslo";
        CHECK(unpackState(packed, back) && back.ready == s.ready && back.place == "Oslo");
        CHECK(back.mailError == s.mailError && back.waitingSince == s.waitingSince && back.usage.week.resetsAt == s.usage.week.resetsAt);
        CHECK(packState(back, 3000) == packed);
        back.place = "";
        for (Page page : {PAGE_MAIN, PAGE_CALENDAR, PAGE_PRINTER, PAGE_MAIL, PAGE_CLAUDE}) {
            Screen(frame, s, now).draw(page);
            memcpy(first, frame, sizeof(first));
            Screen(frame, back, now).draw(page);
            CHECK(!memcmp(first, frame, sizeof(first)));
        }

        // Switched off and on again without asking anew.
        State off;
        off.options.printer = off.options.calendar = off.options.mail = false;
        CHECK(unpackState(packed, off) && off.printer.status == Printer::NONE && off.printer.ams.empty() && off.calendar.empty() && off.mail.empty() && !off.mailError);
        off.options = Options();
        CHECK(unpackState(packed, off) && off.calendar.size() == s.calendar.size() && off.printer.ams.size() == s.printer.ams.size());

        // Damaged: any shorter piece is refused, any other bytes are at least harmless.
        for (size_t i = 0; i < packed.size(); i++) {
            CHECK(!unpackState(packed.substr(0, i), back));
            for (int bit = 0; bit < 8; bit++) {
                std::string other = packed;
                other[i] ^= 1 << bit;
                State any;
                unpackState(other, any);
            }
        }
    }

    // Too much: the last events go, letters stay whole.
    State full;
    for (int i = 0; i < 300; i++) full.calendar.push_back({now + i, now + i + 30, false, std::string(i % 7, 'a') + "Встреча с очень длинным названием, которое никуда не помещается, и ещё немного, и ещё столько же, чтобы точно не поместилось"});
    const std::string packed = packState(full, 3000);
    State back;
    CHECK(packed.size() <= 3000 && packed.size() > 2700 && unpackState(packed, back) && back.calendar.size() > 15);
    for (size_t i = 0; i < back.calendar.size(); i++) {
        const std::string &title = back.calendar[i].title;
        CHECK(back.calendar[i].start == now + (int)i && title.size() <= 150 && !full.calendar[i].title.compare(0, title.size(), title));
        CHECK((full.calendar[i].title[title.size()] & 0xC0) != 0x80);
    }
}

// The layout that the owner has chosen.
static void testLayout() {
    const Minutes now = at("2026-12-22T14:20");
    State s;
    parseState(DATA, s);
    for (const Widget *w : WIDGETS) s.options.main += std::string(" ") + w->key;
    addSamples(s, now);
    s.mail = {{"A", 3}};                            // the one in DATA does not answer
    s.letters = {{now - 5, "Anna", "Invoice", "A"}};
    auto widths = [&](const char *main) {
        s.options.main = main;
        std::string out;
        for (const auto &c : Screen(frame, s, now).columns()) {
            out += std::to_string(c.width);
            for (const Widget *w : c.stack) out += w->key[0];
        }
        return out;
    };
    CHECK(widths("wide-halves calendar printer mail") == "4c2pm" && widths("halves-wide printer mail weather") == "2pm4w");
    CHECK(widths("three calendar weather mail") == "2c2w2m" && widths("wide-one weather calendar") == "4w2c" && widths("whole mail") == "6m");
    // Nobody, somebody unknown and too few.
    CHECK(widths("three - weather mail") == "4w2m" && widths("three calendar - mail") == "4c2m" && widths("three - - mail") == "6m");
    CHECK(widths("wide-halves calendar - mail") == "4c2m" && widths("wide-halves calendar") == "6c" && widths("wide-halves - nonsense mail") == "6m");
    CHECK(widths("three - - -") == "" && widths("whole") == "" && widths("whole ") == "");
    // Claude is wide where it was put, if a computer tells its sessions, also while there are none.
    CHECK(widths("wide-one claude calendar") == "4c2c" && widths("whole claude") == "6c");
    s.sessions.count = s.sessions.waiting = 0;
    CHECK(widths("wide-one claude calendar") == "4c2c" && widths("") == widths("nonsense"));
    s.sessions = Sessions();
    // The printer has nothing to say in a wide place, nor has Claude without that: others take it, or nobody.
    CHECK(widths("wide-one claude calendar") == "2c4c" && widths("halves-wide mail claude printer") == "4mc2p");
    CHECK(widths("three calendar printer -") == "4c2p" && widths("three - claude weather") == "2c4w");
    CHECK(widths("whole claude") == "2c" && widths("three printer - claude") == "2p2c" && widths("wide-one - printer") == "2p");
    s.options.main = "three printer - claude";
    CHECK(Screen(frame, s, now).columns()[1].at == 4);
    const std::string free = widths("");
    CHECK(!free.empty() && widths("nonsense calendar") == free && widths(" ") == free && widths("wide calendar") == free && widths("whole-page mail") == free);
    // A widget that has nothing to show now.
    const State all = s;
    s.calendar.clear();
    CHECK(widths("wide-halves calendar printer mail") == "6pm" && widths("three printer calendar mail") == "2p4m");
    s.letters.clear();                              // only the numbers, from Home Assistant
    CHECK(widths("wide-halves calendar printer mail") == "2pm" && widths("three printer calendar mail") == "2p2m");

    // Without a choice, for everything that can be there: calendar, printer, mail, weather, Claude.
    auto automatic = [&](const char *there) {
        s = all;
        auto has = [&](char c) { return strchr(there, c) != nullptr; };
        s.options.calendar = has('c'), s.options.printer = has('p'), s.options.mail = has('m'), s.options.weather = has('w'), s.options.limits = has('l');
        leaveOut(s);
        return widths("");
    };
    CHECK(automatic("cpmwl") == "2c2p2cm" && automatic("cpmw") == "4c2pm" && automatic("cmw") == "4c2m" && automatic("cw") == "6c");
    CHECK(automatic("pwl") == "2w2p2c" && automatic("pmwl") == "2w2p2cm" && automatic("wl") == "4w2c" && automatic("mw") == "4w2m");
    CHECK(automatic("pl") == "2p2c" && automatic("l") == "2c" && automatic("ml") == "2c4m" && automatic("pml") == "2p2c2m" && automatic("m") == "6m" && automatic("") == "");
    // It never overlaps or leaves the page.
    for (int mix = 0; mix < 32; mix++) {
        std::string there;
        for (int i = 0; i < 5; i++) if (mix >> i & 1) there += "cpmwl"[i];
        automatic(there.c_str());
        int end = 0;
        for (const auto &c : Screen(frame, s, now).columns()) {
            CHECK(c.at >= end && !c.stack.empty());
            end = c.at + c.width;
        }
        CHECK(end <= 6);
    }
    s = all;

    // Every widget stays inside of every size, whatever it has to say.
    const Span spans[] = {{M, M + COLUMN}, {M + COLUMN + GAP, W - M}, {M, W - M}, {M, M + 436}};
    for (int mix = 0; mix < 32; mix++) {
        State full;
        full.options.russian = mix & 1;
        full.options.hours12 = mix & 2;
        if (!(mix & 4)) parseState(mix & 16 ? SPOOLS : DATA, full);
        full.options.main = " calendar printer mail weather claude";
        addSamples(full, now);
        if (mix & 8) {
            const std::string longest(100, 'W');
            for (Event &e : full.calendar) e.title = longest;
            for (Mailbox &m : full.mail) m.name = longest, m.unread = 5000;
            for (Letter &l : full.letters) l.from = l.subject = l.mailbox = longest;
            full.printer.job = longest;
            full.printer.error = mix & 1 ? longest : longest.substr(0, 30) + " " + longest.substr(0, 30) + " " + longest;
            for (Ams &a : full.printer.ams) for (Slot &slot : a.slots) slot.type = longest;
            full.printer.status = mix & 16 ? Printer::FAILED : Printer::PAUSED;
            full.usage.session.percent = full.usage.week.percent = 100;
            full.sessions.count = Sessions::MOST;
            full.sessions.waiting = 100;
            for (Session &one : full.sessions.list) {
                memset(one.project, 'W', sizeof(one.project) - 1);
                one.is = mix & 16 ? Session::WAITS : Session::WORKS;
                one.waitsFor = Session::PERMISSION;
                one.since = now - (mix & 2 ? 5 : DAY);
            }
            Screen(frame, full, now).draw(PAGE_CLAUDE);
        } else if (mix & 16) {
            full.sessions.count = full.sessions.waiting = 0;
        }
        Screen view(frame, full, now);
        for (const Widget *w : WIDGETS) {
            CHECK(w->hasBlock(view));
            for (const Span &span : spans) {
                for (int height : {HALF, 198, 256}) {
                    if (height <= HALF && span.x1 - span.x0 > 436) continue;
                    if (span.x1 - span.x0 > 436 && !w->spreads) continue;
                    memset(frame, 0xFF, sizeof(frame));
                    const int top = 200;
                    w->block(view, top, top + height, span);
                    bool inside = false, outside = false;
                    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
                        if ((frame[(y * W + x) / 2] >> (x & 1 ? 4 : 0) & 15) == 15) continue;
                        (y >= top && y < top + height + 11 && x >= span.x0 - 8 && x <= span.x1 + 1 ? inside : outside) = true;
                    }
                    CHECK(inside);
                    if (outside) printf("%s, %d wide, %d high, mix %d\n", w->key, span.x1 - span.x0, height, mix);
                    CHECK(!outside);
                }
            }
        }
    }

    // The picture for the settings page.
    State empty;
    empty.options.main = "three weather claude printer";
    addSamples(empty, now);
    CHECK(empty.calendar.empty() && empty.weather.known(now) && Screen(frame, empty, now).columns().size() == 3);
    uint8_t header[BITMAP_HEADER];
    bitmapHeader(header, false);
    CHECK(header[0] == 'B' && header[54] == 0 && header[54 + 15 * 4] == 255 && header[10] == BITMAP_HEADER);
}

// Mail comes every 10 minutes, the rest once an hour.
static void testOccasions() {
    auto due = [](Minutes at, Minutes now, int interval, int every) {
        Feed f;
        f.askedAt = at;
        return f.due(now, interval, every);
    };
    CHECK(due(NEVER, 100, 60, 10) && due(200, 100, 60, 10));
    CHECK(!due(100, 110, 60, 10) && !due(100, 150, 60, 10) && due(100, 160, 60, 10));
    CHECK(due(100, 110, 10, 10) && due(100, 109, 10, 10) && !due(100, 102, 10, 10));
    CHECK(due(100, 100 + DAY, 60, DAY));

    // One source that fails does not make the others come more often or later.
    Feed home, sky, mail;
    int homeAsked = 0, skyAsked = 0, mailAsked = 0, outings = 0;
    for (Minutes now = 1000, next = now; now < 1000 + 600; now++) {
        if (now < next) continue;
        outings++;
        if (home.due(now, 10, 10)) home.asked(now, true), homeAsked++;
        if (sky.due(now, 30, 10)) sky.asked(now, false), skyAsked++;
        if (mail.due(now, 30, 10)) mail.asked(now, true), mailAsked++;
        next = std::min(home.next(10), std::min(sky.next(30), mail.next(30)));
        CHECK(next > now);
    }
    CHECK(homeAsked == 60 && mailAsked == 20 && skyAsked < 20 && outings <= 62 && sky.failures == skyAsked);

    Letters a, b;
    Letters::Letter one = {1000, 1, "Anna", "Hello"};
    a.add(one);
    b.add(one);
    b.at = 5;
    CHECK(a.looksLike(b));
    b.unread[4] = -1;
    CHECK(!a.looksLike(b));
    b = a;
    strcpy(b.letters[0].subject, "Hell");
    CHECK(!a.looksLike(b));
}

static void testJournal() {
    constexpr int ALL = JournalFlash::SECTOR * JournalFlash::SECTORS, IN_SECTOR = JournalFlash::SECTOR / sizeof(Entry);
    constexpr uint32_t NOW = 1798000000;
    static uint8_t cells[ALL];
    memset(cells, 0xFF, ALL);
    int erased = 0, room = ALL;                     // how many bytes until the power goes
    JournalFlash flash = {
        [&](int at, void *to, int size) { return at + size <= ALL && memcpy(to, cells + at, size); },
        [&](int at, const void *from, int size) {
            CHECK(at >= 0 && at + size <= ALL);
            for (int i = 0; i < size && room > 0; i++, room--) {
                CHECK(cells[at + i] == 0xFF);       // flash cannot be written twice
                cells[at + i] &= static_cast<const uint8_t *>(from)[i];
            }
            return true;
        },
        [&](int at) {
            CHECK(at % JournalFlash::SECTOR == 0);
            erased++;
            memset(cells + at, 0xFF, JournalFlash::SECTOR);
            return true;
        }};
    CHECK(lastEntries(flash, 10).empty());
    for (int i = 0; i < 5000; i++) {
        room = ALL;
        addEntry(flash, NOW + i, FETCH_FAILED, FROM_HOME, i);
        auto last = lastEntries(flash, 3);
        CHECK(last.size() == (size_t)std::min(i + 1, 3) && last[0].b == i && last[0].number == (uint32_t)i && last[0].at == NOW + i);
        CHECK((int)lastEntries(flash, 9999).size() >= std::min(i + 1, IN_SECTOR * 3));      // rotation takes only the oldest
    }
    CHECK(erased == (5000 - 1) / IN_SECTOR - 3);

    // The power goes in the middle of an entry, at any byte of it.
    for (int left = 0; left < 16; left++) {
        const int before = lastEntries(flash, 1)[0].b;
        room = left;
        addEntry(flash, NOW, STARTED, 1, 77);
        room = ALL;
        addEntry(flash, NOW, STARTED, 1, before + 1);
        const auto last = lastEntries(flash, 2);
        CHECK(last[0].b == before + 1 && last[1].b == before);
    }

    // What other firmware has left there is no journal.
    for (int fill : {0x00, 0x20, 0x55, 0xA5}) {
        memset(cells, fill, ALL);
        CHECK(lastEntries(flash, 10).empty());
        addEntry(flash, 0, SETTINGS_SAVED, 0, 0);
        addEntry(flash, NOW, HUNG, 0, 0);
        CHECK(lastEntries(flash, 10).size() == 2);
    }

    CHECK(versionCode("0.2.2") == 202 && versionCode("1.10.3") == 11003 && versionCode("The new version") == 0 && versionText(11003) == "1.10.3");
    CHECK(describe({0, 0, STARTED, 0, 4, 202}) == "Start of version 0.2.2: crash (4)");
    CHECK(describe({0, 0, FETCH_WORKS, 0, 3, FROM_WEATHER + 1}) == "The weather service works again after 3 failed tries");
    CHECK(describe({0, 0, FETCH_WORKS, 0, 3, 0}) == "A source works again after 3 failed tries");
    CHECK(describe({0, 0, FETCH_FAILED, 0, FROM_HOME, 401}) == "Home Assistant failed: it refused the token (401)");
    CHECK(mailReason(WRONG_PASSWORD) == 2 && mailReason("mail.example.org does not answer") == 1 && mailReason("anything") == 0);
    const std::string refused = describe({0, 0, MAIL_FAILED, 0, 2, mailReason("the server refused: anna@example.org is blocked")});
    CHECK(refused == "Mailbox 2 failed: refused");
    const int broke = installReason("The connection broke at 43%");
    CHECK(describe({0, 0, NOT_INSTALLED, 0, (int16_t)broke, 1501}) == "Could not install version 0.15.1: connection broke");
    CHECK(describe({0, 0, NOT_INSTALLED, 0, 0, 1500}) == "Could not install version 0.15.0" && installReason("anything") == 1);
    CHECK(describe({0, 0, DOWNLOAD_BROKE, 0, -61, 43 + SILENT * 256}) == "The download stopped at 43%: GitHub went silent, Wi-Fi -61 dBm");
    CHECK(describe({0, 0, DOWNLOAD_BROKE, 0, -61, 0 - 11 * 256}) == "The download stopped at 0%: no answer in time (-11), Wi-Fi -61 dBm");
    // Every cause is there in words, not only as a number.
    CHECK(describe({0, 0, FETCH_WORKS, 0, 1, FROM_TIME + 1}) == "The time server works again after 1 failed try");
    CHECK(describe({0, 0, FETCH_FAILED, 0, FROM_WIFI, 202 + (71 << 16)}) == "Wi-Fi failed: the router refused the sign-in (202, -71 dBm)");
    CHECK(describe({0, 0, FETCH_FAILED, 0, FROM_WIFI, 201}) == "Wi-Fi failed: the network was not found (201)");
    CHECK(describe({0, 0, FETCH_FAILED, 0, FROM_WEATHER, NO_NAME}) == "The weather service failed: the name of the server was not found (DNS)");
    CHECK(describe({0, 0, FETCH_FAILED, 0, FROM_UPDATES, -9984}) == "The search for updates failed: its certificate was refused (-9984)");
    CHECK(describe({0, 0, FETCH_FAILED, 0, FROM_WEATHER, 503}) == "The weather service failed: it has a fault of its own (503)");
    CHECK(describe({0, 0, FETCH_FAILED, 0, FROM_WEATHER, 1}) == "The weather service failed: code 1");       // before 0.15.2
    for (int code = -40000; code < 600; code++) {
        if (code < 0 || code >= 100 || (code >= BROKE_OFF && code <= NO_RELEASE)) CHECK(faultText(FROM_HOME, code).compare(0, 4, "code") != 0);
        CHECK(!faultText(FROM_WIFI, abs(code)).empty());
    }
    CHECK(describe({0, 0, STARTED, 0, 4 + DRAWING * 256, 1502}) == "Start of version 0.15.2: crash while drawing on the screen (4)");
    CHECK(describe({0, 0, HUNG, 0, ASKING_MAIL, 0}) == "It hung while reading the mail and was restarted");
    CHECK(describe({0, 0, HUNG, 0, 0, 0}) == "It hung and was restarted");
    CHECK(describe({0, 0, CRASHED, 0, 29, 0x42001234}) == "The crash was at 0x42001234: it used a wrong address in memory (28)");
    CHECK(describe({0, 0, WENT_BACK, 0, NO_WIFI, 1502}) == "Went back from version 0.15.2: it could not join the Wi-Fi");
    CHECK(describe({0, 0, TROUBLE, 0, BUTTON_STUCK, 21}) == "A button stays pressed, the board ignores it (GPIO21)");
    CHECK(describe({0, 0, TROUBLE, 0, STACK_TIGHT, 700}) == "The stack is almost full, 700 bytes left");
    CHECK(describe({0, 0, CRASHED, 0, 1 + BY_ITSELF, 0x42069bba}).find("the stack was full") != std::string::npos);
    CHECK(describe({0, 0, TURNED, 0, 0, 0}) == "Turned off in the menu" && describe({0, 0, TURNED, 0, 1, 0}) == "Turned on with a button");
    const std::string later = "cannot sign in [UNAVAILABLE]";
    CHECK(describe({0, 0, MAIL_FAILED, 0, 1, mailReason(later) + (100 + mailCode(later)) * 256}) == "Mailbox 1 failed: cannot sign in, it says UNAVAILABLE");
    CHECK(describe({0, 0, MAIL_FAILED, 0, 1, 1 - 9984 * 256}) == "Mailbox 1 failed: does not answer, its certificate was refused (-9984)");
    for (int event = 0; event < 256; event++) {
        for (int n : {-40000, -1, 0, 1, 99, 1 << 30}) CHECK(!describe({0, 0, (Incident)event, 0, (int16_t)n, n}).empty());
    }
}

static const char FORECAST[] = R"({"current":{"apparent_temperature":-8.1,"relative_humidity_2m":82,"wind_speed_10m":5.1},
    "hourly":{"time":["2026-12-22T14:00","2026-12-22T15:00","2026-12-22T16:00"],"temperature_2m":[-3.4,-10.6,null],"weather_code":[73,0,3],"is_day":[1,0,0]},
    "daily_units":{"temperature_2m_min":"°F"},
    "daily":{"time":["2026-12-22","2026-12-23"],"temperature_2m_min":[-6.2,-7],"temperature_2m_max":[-1.1,104],"weather_code":[73,95],
             "precipitation_probability_max":[90,null],"sunrise":["2026-12-22T07:10",null],"sunset":["2026-12-22T16:14",null]}})";

static void testWeather() {
    Weather w;
    Minutes now = at("2026-12-22T14:20");
    CHECK(!parseForecast("<html>", now, w) && !parseForecast("{}", now, w) && !parseForecast("", now, w) && !w.known(now));
    CHECK(parseForecast(FORECAST, now, w) && w.known(now) && w.fahrenheit && w.at == now);
    CHECK(w.feels == -8 && w.wind == 5 && w.humidity == 82 && w.hourCount == 2 && w.dayCount == 2);
    CHECK(w.hour(now)->degrees == -3 && w.hour(now)->light && w.hour(now + 60)->degrees == -11 && !w.hour(now + 60)->light);
    CHECK(!w.hour(now + 120) && !w.hour(now - 60) && !w.day(now + 2 * DAY) && !w.day(now - DAY));
    CHECK(w.day(now)->rain == 90 && w.day(now)->sunset == 16 * 60 + 14 && w.day(now + DAY)->rain == -1 && w.day(now + DAY)->sunrise == -1);
    CHECK(iconOf(0, true) == ICON_SUN && iconOf(1, false) == ICON_MOON && iconOf(2, false) == ICON_PARTLY_NIGHT && iconOf(65, true) == ICON_RAIN);
    CHECK(iconOf(86, true) == ICON_SNOW && iconOf(82, true) == ICON_RAIN && iconOf(99, true) == ICON_STORM && iconOf(48, true) == ICON_FOG);

    // A short forecast, extreme numbers and every mix of blocks stay inside the frame.
    State s;
    parseState(SPOOLS, s);
    s.weather = w;
    s.place = "A place with a very long name, longer than there is room for on the screen";
    CHECK(parseState(DATA, s) && s.weather.known(now) && !s.place.empty());     // Home Assistant does not wipe it
    for (int degrees : {-128, -3, 0, 104}) {
        for (auto &h : s.weather.hours) h.degrees = degrees;
        for (int mix = 0; mix < 64; mix++) {
            State part = s;
            if (mix & 1) part.calendar.clear();
            if (mix & 2) part.printer.status = Printer::NONE;
            if (mix & 4) part.usage.known = true;
            if (mix & 8) part.mail.assign(mix & 1 ? 9 : 2, Mailbox{"A mailbox", 12345});
            part.options.hours12 = mix & 16;
            part.options.russian = mix & 32;
            for (int page = 0; page < PAGE_COUNT; page++) {
                Screen screen(frame, part, now);
                screen.battery = mix;
                if (screen.has((Page)page)) screen.draw((Page)page);
            }
        }
    }
    CHECK(Screen(frame, s, now).has(PAGE_WEATHER) && !Screen(frame, s, now + 120).has(PAGE_WEATHER));

    Place p;
    const char *places = R"({"results":[{"name":"Springfield","latitude":37.2,"longitude":-93.3,"country_code":"US","country":"United States","admin1":"Missouri"},
        {"name":"Springfield","latitude":39.8,"longitude":-89.6,"country_code":"US","country":"United States","admin1":"Illinois"}]})";
    CHECK(parsePlace(places, "Springfield", p) && p.latitude > 37 && p.latitude < 38);
    CHECK(parsePlace(places, "springfield, illinois", p) && p.latitude > 39 && p.name == "Springfield");
    CHECK(!parsePlace(places, "Springfield, Ohio", p) && !parsePlace("{}", "X", p) && !parsePlace("<", "X", p));
    CHECK(placePath(" São Paulo , BR") == "/v1/search?count=20&name=%53%C3%A3%6F%20%50%61%75%6C%6F");
    CHECK(placePath("Уфа") == "/v1/search?count=20&name=%D0%A3%D1%84%D0%B0&language=ru");
    CHECK(forecastPath({"", 42.3584f, -71.0598f}, true).find("latitude=42.36&longitude=-71.06&") != std::string::npos);
}

// A mail server that answers with `script`, a few bytes at a time.
static std::string inbox(const std::string &script, Letters &out, std::string *sent = nullptr, bool primary = false) {
    size_t at = 0;
    std::string heard;
    MailLink link;
    link.read = [&](char *to, int size) {
        int n = std::min<size_t>({script.size() - at, (size_t)size, 5});
        memcpy(to, script.data() + at, n);
        at += n;
        return n;
    };
    link.write = [&](const std::string &text) { heard += text; return true; };
    std::string error = readInbox(link, "a@example.org", "p\"w\\", primary, true, 1, out);
    if (sent) *sent = heard;
    return error;
}

static void testMail() {
    const std::string hello = "* OK hi\r\n", in = hello + "* CAPABILITY X\r\na1 OK in\r\n* 7 EXISTS\r\na2 OK read-only\r\n";
    auto fetched = [](const char *date, const std::string &headers) {
        return std::string("* 1 FETCH (UID 5 INTERNALDATE \"") + date + "\" BODY[HEADER.FIELDS (FROM SUBJECT)] {" + std::to_string(headers.size()) + "}\r\n" + headers + ")\r\n";
    };
    Letters l;
    std::string sent;
    CHECK(inbox(in + "* SEARCH 1 2 3 40 50 60\r\na3 OK\r\n" +
                fetched("24-Dec-2026 09:00:00 -0500", "From: Bob <bob@example.org>\r\nSubject: a5 OK\r\n not the end\r\n\r\n") +
                fetched("25-Dec-2026 00:30:00 +0100", "Subject: =?utf-8?B?0J/RgNC4?=\r\n =?utf-8?B?0LLQtdGC?=\r\nFrom: <x@example.org>\r\n\r\n") +
                "a4 OK\r\n* BYE\r\na5 OK\r\n", l, &sent, true).empty());
    CHECK(l.unread[1] == 6 && l.count == 2 && !strcmp(l.letters[0].subject, "Привет") && !strcmp(l.letters[0].from, "x@example.org"));
    CHECK(!strcmp(l.letters[1].from, "Bob") && !strcmp(l.letters[1].subject, "a5 OK not the end") && l.letters[1].box == 1);
    CHECK(l.letters[1].at == 1798120800 && l.letters[0].at == l.letters[1].at + 34200);
    CHECK(sent.find("LOGIN \"a@example.org\" \"p\\\"w\\\\\"") != std::string::npos && sent.find("X-GM-RAW") != std::string::npos);
    CHECK(sent.find("UID FETCH 2,3,40,50,60 (") != std::string::npos && sent.find("BODY.PEEK") != std::string::npos);

    // Nothing unread, refusals, a broken line and nonsense.
    Letters none;
    CHECK(inbox(in + "* SEARCH\r\na3 OK\r\n", none).empty() && none.unread[1] == 0 && !none.count);
    CHECK(inbox(hello + "a1 NO [AUTHENTICATIONFAILED] a@example.org\r\n", none) == WRONG_PASSWORD);
    CHECK(inbox(hello + "a1 NO [UNAVAILABLE] a@example.org, later\r\n", none) == "cannot sign in [UNAVAILABLE]");
    CHECK(inbox(hello, none) == "the server broke off");                    // not a bad password or inbox
    CHECK(!inbox("", none).empty() && !inbox("* BYE busy\r\n", none).empty() && !inbox(in, none).empty());
    CHECK(!inbox(in + "* SEARCH 1\r\na3 OK\r\n* 1 FETCH (X {4000000000}\r\nabc", none).empty());
    CHECK(!inbox(std::string(100000, 'x'), none).empty() && !none.count);

    // Only the newest stay, in order.
    for (uint32_t i = 0; i < 20; i++) {
        Letters::Letter letter{};
        letter.at = i * 7 % 20;
        none.add(letter);
    }
    CHECK(none.count == Letters::COUNT);
    for (int i = 0; i < none.count; i++) CHECK(none.letters[i].at == 19u - i);

    CHECK(decodeHeader(" plain  text ") == "plain text" && decodeHeader("=?utf-8?Q?a_=3D=?= b") == "a == b" && decodeHeader("=?x") == "=?x");
    CHECK(decodeHeader("=?koi8-r?B?8NLJ18XU?=") == "Привет" && decodeHeader("=?windows-1251?Q?=CF=F0=E8=E2=E5=F2?=") == "Привет");
    CHECK(decodeHeader("=?utf-8?Q?=D0?= =?utf-8?Q?=9F?=") == "П" && decodeHeader("=?iso-8859-1?q?caf=E9?=") == "café");
    CHECK(mailServer("A@GMail.com") == "imap.gmail.com" && mailServer("a@example.org").empty() && mailServer("a").empty());
    CHECK(mailRefuses("a@gmail.com").empty() && !mailRefuses("a@outlook.com").empty() && !mailRefuses("a@proton.me").empty() && !mailRefuses("gmail.com").empty());

    // On the screen, next to mailboxes of Home Assistant.
    State s;
    Minutes now = at("2026-12-22T14:20");
    CHECK(!Screen(frame, s, now).has(PAGE_MAIL));
    s.ownMail = {{"own", 3}, {"silent", -1}};
    for (int i = 0; i < 9; i++) s.letters.push_back({now - i * 700, std::string(i * 6, 'W'), std::string(i * 15, 'W'), std::string(i * 3, 'M')});
    CHECK(parseState(DATA, s) && s.ownMail.size() == 2 && s.letters.size() == 9 && s.mail.size() == 1);
    for (int mix = 0; mix < 4; mix++) {
        s.options.russian = mix & 1;
        s.options.hours12 = mix & 2;
        CHECK(Screen(frame, s, now).has(PAGE_MAIL));
        Screen(frame, s, now).draw(PAGE_MAIL);
        Screen(frame, s, now).draw(PAGE_MAIN);
    }
}

static void testMenu() {
    State s;
    Screen::Menu menu;
    menu.begin(false);
    CHECK(menu.selected == Screen::REFRESH);
    menu.previous();
    CHECK(menu.selected == Screen::BACK);
    menu.next();
    int steps = 0;
    do {
        menu.next();
        steps++;
        CHECK(menu.selected != Screen::INSTALL);
    } while (menu.selected != Screen::REFRESH && steps < 20);
    CHECK(steps == Screen::CHOICE_COUNT - 1);

    menu.newVersion = "10.20.30";
    menu.begin(true);
    CHECK(menu.selected == Screen::REFRESH);
    menu.previous();
    CHECK(menu.selected == Screen::INSTALL);
    menu.previous();
    CHECK(menu.selected == Screen::BACK);
    menu.begin(false);
    CHECK(menu.selected == Screen::INSTALL);
    for (int mix = 0; mix < 8; mix++) {
        s.options.russian = mix & 1;
        s.options.dark = mix & 2;
        s.options.hours12 = s.options.night = mix & 4;
        for (int i = 0; i < Screen::CHOICE_COUNT; i++, menu.next()) {
            Screen screen(frame, s, 0);
            screen.caseButtons = mix & 1;
            screen.drawMenu(menu);
            CHECK(!i || memcmp(frame, other, FRAME_BYTES));
            memcpy(other, frame, FRAME_BYTES);
        }
        CHECK(menu.selected == Screen::INSTALL);
        Screen off(frame, s, 0);
        off.caseButtons = mix & 4;
        off.drawOff();
        CHECK(memcmp(frame, other, FRAME_BYTES));
        for (int i = 0; i <= 10; i++) {
            Screen(frame, s, 0).drawInstall(i % 2 ? "" : "10.20.30", i * 10, i + mix * 1000000000u);
            CHECK(memcmp(frame, other, FRAME_BYTES));
            memcpy(other, frame, FRAME_BYTES);
        }
        // Each step looks different, and the longest texts stay in the frame.
        static const Text WHAT = {"Home Assistant", "Home Assistant"};
        for (int step = 0; step < 6; step++) {
            Screen::Start start;
            start.version = mix & 1 ? "10.20.30" : "";
            start.network = std::string(32, 'W');
            start.joined = step > 2;
            if (step == 3) start.getting = &WHAT;
            if (step == 1 || step == 2 || step == 5) start.problem = "Cannot join " + start.network + ". Check the password";
            start.minutes = step == 1 ? 5 : 0;
            Screen(frame, s, 0).drawStart(start);
            CHECK(memcmp(frame, other, FRAME_BYTES));
            memcpy(other, frame, FRAME_BYTES);
        }
    }
}

static void testVersions() {
    CHECK(newer("0.1.1", "0.1.0") && newer("v0.10.0", "0.9.9") && newer("1.0.0", "0.99.99"));
    CHECK(!newer("0.1.0", "0.1.0") && !newer("0.1.0", "0.2.0") && !newer("", "0.1.0") && !newer("1.0", "0.1.0") && !newer("9.0.0/..", "0.1.0"));
    CHECK(newer("999.0.0", VERSION));
    CHECK(latestRelease(R"([{"tag_name":"v0.3.0","draft":true,"assets":[{"name":"firmware.bin"}]},{"tag_name":"v0.2.0","prerelease":true,"assets":[]},
        {"tag_name":"v0.1.9","assets":[{"name":"notes.txt"},{"name":"firmware.bin"}]},{"tag_name":"v0.1.10","assets":[{"name":"firmware.bin"}]}])") == "0.1.10");
    CHECK(latestRelease("[]").empty() && latestRelease("").empty() && latestRelease(R"({"message":"rate limit"})").empty());
}

static void testDownload() {
    static uint8_t file[50001];
    for (size_t i = 0; i < sizeof(file); i++) file[i] = i * 7 + i / 256;
    constexpr int SIZE = sizeof(file);
    uint32_t time = 4294960000u;                    // the milliseconds run over on the way
    int at = 0, opened = 0, gone = 0, breakEvery = 0, code = 200;
    uint32_t silence = 0, silentUntil = 0;
    bool wrongPart = false;
    std::vector<uint8_t> got;
    std::vector<std::pair<int, int>> breaks;
    FileServer server;
    server.broke = [&](int percent, int why) { breaks.push_back({percent, why}); };
    server.now = [&] { return time; };
    server.wait = [&](uint32_t ms) { time += ms; };
    server.open = [&](int from, int &size, int &answer) {
        opened++;
        time += 500;
        answer = code;
        if (code != 200) return false;
        at = from;
        gone = 0;
        size = SIZE - (wrongPart ? 0 : from);
        return true;
    };
    server.read = [&](uint8_t *to, int size) {
        if (breakEvery && gone >= breakEvery) return -1;
        if (int(time - silentUntil) < 0) return 0;
        size = std::min(size, 1436);
        if (breakEvery) size = std::min(size, breakEvery - gone);
        memcpy(to, file + at, size);
        at += size, gone += size, time += 10;
        if (silence) silentUntil = time + silence;
        return size;
    };
    auto run = [&](Download &d) {
        got.clear();
        breaks.clear();
        opened = 0, silentUntil = time;
        return d.run(server, [&](uint8_t *data, int size) {
            CHECK(size == Download::PIECE || d.done + size == SIZE);
            got.insert(got.end(), data, data + size);
            time += 1000;                           // the screen
            return std::string();
        });
    };
    auto whole = [&] { return got.size() == SIZE && !memcmp(got.data(), file, SIZE); };

    Download good;
    CHECK(run(good) == "" && whole() && opened == 1 && breaks.empty());
    silence = 3000;                                 // was too much for readBytes()
    Download slow;
    CHECK(run(slow) == "" && whole() && opened == 1);
    silence = 0;
    for (int every : {1000, 4096, 5000, 49999}) {
        breakEvery = every;
        Download d;
        CHECK(run(d) == "" && whole() && (int)breaks.size() == opened - 1 && opened - 1 == (SIZE - 1) / every && breaks[0].second == HUNG_UP);
    }
    breakEvery = 0, silence = 20000;                // silent for longer than it waits, but each time a little arrives
    Download stubborn;
    CHECK((run(stubborn) != "" || whole()) && !breaks.empty() && breaks[0] == std::make_pair(2, (int)SILENT));
    silence = 0;

    code = 404;
    Download missing;
    CHECK(run(missing) == "GitHub does not answer (404)" && opened == 1 && breaks.size() == 1 && breaks[0].second == 404);
    code = -1;
    Download dead;
    CHECK(run(dead) == "GitHub does not answer (-1)" && opened == Download::TRIES);
    code = 200, breakEvery = 25000, wrongPart = true;       // the beginning again must never end up in the middle
    Download wrong;
    CHECK(run(wrong) == "The connection broke at 49%" && breaks[0].first == 49 && !memcmp(got.data(), file, got.size()));
    breakEvery = 0, wrongPart = false;
    Download full;
    CHECK(full.run(server, [](uint8_t *, int) { return std::string("no room"); }) == "no room");
}

int main() {
    testDownload();
    testState();
    testSpools();
    testClock();
    testWeather();
    testMail();
    testMenu();
    testVersions();
    testLayout();
    testBar();
    testNight();
    testSystemLine();
    testNotices();
    testOccasions();
    testLimits();
    testUsage();
    testPacking();
    testJournal();
    testZone();
    testSchedule();
    puts(failed ? "FAILED" : "OK");
    return failed != 0;
}
