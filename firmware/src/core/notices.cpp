#include "core/notices.h"

static constexpr NoticeSet ALL_EVENTS = bitOf(Notice::ONLY_CLOCK) - bitOf(Notice::PRINT_FAILED);

void Notices::add(Notice event, Minutes now, int number) {
    const int i = static_cast<int>(event) - FIRST;
    if (i < 0 || i >= EVENTS) return;
    there |= bitOf(event);
    read &= ~bitOf(event);
    at[i] = now;
    value[i] = number;
}

void Notices::problemsNow(NoticeSet problems) { read &= problems | ALL_EVENTS; }

// A question that is new since then is told again, even if another one was seen.
// A session that went on or was closed has nothing to tell any more.
void Notices::watch(const Sessions &before, const Sessions &now, Minutes time) {
    if (now.waiting && now.newest != before.newest) read &= ~bitOf(Notice::CLAUDE_WAITS);
    if (now.doneAt == NEVER) forget(Notice::CLAUDE_DONE);
    else if (now.doneAt != before.doneAt && time - now.doneAt < DAY) add(Notice::CLAUDE_DONE, now.doneAt);
}

// The printer may be gone for a while in between.
void Notices::watch(const Printer &p, Minutes now) {
    if (p.status == Printer::PRINTING || p.status == Printer::PAUSED) printing = true;
    if (!printing || (p.status != Printer::FINISHED && p.status != Printer::FAILED)) return;
    printing = false;
    const bool failed = p.status == Printer::FAILED;
    const bool known = !failed && p.doneAt != NEVER && p.doneAt <= now && now - p.doneAt < DAY;
    forget(Notice::PRINT_DONE);
    forget(Notice::PRINT_FAILED);
    add(failed ? Notice::PRINT_FAILED : Notice::PRINT_DONE, known ? p.doneAt : now);
}
