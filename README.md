# E-paper desk organizer

A desk display on a LilyGO T5 4.7" S3 (960x540, 16 grays): clock, calendar for
today and tomorrow, 3D printer progress, Claude usage limits and unread mail.
A black strip appears when Claude is waiting for an answer. Blocks with nothing
to show are left out, and the rest of the screen takes their place.

![Screen](docs/screens/attention.png)

## How it works

Home Assistant collects the data. The renderer turns it into a picture. The
board wakes up, downloads the picture, shows it and goes back to sleep. The
renderer also tells the board how long to sleep, so the refresh rate and the
night pause are changed on the server, without flashing.

Status: the printer comes from Home Assistant. Calendar, mail and Claude are not
connected yet, and the enclosure is not here. Without Home Assistant the
renderer shows test data from `renderer/fixtures`.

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
and its battery. The board itself downloads `/frame.bin`. For that, start the
server with `--host 0.0.0.0`; there is no password, so anyone on your network
can then open the page.

Settings are in `renderer/config.json` and apply without a restart:

| Setting | Meaning |
|---|---|
| `lang` | `en` or `ru` |
| `rotate` | turn the picture 180° on the board |
| `refresh_minutes` | how often the board wakes up |
| `night` | pause, for example `["23:00", "07:00"]`; `null` for none |
| `state` | test data file, used without Home Assistant |

## Home Assistant

The printer comes from the
[ha-bambulab](https://github.com/greghesp/ha-bambulab) integration. The renderer
finds its sensors by itself; keep their default English entity IDs.

1. In Home Assistant create a separate user without administrator rights, sign in
   as that user and create a long-lived access token in the profile.
2. Copy `.env.example` to `.env` and fill in `HA_URL`, `HA_TOKEN` and `TZ`, your
   time zone.
3. Restart the renderer.

A printer that is off or idle takes no space. "Print finished" stays for 12
hours. If Home Assistant does not answer, the screen says "No data".

## Run in Docker

```sh
docker compose up -d --build
docker compose logs -f
```

After a change in `.env` run `docker compose up -d` again.

## Firmware

For the LilyGO T5 4.7" S3 V2.3. In VS Code with PlatformIO:

1. Open the `firmware` folder and wait until PlatformIO has set it up.
2. Connect the board by USB, press RESET, then press Upload.
3. The screen shows a Wi-Fi name and password. Join it from a phone and enter
   your Wi-Fi (2.4 GHz) and the renderer address, such as
   `http://192.168.1.10:8080`.

The button on the board refreshes the screen; holding it for 3 seconds opens the
setup again. The USB port disappears while the board sleeps: press RESET and it
is back for a minute. If Upload still fails, hold BOOT, press RESET, release
BOOT and try again.

Limits: the board talks plain HTTP, so keep the renderer in the home network.
The Wi-Fi password is stored in the board's flash unencrypted.

## License

The code is MIT. The Inter font in `renderer/fonts` is under the SIL Open Font
License. The firmware links the GPL-3.0 library
[LilyGo-EPD47](https://github.com/Xinyuan-LilyGO/LilyGo-EPD47), so a compiled
firmware image as a whole falls under GPL-3.0.
