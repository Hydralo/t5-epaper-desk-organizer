import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
import zlib
from datetime import datetime
from http.server import ThreadingHTTPServer
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent.parent))
import render  # noqa: E402
import server  # noqa: E402


class Quiet(server.Handler):
    def log_message(self, *args):
        pass


class ServerTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        original = server.DEVICE
        server.DEVICE = Path(tmp.name) / "data" / "device.json"
        self.addCleanup(setattr, server, "DEVICE", original)
        self.http = ThreadingHTTPServer(("127.0.0.1", 0), Quiet)
        threading.Thread(target=self.http.serve_forever, daemon=True).start()
        self.addCleanup(self.http.server_close)
        self.addCleanup(self.http.shutdown)

    def get(self, path, **headers):
        req = urllib.request.Request(f"http://127.0.0.1:{self.http.server_port}{path}", headers=headers)
        with urllib.request.build_opener(urllib.request.ProxyHandler({})).open(req) as r:
            return r.read()

    def test_only_the_board_counts_as_a_visit(self):
        self.assertIn(b"has not connected", self.get("/"))
        self.get("/preview.png")
        self.assertEqual(server.device(), {})
        body = self.get("/frame.bin", **{"Battery-Voltage": "3.8"})
        self.assertEqual(len(zlib.decompress(body)), 960 * 540 // 2)
        self.assertEqual(server.device()["battery"], 50)
        self.assertIn(b"battery about 50%", self.get("/"))

    def test_bad_voltage_is_ignored(self):
        for value in ("nan", "inf", "abc"):
            self.get("/frame.bin", **{"Battery-Voltage": value})
            self.assertNotIn("battery", server.device())

    def test_unknown_state_is_404(self):
        for path in ("/?state=../config", "/preview.png?state=%3Cscript%3E", "/config.json"):
            with self.assertRaises(urllib.error.HTTPError) as e:
                self.get(path)
            self.assertEqual(e.exception.code, 404)
            e.exception.close()

    def test_curve(self):
        self.assertEqual([server.percent(v) for v in (3.0, 3.3, 4.2, 4.3)], [0, 0, 100, 100])

    def test_left_pixel_is_in_the_low_half(self):
        img = server.Image.new("L", (2, 1))
        img.putpixel((0, 0), 17 * 3)
        img.putpixel((1, 0), 17 * 12)
        self.assertEqual(render.packed(img), bytes([0xC3]))

    def test_sleep(self):
        cfg = {"refresh_minutes": 10, "night": ["23:00", "07:00"]}
        for clock, seconds in (("14:20:05", 596), ("14:19:50", 611), ("22:55:00", 301), ("22:59:50", 31),
                               ("23:00:00", 8 * 3600 + 1), ("06:59:30", 31), ("07:00:00", 601)):
            now = datetime.fromisoformat(f"2026-12-22T{clock}")
            self.assertEqual(server.seconds_to_sleep(now, cfg), seconds, clock)
        cfg["night"] = None
        self.assertEqual(server.seconds_to_sleep(datetime(2026, 12, 22, 23, 55), cfg), 301)

    def test_live_state_uses_today_and_knows_the_night(self):
        cfg = server.config()
        day = server.live_state(cfg, datetime(2027, 3, 1, 14, 19, 50))
        self.assertEqual(day["now"][:16], "2027-03-01T14:20")
        self.assertEqual(day["calendar"][0]["start"][:10], "2027-03-01")
        self.assertNotIn("night_until", day)
        self.assertEqual(server.live_state(cfg, datetime(2027, 3, 1, 23, 0))["night_until"], "07:00")


if __name__ == "__main__":
    unittest.main()
