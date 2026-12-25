#!/bin/sh
# Sends the usage limits of your Claude plan to Home Assistant, and from there
# they reach the desk organizer. Only two percentages and two times leave this
# computer. Claude Code finds them out itself (`claude -p /usage`), which sends
# no message to a model and uses up nothing. The script never sees its sign-in.
#
#   claude_usage.sh install http://homeassistant.local:8123    every 15 minutes (macOS)
#   claude_usage.sh uninstall
#   claude_usage.sh send http://homeassistant.local:8123       once, for cron elsewhere
#
# It needs Claude Code, signed in with a Pro or Max plan, and jq, which is part
# of macOS 15 and later.
set -eu

HOOK=desk_organizer_claude              # the same as in desk_organizer.yaml
NAME=desk-organizer.claude-usage
DIR="$HOME/Library/Application Support/desk-organizer"
AGENT="$HOME/Library/LaunchAgents/$NAME.plist"
# launchd starts programs with hardly any PATH.
PATH="$HOME/.local/bin:/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:$PATH"

fail() {
    echo "$1" >&2
    exit 1
}

send() {
    command -v claude > /dev/null || fail "Claude Code (the claude command) is not installed"
    command -v jq > /dev/null || fail "jq is not installed"
    # Your hooks are for real sessions, not for this. Outside of any project.
    cd /
    report=$(claude -p /usage --output-format stream-json --verbose --no-session-persistence \
        --settings '{"disableAllHooks":true}' < /dev/null) || fail "Claude Code failed. Is it signed in?"
    limits=$(printf '%s\n' "$report" | jq -c 'select(.usage_report) | .usage_report.rate_limits.limits // []
        | def window($kind): map(select(.kind == $kind))[0] | if . then {percent: (.percent | round), resets_at} else null end;
        {session: window("session"), week: window("weekly_all")} | select(.session and .week)')
    # Happens now and then. The next try is in 15 minutes: asking again soon only makes it worse.
    [ -n "$limits" ] || fail "Claude Code did not tell the limits this time"
    curl -fsS --max-time 20 --retry 3 --retry-connrefused -H 'Content-Type: application/json' \
        -d "$limits" "$1/api/webhook/$HOOK" || fail "Home Assistant did not take them"
    echo "$(date '+%F %T') sent $limits"
}

# That it was not running is no error.
stop() {
    launchctl bootout "gui/$(id -u)/$NAME" 2> /dev/null || true
}

url=${2:-}
url=${url%/}
case "${1:-}" in
    send | install)
        case "$url" in
            http://* | https://*) ;;
            *) fail "The address of Home Assistant is missing, such as http://homeassistant.local:8123" ;;
        esac
        case "$url" in
            *[!A-Za-z0-9.:/_-]* | *:) fail "This address has characters that do not belong there" ;;
        esac ;;
esac
case "${1:-}" in
    send) send "$url" ;;
    install)
        [ "$(uname)" = Darwin ] || fail "Only for macOS. Elsewhere call it with 'send' from cron."
        send "$url"
        mkdir -p "$DIR" "$HOME/Library/LaunchAgents"
        cp "$0" "$DIR/claude_usage.sh"
        cat > "$AGENT" << END
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>Label</key><string>$NAME</string>
    <key>ProgramArguments</key>
    <array><string>/bin/sh</string><string>$DIR/claude_usage.sh</string><string>launchd</string><string>$url</string></array>
    <key>RunAtLoad</key><true/>
    <key>StartInterval</key><integer>900</integer>
    <key>ProcessType</key><string>Background</string>
</dict>
</plist>
END
        stop
        launchctl bootstrap "gui/$(id -u)" "$AGENT"
        echo "Done. It runs every 15 minutes while you are logged in; the last run is in $DIR/last.log" ;;
    launchd)
        send "$url" > "$DIR/last.log" 2>&1 ;;
    uninstall)
        stop
        rm -f "$AGENT" "$DIR/claude_usage.sh" "$DIR/last.log"
        rmdir "$DIR" 2> /dev/null || true
        echo "Removed." ;;
    *) sed -n '2,13s/^# \{0,1\}//p' "$0" ;;
esac
