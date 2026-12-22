"""Reads what the screen shows from Home Assistant.

HA_URL and HA_TOKEN come from the environment or from the .env file next to
compose.yaml. The token is never logged or sent anywhere else.
"""
import json
import sys
import urllib.error
import urllib.request
from datetime import datetime, timedelta

TIMEOUT = 3                             # seconds; the board gives up after 10
KEEP_RESULT = timedelta(hours=12)       # how long "Print finished" stays

# ha-bambulab, https://github.com/greghesp/ha-bambulab
STATUS = {
    "running": "printing", "prepare": "printing", "init": "printing", "slicing": "printing",
    "pause": "paused", "finish": "finished", "failed": "failed",
}


class NoRedirect(urllib.request.HTTPRedirectHandler):
    """A redirect would carry the token to another address."""

    def redirect_request(self, *args):
        return None


OPENER = urllib.request.build_opener(NoRedirect, urllib.request.ProxyHandler({}))


def fetch_states(url, token):
    """All entities as {entity_id: {"state": ..., "attributes": ...}}."""
    request = urllib.request.Request(url.rstrip("/") + "/api/states", headers={"Authorization": f"Bearer {token}"})
    for attempt in (1, 2):
        try:
            with OPENER.open(request, timeout=TIMEOUT) as answer:
                return {e["entity_id"]: e for e in json.load(answer)}
        except urllib.error.HTTPError as e:
            if e.code < 500 or attempt == 2:
                raise
        except OSError:
            if attempt == 2:
                raise


def local(iso):
    """Home Assistant's UTC time as local time without a zone, or None."""
    try:
        return datetime.fromisoformat(iso.replace("Z", "+00:00")).astimezone().replace(tzinfo=None)
    except ValueError:                  # "unknown", "unavailable"
        return None


def number(text):
    try:
        return round(float(text))
    except ValueError:
        return None


def printer(states, now):
    """The printer block, or None if there is nothing to show."""
    # The user can rename a printer, so recognise the sensor by its options.
    found = sorted(i for i, e in states.items()
                   if i.endswith("_print_status") and "slicing" in (e["attributes"].get("options") or []))
    if not found:
        return None
    prefix = found[0][:-len("print_status")]

    def value(name):
        return states.get(prefix + name, {}).get("state", "unknown")

    # Switched off, idle and out of reach look alike: nothing to show.
    status = STATUS.get(value("print_status"))
    if not status:
        return None
    job = value("task_name")
    block = {"status": status, "job": "" if job in ("unknown", "unavailable") else job}
    if status in ("finished", "failed"):
        changed = local(states[found[0]]["last_changed"])
        return block if changed and now - changed < KEEP_RESULT else None

    block["percent"] = number(value("print_progress")) or 0
    done_at = local(value("end_time"))
    if done_at and done_at > now:
        block["done_at"] = done_at.isoformat()
    layer, layers = number(value("current_layer")), number(value("total_layer_count"))
    if layer and layers:
        block.update(layer=layer, layers=layers)
    return block


def read(url, token, now):
    """The part of the screen's state that Home Assistant knows."""
    try:
        states = fetch_states(url, token)
    except (OSError, ValueError) as e:  # HTTPError and URLError are OSErrors
        hint = "the token was refused" if getattr(e, "code", None) == 401 else str(e)
        print(f"Home Assistant: {hint}", file=sys.stderr, flush=True)
        return {"errors": ["printer"]}
    return {"printer": printer(states, now)}
