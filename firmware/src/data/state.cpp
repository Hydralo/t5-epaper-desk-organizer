#include "data/state.h"

#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>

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

// The rest, which does not come from Home Assistant.
static State withoutHome(const State &s) {
    State out;
    out.options = s.options;
    out.weather = s.weather;
    out.place = s.place;
    out.ownMail = s.ownMail;
    out.letters = s.letters;
    out.ownUsage = s.ownUsage;
    out.sessions = s.sessions;
    return out;
}

void leaveOut(State &s) {
    if (!s.options.printer) s.printer = Printer(), s.printerError = false;
    if (!s.options.calendar) s.calendar.clear(), s.calendarError = false;
    if (!s.options.mail) s.mail.clear(), s.ownMail.clear(), s.letters.clear(), s.mailError = false;
    if (!s.options.weather) s.weather = Weather();
    if (!s.options.limits) s.usage = s.ownUsage = NO_USAGE, s.claudeError = false;
    if (!s.options.limits) s.waiting = false, s.sessions = Sessions();
}

bool parseState(const char *json, State &out) {
    JsonDocument doc;
    if (deserializeJson(doc, json) || !doc.is<JsonObject>()) return false;
    JsonVariantConst a = doc.as<JsonVariantConst>();
    if (a["attributes"].is<JsonObjectConst>()) a = a["attributes"];
    out = withoutHome(out);

    for (JsonVariantConst e : a["errors"].as<JsonArrayConst>()) {
        std::string name = str(e);
        if (name == "printer") out.printerError = true;
        if (name == "calendar") out.calendarError = true;
        if (name == "mail") out.mailError = true;
        if (name == "claude") out.claudeError = true;
    }

    JsonVariantConst p = a["printer"], calendar = a["calendar"], mail = a["mail"], claude = a["claude"];

    std::string status = str(p["status"]);
    out.printer.status = status == "printing" ? Printer::PRINTING : status == "paused" ? Printer::PAUSED
                       : status == "finished" ? Printer::FINISHED : status == "failed" ? Printer::FAILED : Printer::NONE;
    out.printer.job = str(p["job"]);
    out.printer.error = str(p["error"]);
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
    out.usage = {limits.is<JsonObjectConst>(), limit(limits["session"]), limit(limits["week"]), parseTime(limits["at"])};
    out.waiting = attention.is<JsonObjectConst>();
    out.waitingProject = str(attention["project"]);
    out.waitingMessage = str(attention["message"]);
    out.waitingSince = parseTime(attention["since"]);

    out.ready = str(doc["state"]) == "ok";
    leaveOut(out);
    return true;
}

bool Sessions::looksLike(const Sessions &o) const {
    return waiting == o.waiting && since == o.since && newest == o.newest && doneAt == o.doneAt
        && !strcmp(project, o.project) && !strcmp(doneProject, o.doneProject);
}

bool Sessions::sameList(const Sessions &o) const {
    return count == o.count && std::equal(list, list + count, o.list, [](const Session &a, const Session &b) {
        return a.is == b.is && a.waitsFor == b.waitsFor && a.since == b.since && !strcmp(a.project, b.project);
    });
}

// Cuts between two letters, not inside of one.
template <size_t SIZE> static void copyName(char (&out)[SIZE], JsonVariantConst from) {
    const std::string name = str(from);
    size_t size = std::min(name.size(), SIZE - 1);
    while (size < name.size() && size && (name[size] & 0xC0) == 0x80) size--;
    memcpy(out, name.data(), size);
    out[size] = 0;
    for (char &c : out) if (c > 0 && c < 32) c = ' ';           // a line break would spoil the bar
}

bool parseUsage(const char *json, int offset, Usage &out, Sessions &sessions, Minutes now) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return false;
    JsonVariantConst from = doc.as<JsonVariantConst>();
    const bool home = from["attributes"].is<JsonObjectConst>();
    const Minutes heard = home ? parseTime(from["attributes"]["heard"]) : now;
    if (home) from = from["attributes"];
    // What the computer has sent, or before 0.13.0 what Home Assistant made of it, in local time.
    if (from["data"].is<JsonObjectConst>()) from = from["data"];
    else if (home) offset = 0;
    if (!from["session"]["percent"].is<int>() || !from["week"]["percent"].is<int>()) return false;
    Usage read = {true, limit(from["session"]), limit(from["week"]), parseTime(from["at"])};
    if (read.at == NEVER) return false;
    JsonVariantConst claude = from["claude"], done = claude["done"];
    Sessions seen;
    seen.script = from["script"] | 0;
    seen.waiting = claude["waiting"] | 0;
    copyName(seen.project, claude["project"]);
    seen.since = parseTime(claude["since"]);
    seen.newest = parseTime(claude["newest"]);
    copyName(seen.doneProject, done["project"]);
    seen.doneAt = parseTime(done["at"]);
    seen.news = claude["news"] | 0u;
    for (JsonVariantConst one : claude["sessions"].as<JsonArrayConst>()) {
        const std::string is = str(one["is"]), what = str(one["for"]);
        if (seen.count == Sessions::MOST) break;
        if (is != "waiting" && is != "busy" && is != "done" && is != "open") continue;
        Session &to = seen.list[seen.count++];
        to.is = is == "waiting" ? Session::WAITS : is == "busy" ? Session::WORKS : is == "open" ? Session::OPEN : Session::DONE;
        to.waitsFor = what == "permission" ? Session::PERMISSION : what == "answer" ? Session::ANSWER : Session::YOU;
        copyName(to.project, one["project"]);
        to.since = parseTime(one["since"]);
        if (to.since != NEVER) to.since += offset;
    }
    for (Minutes *time : {&read.at, &read.session.resetsAt, &read.week.resetsAt, &seen.since, &seen.newest, &seen.doneAt}) {
        if (*time != NEVER) *time += offset;
    }
    // Home Assistant goes on telling what it heard last, even if the computer sleeps.
    if (claude.is<JsonObjectConst>()) seen.at = heard;
    out = read;
    sessions = seen;
    return true;
}

