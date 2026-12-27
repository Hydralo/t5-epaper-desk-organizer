[← Back to the README](../README.md)

# Claude

Shows how much of the 5 hours and of the week of your Claude plan is used, and tells when Claude Code waits for you. For this a small script runs on your Mac.

**You need** a Mac with [Claude Code](https://code.claude.com/docs/en/overview), signed in with a Pro or Max plan. On macOS 14 and older also `jq` (`brew install jq`).

There are two ways, choose one:

| | By way of Home Assistant | Straight to the board |
|---|---|---|
| For whom | you have [Home Assistant](home-assistant.md) already | you do not have it |
| The network | the board and the Mac may be in different ones | both in the same home network |
| The Mac | only sends, nobody can reach it | listens at a port and answers only your board |

Never open the way from a separate network for smart devices to your Mac, only to make this work. Use Home Assistant then.

## By way of Home Assistant

First set up [`desk_organizer.yaml`](home-assistant.md) in Home Assistant and on the board.

1. On the Mac, paste this into Terminal, with the address of your Home Assistant:

   ```sh
   curl -fsSLO https://raw.githubusercontent.com/Hydralo/t5-epaper-desk-organizer/development/computer/claude_usage.sh
   sh claude_usage.sh install http://192.168.1.10:8123
   ```

   It asks whether it may send the names of your project folders, and makes the file `desk_organizer_claude.yaml`. Finder shows it. Leave the window of Terminal open and go on.
2. Copy that file into the folder `packages` in Home Assistant, next to `desk_organizer.yaml`.
3. In Home Assistant open **Developer tools**, **YAML**, and reload **Template entities**. The script notices it, sends the first numbers and says `Done`.
4. On the board, hold the button for 3 seconds, choose **Settings** and scan the QR code with a phone. Open **Claude**, switch on **Show the usage limits**, choose **Home Assistant** and save.

The file contains a secret address that was made only for you, so do not publish it. For another one, run `connect` with the address of Home Assistant and repeat steps 2 and 3. It also asks again about the names:

```sh
sh ~/Library/Application\ Support/desk-organizer/claude_usage.sh connect http://192.168.1.10:8123
```

### From a version before 0.12.0

The older script opens a port on the Mac even with Home Assistant, and `desk_organizer.yaml` listened at an address that is the same for everybody. Neither updates by itself. The screen says **Update claude_usage.sh** as long as the older script is in use.

1. Install 0.12.0 on the board.
2. Follow the steps above. Nothing has to be removed first. The script sees that the old `desk_organizer.yaml` is still there and puts the new one next to the other file: replace it as well.
3. Once Home Assistant listens at the new address, the script closes the port and forgets the paired boards. If you have made a rule in your router that lets the board reach the Mac, delete it.

## Straight to the board

1. On the Mac, paste this into Terminal. If macOS asks about the local network, allow it.

   ```sh
   curl -fsSLO https://raw.githubusercontent.com/Hydralo/t5-epaper-desk-organizer/development/computer/claude_usage.sh
   sh claude_usage.sh install
   ```

   It lists every step: `✓` done and checked, `–` was not there, `!` done with a remark, `✗` failed, with the reason. Then it waits for the board for up to half an hour. Leave the window open and go on.
2. Hold the button on the board for 3 seconds, choose **Settings** and scan the QR code with a phone.
3. Open **Claude**, switch on **Show the usage limits**, choose **A computer with Claude Code** and save. The board finds the Mac by itself, and Terminal says `✓ Board paired`. From then on the Mac answers only this board.

**If it does not find the Mac**, enter the address that the script showed in the field **Address of the computer**. The address of the Mac should not change then.

**If the screen says "Run claude_usage.sh pair on the computer"**, the Mac does not know this board. Run this, and choose **Get new data now** in the menu of the board:

```sh
sh ~/Library/Application\ Support/desk-organizer/claude_usage.sh pair
```

The same lets in a second board. Pair at home, not in a network of others. A board stays paired after updates and even after **Erase everything**. To forget all boards, for example when you give one away, use `unpair` instead of `pair`.

To change over from Home Assistant, run `uninstall` first. Without an address, `install` keeps the way that was in use.

## Notifications

A bar at the bottom of the screen tells when

- a session has been waiting for your answer for half a minute. It goes away once you have answered or refused. If several wait, it names the one that waits longest and how many more there are;
- a session has finished after working for more than two minutes. It goes away once you have seen it, or when that session goes on;
- 90% of the 5 hours or of the week are used, once until the limit resets.

How soon you see it depends on the power:

- **On a USB cable** within seconds, by way of Home Assistant within half a minute. The board stays in the Wi-Fi.
- **On battery** together with the other data, every 10 minutes unless you chose otherwise. The board cannot see the cable itself, so with a battery connected it notices the cable only when the battery is nearly full.

It is silent during the pause at night. In the settings under **Claude** you can switch the notifications off, or only the names of the projects. By way of Home Assistant the names come only if you have allowed the script to send them.

Not seen: sessions in the cloud or on another computer. A session that stopped because of an error looks like one that has finished.

## Remove it

```sh
sh ~/Library/Application\ Support/desk-organizer/claude_usage.sh uninstall
```

It lists what it stopped and removed. If you used Home Assistant, also delete `packages/desk_organizer_claude.yaml` there and reload **Template entities**. On the board, switch Claude off in the settings.

## How it works

- **The sessions.** Every 5 seconds, or once a minute while no board asks, and every 10 seconds for Home Assistant, the script reads [`claude agents --json`](https://code.claude.com/docs/en/agent-view#list-sessions-as-json), where Claude Code says which sessions work and which wait. It changes no settings of Claude Code and needs no hooks.
- **The limits.** Every 15 minutes it asks Claude Code with `claude -p /usage`. This sends no message to a model and uses up nothing. The [format of the report](https://code.claude.com/docs/en/agent-sdk/typescript#sdkusagereport) is experimental, so an update of Claude Code may break this.
- **To Home Assistant.** The script sends the limits every 15 minutes, and the sessions as soon as something changes. If nothing arrives for an hour, a waiting session disappears from the screen.
- **Straight to the board.** macOS waits at port 8765 and starts the script when the board asks. On a cable the answer is held back until there is news, for less than a minute.
- **While the Mac sleeps**, the numbers stay as they were. After an hour the screen says from when they are, after a day they disappear.

Neither the script nor the board ever sees the sign-in of Claude. The Mac answers nobody but paired boards, see [what this protects from](security.md#the-script-for-claude).

If no numbers come, look at `~/Library/Application Support/desk-organizer/last.log`.

## On Linux

**By way of Home Assistant:** run `claude_usage.sh connect http://192.168.1.10:8123` once and follow what it says. Let cron call `claude_usage.sh refresh` every 15 minutes, and let systemd keep `claude_usage.sh watch` running for the notifications.

**Straight to the board:** the same without `connect`. In addition, let systemd or inetd start `claude_usage.sh serve` at port 8765. Then run `claude_usage.sh pair` once.
