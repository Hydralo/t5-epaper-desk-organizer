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


if __name__ == "__main__":
    unittest.main()
