"""Draws the organizer screen: a JSON state in, a 960x540 16-gray PNG out.

    python render.py fixtures/day.json out/day.png [--lang ru] [--rotate]

The panel is 4.7" at about 235 dpi, so 24 px is only 2.6 mm: nothing here is
drawn smaller than that.

A block with nothing to show is left out and the rest take its place. A source
that is connected but failing is listed in the state's "errors" and stays on the
screen as "No data", so that a breakage does not look like a quiet day.
"""
import argparse
import json
import struct
import zlib
from datetime import datetime, timedelta
from functools import lru_cache
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

W, H = 960, 540
M = 28                       # outer margin, leaves room for the bezel
LEFT = (M, 484)              # clock, printer, Claude
RIGHT = (528, W - M)         # agenda
BAND_H = 92                  # "Claude is waiting" strip

BLACK, WHITE = 0, 255
GRAY = 68                    # secondary text: 4/15, still dark on e-paper
LIGHT = 187                  # rules

FONTS = Path(__file__).parent / "fonts"

TEXT = {
    "en": {
        "days": "Monday Tuesday Wednesday Thursday Friday Saturday Sunday".split(),
        "short": "Mon Tue Wed Thu Fri Sat Sun".split(),
        "months": "January February March April May June July August September October November December".split(),
        "today": "Today", "tomorrow": "Tomorrow", "all_day": "all day",
        "more": "+{} more", "printer": "Printer", "preparing": "Preparing", "paused": "Paused", "failed": "Print failed",
        "finished": "Print finished", "done_at": "done at {}", "layer": "layer {} of {}",
        "session": "Claude 5h", "week": "Week", "resets": "resets {}", "no_data": "No data", "since": "since {}",
        "waiting": "Claude is waiting for you", "battery": "Battery {}%", "night": "Back at {}",
    },
    "ru": {
        "days": "Понедельник Вторник Среда Четверг Пятница Суббота Воскресенье".split(),
        "short": "пн вт ср чт пт сб вс".split(),
        "months": "января февраля марта апреля мая июня июля августа сентября октября ноября декабря".split(),
        "today": "Сегодня", "tomorrow": "Завтра", "all_day": "день",
        "more": "ещё {}", "printer": "Принтер", "preparing": "Подготовка", "paused": "Пауза", "failed": "Ошибка печати",
        "finished": "Печать готова", "done_at": "готово в {}", "layer": "слой {} из {}",
        "session": "Claude 5ч", "week": "Неделя", "resets": "сброс {}", "no_data": "Нет данных", "since": "с {}",
        "waiting": "Claude ждёт тебя", "battery": "Батарея {}%", "night": "Вернусь в {}",
    },
}

# 5x7 dot-matrix digits. The clock uses no font on purpose: the firmware can
# redraw it from this same table each minute without going online.
DIGITS = {
    "0": "01110 10001 10001 10001 10001 10001 01110",
    "1": "00100 01100 00100 00100 00100 00100 01110",
    "2": "01110 10001 00001 00110 01000 10000 11111",
    "3": "11110 00001 00001 01110 00001 00001 11110",
    "4": "00010 00110 01010 10010 11111 00010 00010",
    "5": "11111 10000 11110 00001 00001 10001 01110",
    "6": "01110 10000 10000 11110 10001 10001 01110",
    "7": "11111 00001 00010 00100 01000 01000 01000",
    "8": "01110 10001 10001 01110 10001 10001 01110",
    "9": "01110 10001 10001 01111 00001 00001 01110",
    ":": "0 0 1 0 1 0 0",
}
CLOCK_COLUMNS = 25          # four digits, a colon and the gaps between them


@lru_cache
def font(size, bold=False):
    return ImageFont.truetype(str(FONTS / f"Inter-{'Bold' if bold else 'Medium'}.otf"), size)


def two_lines(text, f, width):
    """Split at a space so the first line fits; None if one line is enough."""
    if f.getlength(text) <= width:
        return None
    words = text.split()
    for n in range(len(words) - 1, 0, -1):
        if f.getlength(" ".join(words[:n])) <= width:
            return " ".join(words[:n]), " ".join(words[n:])
    return None


def fit(text, f, width):
    """Shorten text with an ellipsis so that it is at most `width` px wide."""
    if f.getlength(text) <= width:
        return text
    while text and f.getlength(text.rstrip() + "…") > width:
        text = text[:-1]
    return text.rstrip() + "…"


