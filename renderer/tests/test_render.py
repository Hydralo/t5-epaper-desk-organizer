import io
import json
import sys
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).parent.parent
sys.path.insert(0, str(ROOT))
import render  # noqa: E402


def load(name):
    return json.loads((ROOT / "fixtures" / f"{name}.json").read_text("utf-8"))


class RenderTest(unittest.TestCase):
    def test_every_fixture_in_every_language(self):
        for path in (ROOT / "fixtures").glob("*.json"):
            for lang in render.TEXT:
                with self.subTest(path.stem, lang=lang):
                    img = render.Screen(load(path.stem), lang).render()
                    self.assertEqual(img.size, (960, 540))
                    self.assertTrue(all(v % 17 == 0 for v in set(img.tobytes())))

    def test_png_is_4_bit_and_lossless(self):
        img = render.Screen(load("day")).render()
        data = render.png_4bit(img)
        self.assertEqual(data[24:26], bytes((4, 0)))  # bit depth, grayscale
        self.assertEqual(Image.open(io.BytesIO(data)).convert("L").tobytes(), img.tobytes())

    def test_languages_have_the_same_keys(self):
        self.assertEqual(render.TEXT["en"].keys(), render.TEXT["ru"].keys())

    def test_agenda_never_reaches_the_attention_strip(self):
        state = load("overflow")
        with_strip = render.Screen(state).render()
        row = with_strip.crop((500, 540 - render.BAND_H - 8, 960, 540 - render.BAND_H))
        self.assertEqual(set(row.tobytes()), {255})

    def test_finished_events_disappear(self):
        s = render.Screen(load("day"))
        self.assertNotIn("Morning standup", [e[3]["title"] for e in s.events_on(s.now.date())])

    def test_missing_blocks_leave_no_trace(self):
        state = {"now": load("day")["now"]}
        clean = render.Screen(state).render().tobytes()
        empty = dict(state, printer={"status": "idle"}, claude={"limits": None, "attention": None},
                     calendar=[], mail={"accounts": [{"name": "Work", "unread": 0}]})
        self.assertEqual(render.Screen(empty).render().tobytes(), clean)

    def test_any_mix_of_blocks_stays_clear_of_the_strip(self):
        full = load("overflow")
        for skip in range(16):
            state = {k: v for k, v in full.items()
                     if k not in [n for i, n in enumerate(("printer", "calendar", "mail", "battery")) if skip >> i & 1]}
            for limits in (full["claude"]["limits"], None):
                state["claude"] = dict(full["claude"], limits=limits)
                img = render.Screen(state).render()
                row = img.crop((0, 540 - render.BAND_H - 4, 960, 540 - render.BAND_H))
                self.assertEqual(set(row.tobytes()), {255}, state.keys())

    def test_mail_lists_only_mailboxes_with_new_mail(self):
        accounts = [{"name": "Personal", "unread": 3}, {"name": "Shop", "unread": 0}, {"name": "Work", "unread": None}]
        s = render.Screen({"now": load("day")["now"], "mail": {"accounts": accounts}})
        self.assertEqual(s.mail_lines(404, 2), [[("Personal", "3"), ("Work", "–")]])

    def test_every_mailbox_is_shown_or_counted(self):
        s = render.Screen({"now": load("day")["now"]})
        for n in range(1, 12):
            for name in ("A", "Personal", "A mailbox with a long name"):
                s.s["mail"] = {"accounts": [{"name": name, "unread": 5}] * n}
                for width, limit in ((404, 2), (500, 1), (300, 1)):
                    lines = s.mail_lines(width, limit)
                    boxes = [b for line in lines for b in line]
                    extra = int(boxes.pop()[0]) if boxes[-1][0].startswith("+") else 0
                    self.assertEqual(len(boxes) + extra, n)
                    self.assertLessEqual(len(lines), limit)

    def test_night_page_after_midnight_shows_the_day_that_began(self):
        state = load("night")
        before = render.Screen(state).render().tobytes()
        self.assertEqual(render.Screen(dict(state, now="2026-12-23T02:00:00")).render().tobytes(), before)


if __name__ == "__main__":
    unittest.main()
