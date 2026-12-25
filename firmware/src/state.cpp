#include "state.h"

#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>

// Days since 1970 of a date and back, from Howard Hinnant's public-domain
// "chrono-Compatible Low-Level Date Algorithms".
static int daysFrom(int y, int m, int d) {
    y -= m <= 2;
    int era = y / 400, yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

Date dateOf(Minutes t) {
    int days = t / DAY, z = days + 719468;
    int era = z / 146097, doe = z - era * 146097;
    int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int month = mp + (mp < 10 ? 3 : -9);
    return {yoe + era * 400 + (month <= 2), month, doy - (153 * mp + 2) / 5 + 1, (days + 3) % 7};
}

Minutes parseTime(const char *iso) {
    int y, m, d, hour = 0, minute = 0;
    int got = iso ? sscanf(iso, "%4d-%2d-%2dT%2d:%2d", &y, &m, &d, &hour, &minute) : 0;
    if ((got != 3 && got != 5) || y < 1971 || y > 2100 || m < 1 || m > 12 || d < 1 || d > 31 ||
        hour < 0 || hour > 23 || minute < 0 || minute > 59) return NEVER;
    return daysFrom(y, m, d) * DAY + hour * 60 + minute;
}

int offsetAt(const char *zone, uint32_t utc) {
    int offset = 0, used = 0;
    if (sscanf(zone, "%d%n", &offset, &used) != 1) return 0;
    unsigned from;
    int next;
    for (zone += used; sscanf(zone, " %u:%d%n", &from, &next, &used) == 2 && utc >= from; zone += used) offset = next;
    return offset;
}

int parseClock(const char *text) {
    int hour, minute;
    if (!text || sscanf(text, "%2d:%2d", &hour, &minute) != 2) return -1;
    return hour < 0 || hour > 23 || minute < 0 || minute > 59 ? -1 : hour * 60 + minute;
}

static std::string str(JsonVariantConst v) {
    const char *s = v.as<const char *>();
    return s ? s : "";
}

bool Options::isNight(Minutes now) const {
    if (!night || nightStart == nightEnd) return false;
    int t = now % DAY;
    return nightStart < nightEnd ? t >= nightStart && t < nightEnd : t >= nightStart || t < nightEnd;
}

// "#RRGGBB", with or without the # and an alpha channel, as a gray level.
static int shadeOf(const std::string &color) {
    unsigned r, g, b;
    if (sscanf(color.c_str() + (color[0] == '#'), "%2x%2x%2x", &r, &g, &b) != 3) return 15;
    return (r * 30 + g * 59 + b * 11) * 15 / 25500;
}

static Ams amsUnit(JsonVariantConst v) {
    Ams out;
    out.name = str(v["name"]);
    out.humidity = v["humidity"] | -1;
    out.temperature = v["temperature"] | -1;
    out.drying = v["drying"] | 0;
    for (JsonVariantConst slot : v["slots"].as<JsonArrayConst>()) {
        Slot s;
        s.type = str(slot["type"]);
        s.color = str(slot["name"]);
        s.shade = shadeOf(str(slot["color"]));
        s.remain = slot["remain"] | -1;
        s.grams = slot["grams"] | -1;
        s.active = slot["active"] | false;
        out.slots.push_back(s);
    }
    return out;
}

static Limit limit(JsonVariantConst v) { return {v["percent"] | 0, parseTime(v["resets_at"])}; }

bool parseState(const char *json, State &out) {
    JsonDocument doc;
    if (deserializeJson(doc, json) || !doc.is<JsonObject>()) return false;
    JsonVariantConst a = doc.as<JsonVariantConst>();
    if (a["attributes"].is<JsonObjectConst>()) a = a["attributes"];
    State fresh;
    fresh.options = out.options;
    fresh.weather = out.weather;
    fresh.place = out.place;
    fresh.ownMail = out.ownMail;
    fresh.letters = out.letters;
    out = fresh;
    const Options &options = out.options;

    for (JsonVariantConst e : a["errors"].as<JsonArrayConst>()) {
        std::string name = str(e);
        if (name == "printer") out.printerError = options.printer;
        if (name == "calendar") out.calendarError = options.calendar;
        if (name == "mail") out.mailError = options.mail;
        if (name == "claude") out.claudeError = true;
    }

    JsonVariantConst p, calendar, mail, claude = a["claude"];
    if (options.printer) p = a["printer"];
    if (options.calendar) calendar = a["calendar"];
    if (options.mail) mail = a["mail"];

    std::string status = str(p["status"]);
    out.printer.status = status == "printing" ? Printer::PRINTING : status == "paused" ? Printer::PAUSED
                       : status == "finished" ? Printer::FINISHED : status == "failed" ? Printer::FAILED : Printer::NONE;
    out.printer.job = str(p["job"]);
    out.printer.percent = p["percent"] | 0;
    out.printer.layer = p["layer"] | 0;
    out.printer.layers = p["layers"] | 0;
    out.printer.doneAt = parseTime(p["done_at"]);
    out.printer.nozzle = p["nozzle"] | -1;
    out.printer.bed = p["bed"] | -1;
    out.printer.chamber = p["chamber"] | -1;
    for (JsonVariantConst unit : p["ams"].as<JsonArrayConst>()) {
        Ams ams = amsUnit(unit);
        if (!ams.slots.empty()) out.printer.ams.push_back(ams);
    }

    for (JsonVariantConst e : calendar.as<JsonArrayConst>()) {
        const char *start = e["start"];
        // Home Assistant marks a whole-day event by leaving out the time.
        bool allDay = e["all_day"] | (start && !strchr(start, 'T'));
        Event event{parseTime(start), parseTime(e["end"]), allDay, str(e["title"])};
        if (event.start != NEVER && event.end != NEVER) out.calendar.push_back(event);
    }

    for (JsonVariantConst m : mail["accounts"].as<JsonArrayConst>()) {
        out.mail.push_back({str(m["name"]), m["unread"].isNull() ? -1 : m["unread"].as<int>()});
    }

    JsonVariantConst limits = claude["limits"], attention = claude["attention"];
    out.hasLimits = limits.is<JsonObjectConst>();
    out.session = limit(limits["session"]);
    out.week = limit(limits["week"]);
    out.waiting = attention.is<JsonObjectConst>();
    out.waitingProject = str(attention["project"]);
    out.waitingMessage = str(attention["message"]);
    out.waitingSince = parseTime(attention["since"]);

    out.ready = str(doc["state"]) == "ok";
    return true;
}
