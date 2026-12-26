[← Back to the README](../README.md)

# Claude

Shows how much of the 5 hours and of the week of your Claude plan is used, and tells when Claude Code waits for you. For this a small script runs on your Mac.

**You need** a Mac with [Claude Code](https://code.claude.com/docs/en/overview), signed in with a Pro or Max plan. On macOS 14 and older also `jq` (`brew install jq`). The Mac and the board are in the same network.

## Set it up

1. On the Mac, paste this into Terminal. If macOS asks about the local network, allow it.

   ```sh
   curl -fsSLO https://raw.githubusercontent.com/Hydralo/t5-epaper-desk-organizer/development/computer/claude_usage.sh
   sh claude_usage.sh install
   ```

   It lists every step: `✓` done and checked, `–` was not there, `!` done with a remark, `✗` failed, with the reason. Then it waits for the board for up to half an hour. Leave the window open and go on.
2. Hold the button on the board for 3 seconds, choose **Settings** and scan the QR code with a phone.
3. Open **Claude**, switch on **Show the usage limits**, choose **A computer with Claude Code** and save. The board finds the Mac by itself, and Terminal says `✓ Board paired`. From then on the Mac answers only this board.

**If it does not find the Mac**, enter the address that the script showed in the field **Address of the computer**. This is needed when the two are in different networks behind one router. The router then has to let the board reach port 8765 of the Mac, and the address of the Mac should not change.

**If the screen says "Run claude_usage.sh pair on the computer"**, the Mac does not know this board. Run this, and choose **Get new data now** in the menu of the board:

```sh
sh ~/Library/Application\ Support/desk-organizer/claude_usage.sh pair
```

The same lets in a second board. Pair at home, not in a network of others. A board stays paired after updates and even after **Erase everything**. To forget all boards, for example when you give one away, use `unpair` instead of `pair`.

## Notifications

A bar at the bottom of the screen tells when

- a session has been waiting for your answer for half a minute. It goes away once you have answered or refused. If several wait, it names the one that waits longest and how many more there are;
- a session has finished after working for more than two minutes. It goes away once you have seen it, or when that session goes on;
- 90% of the 5 hours or of the week are used, once until the limit resets.

How soon you see it depends on the power:

- **On a USB cable** within seconds. The board stays in the Wi-Fi.
- **On battery** together with the other data, every 10 minutes unless you chose otherwise. The board cannot see the cable itself, so with a battery connected it notices the cable only when the battery is nearly full.

It is silent during the pause at night. In the settings under **Claude** you can switch the notifications off, or only the names of the projects.

Not seen: sessions in the cloud or on another computer. A session that stopped because of an error looks like one that has finished.

## Remove it

```sh
sh ~/Library/Application\ Support/desk-organizer/claude_usage.sh uninstall
```

It lists what it stopped and removed. On the board, switch Claude off in the settings.

## How it works

- **The sessions.** Every 5 seconds, or once a minute while no board asks, the script reads [`claude agents --json`](https://code.claude.com/docs/en/agent-view#list-sessions-as-json), where Claude Code says which sessions work and which wait. It changes no settings of Claude Code and needs no hooks.
- **The limits.** Every 15 minutes it asks Claude Code with `claude -p /usage`. This sends no message to a model and uses up nothing. The [format of the report](https://code.claude.com/docs/en/agent-sdk/typescript#sdkusagereport) is experimental, so an update of Claude Code may break this.
- **The answer.** macOS waits at port 8765 and starts the script when the board asks. On a cable the answer is held back until there is news, for less than a minute.
- **While the Mac sleeps**, the numbers stay as they were. After an hour the screen says from when they are, after a day they disappear.

Neither the script nor the board ever sees the sign-in of Claude. The Mac answers only boards that it is paired with, see [what this protects from](security.md#the-script-for-claude).

If no numbers come, look at `~/Library/Application Support/desk-organizer/last.log`.

## By way of Home Assistant

With the address of Home Assistant the script sends the numbers there as well: `sh claude_usage.sh install http://192.168.1.10:8123`. This needs [`desk_organizer.yaml`](../homeassistant/desk_organizer.yaml) in there. Then choose Home Assistant under **Get them from** on the board. The limits then come even while the Mac sleeps, but not the notifications about sessions. For those, run `pair` as above and choose the computer on the board.

## On Linux

Let cron call `claude_usage.sh refresh` every 15 minutes, let systemd keep `claude_usage.sh watch` running, and let systemd or inetd start `claude_usage.sh serve` at port 8765. Then run `claude_usage.sh pair` once. For Home Assistant alone, `claude_usage.sh refresh http://192.168.1.10:8123` from cron is enough.
