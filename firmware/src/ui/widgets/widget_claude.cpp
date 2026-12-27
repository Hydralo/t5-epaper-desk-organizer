#include "ui/widgets/widget.h"

#include <algorithm>

static const Text SESSION = {"5 hours", "5 часов"};
static const Text WEEK = {"Week", "Неделя"};
static const Text RESETS = {"resets %s", "сброс %s"};
static const Text AS_OF = {"as of %s", "на %s"};
static const Text WAITING = {"Claude is waiting", "Claude ждёт"};
static const Text DONE = {"Claude has finished", "Claude закончил"};
static const Text AND_MORE = {"%s and %d more", "%s и ещё %d"};
static const Text QUESTIONS = {"%d sessions", "Сессий: %d"};
static const Text SESSION_NEAR = {"5 hours of Claude: %d%% used", "Claude, 5 часов: занято %d%%"};
static const Text WEEK_NEAR = {"Week of Claude: %d%% used", "Claude, неделя: занято %d%%"};
static const Text NAME = {"Claude", "Claude"};
static const Text HOW_MANY = {"%d waiting", "ждут: %d"};
static const Text FOR_YOU = {"Waits for you", "Ждёт вас"}, FOR_PERMISSION = {"Waits for permission", "Ждёт разрешения"}, FOR_ANSWER = {"Waits for your answer", "Ждёт ответа"};
static const Text YOU = {"Waits", "Ждёт"}, PERMISSION = {"Permission", "Разрешение"}, ANSWER = {"Question", "Ответ"};    // the same in less room
static const Text WORKS = {"Works", "Работает"}, FINISHED = {"Done", "Закончил"}, OPENED = {"Open", "Открыта"};
static const Text SINCE = {"since %s", "с %s"}, AT = {"at %s", "в %s"};
static const Text ONE_SESSION = {"Session", "Сессия"};
static const Text NO_SESSIONS = {"No session is open", "Открытых сессий нет"};
static const Text SILENT = {"No news from the computer", "Компьютер молчит"};

// The computer that knows the limits may be asleep.
constexpr int OLD = 60;                     // minutes
constexpr int NEAR = 90;                    // percent: time to say so

static std::string asOf(const View &v) {
    const Minutes at = v.s.limits().at;
    return at == NEVER || v.now - at < OLD ? "" : format(v.t(AS_OF), v.when(at).c_str());
}

// A window that has ended since then is a new one, with nothing used.
static Limit current(const View &v, const Limit &read) {
    return read.resetsAt != NEVER && read.resetsAt <= v.now ? Limit{0, NEVER} : read;
}

// A line for each session, as many as fit. Next to its name why it waits and
// since when, if there is `more` room: a sentence on a page, a word in a block.
enum More { ONLY_NAMES, A_WORD, A_SENTENCE };

static const char *doing(const View &v, const Session &one, More more) {
    if (one.is != Session::WAITS) return v.t(one.is == Session::WORKS ? WORKS : one.is == Session::DONE ? FINISHED : OPENED);
    switch (one.waitsFor) {
        case Session::PERMISSION: return v.t(more == A_WORD ? PERMISSION : FOR_PERMISSION);
        case Session::ANSWER: return v.t(more == A_WORD ? ANSWER : FOR_ANSWER);
        default: return v.t(more == A_WORD ? YOU : FOR_YOU);
    }
}

static void list(View &v, int y, int bottom, Span c, int step, More more) {
    const int size = more == A_SENTENCE ? 20 : 16, x = c.x0 + size + (more == A_SENTENCE ? 20 : 12);
    const int middle = c.x0 + (c.x1 - c.x0) * (more == A_SENTENCE ? 48 : 52) / 100;
    for (int i = 0; i < v.s.sessions.count && y <= bottom; i++, y += step) {
        const Session &one = v.s.sessions.list[i];
        const bool waits = one.is == Session::WAITS, done = one.is == Session::DONE || one.is == Session::OPEN;
        const int top = y - size - (size == 16 ? 2 : 0);
        if (waits) v.fill(c.x0, top, c.x0 + size, top + size, BLACK);
        else if (!done) v.frameRect(c.x0, top, c.x0 + size, top + size, size / 7);
        else v.fill(c.x0 + size / 2 - 3, top + size / 2 - 3, c.x0 + size / 2 + 3, top + size / 2 + 3, GRAY);
        const Font &font = waits ? bold26 : medium26;
        const bool named = v.options.claudeNames && one.project[0];
        v.text(x, y, named ? one.project : v.t(ONE_SESSION), font, done ? GRAY : BLACK, false, (more == ONLY_NAMES ? c.x1 : middle - 12) - x);
        if (more == ONLY_NAMES) continue;
        int w = 0;
        if (one.since != NEVER) {
            const bool today = one.since / DAY == v.now / DAY;
            const std::string when = more == A_SENTENCE ? format(v.t(done ? AT : SINCE), v.when(one.since).c_str())
                                   : today ? v.clockText(one.since) : v.shortWeekday(one.since);
            w = v.text(c.x1, y, when, medium26, GRAY, true) + 12;
        }
        v.text(middle, y, doing(v, one, more), font, waits ? BLACK : GRAY, false, c.x1 - w - middle);
    }
}

