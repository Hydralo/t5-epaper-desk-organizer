#pragma once
#include <stdint.h>

#include <string>
#include <vector>

// Local time in minutes since 1970. The board never needs a time zone: Home
// Assistant sends local times and its offset from UTC.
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

struct Limit {
    int percent;
    Minutes resetsAt;
};

struct Printer {
    enum Status { NONE, PRINTING, PAUSED, FINISHED, FAILED } status = NONE;
    std::string job;
    int percent = 0, layer = 0, layers = 0;
    Minutes doneAt = NEVER;
};

// Everything the board knows, filled from the attributes of one sensor.
struct State {
    Printer printer;
    std::vector<Event> calendar;
    std::vector<Mailbox> mail;
    bool hasLimits = false;
    Limit session{}, week{};
    bool waiting = false;           // Claude needs an answer
    std::string waitingProject, waitingMessage;
    Minutes waitingSince = NEVER;

    // Connected sources that fail: shown as "No data", unlike missing ones.
    bool printerError = false, calendarError = false, mailError = false, claudeError = false;

    bool ready = false;             // Home Assistant has filled the sensor
    bool russian = false;
    int refreshMinutes = 10;
    int nightStart = -1, nightEnd = -1;     // minutes of the day, -1: no pause
    int utcOffset = 0;                      // minutes

    bool isNight(Minutes now) const;
};

// `json` is an entity from /api/states/<entity_id>, or only its attributes.
// Returns false if it is not JSON or has the wrong shape.
bool parseState(const char *json, State &out);

// "2026-12-22T14:20..." or "2026-12-22"; NEVER if it is something else.
Minutes parseTime(const char *iso);

struct Date {
    int year, month, day, weekday;          // month 1..12, weekday 0 = Monday
};
Date dateOf(Minutes t);
