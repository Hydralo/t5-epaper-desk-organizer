#include "ui/widgets/widget.h"

#include <algorithm>

static const Text MAIL = {"Mail", "Почта"};
static const Text UNREAD = {"%d unread", "непрочитанных: %d"};
static const Text NO_SUBJECT = {"No subject", "Без темы"};
static const Text MAIL_CONNECTED = {"Mail works", "Почта подключена"};
static const Text NO_MAIL = {"Mail not updated", "Почта не обновлена"};

struct Row { std::string name, count; };

static std::vector<Mailbox> mailboxes(const View &v) {
    std::vector<Mailbox> all = v.s.ownMail;
    all.insert(all.end(), v.s.mail.begin(), v.s.mail.end());
    return all;
}

static std::vector<Row> newMail(const View &v) {
    std::vector<Row> out;
    for (const Mailbox &m : mailboxes(v)) {
        if (m.unread) out.push_back({m.name, m.unread < 0 ? "–" : m.unread < 1000 ? format("%d", m.unread) : "999+"});
    }
    return out;
}

static bool isSilent(const std::vector<Row> &boxes) {
    return std::any_of(boxes.begin(), boxes.end(), [](const Row &r) { return r.count == "–"; });
}

// Is there room for the messages themselves? A mailbox that does not answer has to be named.
static bool hasLetters(const View &v) { return !v.s.letters.empty() && !isSilent(newMail(v)); }

// The time for today, then the weekday, then the date.
static std::string age(const View &v, const Letter &letter) {
    const Minutes days = v.now / DAY - letter.at / DAY;
    const Date d = dateOf(letter.at);
    return days < 1 ? v.clockText(letter.at) : days < 7 ? v.shortWeekday(letter.at) : format("%d.%02d", d.day, d.month);
}

static int total(const View &v) {
    int sum = 0;
    for (const Mailbox &m : mailboxes(v)) sum += std::max(m.unread, 0);
    return sum;
}

// The newest letters: when, who, where, and below it about what.
static void letters(View &v, int y, int bottom, Span c, int step) {
    const int x = c.x0 + (v.options.hours12 ? 124 : 90);
    for (const Letter &letter : v.s.letters) {
        if (y + 30 > bottom) break;
        v.text(c.x0, y, age(v, letter), medium26, GRAY);
        int w = v.text(c.x1, y, letter.mailbox, medium24, GRAY, true, 260);
        v.text(x, y, letter.from, bold26, BLACK, false, c.x1 - x - w - 24);
        const bool empty = letter.subject.empty();
        v.text(x, y + 30, empty ? v.t(NO_SUBJECT) : letter.subject, medium26, empty ? GRAY : BLACK, false, c.x1 - x);
        y += step;
    }
}

// A row per mailbox, or only the sum if there is no room for all. In a column of
// its own also who wrote last, and with two columns about what.
static void block(View &v, int y, int bottom, Span c) {
    const std::vector<Row> boxes = newMail(v);
    if (c.x1 - c.x0 > COLUMN && bottom - y > HALF && hasLetters(v)) {
        v.heading(y + 40, c, ICON_MAIL, v.t(MAIL), format(v.t(UNREAD), total(v)));
        return letters(v, y + 84, bottom, c, 74);
    }
    int step = 40, rows = boxes.size();
    if (y + 40 + step * rows > bottom) step = 36;
    if (y + 40 + step * rows > bottom) rows = 0;
    v.heading(y + 40, c, ICON_MAIL, v.t(MAIL));
    if (!rows) {
        const int sum = total(v);
        v.text(c.x1, y + 40, sum ? format("%d", sum) : isSilent(boxes) ? "–" : "0", bold26, BLACK, true);
    }
    for (int i = 0; i < rows; i++) {
        int at = y + 40 + step * (i + 1), w = v.text(c.x1, at, boxes[i].count, bold26, BLACK, true);
        v.text(c.x0, at, boxes[i].name, medium26, BLACK, false, c.x1 - c.x0 - w - 12);
    }
    const int line = y + 58 + step * rows;
    if (bottom - y <= HALF || v.s.letters.empty() || line + 36 > bottom) return;
    v.fill(c.x0, line, c.x1 + 1, line + 1, LIGHT);
    int at = line + 36;
    for (const Letter &letter : v.s.letters) {
        if (at > bottom) break;
        const int w = v.text(c.x1, at, age(v, letter), medium24, GRAY, true);
        v.text(c.x0, at, letter.from, medium26, BLACK, false, c.x1 - c.x0 - w - 12);
        at += 38;
    }
}

// Who wrote and about what. Only the mailboxes that the board reads itself.
static void page(View &v) {
    const bool fails = !v.mailProblem.empty();
    v.title(ICON_MAIL, v.t(MAIL), fails ? v.t(NO_MAIL) : format(v.t(UNREAD), total(v)), fails);
    letters(v, 148, 490, {M, W - M}, 76);
}

static NoticeSet problems(const View &v) { return v.mailProblem.empty() ? 0 : bitOf(Notice::MAIL_FAILS); }

static bool tell(const View &v, Notice what, int value, Told &out) {
    if (what == Notice::MAIL_FAILS) {
        out.title = v.t(NO_MAIL);
        out.text = v.mailProblem;
        return true;
    }
    if (what != Notice::MAIL_WORKS) return false;
    out.icon = ICON_MAIL;
    out.title = v.t(MAIL_CONNECTED);
    out.text = format(v.t(UNREAD), value);
    return true;
}

const Widget MAIL_WIDGET = {
    .key = "mail",
    .name = MAIL,
    .place = Widget::UNDER,
    .on = &Options::mail,
    .hasBlock = [](const View &v) { return !newMail(v).empty(); },
    .block = block,
    .spreads = hasLetters,
    .untilMorning = false,
    .corner = nullptr,
    .hasPage = [](const View &v) { return !v.s.letters.empty(); },
    .page = page,
    .silent = &State::mailError,
    .problems = problems,
    .tell = tell,
};
