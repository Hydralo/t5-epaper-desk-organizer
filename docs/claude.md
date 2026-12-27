[← Back to the README](../README.md)

# Claude

Shows how much of the 5 hours and of the week of your Claude plan is used, and which sessions of Claude Code are open: whether they wait for you, work or have finished.

<img src="screens/page_claude.png" alt="The page of Claude: both limits, and four sessions of which two wait" width="480">

**You need** [Claude Code](https://code.claude.com/docs/en/overview), signed in with a Pro or Max plan. A small script on the same computer sends the numbers. The steps below are for a Mac, on macOS 14 and older also with `jq` (`brew install jq`). On Linux you [set it up by hand](../CONTRIBUTING.md#the-script-for-claude).

[With Home Assistant](#with-home-assistant) · [Without Home Assistant](#without-home-assistant) · [Notifications](#notifications) · [If it does not work](#if-it-does-not-work) · [Remove it](#remove-it)

## With Home Assistant

Set up [Home Assistant for the board](home-assistant.md) first.

1. On the Mac, paste this into Terminal, with the address of your Home Assistant:

   ```sh
   curl -fsSLO https://raw.githubusercontent.com/Hydralo/t5-epaper-desk-organizer/development/computer/claude_usage.sh
   sh claude_usage.sh install http://192.168.1.10:8123
   ```

   It asks whether the screen may show the names of your project folders. Then it opens a folder with the file `desk_organizer_claude.yaml` and waits.
2. Copy this file into the folder `packages` in Home Assistant. It contains a secret address, so do not publish it.
3. In Home Assistant open **Developer tools**, **YAML**, and reload **Template entities**. After a few seconds Terminal says `Done`.
4. On the board, hold the button for 3 seconds, choose **Settings** and scan the QR code with a phone. Open **Claude**, switch it on, choose **Home Assistant** and save.

## Without Home Assistant

The Mac and the board have to be in the same home network.

1. On the Mac, paste this into Terminal. If macOS asks about the local network, allow it.

   ```sh
   curl -fsSLO https://raw.githubusercontent.com/Hydralo/t5-epaper-desk-organizer/development/computer/claude_usage.sh
   sh claude_usage.sh install
   ```

   Then it waits for the board. Leave the window open.
2. On the board, hold the button for 3 seconds, choose **Settings** and scan the QR code with a phone. Open **Claude**, switch it on, choose **A computer with Claude Code** and save.

The two find each other, and Terminal says `✓ Board paired`. From then on the Mac answers only this board.

## Notifications

A black bar at the bottom of any other page tells when

- a session has been waiting for you for half a minute,
- a session has finished after working for more than two minutes,
- 90% of the 5 hours or of the week are used.

On a USB cable you see it within half a minute, on battery with the next update, every 10 minutes unless you chose otherwise. It is silent during the pause at night. You can switch the notifications off in the settings under **Claude**.

Only sessions of Claude Code on this Mac are seen, not those in the cloud. While the Mac sleeps, the limits stay as they were and the sessions disappear after an hour.

## If it does not work

| What you see | What to do |
|---|---|
| **"Update claude_usage.sh"** on the screen | Run the two lines from step 1 again. Your answers and settings are kept. |
| **"Run claude_usage.sh pair on the computer"** on the screen | The Mac does not know this board. Run the line below, then choose **Get new data now** in the menu of the board. A second board is added the same way. |
| The board does not find the Mac | Enter the address that Terminal showed in the settings, under **Address of the computer**. |
| A step in Terminal begins with `✗` or `!` | The reason stands next to it or below it. |

```sh
sh ~/Library/Application\ Support/desk-organizer/claude_usage.sh pair
```

## Remove it

```sh
sh ~/Library/Application\ Support/desk-organizer/claude_usage.sh uninstall
```

If you use Home Assistant, also delete `desk_organizer_claude.yaml` from `packages` and reload **Template entities**. On the board, switch Claude off in the settings.

To change between with and without Home Assistant, remove it first and then install it the other way.

---

What leaves your Mac and who can see it: [Passwords and privacy](security.md#the-script-for-claude). How the script works: [Development](../CONTRIBUTING.md#the-script-for-claude).
