"""Serves the screen to the board and a preview page to a browser.

    python server.py [--host 0.0.0.0] [--port 8080]

/frame.bin    for the board: zlib-packed pixels, and in the X-Sleep header the
              seconds to sleep; it may send its battery as Battery-Voltage
/             preview page; opening it does not count as a visit of the board
"""
import argparse
import html
import json
import math
import os
import zlib
from datetime import datetime, timedelta
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, quote, urlsplit

from PIL import Image

import homeassistant
import render

ROOT = Path(__file__).parent
DEVICE = ROOT / "data" / "device.json"      # last visit, survives a restart

# Rough LiPo curve: volts -> percent. Good enough for a "charge me" hint.
CURVE = [(3.3, 0), (3.6, 10), (3.7, 25), (3.8, 50), (3.95, 75), (4.2, 100)]

PAGE = """<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<meta http-equiv="refresh" content="60"><title>Desk organizer</title>
<style>
body {{ font: 16px/1.5 system-ui, sans-serif; max-width: 960px; margin: 32px auto; padding: 0 16px;
       background: #e9e9e6; color: #222 }}
img {{ display: block; width: 100%; height: auto; border: 1px solid #999; box-sizing: border-box }}
nav a {{ color: inherit; margin-right: 14px }} nav a[aria-current] {{ font-weight: 700; text-decoration: none }}
</style>
<h1>Desk organizer</h1>
<p>{device}</p>
<img src="/preview.png{query}" width="960" height="540" alt="Screen: {name}">
<p>{source}</p>
<nav>{links}</nav>
</html>"""


def percent(volts):
    if volts <= CURVE[0][0]:
        return 0
    for (v0, p0), (v1, p1) in zip(CURVE, CURVE[1:]):
        if volts <= v1:
            return round(p0 + (p1 - p0) * (volts - v0) / (v1 - v0))
    return 100


def config():
    """Read on every request, so an edit needs no restart."""
    return json.loads((ROOT / "config.json").read_text("utf-8"))


def device():
    try:
        return json.loads(DEVICE.read_text("utf-8"))
    except (FileNotFoundError, ValueError):
        return {}


def remember(voltage):
    seen = {"seen_at": datetime.now().astimezone().isoformat(timespec="seconds")}
    try:
        volts = float(voltage)
    except (TypeError, ValueError):
        volts = math.nan
    if math.isfinite(volts):
        seen.update(voltage=volts, battery=percent(volts))
    DEVICE.parent.mkdir(exist_ok=True)
    DEVICE.write_text(json.dumps(seen), "utf-8")


def moved(value, days):
    """Test data with every date moved by `days`."""
    if isinstance(value, dict):
        return {k: moved(v, days) for k, v in value.items()}
    if isinstance(value, list):
        return [moved(v, days) for v in value]
    try:
        return (datetime.fromisoformat(value) + days).isoformat()
    except (TypeError, ValueError):
        return value


def is_night(now, night):
    """`night` is ["23:00", "07:00"], or null for no pause."""
    if not night:
        return False
    start, end = night
    clock = f"{now:%H:%M}"
    return start <= clock < end if start < end else clock >= start or clock < end


def next_time(now, clock):
    """The next moment the clock shows `clock`."""
    hour, minute = map(int, clock.split(":"))
    at = now.replace(hour=hour, minute=minute, second=0, microsecond=0)
    return at if at > now else at + timedelta(days=1)


def seconds_to_sleep(now, cfg):
    """Until the next round time, the start of the night or the end of it."""
    night = cfg["night"]
    if is_night(now, night):
        wake = next_time(now, night[1])
    else:
        step = cfg["refresh_minutes"]
        midnight = now.replace(hour=0, minute=0, second=0, microsecond=0)
        # The board's timer drifts: waking a bit early must not mean twice.
        passed = int((now - midnight).total_seconds() + 60) // (step * 60)
        wake = midnight + timedelta(minutes=step * (passed + 1))
        if night:
            wake = min(wake, max(next_time(now, night[0]), now + timedelta(seconds=30)))
    return math.ceil((wake - now).total_seconds()) + 1


