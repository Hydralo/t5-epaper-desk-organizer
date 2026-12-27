[← Back to the README](../README.md)

# Home Assistant

The calendar and the 3D printer reach the board by way of [Home Assistant](https://www.home-assistant.io), version 2024.10 or later. One file collects everything for the board into one sensor, `sensor.desk_organizer`.

## In Home Assistant

1. Copy [`desk_organizer.yaml`](../homeassistant/desk_organizer.yaml) into a folder `packages` next to `configuration.yaml`, and add this to `configuration.yaml`:

   ```yaml
   homeassistant:
     packages: !include_dir_named packages
   ```

   If there is a `homeassistant:` section already, add only the second line to it.
2. Restart Home Assistant. `sensor.desk_organizer` now exists. Its attributes are what the board will show.
3. Create a separate user **without administrator rights**. Sign in as that user, open the profile, and create a long-lived access token under **Security**. A token is a long password for programs.

## On the board

1. Hold the button on the board for 3 seconds, choose **Settings** and scan the QR code with a phone.
2. Open **Home Assistant**, enter its address, such as `http://192.168.1.10:8123`, and the token.
3. Press **Save and restart**.

## Add the sources you want

The board finds them by itself:

| Source | What to add in Home Assistant |
|---|---|
| Calendar | Any calendar integration, for example [CalDAV](https://www.home-assistant.io/integrations/caldav/) for iCloud |
| Printer | [ha-bambulab](https://github.com/greghesp/ha-bambulab), with its default English entity IDs |
| Mail, instead of [directly](mail.md) | [IMAP](https://www.home-assistant.io/integrations/imap/), once for each mailbox. Gmail needs an app password. The name of the device in Home Assistant is the name on the screen, so make it short. |
| Limits and sessions of Claude, instead of [directly](claude.md) | A second small file, [which the script on your Mac makes](claude.md#by-way-of-home-assistant) |

## What the printer page shows

Every AMS that ha-bambulab reports, of any kind and number, with humidity and the drying time. The weight left on a spool comes from the printer if it reports grams, otherwise it is worked out from the percentage. Spools without an RFID tag have neither. The spool on the printer's own holder appears when it is in use or when there is no AMS. "Print finished" stays on the main page for 12 hours.