static bool hasList(const View &v) { return v.s.sessions.fresh(v.now) && v.s.sessions.count; }

// In one column there is only room for the names, so without them there is no use in it.
static bool hasNames(const View &v) {
    if (!hasList(v) || !v.options.claudeNames) return false;
    const Sessions &s = v.s.sessions;
    return std::any_of(s.list, s.list + s.count, [](const Session &one) { return one.project[0]; });
}

static std::string howMany(const View &v) { return v.s.sessions.wait(v.now) ? format(v.t(HOW_MANY), v.s.sessions.waiting) : ""; }

// Name, bar and percent in one line.
static void row(View &v, int y, Span c, const char *name, int nameWidth, int percent) {
    v.text(c.x0, y, name, medium26);
    v.text(c.x1, y, format("%d%%", percent), bold26, BLACK, true);
    v.bar(c.x0 + nameWidth + 12, y - 17, c.x1 - 72, percent, 16, 10);
}

// Both limits next to each other, the sessions below.
static void wideBlock(View &v, int y, int bottom, Span c, const Limit (&both)[2]) {
    const std::string waiting = howMany(v);
    v.heading(y + 40, c, ICON_TERMINAL, "Claude", waiting.empty() ? asOf(v) : waiting, !waiting.empty());
    const int half = (c.x1 - c.x0 - GAP) / 2;
    for (int i = 0; i < 2; i++) {
        const int x = c.x0 + i * (half + GAP);
        const char *name = v.t(i ? WEEK : SESSION);
        row(v, y + 80, {x, x + half}, name, textWidth(name, medium26), both[i].percent);
    }
    if (y + 140 > bottom) return;
    v.fill(c.x0, y + 102, c.x1 + 1, y + 103, LIGHT);
    if (hasList(v)) list(v, y + 140, bottom, c, 36, A_WORD);
    else v.text(c.x0, y + 140, v.t(v.s.sessions.fresh(v.now) ? NO_SESSIONS : SILENT), medium26, GRAY);
}

static void block(View &v, int y, int bottom, Span c) {
    const Limit both[] = {current(v, v.s.limits().session), current(v, v.s.limits().week)};
    // The 5 hours end within a day: the time alone is clear, and with a weekday it would not fit.
    std::string resets[2];
    for (int i = 0; i < 2; i++) {
        Minutes at = both[i].resetsAt;
        if (at != NEVER) resets[i] = format(v.t(RESETS), (i ? v.when(at) : v.clockText(at)).c_str());
    }
    const std::string old = asOf(v), waiting = howMany(v);
    if (bottom - y >= ONE_LINE && c.x1 - c.x0 >= 2 * COLUMN && v.s.sessions.at != NEVER) return wideBlock(v, y, bottom, c, both);
    if (bottom - y < ONE_LINE) {
        return v.heading(y + 40, c, ICON_TERMINAL, "Claude", format("%d%% / %d%%", both[0].percent, both[1].percent), true);
    }
    const bool roomy = bottom - y >= 240;           // for both times below the bars
    const bool listed = bottom - y > HALF && hasNames(v);
    if (!waiting.empty()) v.heading(y + 40, c, ICON_TERMINAL, "Claude", waiting, true);
    else v.heading(y + 40, c, ICON_TERMINAL, "Claude", (roomy && !listed) || !old.empty() ? old : resets[0]);
    if (bottom - y <= HALF || listed) {
        const int name = std::max(textWidth(v.t(SESSION), medium26), textWidth(v.t(WEEK), medium26));
        for (int i = 0; i < 2; i++) row(v, y + 80 + 40 * i, c, v.t(i ? WEEK : SESSION), name, both[i].percent);
        if (!listed || y + 180 > bottom) return;
        v.fill(c.x0, y + 142, c.x1 + 1, y + 143, LIGHT);
        list(v, y + 180, bottom, c, 38, ONLY_NAMES);
        return;
    }
    for (int i = 0; i < 2; i++) {
        const int at = y + 80 + i * (roomy ? 100 : 64);
        v.text(c.x0, at, v.t(i ? WEEK : SESSION), medium26);
        v.text(c.x1, at, format("%d%%", both[i].percent), bold26, BLACK, true);
        v.bar(c.x0, at + 14, c.x1, both[i].percent);
        if (roomy) v.text(c.x0, at + 60, resets[i], medium24, GRAY, false, c.x1 - c.x0);
    }
}

static bool waits(const View &v) { return v.options.claudeNews && (v.s.waiting || v.s.sessions.wait(v.now)); }

