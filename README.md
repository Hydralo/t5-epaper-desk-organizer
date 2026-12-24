# E-paper desk organizer

A desk display on a LilyGO T5 4.7" S3 (960x540, 16 grays): clock, calendar for
today and tomorrow, 3D printer progress, Claude usage limits and unread mail.
A black strip appears when Claude is waiting for an answer. Blocks with nothing
to show are left out, and the rest of the screen takes their place.

![Screen](docs/screens/attention.png)

## How it works

The clock and the date are always there and need only Wi-Fi. Everything else
comes from Home Assistant, and only what matters now takes space: no print, no
printer block, and the calendar gets its place.

A black bar at the bottom says what needs attention: Claude is waiting, the
battery is low, Home Assistant is not set up or does not answer.

| | |
|---|---|
| ![Only the clock](docs/screens/clock_only.png) | ![Calendar](docs/screens/quiet.png) |
| ![Everything](docs/screens/day.png) | ![Calendar page](docs/screens/page_calendar.png) |
| ![Printer page](docs/screens/page_printer.png) | ![Low battery](docs/screens/no_calendar.png) |

Home Assistant collects the data into one sensor. The board reads it over Wi-Fi
every 10 minutes and draws the screen itself. In between it sleeps and wakes up
once a minute to move the digits of the clock, without Wi-Fi: the time comes
from the clock chip on the board. At night the radio rests, the clock goes on.

The dots at the bottom are pages: main, calendar, printer, Claude. A press of
the button turns the page, and after 3 minutes the main page returns. Pages
without data are skipped; if there are no others, a press fetches fresh data.
The button is the third one on the board, next to RST and BOOT.

Status: printer, calendar and mail are ready in Home Assistant, Claude has a
place on the screen but no source yet. The enclosure is not here.

## Home Assistant

Needs version 2024.10 or later.

1. Copy `homeassistant/desk_organizer.yaml` to the `packages` folder next to
   Home Assistant's `configuration.yaml`, and add to `configuration.yaml`:

   ```yaml
   homeassistant:
     packages: !include_dir_named packages
   ```

   If there is a `homeassistant:` section already, add only the second line to it.
2. Restart Home Assistant. `sensor.desk_organizer` appears in Settings > Tools >
   States; its attributes are what the board will show.
3. Create a separate user without administrator rights, sign in as that user and
   create a long-lived access token in the profile. This is the board's token.

Printer: install [ha-bambulab](https://github.com/greghesp/ha-bambulab) and keep
its default English entity IDs; the sensor finds it by itself. A printer that is
off or idle takes no space on the main page, "Print finished" stays for 12 hours.
The printer page has the temperatures and the spools: every AMS that ha-bambulab
reports, of any kind and number, with humidity and the drying time. The spool on
the printer's own holder is shown when it is in use or there is no AMS.

Calendar: every calendar in Home Assistant is shown, for example iCloud through
the built-in CalDAV integration.

Mail: add each mailbox with the built-in
[IMAP](https://www.home-assistant.io/integrations/imap/) integration; Gmail needs
an app password. The screen shows the number of unread mails under the name of the
mailbox's device in Home Assistant, so rename the device to something short.

The first lines of `desk_organizer.yaml` hold the settings: language, refresh
rate and the night hours without updates. The board picks them up at its next visit.

## Firmware

For the LilyGO T5 4.7" S3 V2.3. In VS Code with PlatformIO:

1. Open the `firmware` folder and wait until PlatformIO has set it up.
2. Connect the board by USB, press RESET, then press Upload.
3. The screen shows a QR code. Scan it with a phone to join the board's own
   network; the settings page opens by itself. Enter
   your Wi-Fi (2.4 GHz). The time zone comes from the phone. The Home Assistant
   address, such as `http://192.168.1.10:8123`, and the token can wait.

Hold the button for 3 seconds to open the setup again. The USB port disappears
while the board sleeps: press RESET and it is back for a minute. If Upload still
fails, hold BOOT, press RESET, release BOOT and try again.

Limits: the board talks plain HTTP, so keep it in the home network. The Wi-Fi
password and the token are stored in the board's flash unencrypted; that is why
the token should belong to a user without administrator rights.

## Change the screen

The layout is in `firmware/src/screen.cpp` and does not depend on the board, so
it can be tried on a computer. With [ArduinoJson](https://arduinojson.org) at
hand (PlatformIO downloads it to `firmware/.pio/libdeps`):

```sh
cd firmware
JSON=.pio/libdeps/T5-ePaper-S3/ArduinoJson/src
CORE="src/screen.cpp src/state.cpp src/fonts.cpp"
c++ -std=c++17 -I$JSON -o preview tools/preview.cpp $CORE
./preview ../renderer/fixtures/day.json day.pgm main
c++ -std=c++17 -I$JSON -o test tools/test.cpp src/schedule.cpp $CORE && ./test
```

`tools/make_fonts.py` adds font sizes and characters.

The `renderer` folder and `compose.yaml` are the earlier version, where a server
drew the picture. The firmware no longer uses them, except for the test data.

## License

The code is MIT. The Inter font in `firmware/fonts` is under the SIL Open Font
License. The firmware links the GPL-3.0 library
[LilyGo-EPD47](https://github.com/Xinyuan-LilyGO/LilyGo-EPD47), so a compiled
firmware image as a whole falls under GPL-3.0.
