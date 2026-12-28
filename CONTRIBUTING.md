# Development

[How it works](#how-it-works) · [Build and test](#build-and-test) · [Where things are](#where-things-are) · [The script for Claude](#the-script-for-claude) · [Adding something new](#adding-something-new) · [Release notes](#release-notes)

## How it works

```mermaid
flowchart LR
    C[Calendars] --> HA
    P[Bambu Lab printer] --> HA
    N[More mailboxes] --> HA
    HA["Home Assistant, optional<br>sensor.desk_organizer"] -- "every 10 minutes,<br>on a cable every 5" --> B["T5 board<br>draws the screen"]
    O[Open-Meteo] -- "every 30 minutes" --> B
    M[Mailboxes] -- "every 30 minutes,<br>on a cable every 5" --> B
    K["Mac with Claude Code"] -- "every 10 minutes,<br>on a cable at once" --> B
    K -- "instead of that:<br>when something changes" --> HA
```

The board wakes up once a minute to move the digits of the clock, with the time from the clock chip and Wi-Fi off. Every 10 minutes it reads one sensor from Home Assistant, every 30 minutes it asks for the forecast and looks for mail, and it draws the whole screen. The rest of the time it sleeps.

On a cable and with notifications of Claude, the board stays awake and in the Wi-Fi instead. Then it asks Home Assistant for `sensor.desk_organizer_claude` every 15 seconds and draws only if something has changed.

## Build and test

Open the `firmware` folder in [PlatformIO](https://platformio.org), an extension of VS Code, and build it once. To put it on the board, connect it by USB, press RST and then **Upload**. This also downloads ArduinoJson to `firmware/.pio/libdeps`, which the commands below need.

The layout does not depend on the board, so it can be changed and tested on a computer.

```sh
cd firmware
JSON=.pio/libdeps/T5-ePaper-S3/ArduinoJson/src
CORE="src/ui/screen.cpp src/ui/sample.cpp src/ui/canvas.cpp src/ui/widgets/widget_*.cpp src/data/state.cpp src/data/weather.cpp src/ui/fonts.cpp src/core/version.cpp src/core/notices.cpp"

# draw a page into a picture
c++ -std=c++17 -Isrc -I$JSON -o preview tools/preview.cpp $CORE
./preview tools/states/desk.json desk.pgm main

# run the tests
c++ -std=c++17 -Isrc -I$JSON -o test tools/test.cpp src/core/schedule.cpp src/data/mail.cpp src/core/journal.cpp src/core/download.cpp $CORE && ./test
```

## Where things are

| Path | What is there |
|---|---|
| `firmware/src/main.cpp` | what happens at each wake-up, and where the data comes from (`SUPPLIERS`) |
| `firmware/src/ui` | `screen` puts the widgets on the main page and draws the notifications and the menu, `canvas` has text, bars and big numbers, `icons.h` the icons as text, `sample` the picture on the settings page |
| `firmware/src/ui/widgets` | one file for each thing it shows: the block, the page, the notifications. `widget.h` says what a widget is and how to add one |
| `firmware/src/data` | `state` is everything the board knows, `weather` the forecast of Open-Meteo, `mail` reads mailboxes over IMAP |
| `firmware/src/core` | `settings`, `schedule` for when to fetch and what to redraw, `notices` for what has happened and was read, `journal`, `version` |
| `firmware/src/board` | `board` is everything specific to the LilyGO board, `vault` encrypts the passwords, `updater` installs new versions and goes back, `guard` gets it out of hangs and repeated crashes |
| `firmware/src/setup` | the settings page and the network it opens |
| `firmware/tools` | preview, tests, sample data, font maker |
| `web` | the page that installs the newest release from the browser. `.github/workflows/pages.yml` publishes it after each release |
| `homeassistant` | the file for Home Assistant |
| `computer` | the script for the limits and the sessions of Claude |

## The script for Claude

`computer/claude_usage.sh` runs on the Mac under launchd. Claude Code tells it everything, so it needs no hooks, changes no settings and never sees the sign-in.

- **The sessions** come from [`claude agents --json`](https://code.claude.com/docs/en/agent-view#list-sessions-as-json), every 10 seconds, or without Home Assistant every 5 seconds while a board asks. A session that stopped because of an error looks like one that has finished.
- **The limits** come from `claude -p /usage`, every 15 minutes. This sends no message to a model and uses up nothing. The [format of the report](https://code.claude.com/docs/en/agent-sdk/typescript#sdkusagereport) is experimental, so an update of Claude Code may break this.
- **With Home Assistant** it posts both to a webhook, whenever something changes and every 15 minutes. The script writes the file for Home Assistant itself, with an address of its own. The board reads the attribute `data`, which is what the script has sent, so new fields need no new file. If the file does change, raise `PACKAGE`: `install` then asks to replace it.
- **Without** it launchd waits at port 8765 and starts the script when the board asks. On a cable the answer is held back until there is news.
- **`SCRIPT`** is raised together with `state.h` when the firmware needs a newer script. The screen then asks for the update.

More commands: `connect <address>` makes a new secret address, `pair` lets in another board, `unpair` forgets all of them. Its log is `~/Library/Application Support/desk-organizer/last.log`.

**On Linux** there is no `install`. Let cron call `claude_usage.sh refresh` every 15 minutes and let systemd keep `claude_usage.sh watch` running. With Home Assistant run `claude_usage.sh connect http://192.168.1.10:8123` once. Without it let systemd or inetd start `claude_usage.sh serve` at port 8765, run `claude_usage.sh pair` once, and enter the address of the computer in the settings of the board: only a Mac is found by itself.

## Adding something new

What it shows is a **widget**, where the data comes from is a **supplier**. They only meet in `State`, so a calendar can come from Home Assistant today and from the internet tomorrow, and nothing on the screen changes.

1. Give the data a place in `State`, see `state.h`.
2. If Home Assistant has it, read it in `parseState()` and add it to `fields()` below, which keeps it during deep sleep. If the board asks somebody else, write how and add a line to `SUPPLIERS`: when to ask, how often, and what to do. Pauses after failures and sharing one trip to the network come by themselves.
3. Copy the smallest widget, `widget_mail.cpp`, and add it to `WIDGETS` and `Page`. Its block has to do with every size listed in `widget.h`: a larger one says more, not the same in larger letters. If it has nothing more to say in two columns, leave `spreads` empty. The settings page offers it by itself. Give it an example in `sample.cpp`.
4. For a switch in the settings, add a line to `SWITCHES` and a box to `setup_page.h`.
5. Run the tests and look at it with `preview`, in both languages.

New blocks and pages follow the [design rules](docs/design.md), so that everything looks like one piece.

## Release notes

Every release has the same form. The names of the sections follow [Keep a Changelog](https://keepachangelog.com). One without entries is left out, except the last one.

```markdown
One sentence: what this version is about.

### Added
- What is new, and where to find it.

### Changed
- What works differently than before.

### Fixed
- What was wrong, as the owner of a board saw it.

### Before you install
- What to do on the computer or in Home Assistant, or "Nothing to do."
```

The title is the tag, such as `v0.8.0`. An entry is a full sentence in plain words, without names from the code. A new feature raises the middle number, a version with only fixes the last one.
