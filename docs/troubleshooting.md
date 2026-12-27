[← Back to the README](../README.md)

# If something goes wrong

| What you see | What to do |
|---|---|
| **The installation or an upload fails**, or the computer does not see the board | The USB port disappears while the board sleeps. Press RST and it is back for a minute. If that is not enough, hold BOOT, press RST, release BOOT and try again. The cable must carry data, not only power. |
| **The settings page does not open** after scanning the QR code | Stay in the network of the board, even if the phone says that it has no internet, and open http://192.168.4.1 in a browser. |
| **"Cannot join"** or **"No 2.4 GHz network"** | Check the Wi-Fi password. The board only knows 2.4 GHz, not 5 GHz. |
| **"Home Assistant refused the token"** | Create a [new token](home-assistant.md#in-home-assistant) and enter it in the settings. |
| **"Home Assistant does not answer"** | Check the address. Use the number, such as `http://192.168.1.10:8123`, instead of a name. |
| **A mailbox does not answer** | It needs an [app password](mail.md#1-get-an-app-password), not your usual one. |
| **No numbers of Claude** | The Mac sleeps, or the board [does not find it](claude.md#straight-to-the-board). By way of Home Assistant, `last.log` next to the script tells whether the numbers arrived. |
| **"Update claude_usage.sh"** | The script on your computer is from before 0.12.0. [How to update](claude.md#from-a-version-before-0120). |
| **The board hangs** | Wait: after three minutes without progress it restarts by itself. |
| **It fails again and again** | After three failed starts in a row the board offers the settings by itself. There you can install another version. |
| **You cannot get into the settings** | Hold the button while pressing RST, and keep holding it for 3 seconds. This works without the network. |

## The journal

The board notes starts, crashes, updates, sources that failed and when they came back. Choose **Settings**, then **About** and **Journal**. An entry is only a code and a few numbers, so it is safe to put into a bug report. **Copy** and **Save as a file** are there for that; the window that a phone opens by itself can only copy. It takes 16 KB of flash; when that is full, the oldest entries go. The code of a failed source is that of HTTP, for example 401 for a refused token, or below zero for no answer. For Wi-Fi it is the [reason](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/wifi.html#wi-fi-reason-code), for example 201 for a network that was not found.

## Report a problem

[Open an issue](https://github.com/Hydralo/t5-epaper-desk-organizer/issues) with what you see on the screen, the version (in the settings, **About**) and the journal. Leave out names, addresses and passwords that you see on the screen.
