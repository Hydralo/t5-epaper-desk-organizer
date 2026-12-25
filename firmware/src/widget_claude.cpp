#include "widget.h"

#include <algorithm>

static const Text SESSION = {"5 hours", "5 часов"};
static const Text WEEK = {"Week", "Неделя"};
static const Text RESETS = {"resets %s", "сброс %s"};
static const Text AS_OF = {"as of %s", "на %s"};
static const Text WAITING = {"Claude is waiting", "Claude ждёт"};
static const Text NAME = {"Claude", "Claude"};

// The computer that knows the limits may be asleep.
constexpr int OLD = 60;                     // minutes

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
    bool wide = c.x1 - c.x0 > COLUMN;
    int half = (c.x1 - c.x0 - GAP) / 2;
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
    v.heading(y + 40, c, ICON_TERMINAL, "Claude", wide || !old.empty() ? old : resets[0]);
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
        int x0 = wide ? c.x0 + i * (half + GAP) : c.x0, x1 = wide ? x0 + half : c.x1;
        int at = y + 80 + (wide ? 0 : i * 64);
        v.text(x0, at, v.t(i ? WEEK : SESSION), medium26);
        v.text(x1, at, format("%d%%", both[i].percent), bold26, BLACK, true);
        v.bar(x0, at + 14, x1, both[i].percent);
        if (wide && at + 66 <= bottom) v.text(x0, at + 66, resets[i], medium24, GRAY, false, half);
    }
}

static bool tell(const View &v, Notice what, int, Told &out) {
    if (what != Notice::CLAUDE_WAITS) return false;
    out.icon = ICON_TERMINAL;
    out.title = v.t(WAITING);
    out.text = v.s.waitingProject.empty() ? v.s.waitingMessage : v.s.waitingProject + ": " + v.s.waitingMessage;
    out.at = v.s.waitingSince;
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
    if (v.s.waiting) {
        Told told;
        tell(v, Notice::CLAUDE_WAITS, 0, told);
        v.drawToast(told, told.at == NEVER ? "" : v.when(told.at));
    }
}

const Widget CLAUDE_WIDGET = {
    .key = "claude",
    .name = NAME,
    .place = Widget::COLUMN,
    .hasBlock = [](const View &v) { return v.s.limits().fresh(v.now); },
    .block = block,
    .corner = nullptr,
    .hasPage = [](const View &v) { return v.s.limits().fresh(v.now) || v.s.waiting; },
    .page = page,
    .silent = &State::claudeError,
    .problems = [](const View &v) -> NoticeSet { return v.s.waiting ? bitOf(Notice::CLAUDE_WAITS) : 0; },
    .tell = tell,
};
