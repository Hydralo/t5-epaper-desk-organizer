import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
from http.server import ThreadingHTTPServer
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent.parent))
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
        self.assertTrue(self.get("/frame.png", **{"Battery-Voltage": "3.8"}).startswith(b"\x89PNG"))
        self.assertEqual(server.device()["battery"], 50)
        self.assertIn(b"battery about 50%", self.get("/"))

    def test_bad_voltage_is_ignored(self):
        for value in ("nan", "inf", "abc"):
            self.get("/frame.png", **{"Battery-Voltage": value})
            self.assertNotIn("battery", server.device())

    def test_unknown_state_is_404(self):
        for path in ("/?state=../config", "/preview.png?state=%3Cscript%3E", "/config.json"):
            with self.assertRaises(urllib.error.HTTPError) as e:
                self.get(path)
            self.assertEqual(e.exception.code, 404)
            e.exception.close()

    def test_curve(self):
        self.assertEqual([server.percent(v) for v in (3.0, 3.3, 4.2, 4.3)], [0, 0, 100, 100])


if __name__ == "__main__":
    unittest.main()