class Screen:
    def __init__(self, state, lang="en"):
        self.s = state
        self.t = TEXT[lang]
        self.now = datetime.fromisoformat(state["now"])
        self.errors = state.get("errors", [])
        self.img = Image.new("L", (W, H), WHITE)
        self.d = ImageDraw.Draw(self.img)

    # --- helpers -------------------------------------------------------

    def text(self, x, y, s, size=26, bold=False, fill=BLACK, right=False, width=None):
        """Draw on baseline y and return the text's width."""
        f = font(size, bold)
        if width is not None:
            s = fit(s, f, width)
        self.d.text((x, y), s, font=f, fill=fill, anchor="rs" if right else "ls")
        return f.getlength(s)

    def rule(self, y, span):
        self.d.line((span[0], y, span[1], y), fill=LIGHT, width=2)

    def bar(self, x0, y, x1, percent, h=16):
        self.d.rectangle((x0, y, x1, y + h), outline=BLACK, width=2)
        end = x0 + round((x1 - x0) * min(max(percent, 0), 100) / 100)
        if end > x0:
            self.d.rectangle((x0, y, end, y + h), fill=BLACK)

    def when(self, iso):
        """An absolute time, with the weekday if it is not today."""
        at = datetime.fromisoformat(iso)
        clock = f"{at:%H:%M}"
        if at.date() == self.now.date():
            return clock
        return f"{self.t['short'][at.weekday()]} {clock}"

    def date(self, day, weekday=True):
        text = f"{day.day} {self.t['months'][day.month - 1]}"
        return f"{self.t['days'][day.weekday()]}, {text}" if weekday else text

    # --- blocks --------------------------------------------------------

    def clock(self, pitch):
        x, y, dot = M, M, pitch - pitch // 9
        for char in f"{self.now:%H:%M}":
            rows = DIGITS[char].split()
            for r, row in enumerate(rows):
                for c, on in enumerate(row):
                    if on == "1":
                        px, py = x + c * pitch, y + r * pitch
                        self.d.rectangle((px, py, px + dot - 1, py + dot - 1), fill=BLACK)
            x += (len(rows[0]) + 1) * pitch

    def mail_lines(self, width, limit):
        """Mailboxes with new mail as lines of (name, count), or [] if none.

        A mailbox that fails has unread = null and shows a dash.
        """
        if "mail" in self.errors:
            return [[("", "–")]]
        def count(n):
            return "–" if n is None else str(n) if n < 1000 else "999+"

        boxes = [(fit(a["name"], font(26), 180), count(a["unread"]))
                 for a in (self.s.get("mail") or {}).get("accounts", []) if a["unread"] != 0]
        lines, x = [], width
        for n, box in enumerate(boxes):
            w = self.mailbox_width(box)
            if x + w > width:
                if len(lines) == limit:
                    # The rest becomes "+N"; if even that does not fit, it
                    # takes the place of the last mailbox shown.
                    if x + 40 > width:
                        lines[-1].pop()
                        n -= 1
                    lines[-1].append((f"+{len(boxes) - n}", ""))
                    break
                lines.append([])
                x = 46
            lines[-1].append(box)
            x += w + 24
        return lines

    def mailbox_width(self, box):
        name, count = box
        return font(26).getlength(name) + 8 + font(28, True).getlength(count)

    def mail(self, x, y, lines):
        """Envelope, then each mailbox by name; y is the first baseline."""
        self.d.rectangle((x, y - 22, x + 32, y), outline=BLACK, width=3)
        self.d.line((x + 1, y - 20, x + 16, y - 8, x + 31, y - 20), fill=BLACK, width=3)
        for line in lines:
            at = x + 46
            for name, count in line:
                w = self.text(at, y, name, 26) + 8 if name else 0
                self.text(at + w, y, count, 28, bold=True)
                at += self.mailbox_width((name, count)) + 24
            y += 38

    def low_battery(self, right, y):
        level = self.s.get("battery")
        if level is None or level > 20:
            return 0
        return self.text(right, y, self.t["battery"].format(level), 24, bold=True, right=True)

    def blocks(self):
        """The blocks that have something to show, as (height, draw) pairs."""
        out = []
        p = self.s.get("printer")
        if "printer" in self.errors:
            out.append((4, lambda y, span: self.no_data(y, span, self.t["printer"])))
        elif p and p["status"] != "idle":
            running = p["status"] in ("printing", "paused")
            out.append((62 if running else 40, self.printing if running else self.print_ended))
        if "claude" in self.errors:
            out.append((4, lambda y, span: self.no_data(y, span, "Claude")))
        elif (self.s.get("claude") or {}).get("limits"):
            out.append((62, self.limits))
        return out

    def no_data(self, y, span, name):
        self.text(span[0], y, name, 28, bold=True)
        self.text(span[1], y, self.t["no_data"], 26, fill=GRAY, right=True)

    def printing(self, y, span):
        x0, x1 = span
        p = self.s["printer"]
        w = self.text(x1, y, f"{p['percent']}%", 30, bold=True, right=True)
        self.text(x0, y, p["job"] or self.t["printer"], 28, bold=True, width=x1 - x0 - w - 16)
        self.bar(x0, y + 14, x1, p["percent"])
        paused = p["status"] == "paused"
        note = self.t["paused"] if paused else self.t["preparing"]
        if not paused and p.get("done_at"):
            note = self.t["done_at"].format(self.when(p["done_at"]))
        self.text(x0, y + 62, note, 24, bold=paused)
        if p.get("layer"):
            self.text(x1, y + 62, self.t["layer"].format(p["layer"], p["layers"]), 24, fill=GRAY, right=True)

    def print_ended(self, y, span):
        p = self.s["printer"]
        self.text(span[0], y, self.t["printer"], 28, bold=True)
        self.text(span[1], y, self.t[p["status"]], 26, bold=True, right=True)
        self.text(span[0], y + 40, p.get("job", ""), 24, fill=GRAY, width=span[1] - span[0])

    def limits(self, y, span):
        """Two limits side by side."""
        usage = self.s["claude"]["limits"]
        x0, x1 = span
        gap = 24
        half = (x1 - x0 - gap) // 2
        for i, key in enumerate(("session", "week")):
            a = x0 + i * (half + gap)
            self.text(a, y, self.t[key], 26, bold=True)
            self.text(a + half, y, f"{usage[key]['percent']}%", 26, bold=True, right=True)
            self.bar(a, y + 14, a + half, usage[key]["percent"])
            self.text(a, y + 62, self.t["resets"].format(self.when(usage[key]["resets_at"])), 24, fill=GRAY, width=half)

    def attention(self):
        """Black strip along the bottom, only while Claude needs an answer."""
        a = self.s["claude"]["attention"]
        top = H - BAND_H
        self.d.rectangle((0, top, W, H), fill=BLACK)
        self.text(M, top + 40, self.t["waiting"], 30, bold=True, fill=WHITE)
        self.text(W - M, top + 40, self.t["since"].format(self.when(a["since"])), 26, fill=WHITE, right=True)
        self.text(M, top + 74, f"{a['project']}: {a['message']}", 24, fill=WHITE, width=W - 2 * M)

    def events_on(self, day):
        out = []
        for e in self.s.get("calendar") or []:
            start = datetime.fromisoformat(e["start"])
            end = datetime.fromisoformat(e["end"])
            if e.get("all_day"):
                if start.date() <= day < end.date():      # iCal: end is exclusive
                    out.append((0, start, end, e))
            elif start.date() == day and end > self.now:   # skip what is over
                out.append((1, start, end, e))
        return sorted(out, key=lambda x: x[:2])

    def busy_days(self):
        today = self.now.date()
        days = ((self.t["today"], self.events_on(today)),
                (self.t["tomorrow"], self.events_on(today + timedelta(days=1))))
        return [d for d in days if d[1]]

    def agenda(self, bottom, span=RIGHT, size=26):
        x0, x1 = span
        step = size + 14
        y = M + 24
        if "calendar" in self.errors:
            self.text(x0, y, self.t["today"], 28, bold=True)
            self.text(x0, y + 44, self.t["no_data"], size, fill=GRAY)
            return
        days = self.busy_days()
        # Rows that fit under the headings; tomorrow always keeps two of them.
        rows = (bottom - y - 12 - 60 * (len(days) - 1)) // step
        first = min(len(days[0][1]), rows - (min(len(days[1][1]), 2) if len(days) > 1 else 0))
        # Lines nobody needs let a long title wrap instead of being cut.
        spare = rows - sum(len(events) for _, events in days)
        for (title, events), room in zip(days, (first, rows - first)):
            self.text(x0, y, title, 28, bold=True)
            y += 12
            self.d.line((x0, y, x1, y), fill=BLACK, width=2)
            hidden = len(events) - room
            shown = events if hidden <= 0 else events[:room - 1]
            for _, start, end, e in shown:
                y += step
                col = 96
                f = font(size)
                lines = two_lines(e["title"], f, x1 - x0 - col - 8) if spare > 0 else None
                spare -= bool(lines)
                live = not e.get("all_day") and start <= self.now < end
                if live:
                    self.d.rectangle((x0, y - size - 5, x1, y + 6 + (size + 6 if lines else 0)), fill=BLACK)
                ink = WHITE if live else BLACK
                label = self.t["all_day"] if e.get("all_day") else f"{start:%H:%M}"
                pad = 8 if live else 0
                self.text(x0 + pad, y - 3, label, 24 if e.get("all_day") else size, bold=not e.get("all_day"), fill=ink)
                for i, line in enumerate(lines or (e["title"],)):
                    y += i * (size + 6)
                    self.text(x0 + col, y - 3, line, size, fill=ink, width=x1 - x0 - col - 8)
            if hidden > 0:
                y += step
                self.text(x0, y - 3, self.t["more"].format(len(events) - len(shown)), size, fill=GRAY)
            y += 50

    # --- pages ---------------------------------------------------------

    def day(self):
        waiting = bool((self.s.get("claude") or {}).get("attention"))
        blocks = self.blocks()
        if self.busy_days() or "calendar" in self.errors:
            self.two_columns(blocks, waiting)
        else:
            self.wide(blocks, waiting)
        if waiting:
            self.attention()

    def two_columns(self, blocks, waiting):
        """Clock and blocks on the left, agenda on the right."""
        bottom = H - BAND_H - 8 if waiting else H - M
        self.clock((LEFT[1] - LEFT[0]) // CLOCK_COLUMNS)
        # What the blocks do not use goes into the gaps, up to a limit.
        used = 200 + sum(57 + height for height, _ in blocks)
        gap = min(20, (bottom - used) // (1 + 2 * len(blocks)))
        y = 200 + gap
        self.text(LEFT[0], y, self.date(self.now), 30, bold=True)
        for height, draw in blocks:
            y += 20 + gap
            self.rule(y, LEFT)
            y += 37 + gap
            draw(y, LEFT)
            y += height
        mail = self.mail_lines(RIGHT[1] - RIGHT[0], 2)
        if mail:
            top = bottom - 6 - 38 * (len(mail) - 1)
            self.mail(RIGHT[0], top, mail)
            self.rule(top - 38, RIGHT)
            bottom = top - 44
        self.agenda(bottom - 2)
        self.low_battery(RIGHT[1], M + 24)

    def wide(self, blocks, waiting):
        """No agenda: a clock across the screen, blocks side by side below."""
        span = (M, W - M)
        pitch = 27 if waiting and blocks else 36
        self.clock(pitch)
        y = M + 7 * pitch + 58
        date = self.text(M, y, self.date(self.now), 30, bold=True)
        right = span[1] - self.low_battery(span[1], y)
        x = M + date + 40
        mail = self.mail_lines(right - 32 - x, 1)
        if mail:
            self.mail(x, y, mail)
        if not blocks:
            return
        y += 24
        self.rule(y, span)
        y += 44
        gap = 32
        width = (span[1] - span[0] - gap * (len(blocks) - 1)) // len(blocks)
        for i, (_, draw) in enumerate(blocks):
            x = span[0] + i * (width + gap)
            draw(y, (x, x + width))

    def night(self):
        """Last frame before the overnight pause: no clock, it would freeze."""
        # After midnight the day ahead is already today.
        ahead = self.now.date() + timedelta(days=self.now.hour >= 12)
        self.text(M, 76, self.date(ahead), 44, bold=True)
        self.text(W - M, 76, self.t["night"].format(self.s["night_until"]), 26, fill=GRAY, right=True)
        self.d.line((M, 100, W - M, 100), fill=BLACK, width=2)
        events = self.events_on(ahead)
        shown = events if len(events) <= 7 else events[:6]
        y = 100
        for _, start, _, e in shown:
            y += 54
            self.text(M, y, self.t["all_day"] if e.get("all_day") else f"{start:%H:%M}", 32, bold=not e.get("all_day"))
            self.text(M + 136, y, e["title"], 32, width=W - 2 * M - 136)
        if len(shown) < len(events):
            self.text(M, y + 54, self.t["more"].format(len(events) - len(shown)), 32, fill=GRAY)

    def render(self):
        self.night() if self.s.get("night_until") else self.day()
        return self.img.point([round(v / 17) * 17 for v in range(256)])


def png_4bit(img):
    """Encode as 4-bit grayscale PNG. Pillow only writes 4-bit with a palette."""
    px, w, h = img.tobytes(), img.width, img.height
    raw = b"".join(
        b"\0" + bytes((px[i] & 0xF0) | (px[i + 1] >> 4) for i in range(r * w, (r + 1) * w, 2)) for r in range(h))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 4, 0, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def packed(img):
    """The panel's own format: two pixels per byte, the left one in the low half."""
    px = img.tobytes()
    return bytes((px[i] >> 4) | (px[i + 1] & 0xF0) for i in range(0, len(px), 2))


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("state")
    ap.add_argument("output")
    ap.add_argument("--lang", choices=TEXT, default="en")
    ap.add_argument("--rotate", action="store_true", help="turn 180°, for the board mounted header down")
    a = ap.parse_args()
    img = Screen(json.loads(Path(a.state).read_text("utf-8")), a.lang).render()
    if a.rotate:
        img = img.transpose(Image.Transpose.ROTATE_180)
    out = Path(a.output)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(png_4bit(img))


if __name__ == "__main__":
    main()
