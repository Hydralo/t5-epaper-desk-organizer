#include "widget.h"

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

// A row per mailbox, or only the sum if there is no room for all.
static int block(View &v, int y, int bottom, Span c) {
    std::vector<Row> boxes = newMail(v);
    int step = 40, rows = boxes.size();
    if (y + 40 + step * rows > bottom) step = 36;
    if (y + 40 + step * rows > bottom) rows = 0;
    v.heading(y + 40, c, ICON_MAIL, v.t(MAIL));
    if (!rows) {
        int sum = 0;
        bool silent = false;
        for (const Mailbox &m : mailboxes(v)) (m.unread < 0 ? silent = true : sum += m.unread);
        v.text(c.x1, y + 40, sum ? format("%d", sum) : silent ? "–" : "0", bold26, BLACK, true);
    }
    for (int i = 0; i < rows; i++) {
        int at = y + 40 + step * (i + 1), w = v.text(c.x1, at, boxes[i].count, bold26, BLACK, true);
        v.text(c.x0, at, boxes[i].name, medium26, BLACK, false, c.x1 - c.x0 - w - 12);
    }
    return y + 50 + step * rows;
}

// Who wrote and about what. Only the mailboxes that the board reads itself.
static void page(View &v) {
    int sum = 0;
    for (const Mailbox &m : mailboxes(v)) sum += std::max(m.unread, 0);
    v.title(ICON_MAIL, v.t(MAIL), format(v.t(UNREAD), sum));
    const int x = M + (v.options.hours12 ? 124 : 90);
    int y = 148;
    for (const Letter &letter : v.s.letters) {
        if (y > 460) break;
        // The time for today, then the weekday, then the date.
        const Minutes age = v.now / DAY - letter.at / DAY;
        v.text(M, y, age < 1 ? v.clockText(letter.at) : age < 7 ? v.shortWeekday(letter.at) : format("%d.%02d", dateOf(letter.at).day, dateOf(letter.at).month), medium26, GRAY);
        int w = v.text(W - M, y, letter.mailbox, medium24, GRAY, true, 260);
        v.text(x, y, letter.from, bold26, BLACK, false, W - M - x - w - 24);
        const bool empty = letter.subject.empty();
        v.text(x, y + 30, empty ? v.t(NO_SUBJECT) : letter.subject, medium26, empty ? GRAY : BLACK, false, W - M - x);
        y += 76;
    }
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
    .name = MAIL,
    .place = Widget::UNDER,
    .hasBlock = [](const View &v) { return !newMail(v).empty(); },
    .block = block,
    .height = [](const View &v) { return 40 + 36 * static_cast<int>(newMail(v).size()); },
    .corner = nullptr,
    .hasPage = [](const View &v) { return !v.s.letters.empty(); },
    .page = page,
    .silent = &State::mailError,
    .problems = problems,
    .tell = tell,
};
