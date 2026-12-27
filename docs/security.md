[← Back to the README](../README.md)

# Passwords and privacy

[What the board stores](#what-the-board-stores) · [The permanent key](#the-permanent-key) · [What goes over the network](#what-goes-over-the-network) · [The script for Claude](#the-script-for-claude) · [Updates](#updates)

## What the board stores

- The Wi-Fi password, the token and the mail passwords are stored encrypted (AES-256-GCM). The key is derived from one inside the chip that software can use but not read, so a copy of the flash does not reveal them. The rest is not encrypted: the name of the Wi-Fi, the address of Home Assistant, the city and the time zone. If the chip has no room for a key, the Wi-Fi password and the token are stored openly, mailboxes are refused, and the board says so: after saving, and in a [notification](manual.md#notifications) on the screen.
- Whether they are encrypted is under **About** in the settings. The board tries it out every time you save: it decrypts what it has encrypted and compares.
- Encryption does not protect against someone who takes the board and puts their own program on it: that program can use the key as well. If the board gets lost, revoke the app passwords and the token.
- The token should belong to a user without administrator rights.
- The [journal](troubleshooting.md#the-journal) holds no passwords, names, addresses or subjects.

## The permanent key

**The key in the chip cannot be removed again.** The first time you save the settings, or after an update from a version before 0.2.0, the firmware writes a random key into one of the six key slots of the ESP32-S3. This happens once and cannot be undone. If a suitable key is there already, it is used and nothing is written, and at least three slots always stay free. The board can still be flashed with any firmware, over USB as before.

## What goes over the network

- The forecast is fetched over HTTPS. Open-Meteo gets the coordinates of the city, not of your home.
- Mail is read over TLS. The passwords go only to your mail server.
- The board talks plain HTTP to Home Assistant, so keep it in your home network.
- The settings page is reachable only through the board's own network. Its password of 12 characters is new each time and visible only on the screen. Pages of other sites cannot send anything to it.
- The board checks who issued the certificate of a server and for which name, but not whether it has expired.

## The script for Claude

The script tells two percentages, a few times, how many sessions wait, and the names of the folders of two of them. Never what is said in a session, and it never sees the sign-in of Claude.

**By way of Home Assistant** the Mac only sends. It listens nowhere, so the board, Home Assistant and everything else in their network cannot start a connection to it.

- **The secret address.** Home Assistant takes the numbers at an address that the script has made up, 256 random bits long. [There is no other password](https://www.home-assistant.io/triggers/webhook/), so treat `desk_organizer_claude.yaml` like one. Who knows the address can show you false numbers and texts, nothing else: what comes in is made a number, a time or a short text. The script needs no token.
- **The names of folders** are sent only if you say yes. Home Assistant keeps them in its [history](https://www.home-assistant.io/integrations/recorder/), for 10 days unless you chose otherwise, and its other users may see them.
- **What it does not protect from.** With an `http://` address nothing is encrypted on the way. Somebody who listens there can read the numbers and the secret address.
- **Before 0.12.0** the address was the same for everybody, and the port described below was open as well. [How to update](claude.md#from-a-version-before-0120).

**Straight to the board** the Mac listens at port 8765 and answers only a board that it is paired with.

- **How they pair.** For half an hour after `install` or `pair`, the first board that asks is let in, and nobody after it. It is known by a code that is made from the key in its chip and tells nothing about that key. A chip without a key uses a random code.
- **What this protects from.** Strangers in other networks, such as in a café, and web pages in your browser get nothing.
- **What it does not protect from.** Between the board and the computer nothing is encrypted. Somebody in your home network who listens there, or pretends to be your computer, can learn the code and ask the same as the board. If the wrong one was paired, your board says that the computer does not know it: run `unpair`, then `pair`.
- **Do not open your router for this.** If smart devices have a network of their own, a rule that lets them reach your computer weakens exactly what that network is for.

## Updates

Updates come over HTTPS from the releases of this repository. They are not signed separately: whoever could publish a release here could also read the passwords on the boards that install it.
