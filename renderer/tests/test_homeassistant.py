import json
import os
import sys
import threading
import unittest
from datetime import datetime, timedelta, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).parent.parent))
import homeassistant  # noqa: E402
import render  # noqa: E402
import server  # noqa: E402

NOW = datetime(2026, 12, 22, 14, 20)


def utc(at):
    return at.astimezone(timezone.utc).isoformat()


def states(status, changed=NOW, **values):
    values = {"print_progress": "71", "current_layer": "113", "total_layer_count": "201",
              "task_name": "enclosure_front_v2", "end_time": utc(NOW + timedelta(hours=2)), **values}
    out = {f"sensor.my_h2s_{k}": {"entity_id": f"sensor.my_h2s_{k}", "state": v, "attributes": {}}
           for k, v in values.items()}
    out["sensor.my_h2s_print_status"] = {
        "entity_id": "sensor.my_h2s_print_status", "state": status, "last_changed": utc(changed),
        "attributes": {"options": ["failed", "finish", "idle", "pause", "running", "slicing"]}}
    out["sensor.other_print_status"] = {
        "entity_id": "sensor.other_print_status", "state": "ok", "last_changed": utc(changed), "attributes": {}}
    return out


class PrinterTest(unittest.TestCase):
    def test_printing(self):
        self.assertEqual(homeassistant.printer(states("running"), NOW), {
            "status": "printing", "job": "enclosure_front_v2", "percent": 71,
            "done_at": "2026-12-22T16:20:00", "layer": 113, "layers": 201})

    def test_preparing_without_values_still_draws(self):
        blank = dict.fromkeys(("print_progress", "current_layer", "total_layer_count", "task_name", "end_time"), "unknown")
        block = homeassistant.printer(states("prepare", **blank), NOW)
        self.assertEqual(block, {"status": "printing", "job": "", "percent": 0})
        render.Screen({"now": NOW.isoformat(), "printer": block}).render()

    def test_nothing_to_show(self):
        for status in ("idle", "offline", "unavailable", "unknown"):
            self.assertIsNone(homeassistant.printer(states(status), NOW), status)
        self.assertIsNone(homeassistant.printer({}, NOW))

    def test_result_disappears_after_a_while(self):
        for status, shown in (("finish", "finished"), ("failed", "failed")):
            self.assertEqual(homeassistant.printer(states(status, NOW - timedelta(hours=11)), NOW)["status"], shown)
            self.assertIsNone(homeassistant.printer(states(status, NOW - timedelta(hours=13)), NOW))


class FakeHomeAssistant(BaseHTTPRequestHandler):
    code = 200
    seen = []

    def do_GET(self):
        self.seen.append((self.path, self.headers["Authorization"]))
        self.send_response(self.code)
        if self.code == 302:
            self.send_header("Location", "/elsewhere")
        self.end_headers()
        if self.code == 200:
            self.wfile.write(json.dumps(list(states("running").values())).encode())

    def log_message(self, *args):
        pass


class ReadTest(unittest.TestCase):
    def setUp(self):
        FakeHomeAssistant.code, FakeHomeAssistant.seen = 200, []
        http = ThreadingHTTPServer(("127.0.0.1", 0), FakeHomeAssistant)
        threading.Thread(target=http.serve_forever, kwargs={"poll_interval": 0.02}, daemon=True).start()
        self.addCleanup(http.server_close)
        self.addCleanup(http.shutdown)
        self.url = f"http://127.0.0.1:{http.server_port}/"

    def test_live_state_comes_from_home_assistant(self):
        with mock.patch.dict(os.environ, HA_URL=self.url, HA_TOKEN="secret"):
            state = server.live_state(server.config(), NOW)
        self.assertEqual(FakeHomeAssistant.seen, [("/api/states", "Bearer secret")])
        self.assertEqual(state["printer"]["percent"], 71)
        self.assertNotIn("calendar", state)
        render.Screen(state).render()

    def test_failures_become_no_data(self):
        for code, requests in ((401, 1), (302, 1), (500, 2)):
            FakeHomeAssistant.code, FakeHomeAssistant.seen = code, []
            with mock.patch("sys.stderr") as log:
                self.assertEqual(homeassistant.read(self.url, "secret", NOW), {"errors": ["printer"]})
            self.assertEqual(len(FakeHomeAssistant.seen), requests, code)
            self.assertNotIn("secret", str(log.mock_calls))

    def test_env_file(self):
        with mock.patch.dict(os.environ, {"TZ": "UTC"}, clear=True):
            path = mock.Mock(**{"read_text.return_value": '# note\nHA_URL="http://x"\nTZ=Other\n\nHA_TOKEN=a=b\n'})
            server.load_env(path)
            self.assertEqual(dict(os.environ), {"TZ": "UTC", "HA_URL": "http://x", "HA_TOKEN": "a=b"})


if __name__ == "__main__":
    unittest.main()
