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

static void block(View &v, int y, int bottom, Span c) {
    const Limit both[] = {current(v, v.s.limits().session), current(v, v.s.limits().week)};
    // The 5 hours end within a day: the time alone is clear, and with a weekday it would not fit.
    std::string resets[2];
    for (int i = 0; i < 2; i++) {
        Minutes at = both[i].resetsAt;
        if (at != NEVER) resets[i] = format(v.t(RESETS), (i ? v.when(at) : v.clockText(at)).c_str());
    }
    const std::string old = asOf(v);
    if (bottom - y < ONE_LINE) {
        return v.heading(y + 40, c, ICON_TERMINAL, "Claude", format("%d%% / %d%%", both[0].percent, both[1].percent), true);
    }
    const bool roomy = bottom - y >= 240;           // for both times below the bars
    v.heading(y + 40, c, ICON_TERMINAL, "Claude", roomy || !old.empty() ? old : resets[0]);
    if (bottom - y <= HALF) {
        const int name = std::max(textWidth(v.t(SESSION), medium26), textWidth(v.t(WEEK), medium26));
        for (int i = 0; i < 2; i++) {
            const int at = y + 80 + 40 * i;
            v.text(c.x0, at, v.t(i ? WEEK : SESSION), medium26);
            v.text(c.x1, at, format("%d%%", both[i].percent), bold26, BLACK, true);
            v.bar(c.x0 + name + 12, at - 17, c.x1 - 72, both[i].percent, 16, 10);
        }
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

static bool waits(const View &v) { return v.s.waiting || v.s.sessions.wait(v.now); }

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
    }
}

const Widget CLAUDE_WIDGET = {
    .key = "claude",
    .name = NAME,
    .place = Widget::COLUMN,
    .on = &Options::limits,
    .hasBlock = [](const View &v) { return v.s.limits().fresh(v.now); },
    .block = block,
    .spreads = nullptr,
    .corner = nullptr,
    .hasPage = [](const View &v) { return v.s.limits().fresh(v.now) || waits(v); },
    .page = page,
    .silent = &State::claudeError,
    .problems = problems,
    .tell = tell,
};