bool leftByOldScript(const char *json) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return false;
    return str(doc["state"]) == "unavailable" || (doc["attributes"]["session"].is<JsonObjectConst>() && !doc["attributes"]["script"].is<int>());
}

// --- in a few bytes --------------------------------------------------------

// Numbers take 7 bits a byte, the small ones only one. Texts begin with their length.
struct Packer {
    std::string bytes;

    void operator()(int32_t &v) {
        uint32_t u = static_cast<uint32_t>(v) << 1 ^ static_cast<uint32_t>(v >> 31);
        for (; u > 127; u >>= 7) bytes += static_cast<char>(u | 128);
        bytes += static_cast<char>(u);
    }
    void operator()(std::string &text) {
        constexpr size_t MOST = 150;                // wider than the screen
        size_t size = std::min(text.size(), MOST);
        while (size < text.size() && size && (text[size] & 0xC0) == 0x80) size--;   // no half letters
        int32_t length = size;
        (*this)(length);
        bytes.append(text, 0, size);
    }
    template <class T> void count(std::vector<T> &list) {
        int32_t size = list.size();
        (*this)(size);
    }
};

struct Unpacker {
    const std::string &bytes;
    size_t at = 0;
    bool ok = true;

    explicit Unpacker(const std::string &bytes) : bytes(bytes) {}

    void operator()(int32_t &v) {
        uint32_t u = 0;
        for (int shift = 0;; shift += 7) {
            if (at >= bytes.size() || shift > 28) {
                ok = false;
                v = 0;
                return;
            }
            const uint8_t b = bytes[at++];
            u |= static_cast<uint32_t>(b & 127) << shift;
            if (b < 128) break;
        }
        v = static_cast<int32_t>(u >> 1 ^ (0 - (u & 1)));
    }
    void operator()(std::string &text) {
        int32_t size;
        (*this)(size);
        if (!fits(size)) return;
        text.assign(bytes, at, size);
        at += size;
    }
    template <class T> void count(std::vector<T> &list) {
        int32_t size;
        (*this)(size);
        if (fits(size)) list.resize(size);
    }
    // Every element takes a byte at least.
    bool fits(int32_t size) {
        if (size < 0 || static_cast<size_t>(size) > bytes.size() - at) ok = false;
        return ok;
    }
};

// One list of fields for both ways, so that they cannot differ.
template <class Way> static void flag(Way &way, bool &v) {
    int32_t number = v;
    way(number);
    v = number;
}

// An int is another type than int32_t for the compiler of the board.
template <class Way> static void number(Way &way, int &v) {
    int32_t same = v;
    way(same);
    v = same;
}

template <class Way> static void fields(Way &way, State &s) {
    int32_t status = s.printer.status;
    way(status);
    s.printer.status = status >= Printer::NONE && status <= Printer::FAILED ? static_cast<Printer::Status>(status) : Printer::NONE;
    way(s.printer.job);
    way(s.printer.error);
    for (int *v : {&s.printer.percent, &s.printer.layer, &s.printer.layers, &s.printer.nozzle, &s.printer.bed, &s.printer.chamber}) number(way, *v);
    way(s.printer.doneAt);
    way.count(s.printer.ams);
    for (Ams &ams : s.printer.ams) {
        way(ams.name);
        for (int *v : {&ams.humidity, &ams.temperature, &ams.drying}) number(way, *v);
        way.count(ams.slots);
        for (Slot &slot : ams.slots) {
            way(slot.type);
            way(slot.color);
            for (int *v : {&slot.shade, &slot.remain, &slot.grams}) number(way, *v);
            flag(way, slot.active);
        }
    }
    way.count(s.mail);
    for (Mailbox &box : s.mail) {
        way(box.name);
        number(way, box.unread);
    }
    for (bool *v : {&s.usage.known, &s.waiting, &s.printerError, &s.calendarError, &s.mailError, &s.claudeError, &s.ready}) flag(way, *v);
    for (Limit *l : {&s.usage.session, &s.usage.week}) {
        number(way, l->percent);
        way(l->resetsAt);
    }
    way(s.usage.at);
    way(s.waitingProject);
    way(s.waitingMessage);
    way(s.waitingSince);
    way.count(s.calendar);
    for (Event &e : s.calendar) {
        way(e.start);
        way(e.end);
        flag(way, e.allDay);
        way(e.title);
    }
}

std::string packState(const State &s, size_t most) {
    State copy = s;
    for (;;) {
        Packer way;
        fields(way, copy);
        if (way.bytes.size() <= most) return way.bytes;
        if (copy.calendar.empty()) return "";
        copy.calendar.pop_back();
    }
}

bool unpackState(const std::string &packed, State &out) {
    State fresh = withoutHome(out);
    Unpacker way(packed);
    fields(way, fresh);
    if (!way.ok || way.at != packed.size()) return false;
    leaveOut(fresh);
    out = fresh;
    return true;
}
