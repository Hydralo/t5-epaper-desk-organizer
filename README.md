<div align="center">

# T5 E-Paper Desk Organizer

**A quiet paper screen for your desk: time, weather, mail, calendar, 3D printer and the limits of Claude at a glance.**<br>
The board works on its own, without a subscription. Only the calendar and the printer need Home Assistant.<br>
Firmware for the **LilyGO T5 4.7" E-Paper S3 (V2.3)**, 960×540.

[![Build](https://github.com/Hydralo/t5-epaper-desk-organizer/actions/workflows/build.yml/badge.svg)](https://github.com/Hydralo/t5-epaper-desk-organizer/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-black)](LICENSE)
![ESP32-S3](https://img.shields.io/badge/ESP32--S3-LilyGO_T5_4.7%22-E7352C?logo=espressif&logoColor=white)
[![PlatformIO](https://img.shields.io/badge/PlatformIO-Arduino-F5822A?logo=platformio&logoColor=white)](https://platformio.org)

<img src="docs/hero.png" alt="The main screen: a large clock, the date and the weather, events of today and tomorrow, a print at 71 percent and unread mail" width="800">

[What it shows](#what-it-shows) · [What you need](#what-you-need) · [Quick start](#quick-start) · [Add more](#add-more) · [Manual](docs/manual.md) · [Help](#help)

</div>

> [!IMPORTANT]
> LilyGO sells several boards called T5. This firmware is only for the one with the **4.7-inch** screen and an ESP32-S3, V2.3. It does not run on the older 4.7" T5 with an ESP32, the T5 S3 Pro or the small 2.13" T5.

> [!NOTE]
> This is a beta: expect rough edges. There is no printed case yet, and how long a battery lasts has not been measured.

## What it shows

| | | What it needs |
|---|---|---|
| **Clock** | the time and the date, always | Wi-Fi |
| **Weather** | now, the next hours and days, for any city | Wi-Fi |
| **Mail** | how many unread messages, who wrote and about what | an [app password](docs/mail.md) |
| **Claude** | how much of your limits is used, and which sessions of Claude Code wait for you | [Claude Code](docs/claude.md) with a Pro or Max plan, on a Mac or Linux |
| **Calendar** | today and tomorrow, from iCloud, Google and others | [Home Assistant](docs/home-assistant.md) with your calendar |
| **3D printer** | progress of a Bambu Lab print and the filament on each spool | [Home Assistant](docs/home-assistant.md) with ha-bambulab |

What has nothing to show takes no room. You choose the [layout](docs/manual.md#main-page), black on white or white on black, and English or Russian. At night the board fetches nothing, but the clock keeps running.

| | |
|:---:|:---:|
| ![Clock, weather now and a forecast](docs/screens/only_weather.png) | ![Weather page](docs/screens/page_weather.png) |
| Without Home Assistant: clock and forecast | Weather page |
| ![Printer page with four spools](docs/screens/page_printer.png) | ![Calendar page](docs/screens/page_calendar.png) |
| Printer page with the spools in the AMS | Calendar page |
| ![Mail page with five messages](docs/screens/page_mail.png) | ![Main page, white on black](docs/screens/dark.png) |
| Mail page | White on black |
| ![Page of Claude with both limits and four sessions](docs/screens/page_claude.png) | ![Main page with the sessions of Claude](docs/screens/claude.png) |
| Claude page with limits and sessions | Claude on the main page, in a wide place |

<sub>These pictures are drawn on a computer by the same code that runs on the board.</sub>

## What you need

- **LilyGO T5 4.7" E-Paper S3, V2.3**. Look for "S3" and "V2.3", the names in the shops are alike.
- **A USB-C cable** that carries data, not only power.
- **A computer** for the first installation, and a phone for the settings.
- Optional: **a LiPo battery** with a JST-PH 2.0 plug. The plus and minus of the plugs differ between sellers, so compare them with the marks on the board first. The wrong way round damages the board.

## Quick start

> [!IMPORTANT]
> When you save the settings for the first time (step 3), the board writes a random key into its chip to encrypt your passwords. **This cannot be undone**, but the board can still be used with any other firmware. [More about it](docs/security.md#the-permanent-key)

1. **Install.** Connect the board to a computer and open the **[installation page](https://hydralo.github.io/t5-epaper-desk-organizer/)** in Chrome, Edge or Firefox. It shows which buttons to press and puts the newest version on the board in about two minutes.
2. **Join the board.** Press RST, then scan the QR code on its screen with a phone. The settings page opens by itself.
3. **Enter your Wi-Fi** (2.4 GHz) and your city, and save. The clock and the forecast appear.

<img src="docs/screens/setup.png" alt="The setup screen with a QR code, the name of the network and its password" width="480">

New versions are later installed from the menu of the board, without a cable. If you would rather build the firmware yourself, see [Build and test](CONTRIBUTING.md#build-and-test).

## Add more

### Mail

Up to five mailboxes: Gmail, iCloud and most others, but not Outlook.com or Proton. [Set up mail](docs/mail.md)

### Claude

A small script on the computer with Claude Code sends the numbers, straight to the board or through Home Assistant. On a Mac it installs itself, on Linux you [set it up by hand](CONTRIBUTING.md#the-script-for-claude). [Set up Claude](docs/claude.md)

### Calendar and 3D printer

Both come from Home Assistant, where your calendar or [ha-bambulab](https://github.com/greghesp/ha-bambulab) has to be set up. The board then needs one file in there and a token. [Set up Home Assistant](docs/home-assistant.md)

## Everyday use

The button is the third one on the board, next to RST and BOOT.

- **Press** it for the next page.
- **Hold** it for 3 seconds for the menu: new data, updates, colors, language and the settings.

Everything else is in the [manual](docs/manual.md).

## Passwords and privacy

- Your passwords stay on the board, encrypted, and go only to your own Wi-Fi, mail server and Home Assistant.
- The board only reads. It changes nothing in your mailboxes or in Home Assistant.
- Someone who has the board in their hands can still get at the passwords with a program of their own. If you lose it, revoke the app passwords and the token.
- The script for Claude never sees your sign-in. It sends only to your Home Assistant, or answers only your board.

[All the details](docs/security.md)

## Help

- **Installation fails?** Hold BOOT, press RST, release BOOT and try again. The cable must carry data.
- **No Wi-Fi?** Check the password. The board needs 2.4 GHz.
- **Something else?** See [If something goes wrong](docs/troubleshooting.md), or [open an issue](https://github.com/Hydralo/t5-epaper-desk-organizer/issues).

To build it yourself or to add a widget, see [Development](CONTRIBUTING.md).

## License and credits

The code is under the [MIT license](LICENSE). The [Inter](https://rsms.me/inter/) font in `firmware/fonts` is under the SIL Open Font License. The firmware links the GPL-3.0 library [LilyGo-EPD47](https://github.com/Xinyuan-LilyGO/LilyGo-EPD47), so a compiled `firmware.bin` as a whole falls under GPL-3.0.

The weather is by [Open-Meteo.com](https://open-meteo.com), under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Its free service is for [non-commercial use](https://open-meteo.com/en/terms).

Not affiliated with Anthropic, Open-Meteo, LilyGO, Bambu Lab or Home Assistant.
