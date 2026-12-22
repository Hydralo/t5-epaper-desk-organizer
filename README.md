# E-paper desk organizer

A desk display on a LilyGO T5 4.7" S3 (960x540, 16 grays): clock, calendar for
today and tomorrow, 3D printer progress, Claude usage limits and unread mail.
A black strip appears when Claude is waiting for an answer.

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
.venv/bin/python -m unittest tests/test_render.py
```

Options: `--lang ru` for Russian labels, `--rotate` to turn the picture 180°.
Edit a file in `fixtures` to see how the screen reacts.

## License

MIT. The Inter font in `renderer/fonts` is under the SIL Open Font License.
