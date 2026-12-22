"""Serves the screen to the board and a preview page to a browser.

    python server.py [--host 0.0.0.0] [--port 8080]

/frame.png    for the board; it may send its battery in a Battery-Voltage header
/             preview page; opening it does not count as a visit of the board
"""
import argparse
import html
import json
import math
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, quote, urlsplit

from PIL import Image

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
<img src="/preview.png?state={query}" width="960" height="540" alt="Screen: {name}">
<p>Test data. The board gets <b>{live}</b>.</p>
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


def frame(path, cfg, battery=None, rotate=False):
    state = json.loads(path.read_text("utf-8"))
    if battery is not None:
        state["battery"] = battery
    img = render.Screen(state, cfg["lang"]).render()
    return render.png_4bit(img.transpose(Image.Transpose.ROTATE_180) if rotate else img)


def page(chosen, live):
    seen = device()
    if seen:
        at = datetime.fromisoformat(seen["seen_at"])
        minutes = int((datetime.now().astimezone() - at).total_seconds() // 60)
        status = f"Board last seen {minutes} min ago ({at:%d.%m %H:%M})"
        if "battery" in seen:
            status += f", battery about {seen['battery']}% ({seen['voltage']:.2f} V)"
    else:
        status = "The board has not connected yet"
    links = "".join(
        f'<a href="/?state={quote(n)}"{" aria-current=page" if n == chosen else ""}>{html.escape(n)}</a>'
        for n in fixtures())
    return PAGE.format(device=status, name=html.escape(chosen), query=quote(chosen),
                       live=html.escape(live), links=links).encode()


def fixtures():
    return {p.stem: p for p in sorted((ROOT / "fixtures").glob("*.json"))}


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        url = urlsplit(self.path)
        cfg = config()
        live = ROOT / cfg["state"]
        chosen = parse_qs(url.query).get("state", [live.stem])[0]
        if url.path == "/frame.png":
            remember(self.headers.get("Battery-Voltage"))
            self.reply("image/png", frame(live, cfg, device().get("battery"), cfg["rotate"]))
        elif url.path == "/preview.png" and chosen in fixtures():
            self.reply("image/png", frame(fixtures()[chosen], cfg))
        elif url.path == "/" and chosen in fixtures():
            self.reply("text/html; charset=utf-8", page(chosen, live.stem))
        else:
            self.send_error(404)

    def reply(self, kind, body):
        self.send_response(200)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--host", default="127.0.0.1", help="0.0.0.0 lets the board, and the whole network, connect")
    ap.add_argument("--port", type=int, default=8080)
    a = ap.parse_args()
    print(f"http://{a.host}:{a.port}")
    try:
        ThreadingHTTPServer((a.host, a.port), Handler).serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
