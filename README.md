<div align="center">

# T5 E-Paper Desk Organizer

**Your clock, weather, calendar, 3D printer and mail on a quiet paper screen.**<br>
No server, no cloud account. The board gets its data and draws everything itself.<br>
Firmware for the **LilyGO T5 4.7" E-Paper S3 (V2.3)**, 960×540.

[![Build](https://github.com/Hydralo/t5-epaper-desk-organizer/actions/workflows/build.yml/badge.svg)](https://github.com/Hydralo/t5-epaper-desk-organizer/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-black)](LICENSE)
![ESP32-S3](https://img.shields.io/badge/ESP32--S3-LilyGO_T5_4.7%22-E7352C?logo=espressif&logoColor=white)
[![PlatformIO](https://img.shields.io/badge/PlatformIO-Arduino-F5822A?logo=platformio&logoColor=white)](https://platformio.org)
[![Home Assistant](https://img.shields.io/badge/Home_Assistant-2024.10+-18BCF2?logo=homeassistant&logoColor=white)](https://www.home-assistant.io)

<img src="docs/hero.png" alt="The main screen: a large clock, the date and the weather, events of today and tomorrow, a print at 71 percent and unread mail" width="800">

[Hardware](#hardware) · [Quick start](#quick-start) · [Home Assistant](#home-assistant) · [Settings](#settings) · [How it works](#how-it-works) · [Development](#development)

</div>

> [!NOTE]
> This is a beta: expect rough edges.

> [!IMPORTANT]
> LilyGO sells several boards called T5. This firmware is only for the one with the **4.7-inch** screen and an ESP32-S3, V2.3. It does not run on the small 2.13-inch T5 or on the T5 S3 Pro. See [Hardware](#hardware).

## Features

- **Clock** that moves every minute without flashing the whole screen, in 24 or 12 hours.
- **Weather** now, for the next hours and days, for any city. It comes straight from [Open-Meteo](https://open-meteo.com), without a key or an account.
- **Calendar** for today and tomorrow, with the current event highlighted. Any calendar in Home Assistant works, such as iCloud or Google.
- **3D printer**: progress and finish time of a Bambu Lab print, temperatures, and every AMS with the filament left on each spool.
- **Mail**: how many unread messages wait in each mailbox, who wrote and about what. Up to five mailboxes, read directly over IMAP.
- **Claude**: how much of the usage limits of a plan is used and when they reset, and a bar at the bottom when Claude Code waits for you or has finished.
- **Works alone.** Clock, weather and mail need only Wi-Fi, and Claude a Mac. Home Assistant is optional and adds the calendar, the printer and more mailboxes.
- **Only what matters.** Blocks with nothing to show disappear, and the rest takes their place.
- **Setup from a phone.** Scan the QR code on the screen; there is no app to install and no file to edit on the board.
- **Sleeps between updates**, and Wi-Fi rests at night while the clock goes on.
- **White on black** if you like, and **English or Russian** on the screen.

| | |
|:---:|:---:|
| ![Clock, weather now and a forecast](docs/screens/only_weather.png) | ![Weather page](docs/screens/page_weather.png) |
| Without Home Assistant: clock and forecast | Weather page |
| ![Printer page with four spools](docs/screens/page_printer.png) | ![Calendar page](docs/screens/page_calendar.png) |
| Printer page with the spools in the AMS | Calendar page |
| ![Mail page with five messages](docs/screens/page_mail.png) | ![Main page, white on black](docs/screens/dark.png) |
| Mail page | White on black |

<sub>These pictures are drawn on a computer by the same code that runs on the board.</sub>

## Hardware

| Part | Notes |
|---|---|
| **LilyGO T5 4.7" E-Paper S3, V2.3** | 960×540, 16 grays. The only supported board. The older 4.7" T5 with an ESP32, the T5 S3 Pro and the small 2.13" T5 are wired differently. |
| USB-C cable | It must carry data, for the first installation. |
| LiPo battery, optional | JST-PH 2.0 plug. Check the polarity against the marks on the board first. |

The button in use is the third one on the board, next to RST and BOOT. [Three more](#buttons-for-a-case) can be added.

## Quick start

1. Install [VS Code](https://code.visualstudio.com) with the [PlatformIO](https://platformio.org/install/ide?install=vscode) extension, and open the `firmware` folder of this repository in it.
2. Connect the board by USB, press RST, then press **Upload** in PlatformIO.
3. Scan the QR code on the screen with a phone to join the board's own network. The settings page opens by itself.
4. Enter your Wi-Fi (2.4 GHz) and your city, and save. The clock and the forecast appear.

<img src="docs/screens/setup.png" alt="The setup screen with a QR code, the name of the network and its password" width="480">

That is all it needs. [Mail](#mail) and the [limits of Claude](#claude) are added on the same page. For the calendar and the printer, connect [Home Assistant](#home-assistant).

> [!TIP]
> The USB port disappears while the board sleeps. Press RST and it is back for a minute. If Upload still fails, hold BOOT, press RST, release BOOT and try again.

## Mail

Optional. Make an app password for each mailbox first, because the settings page has no internet:

| Mailbox | What you need |
|---|---|
| Gmail | an [app password](https://support.google.com/accounts/answer/185833), after turning on 2-Step Verification |
| iCloud | an [app-specific password](https://support.apple.com/102654) |
| Another one with IMAP, such as Fastmail or GMX | usually an app password from its security settings, for some also the name of the mail server |
| Outlook.com, Hotmail | not possible: Microsoft has [stopped accepting passwords](https://support.microsoft.com/office/c5d65390-9676-4763-b41f-d7986499a90d). Try Home Assistant. |
| Proton Mail | only with [Proton Bridge](https://proton.me/mail/bridge), which needs a paid plan and a computer, so not directly |

Then hold the button, choose **Settings**, scan the QR code, open **Mail**, press **Add a mailbox** and save. The page explains how to get the password. After saving, the screen says once that mail works and how many messages are unread; a mailbox with none takes no place on the screen. The address is enough for the board to know the server of the common services.

The board only looks: messages stay unread. If others can see your desk, switch off "Show senders and subjects", and only the numbers remain. For Gmail there is a switch that leaves out promotions and social mail.

> [!IMPORTANT]
> An app password opens the whole mailbox, not only the subjects. Read [how it is stored](#security). You can revoke it at any time where you made it.

## Claude

Optional. How much of the 5 hours and of the week of a Claude plan is used, and whether Claude Code waits for you, without Home Assistant. This comes from a Mac in the same network with [Claude Code](https://code.claude.com/docs/en/overview), signed in with a Pro or Max plan.

1. On the Mac, paste this into Terminal. If macOS asks about the local network, allow it.

   ```sh
   curl -fsSLO https://raw.githubusercontent.com/Hydralo/t5-epaper-desk-organizer/development/computer/claude_usage.sh
   sh claude_usage.sh install
   ```

   It shows every step and what came of it: `✓` done and checked, `–` was not there, `!` done with a remark, `✗` failed, with the reason.
2. Hold the button on the board, choose **Settings**, scan the QR code, open **Claude**, switch on **Show the usage limits**, leave **Get them from** at the computer, and save. The board finds the Mac by itself.

If it does not, for example because the two are in different networks behind one router, enter the address that the script shows in the field **Computer**. The router has to let the board reach port 8765 of the Mac, and the address should not change.

**Notifications.** The bar at the bottom tells when

- a session has been waiting for your answer for half a minute. It goes away once you have answered or refused. If several wait, it names the one that waits longest and how many more there are;
- a session has finished after working for more than two minutes. It goes away once you have seen it, or when that session goes on;
- 90% of the 5 hours or of the week are used, once until the limit resets.

On a cable the board stays in the Wi-Fi and knows within seconds. On battery it asks together with the other data, every 10 minutes unless you chose otherwise. It cannot see the cable itself: with a battery connected it only knows once that is nearly full. During the pause at night it stays silent. The settings under **Claude** switch the notifications off, or only the names of the projects. Sessions in the cloud or on another computer are not seen, and one that stopped because of an error looks like one that has finished.

**How it works.** Every 5 seconds, or once a minute while no board asks, the script looks at [`claude agents --json`](https://code.claude.com/docs/en/agent-view#list-sessions-as-json), where Claude Code says which sessions work and which wait. It changes no settings of Claude Code and needs no hooks. Every 15 minutes the script asks Claude Code with `claude -p /usage`, which sends no message to a model and uses up nothing. macOS itself waits at the port and starts the script when the board asks. On a cable the answer is held back until there is news, for less than a minute. **Neither the script nor the board ever sees the sign-in of Claude.** While the Mac sleeps, the numbers stay as they were. After an hour the screen says from when they are, after a day they disappear.

To remove everything, whether or not you still have the file:

```sh
sh ~/Library/Application\ Support/desk-organizer/claude_usage.sh uninstall
```

It lists what it stopped and removed. On the board, switch Claude off in the settings. If no numbers come, look at `~/Library/Application Support/desk-organizer/last.log`. Claude Code calls the [format of its report](https://code.claude.com/docs/en/agent-sdk/typescript#sdkusagereport) experimental, so an update of it may break this.

<details>
<summary><b>By way of Home Assistant, or from Linux</b></summary>

With the address of Home Assistant, the script sends the numbers there as well: `sh claude_usage.sh install http://192.168.1.10:8123`. It needs [`desk_organizer.yaml`](homeassistant/desk_organizer.yaml) in there. Then choose Home Assistant under **Get them from** on the board, which also works while the Mac sleeps.

On Linux, call `claude_usage.sh refresh` from cron every 15 minutes and let systemd or inetd start `claude_usage.sh serve` at port 8765. Or call `claude_usage.sh refresh http://192.168.1.10:8123` for Home Assistant alone.

</details>

## Home Assistant

Optional. You need version 2024.10 or later. One file collects the data for the board into `sensor.desk_organizer`.

1. Copy [`homeassistant/desk_organizer.yaml`](homeassistant/desk_organizer.yaml) into a `packages` folder next to `configuration.yaml`, and add this to `configuration.yaml`:

   ```yaml
   homeassistant:
     packages: !include_dir_named packages
   ```

   If there is a `homeassistant:` section already, add only the second line to it.
2. Restart Home Assistant. `sensor.desk_organizer` now exists; its attributes are what the board will show.
3. Create a separate user **without administrator rights**, sign in as that user and create a long-lived access token in the profile.
4. Hold the button on the board for 3 seconds and enter the address, such as `http://192.168.1.10:8123`, and the token.

Then add the sources you want. The board finds them by itself:

| Source | What to add in Home Assistant |
|---|---|
| Calendar | Any calendar integration, for example [CalDAV](https://www.home-assistant.io/integrations/caldav/) for iCloud |
| Printer | [ha-bambulab](https://github.com/greghesp/ha-bambulab), with its default English entity IDs |
| Mail, instead of [directly](#mail) | [IMAP](https://www.home-assistant.io/integrations/imap/), once for each mailbox. Gmail needs an app password. The name of the device in Home Assistant is the name on the screen, so make it short. |
| Claude usage limits, instead of [directly](#claude) | The same script, with the address of Home Assistant |

<details>
<summary><b>What the printer page shows</b></summary>

Every AMS that ha-bambulab reports, of any kind and number, with humidity and the drying time. The weight left on a spool comes from the printer if it reports grams, otherwise it is worked out from the percentage. Spools without an RFID tag have neither. The spool on the printer's own holder appears when it is in use or when there is no AMS. "Print finished" stays on the main page for 12 hours.

</details>

## Settings

Hold the button for 3 seconds to open the menu. There a press goes to the next line and holding the button for a second chooses it: install a new version, fetch fresh data, switch the colors, the language and the pause at night, or turn the picture upside down.

What needs typing is on a page for a phone or a computer: Wi-Fi, the city, mailboxes, Claude, Home Assistant. Choose **Settings** in the menu and scan the QR code. The list has four groups and shows what everything is set to; tap a line to change it, then press **Save and restart**.

- **Screen**: the layout of the main page, the language, the clock and the colors.
- **Widgets**: the calendar, the printer, mail, the weather and Claude. Each has its own switch and settings. One that is off appears nowhere, and the board does not ask for its data.
- **Connections**: Wi-Fi and Home Assistant.
- **Device**: the time zone, how often to get new data, and **About** with updates from a file and the journal.

<img src="docs/settings.png" alt="The settings page on a phone: the list with its four groups, a new mailbox, and the settings of Claude" width="800">

### Main page

The clock and the date are always there. What is below is up to you: choose **Settings**, then **Layout**, one of five divisions and what goes where. The picture on top is drawn by the board from your own data.

**Automatic** is the default. Only widgets with something to show appear. The calendar comes first and takes the free room; without it, the weather does. Then come the printer and Claude, and mail if something is unread.

<img src="docs/layouts.png" alt="The settings of the main page on a phone, next to eight examples with the calendar, the printer, mail and weather in different sizes" width="800">

A widget says more in a larger place: the printer adds the layer, the temperatures and the spool, mail adds the senders and then the subjects. Only the calendar, the weather and mail that the board reads itself have more to say in a wide place, so only they get one. They also take the room of a place with nothing to show. If there is none of them, it stays empty.

### Notifications

A black bar at the bottom of the main page tells the most urgent thing and how many more there are: the battery is low, a source does not answer, a print has finished, a new version is out. A press opens the list, four on a page, and the next press goes on or back to the main page. The bell to the left of the page dots is there as long as the list has something in it.

<img src="docs/screens/page_notices.png" alt="The list of notifications: a low battery, a finished print and a new version" width="480">

Only what was on the screen counts as read. An event is then gone. A problem leaves the bar but stays in the list until it is solved, and is told again if it comes back. New mail is not in this list, it has a page of its own.

### Pages

A short press turns the page: main, calendar, printer, mail, weather. The main page returns after 3 minutes. If there is only one page, a press fetches fresh data.

**Update.** Once a day the board looks for a new version among the [releases](https://github.com/Hydralo/t5-epaper-desk-organizer/releases) and says so on the screen once. It never installs anything by itself: choose **Install** in the menu or on the settings page. You can also choose a `firmware.bin` there. The window that a phone opens by itself after joining the Wi-Fi cannot choose files: open http://192.168.4.1 in a browser, on the phone or on a computer. The settings stay, and the screen shows how far it is.

A new version is on trial until it has joined your Wi-Fi and drawn the screen. If it crashes, hangs or fails to do so, the board goes back to the version before. The screen says how it went.

<img src="docs/screens/install.png" alt="An update at 70 percent, with the remark: Reticulating splines" width="480">

**Erase everything** wipes all passwords, the token and the settings from the board. Do it before giving the board away.

### If something goes wrong

**Journal.** Choose **Settings**, then **About** and **Journal**: starts, crashes, updates, sources that failed and when they came back. An entry is only a code and a few numbers, so it is safe to put into a bug report. **Copy** and **Save as a file** are there for that; the window that a phone opens by itself can only copy. It takes 16 KB of flash; when that is full, the oldest entries go. The code of a failed source is that of HTTP, for example 401 for a refused token, or below zero for no answer. For Wi-Fi it is the [reason](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/wifi.html#wi-fi-reason-code), for example 201 for a network that was not found.

**A hang** ends by itself: after three minutes without progress the board restarts.

**Settings without the network.** Hold the button while pressing RST, and keep holding it for 3 seconds. After three failed starts in a row the board offers the settings by itself.

### Buttons for a case

The button on the board is enough. Three more are optional: connect each between its pin and GND, and the menu shows what they do as soon as one of them is pressed. The button on the board keeps working.

| Button | Pin | On the pages | In the menu |
|---|---|---|---|
| Left | IO15, connector P5 | previous page | up |
| Middle | IO10, pin header | menu, or opens the notifications | choose |
| Right | IO16, connector P5 | next page | down |

> [!NOTE]
> This wiring comes from the schematic and has not been tried on a board yet. Leave the memory card slot empty: it shares two of the pins.

## How it works

```mermaid
flowchart LR
    C[Calendars] --> HA
    P[Bambu Lab printer] --> HA
    N[More mailboxes] --> HA
    HA["Home Assistant, optional<br>sensor.desk_organizer"] -- "every 10 minutes" --> B["T5 board<br>draws the screen"]
    O[Open-Meteo] -- "every 30 minutes" --> B
    M[Mailboxes] -- "every 30 minutes" --> B
```

The board wakes up once a minute to move the digits of the clock, with the time from the clock chip and Wi-Fi off. Every 10 minutes it reads one sensor from Home Assistant, every 30 minutes it asks for the forecast and looks for mail, and it draws the whole screen. The rest of the time it sleeps.

### Security

- The forecast is fetched over HTTPS. Open-Meteo gets the coordinates of the city, not of your home.
- The board talks plain HTTP to Home Assistant, so keep it in your home network.
- Mail is read over TLS. The passwords go only to your mail server.
- The Wi-Fi password, the token and the mail passwords are stored encrypted (AES-256-GCM). The key is derived from one inside the chip that software can use but not read, so a copy of the flash does not reveal them. The rest is not encrypted: the name of the Wi-Fi, the address of Home Assistant, the city and the time zone. If the chip has no room for a key, the Wi-Fi password and the token are stored openly, mailboxes are refused, and the settings page says so.
- **That key is permanent.** The first time you save the settings, or after an update from a version before 0.2.0, the firmware writes a random key into one of the six key slots of the ESP32-S3. This happens once and cannot be undone. If a suitable key is there already, it is used and nothing is written, and at least three slots always stay free. The board can still be flashed with any firmware, over USB as before.
- Encryption does not protect against someone who takes the board and puts their own program on it: that program can use the key as well. If the board gets lost, revoke the app passwords and the token.
- The token should belong to a user without administrator rights.
- The script for Claude tells anyone who asks the computer in its network, also in a café: two percentages, a few times, how many sessions wait, and the names of the folders of two of them. Never what is said in a session. If a folder name is a secret, do not use the script in networks of others. Anyone in your home network can send false ones to Home Assistant. Nothing else is possible that way.
- Updates come over HTTPS from the releases of this repository. They are not signed separately: whoever could publish a release here could also read the passwords on the boards that install it.
- The settings page is reachable only through the board's own network. Its password of 12 characters is new each time and visible only on the screen. Pages of other sites cannot send anything to it.
- The board checks who issued the certificate of a server and for which name, but not whether it has expired.
- The [journal](#if-something-goes-wrong) holds no passwords, names, addresses or subjects.

## Development

The layout does not depend on the board, so it can be changed and tested on a computer. PlatformIO downloads ArduinoJson to `firmware/.pio/libdeps`.

```sh
cd firmware
JSON=.pio/libdeps/T5-ePaper-S3/ArduinoJson/src
CORE="src/ui/screen.cpp src/ui/sample.cpp src/ui/canvas.cpp src/ui/widgets/widget_*.cpp src/data/state.cpp src/data/weather.cpp src/ui/fonts.cpp src/core/version.cpp src/core/notices.cpp"

# draw a page into a picture
c++ -std=c++17 -Isrc -I$JSON -o preview tools/preview.cpp $CORE
./preview tools/states/desk.json desk.pgm main

# run the tests
c++ -std=c++17 -Isrc -I$JSON -o test tools/test.cpp src/core/schedule.cpp src/data/mail.cpp src/core/journal.cpp $CORE && ./test
```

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
| `homeassistant` | the file for Home Assistant |

### Adding something new

What it shows is a **widget**, where the data comes from is a **supplier**. They only meet in `State`, so a calendar can come from Home Assistant today and from the internet tomorrow, and nothing on the screen changes.

1. Give the data a place in `State`, see `state.h`.
2. If Home Assistant has it, read it in `parseState()` and add it to `fields()` below, which keeps it during deep sleep. If the board asks somebody else, write how and add a line to `SUPPLIERS`: when to ask, how often, and what to do. Pauses after failures and sharing one trip to the network come by themselves.
3. Copy the smallest widget, `widget_claude.cpp`, and add it to `WIDGETS` and `Page`. Its block has to do with every size listed in `widget.h`: a larger one says more, not the same in larger letters. If it has nothing more to say in two columns, leave `spreads` empty. The settings page offers it by itself. Give it an example in `sample.cpp`.
4. For a switch in the settings, add a line to `SWITCHES` and a box to `setup_page.h`.
5. Run the tests and look at it with `preview`, in both languages.

New blocks and pages follow the [design rules](docs/design.md), so that everything looks like one piece.

## Status

- [x] Clock, weather, calendar, printer, mail
- [x] Settings page, updates from GitHub with a way back
- [ ] Battery life has not been measured yet
- [x] Mail straight from the mailboxes
- [ ] Printer and calendar straight from the source, without Home Assistant
- [x] Claude usage limits and notifications, by way of a computer with Claude Code
- [ ] Printed enclosure
- [ ] Installation from the browser, without VS Code

## License and credits

The code is under the [MIT license](LICENSE). The [Inter](https://rsms.me/inter/) font in `firmware/fonts` is under the SIL Open Font License. The firmware links the GPL-3.0 library [LilyGo-EPD47](https://github.com/Xinyuan-LilyGO/LilyGo-EPD47), so a compiled `firmware.bin` as a whole falls under GPL-3.0.

The weather is by [Open-Meteo.com](https://open-meteo.com), under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Its free service is for [non-commercial use](https://open-meteo.com/en/terms).

Not affiliated with Anthropic, Open-Meteo, LilyGO, Bambu Lab or Home Assistant.