def load_env(path):
    """KEY=VALUE lines for a start without Docker; real variables win."""
    if path.exists():
        for line in path.read_text("utf-8").splitlines():
            key, sep, value = line.partition("=")
            if sep and not line.lstrip().startswith("#"):
                os.environ.setdefault(key.strip(), value.strip().strip("\"'"))


def connected():
    return bool(os.environ.get("HA_URL") and os.environ.get("HA_TOKEN"))


def test_data(cfg, now):
    """The chosen test file with its dates moved to today."""
    state = json.loads((ROOT / cfg["state"]).read_text("utf-8"))
    then = datetime.fromisoformat(state["now"])
    return moved(state, timedelta(days=(now.date() - then.date()).days))


def live_state(cfg, now):
    """What the board shows now."""
    if connected():
        state = homeassistant.read(os.environ["HA_URL"], os.environ["HA_TOKEN"], now)
    else:
        state = test_data(cfg, now)
    # Rounded, as the board may wake a few seconds before the minute.
    shown = now + timedelta(seconds=30)
    state["now"] = shown.isoformat()
    state.pop("night_until", None)
    if is_night(shown, cfg["night"]):
        state["night_until"] = cfg["night"][1]
    battery = device().get("battery")
    if battery is not None:
        state["battery"] = battery
    return state


def page(chosen, cfg):
    seen = device()
    if seen:
        at = datetime.fromisoformat(seen["seen_at"])
        minutes = int((datetime.now().astimezone() - at).total_seconds() // 60)
        status = f"Board last seen {minutes} min ago ({at:%d.%m %H:%M})"
        if "battery" in seen:
            status += f", battery about {seen['battery']}% ({seen['voltage']:.2f} V)"
    else:
        status = "The board has not connected yet"
    links = '<a href="/"%s>on the board now</a>' % ("" if chosen else " aria-current=page") + "".join(
        f'<a href="/?state={quote(n)}"{" aria-current=page" if n == chosen else ""}>{html.escape(n)}</a>'
        for n in fixtures())
    source = "Data from Home Assistant" if connected() and not chosen else \
        f"Test data: {chosen or Path(cfg['state']).stem}"
    return PAGE.format(device=status, name=html.escape(chosen or "now"),
                       query=f"?state={quote(chosen)}" if chosen else "",
                       source=html.escape(source), links=links).encode()


def fixtures():
    return {p.stem: p for p in sorted((ROOT / "fixtures").glob("*.json"))}


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        url = urlsplit(self.path)
        cfg = config()
        now = datetime.now()
        chosen = parse_qs(url.query).get("state", [""])[0]
        if chosen and chosen not in fixtures():
            self.send_error(404)
        elif url.path == "/frame.bin":
            remember(self.headers.get("Battery-Voltage"))
            img = render.Screen(live_state(cfg, now), cfg["lang"]).render()
            if cfg["rotate"]:
                img = img.transpose(Image.Transpose.ROTATE_180)
            self.reply("application/octet-stream", zlib.compress(render.packed(img), 9),
                       {"X-Sleep": seconds_to_sleep(now, cfg)})
        elif url.path == "/preview.png":
            state = json.loads(fixtures()[chosen].read_text("utf-8")) if chosen else live_state(cfg, now)
            self.reply("image/png", render.png_4bit(render.Screen(state, cfg["lang"]).render()))
        elif url.path == "/":
            self.reply("text/html; charset=utf-8", page(chosen, cfg))
        else:
            self.send_error(404)

    def reply(self, kind, body, headers={}):
        self.send_response(200)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        for name, value in headers.items():
            self.send_header(name, str(value))
        self.end_headers()
        self.wfile.write(body)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--host", default="127.0.0.1", help="0.0.0.0 lets the board, and the whole network, connect")
    ap.add_argument("--port", type=int, default=8080)
    a = ap.parse_args()
    load_env(ROOT.parent / ".env")
    print(f"http://{a.host}:{a.port}", "with Home Assistant" if connected() else "with test data", flush=True)
    try:
        ThreadingHTTPServer((a.host, a.port), Handler).serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