static NoticeSet problems(const View &v) {
    NoticeSet out = waits(v) ? bitOf(Notice::CLAUDE_WAITS) : 0;
    if (!v.s.options.claudeNews || !v.s.limits().fresh(v.now)) return out;
    if (current(v, v.s.limits().session).percent >= NEAR) out |= bitOf(Notice::SESSION_LIMIT);
    if (current(v, v.s.limits().week).percent >= NEAR) out |= bitOf(Notice::WEEK_LIMIT);
    return out;
}

static bool tell(const View &v, Notice what, int, Told &out) {
    const Sessions &sessions = v.s.sessions;
    const bool names = v.s.options.claudeNames;
    switch (what) {
        case Notice::CLAUDE_WAITS:
            out.title = v.t(WAITING);
            if (!sessions.wait(v.now)) {                            // Home Assistant says so
                out.text = !names || v.s.waitingProject.empty() ? v.s.waitingMessage : v.s.waitingProject + ": " + v.s.waitingMessage;
                out.at = v.s.waitingSince;
                break;
            }
            if (names) out.text = sessions.project;
            if (sessions.waiting > 1) {
                out.text = out.text.empty() ? format(v.t(QUESTIONS), sessions.waiting) : format(v.t(AND_MORE), sessions.project, sessions.waiting - 1);
            }
            out.at = sessions.since;
            break;
        case Notice::CLAUDE_DONE:
            out.title = v.t(DONE);
            if (names) out.text = sessions.doneProject;
            break;
        case Notice::SESSION_LIMIT: case Notice::WEEK_LIMIT: {
            const bool week = what == Notice::WEEK_LIMIT;
            const Limit limit = current(v, week ? v.s.limits().week : v.s.limits().session);
            out.title = format(v.t(week ? WEEK_NEAR : SESSION_NEAR), limit.percent);
            if (limit.resetsAt != NEVER) out.text = format(v.t(RESETS), v.when(limit.resetsAt).c_str());
            break;
        }
        default: return false;
    }
    out.icon = ICON_TERMINAL;
    return true;
}

static void page(View &v) {
    v.title(ICON_TERMINAL, "Claude", v.s.limits().fresh(v.now) ? asOf(v) : "");
    if (hasList(v)) {
        const Limit both[] = {current(v, v.s.limits().session), current(v, v.s.limits().week)};
        const int half = (W - 2 * M - GAP) / 2;
        const bool known = v.s.limits().fresh(v.now);
        for (int i = 0; i < 2 && known; i++) {
            const int x = M + i * (half + GAP);
            v.text(x, 138, v.t(i ? WEEK : SESSION), medium26);
            v.text(x + half, 138, format("%d%%", both[i].percent), bold26, BLACK, true);
            v.bar(x, 154, x + half, both[i].percent, 16, 20);
            if (both[i].resetsAt != NEVER) v.text(x, 202, format(v.t(RESETS), v.when(both[i].resetsAt).c_str()), medium24, GRAY, false, half);
        }
        if (known) v.fill(M, 226, W - M + 1, 227, LIGHT);
        return list(v, known ? 272 : 152, 490, {M, W - M}, 54, A_SENTENCE);
    }
    if (v.s.limits().fresh(v.now)) {
        const Limit both[] = {current(v, v.s.limits().session), current(v, v.s.limits().week)};
        for (int i = 0; i < 2; i++) {
            int y = 122 + i * 160;
            v.number(M, y, format("%d%%", both[i].percent), 12);
            v.text(W - M, y + 26, v.t(i ? WEEK : SESSION), medium26, BLACK, true);
            if (both[i].resetsAt != NEVER) {
                v.text(W - M, y + 82, format(v.t(RESETS), v.when(both[i].resetsAt).c_str()), medium26, GRAY, true);
            }
            v.bar(M, y + 104, W - M, both[i].percent, 24, 40);
        }
    }
    if (waits(v)) {
        Told told;
        tell(v, Notice::CLAUDE_WAITS, 0, told);
        v.drawToast(told, told.at == NEVER ? "" : v.when(told.at));
    } else if (v.s.sessions.at != NEVER) {
        v.text(M, 476, v.t(v.s.sessions.fresh(v.now) ? NO_SESSIONS : SILENT), medium26, GRAY);
    }
}

const Widget CLAUDE_WIDGET = {
    .key = "claude",
    .name = NAME,
    .place = Widget::COLUMN,
    .on = &Options::limits,
    .hasBlock = [](const View &v) { return v.s.limits().fresh(v.now); },
    .block = block,
    // Only where the owner has put it. It stays wide without sessions: they come and go.
    .spreads = [](const View &v) { return !v.options.main.empty() && v.s.sessions.at != NEVER; },
    .corner = nullptr,
    .hasPage = [](const View &v) { return v.s.limits().fresh(v.now) || waits(v) || hasList(v); },
    .page = page,
    .silent = &State::claudeError,
    .problems = problems,
    .tell = tell,
};
