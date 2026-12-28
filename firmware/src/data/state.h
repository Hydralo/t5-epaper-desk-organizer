#pragma once
#include <stdint.h>

#include <string>
#include <vector>

#include "data/weather.h"

// Local time in minutes since 1970.
using Minutes = int32_t;
constexpr Minutes NEVER = -1;
constexpr int DAY = 24 * 60;

struct Event {
    Minutes start, end;
    bool allDay;
    std::string title;
};

struct Mailbox {
    std::string name;
    int unread;                     // -1: this mailbox does not answer
};

// An unread message.
struct Letter {
    Minutes at;
    std::string from, subject, mailbox;
};

struct Limit {
    int percent;
    Minutes resetsAt;               // then it begins again at 0
};

// How much of the limits of a Claude plan is used.
struct Usage {
    bool known;
    Limit session, week;
    Minutes at;                     // when it was read, NEVER: just now

    bool fresh(Minutes now) const { return known && (at == NEVER || now - at < DAY); }
};
// One session of Claude Code.
struct Session {
    enum Is : uint8_t { WAITS, WORKS, DONE, OPEN } is = DONE;     // OPEN: nothing was asked yet
    enum For : uint8_t { YOU, PERMISSION, ANSWER } waitsFor = YOU;
    char project[42] = "";          // empty: not told
    Minutes since = NEVER;
};

// What the sessions of Claude Code on a computer want. Survives deep sleep.
struct Sessions {
    static constexpr int MOST = 5;
    int waiting = 0;                // how many need an answer
    char project[48] = "";          // the one that has been waiting for longest
    Minutes since = NEVER, newest = NEVER;      // when the first and the last of them began to wait
    char doneProject[48] = "";      // the one that has finished last after some work
    Minutes doneAt = NEVER;         // NEVER: none, or you have been there since
    Minutes at = NEVER;             // when the computer said so
    uint32_t news = 0;              // the number of this news, 0: the computer does not tell any
    int script = 0;                 // which claude_usage.sh says so, see SCRIPT
    int count = 0;                  // of the list: first who waits, then who works, who has finished, who is only open
    Session list[MOST] = {};

    // If the computer has gone, the question may have been answered on it.
    bool fresh(Minutes now) const { return at != NEVER && now - at < 60; }
    bool wait(Minutes now) const { return waiting > 0 && fresh(now); }
    bool looksLike(const Sessions &other) const;    // apart from the list
    bool sameList(const Sessions &other) const;
};
// Raised when an older script should be replaced. The same as in claude_usage.sh.
constexpr int SCRIPT = 4;
constexpr Usage NO_USAGE = {false, {0, NEVER}, {0, NEVER}, NEVER};

struct Slot {
    std::string type, color;        // type is empty: no spool
    int shade = 15;                 // of the filament on the screen, 0 black .. 15 white
    int remain = -1, grams = -1;    // percent and weight left, -1: unknown
    bool active = false;            // being printed with
};

// An AMS of any kind. Without a name: the spool holder of the printer.
struct Ams {
    std::string name;
    int humidity = -1, temperature = -1;    // -1: not measured
    int drying = 0;                         // minutes left
    std::vector<Slot> slots;
};

struct Printer {
    enum Status { NONE, PRINTING, PAUSED, FINISHED, FAILED } status = NONE;
    std::string job;
    std::string error;                              // what the printer says about it, in its own words
    int percent = 0, layer = 0, layers = 0;
    int nozzle = -1, bed = -1, chamber = -1;        // degrees, -1: not measured
    std::vector<Ams> ams;
    Minutes doneAt = NEVER;

    bool ended() const { return status == FINISHED || status == FAILED; }
    bool needsHelp() const { return status == PAUSED || (!error.empty() && !ended()); }
};

// What the owner chose on the settings page.
struct Options {
    bool russian = false;
    bool hours12 = false;                   // 4:05 PM instead of 16:05
    bool fahrenheit = false;
    int refreshMinutes = 10;
    int homeMinutes = 3;                    // then back to the main page, 0: never
    bool night = true;                      // no updates between these minutes of the day
    int nightStart = 23 * 60, nightEnd = 7 * 60;
    bool dark = false;                      // white on black
    // Widgets to show at all.
    bool calendar = true, printer = true, mail = true, weather = true, limits = true;
    bool claude = false;                    // ask a computer for the limits, not Home Assistant
    bool claudeNews = true;                 // tell when Claude waits or has finished and when a limit is near
    bool claudeNames = true;                // and in which project
    // A Layout and the key of a Widget for each of its places, such as
    // "wide-halves calendar printer mail". Anything else: the board decides.
    std::string main;
    // The keys of the widgets in the order of their pages. Those that are not in
    // it come after them, in the usual order.
    std::string pages;

    bool isNight(Minutes now) const;
    bool asksComputer() const { return limits && claude; }
};

// Everything the board knows, most of it from the attributes of one sensor.
struct State {
    Printer printer;
    std::vector<Event> calendar;
    std::vector<Mailbox> mail;
    Usage usage = NO_USAGE;
    bool waiting = false;           // Claude needs an answer
    std::string waitingProject, waitingMessage;
    Minutes waitingSince = NEVER;

    // Connected sources that fail: shown as "No data", unlike missing ones.
    bool printerError = false, calendarError = false, mailError = false, claudeError = false;

    bool ready = false;             // Home Assistant has filled the sensor

    // Not from Home Assistant: parseState() keeps these.
    Options options;
    Weather weather;
    std::string place;              // that the weather is for
    std::vector<Mailbox> ownMail;   // the mailboxes that the board reads itself
    std::vector<Letter> letters;    // the newest ones in them
    Usage ownUsage = NO_USAGE;      // from claude_usage.sh, straight or by way of Home Assistant
    Sessions sessions;              // the same

    const Usage &limits() const { return options.claude || ownUsage.known ? ownUsage : usage; }
};

// `json` is an entity from /api/states/<entity_id>, or only its attributes.
// Widgets that are switched off in out.options are left out.
// Returns false if it is not JSON or has the wrong shape.
bool parseState(const char *json, State &out);

// Forgets what belongs to them, wherever it came from.
void leaveOut(State &s);

// What came from Home Assistant, in a few bytes that survive deep sleep. If it is
// more than `most`, the last events of the calendar are left out.
std::string packState(const State &s, size_t most);
// Widgets that are switched off in out.options are left out. False if it is damaged.
bool unpackState(const std::string &packed, State &out);

// "2026-12-22T14:20..." or "2026-12-22"; NEVER if it is something else.
Minutes parseTime(const char *iso);

// The answer of claude_usage.sh, its times are UTC. `offset`: see offsetAt().
// Or the sensor that Home Assistant makes of it, with local times. False if it is
// something else.
bool parseUsage(const char *json, int offset, Usage &out, Sessions &sessions, Minutes now);

// "23:05" in minutes; -1 if it is something else.
int parseClock(const char *text);

// Is this the sensor of a script before 0.12.0, or what is left of it?
bool leftByOldScript(const char *json);

// Minutes to add to UTC. `zone` lists when the offset changes, as the setup page
// writes it: "-300 1773039600:-240 1793599200:-300". Empty means UTC.
int offsetAt(const char *zone, uint32_t utc);

struct Date {
    int year, month, day, weekday;          // month 1..12, weekday 0 = Monday
};
Date dateOf(Minutes t);
