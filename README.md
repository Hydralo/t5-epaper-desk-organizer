# E-paper desk organizer

A desk display on a LilyGO T5 4.7" S3 (960x540, 16 grays): clock, calendar for
today and tomorrow, 3D printer progress, Claude usage limits and unread mail.
A black strip appears when Claude is waiting for an answer. Blocks with nothing
to show are left out, and the rest of the screen takes their place.

![Screen](docs/screens/attention.png)

## How it works

Home Assistant collects the data. The renderer turns it into a PNG. The board
wakes up, downloads the PNG, shows it and goes back to sleep.

Status: the renderer draws test data from `renderer/fixtures`. The Home
Assistant source, the firmware and the enclosure are not here yet.

## Try the renderer

```sh
cd renderer
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt
.venv/bin/python render.py fixtures/day.json out/day.png
.venv/bin/python -m unittest discover tests
```

Options: `--lang ru` for Russian labels, `--rotate` to turn the picture 180°.
Edit a file in `fixtures` to see how the screen reacts.

## Preview in a browser

```sh
.venv/bin/python server.py
```

Open http://127.0.0.1:8080. The page shows the screen, the board's last visit
and its battery. The board itself downloads `/frame.png`. For that, start the
server with `--host 0.0.0.0`; there is no password, so anyone on your network
can then open the page.

Settings are in `renderer/config.json`: `lang`, `rotate` (for the board only)
and `state`, the file the board gets. Changes apply without a restart.

## License

MIT. The Inter font in `renderer/fonts` is under the SIL Open Font License.
