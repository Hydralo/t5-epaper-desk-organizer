[← Back to the README](../README.md)

# Manual

[The button](#the-button) · [Settings](#settings) · [Main page](#main-page) · [At night](#at-night) · [Notifications](#notifications) · [Updates](#updates) · [Before giving it away](#before-giving-it-away) · [Buttons for a case](#buttons-for-a-case)

## The button

It is the third one on the board, next to RST and BOOT.

| | On the pages | In the menu |
|---|---|---|
| **Short press** | next page, or the notifications while there is a black bar | next line |
| **Hold** | 3 seconds: open the menu | 1 second: choose the line |

A short press turns the page: main, calendar, printer, mail, weather, Claude. Pages with nothing to show are skipped. The order is up to you: choose **Settings**, then **Layout**, and move them under **Pages**. The main page is always the first one. It returns after 3 minutes; under **Return to the main page after** you can make that 15 or 60 minutes, or never. Every page has the time on top and gets fresh data. If there is only one page, a press fetches fresh data.

The menu installs a new version, fetches fresh data, switches the colors, the language and the pause at night, turns the picture upside down, opens the settings, and turns the board off.

**Turn off** is for a journey or a cupboard. The board then sleeps until you press a button: no clock, no Wi-Fi, no data. The settings and the time stay. It is a deep sleep, not a cut: a little current still flows, and with a cable the battery is charged all the same. To cut the power, unplug the battery and the cable.

## Settings

What needs typing is on a page for a phone or a computer: Wi-Fi, the city, mailboxes, Claude, Home Assistant. Choose **Settings** in the menu and scan the QR code. The list has four groups and shows what everything is set to; tap a line to change it, then press **Save and restart**.

- **Screen**: the layout of the main page, the order of the pages, when the main page returns, the language, the clock and the colors.
- **Widgets**: the calendar, the printer, mail, the weather and Claude. Each has its own switch and settings. One that is off appears nowhere, and the board does not ask for its data.
- **Connections**: Wi-Fi and Home Assistant.
- **Device**: the time zone, how often to get new data, and **About** with updates from a file and the journal.

<img src="settings.png" alt="The settings page on a phone: the list with its four groups, a new mailbox, and the settings of Claude" width="800">

**How often it gets new data.** On battery as often as you set, on a cable every 5 minutes. The forecast comes every half an hour either way, and [at night](#at-night) the board pauses. It cannot see the cable itself, only the voltage: with a battery connected it notices the cable when the battery is nearly full, and up to then it goes by your setting.

## Main page

The clock and the date are always there. What is below is up to you: choose **Settings**, then **Layout**, one of five divisions and what goes where. The picture on top is drawn by the board from your own data.

**Automatic** is the default. Only widgets with something to show appear. The calendar comes first and takes the free room; without it, the weather does. Then come the printer and Claude, and mail if something is unread.

<img src="layouts.png" alt="The settings of the main page on a phone, next to eight examples with the calendar, the printer, mail, the weather and Claude in different sizes" width="800">

A widget says more in a larger place: the printer adds the layer, the temperatures and the spool, mail adds the senders and then the subjects. Only the calendar, the weather and mail that the board reads itself have more to say in a wide place, so only they get one. They also take the room of a place with nothing to show. If there is none of them, it stays empty.

## At night

From 23:00 to 7:00 the board gets no new data, to save the battery. The clock goes on. The main page then shows only what is still right in the morning, the calendar and the forecast, and at the bottom a moon with the end of the pause. Without these two there is a large clock.

<img src="screens/night.png" alt="The main page at night: the clock, tomorrow's events, the forecast, and a moon with: paused until 07:00" width="480">

Any press of the button wakes it: the page of the day comes back with new data, once, and the button turns the pages as usual. 15 minutes after the last press the night goes on. Change the times or switch the pause off in the settings under **Updating data**.

## Notifications

A black bar at the bottom tells the most urgent thing and how many more there are: the print is paused, for example because the filament ran out, the battery is low, a source does not answer, the passwords could not be encrypted, the script for Claude is too old, a print has finished, a new version is out. It lies on top of any page, except for the one it is about: that page says it itself. A press opens the list, four on a page, and the next press goes on or back to where you were. The bell to the left of the page dots is there as long as the list has something in it.

<img src="screens/page_notices.png" alt="The list of notifications: a low battery, a finished print and a new version" width="480">

Only what was in the list counts as read, or what was on the screen when you pressed the button on the page it is about. An event is then gone. A problem leaves the bar but stays in the list until it is solved, and is told again if it comes back. New mail is not in this list, it has a page of its own.

## Updates

Once a day the board looks for a new version among the [releases](https://github.com/Hydralo/t5-epaper-desk-organizer/releases) and says so on the screen once. **Get new data now** in the menu looks at once and tells the result. It never installs anything by itself: choose **Install** in the menu or on the settings page. You can also choose a `firmware.bin` there. If nothing happens when you choose the file, the window that opened by itself after joining the Wi-Fi cannot do it this time: open http://192.168.4.1 in a browser, on the phone or on a computer. The settings stay, and the screen shows how far it is. If the connection breaks, the download goes on from where it stopped.

A new version is on trial until it has joined your Wi-Fi and drawn the screen. If it crashes, hangs or fails to do so, the board goes back to the version before. The screen shows each step, and what is wrong if one fails. Leave the board on meanwhile: a restart before the last step brings the old version back. The data does not have to arrive for the new version to stay.

<img src="screens/install.png" alt="An update at 70 percent, with the remark: Reticulating splines" width="480">

<img src="screens/start.png" alt="The start of a new version: installed, joined the Wi-Fi, getting new data at the moment, ready still to come" width="480">

## Before giving it away

**Erase everything** wipes all passwords, the token and the settings from the board. It is at the end of **About** in the settings.

## Buttons for a case

The button on the board is enough. Three more are optional: connect each between its pin and GND, and the menu shows what they do as soon as one of them is pressed. The button on the board keeps working.

| Button | Pin | On the pages | In the menu |
|---|---|---|---|
| Left | IO15, connector P5 | previous page | up |
| Middle | IO10, pin header | menu, or opens the notifications | choose |
| Right | IO16, connector P5 | next page | down |

> [!NOTE]
> This wiring comes from the schematic and has not been tried on a board yet. Leave the memory card slot empty: it shares two of the pins.
