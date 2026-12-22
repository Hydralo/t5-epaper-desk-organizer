"""Draws the organizer screen: a JSON state in, a 960x540 16-gray PNG out.

    python render.py fixtures/day.json out/day.png [--lang ru] [--rotate]

The panel is 4.7" at about 235 dpi, so 24 px is only 2.6 mm: nothing here is
drawn smaller than that.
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
        "today": "Today", "tomorrow": "Tomorrow", "all_day": "all day", "free": "Nothing planned",
        "more": "+{} more", "printer": "Printer", "idle": "Idle", "paused": "Paused", "failed": "Print failed",
        "finished": "Print finished", "done_at": "done at {}", "layer": "layer {} of {}",
        "session": "Claude 5 h", "week": "Week", "resets": "resets {}", "no_data": "No data", "since": "since {}",
        "waiting": "Claude is waiting for you", "battery": "Battery {}%", "night": "Back at {}",
    },
    "ru": {
        "days": "Понедельник Вторник Среда Четверг Пятница Суббота Воскресенье".split(),
        "short": "пн вт ср чт пт сб вс".split(),
        "months": "января февраля марта апреля мая июня июля августа сентября октября ноября декабря".split(),
        "today": "Сегодня", "tomorrow": "Завтра", "all_day": "день", "free": "Ничего не запланировано",
        "more": "ещё {}", "printer": "Принтер", "idle": "Свободен", "paused": "Пауза", "failed": "Ошибка печати",
        "finished": "Печать готова", "done_at": "готово в {}", "layer": "слой {} из {}",
        "session": "Claude 5 ч", "week": "Неделя", "resets": "сброс {}", "no_data": "Нет данных", "since": "с {}",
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
CLOCK_XY, CLOCK_PITCH, CLOCK_DOT = (M, M), 18, 16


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

    def clock(self):
        x, y = CLOCK_XY
        for char in f"{self.now:%H:%M}":
            rows = DIGITS[char].split()
            for r, row in enumerate(rows):
                for c, on in enumerate(row):
                    if on == "1":
                        px, py = x + c * CLOCK_PITCH, y + r * CLOCK_PITCH
                        self.d.rectangle((px, py, px + CLOCK_DOT - 1, py + CLOCK_DOT - 1), fill=BLACK)
            x += (len(rows[0]) + 1) * CLOCK_PITCH

    def date_and_mail(self, y):
        right = LEFT[1]
        unread = self.s.get("mail", {}).get("unread")
        label = "–" if unread is None else str(unread) if unread < 100 else "99+"
        if unread != 0:
            right -= self.text(right, y, label, 30, bold=True, right=True) + 10
            box = (right - 36, y - 24, right, y)
            self.d.rectangle(box, outline=BLACK, width=3)
            self.d.line((box[0] + 1, box[1] + 2, right - 18, y - 9, right - 1, box[1] + 2), fill=BLACK, width=3)
            right = box[0] - 14
        self.text(LEFT[0], y, self.date(self.now), 30, bold=True, width=right - LEFT[0])

    def printer(self, y):
        x0, x1 = LEFT
        p = self.s.get("printer") or {"status": "no_data"}
        status = p["status"]
        if status in ("printing", "paused"):
            pct = f"{p['percent']}%"
            w = self.text(x1, y, pct, 30, bold=True, right=True)
            self.text(x0, y, p["job"], 28, bold=True, width=x1 - x0 - w - 16)
            self.bar(x0, y + 14, x1, p["percent"])
            note = self.t["paused"] if status == "paused" else self.t["done_at"].format(self.when(p["done_at"]))
            w = self.text(x0, y + 62, note, 24, bold=status == "paused")
            if p.get("layer"):
                self.text(x1, y + 62, self.t["layer"].format(p["layer"], p["layers"]), 24, fill=GRAY, right=True)
        else:
            w = self.text(x1, y, self.t[status], 26, bold=status in ("failed", "finished"),
                          fill=GRAY if status in ("idle", "no_data") else BLACK, right=True)
            self.text(x0, y, self.t["printer"], 28, bold=True)
            if p.get("job"):
                self.text(x0, y + 40, p["job"], 24, fill=GRAY, width=x1 - x0)

    def limits(self, y):
        """Two limits side by side."""
        usage = (self.s.get("claude") or {}).get("limits")
        x0, x1 = LEFT
        if not usage:
            self.text(x0, y, "Claude", 28, bold=True)
            self.text(x1, y, self.t["no_data"], 26, fill=GRAY, right=True)
            return
        gap = 32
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

    def agenda(self, bottom, span=RIGHT, size=26):
        x0, x1 = span
        step = size + 14
        y = M + 24
        if self.s.get("calendar") is None:
            self.text(x0, y, self.t["today"], 28, bold=True)
            self.text(x0, y + 44, self.t["no_data"], size, fill=GRAY)
            return
        today = self.now.date()
        days = [(self.t["today"], self.events_on(today)),
                (self.t["tomorrow"], self.events_on(today + timedelta(days=1)))]
        # Rows that fit under two headings; tomorrow always keeps two of them.
        rows = (bottom - y - 72) // step
        first = min(max(len(days[0][1]), 1), rows - min(max(len(days[1][1]), 1), 2))
        # Lines nobody needs let a long title wrap instead of being cut.
        spare = rows - sum(max(len(events), 1) for _, events in days)
        for (title, events), room in zip(days, (first, rows - first)):
            self.text(x0, y, title, 28, bold=True)
            y += 12
            self.d.line((x0, y, x1, y), fill=BLACK, width=2)
            if not events:
                y += step
                self.text(x0, y - 4, self.t["free"], size, fill=GRAY)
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
        waiting = (self.s.get("claude") or {}).get("attention")
        bottom = H - (BAND_H if waiting else M)
        # The clock never moves; the blocks under it share the space left.
        gap = 0 if waiting else 14
        self.clock()
        self.date_and_mail(200 + gap)
        self.rule(220 + 2 * gap, LEFT)
        self.printer(258 + 3 * gap)
        self.rule(338 + 4 * gap, LEFT)
        self.limits(374 + 5 * gap)
        self.agenda(bottom - (10 if waiting else 0))
        if waiting:
            self.attention()
        battery = self.s.get("battery")
        if battery is not None and battery <= 20:
            self.text(RIGHT[1], M + 24, self.t["battery"].format(battery), 24, bold=True, right=True)

    def night(self):
        """Last frame before the overnight pause: no clock, it would freeze."""
        tomorrow = self.now.date() + timedelta(days=1)
        self.text(M, 76, self.date(tomorrow), 44, bold=True)
        self.text(W - M, 76, self.t["night"].format(self.s["night_until"]), 26, fill=GRAY, right=True)
        self.d.line((M, 100, W - M, 100), fill=BLACK, width=2)
        events = self.events_on(tomorrow)
        if not events:
            self.text(M, 156, self.t["free"], 32, fill=GRAY)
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
