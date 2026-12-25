#!/bin/sh
# Tells the desk organizer how much of the limits of your Claude plan is used.
# Only two percentages and the times leave this computer. Claude Code finds them
# out itself (`claude -p /usage`), which sends no message to a model and uses up
# nothing. This script never sees its sign-in.
#
#   claude_usage.sh install                                    macOS: from now on
#   claude_usage.sh install http://homeassistant.local:8123    to Home Assistant as well
#   claude_usage.sh uninstall
#   claude_usage.sh refresh [address of Home Assistant]        once, for cron elsewhere
#   claude_usage.sh serve                                      answers one request, for inetd
#
# It needs Claude Code, signed in with a Pro or Max plan, and jq, which is part
# of macOS 15 and later.
set -eu

PORT=8765                               # the same as in firmware/src/main.cpp
HOOK=desk_organizer_claude              # the same as in desk_organizer.yaml
REFRESH=desk-organizer.claude-usage     # every 15 minutes
SERVE=desk-organizer.claude-serve       # when the board asks
case "$(uname)" in
    Darwin) DIR="$HOME/Library/Application Support/desk-organizer" ;;
    *) DIR="${XDG_CACHE_HOME:-$HOME/.cache}/desk-organizer" ;;
esac
AGENTS="$HOME/Library/LaunchAgents"
# launchd starts programs with hardly any PATH.
PATH="$HOME/.local/bin:/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:$PATH"

fail() {
    echo "$1" >&2
    exit 1
}

refresh() {
    command -v claude > /dev/null || fail "Claude Code (the claude command) is not installed"
    command -v jq > /dev/null || fail "jq is not installed"
    # Your hooks are for real sessions, not for this. Outside of any project.
    report=$(cd / && claude -p /usage --output-format stream-json --verbose --no-session-persistence \
        --settings '{"disableAllHooks":true}' < /dev/null) || fail "Claude Code failed. Is it signed in?"
    limits=$(printf '%s\n' "$report" | jq -c 'select(.usage_report) | .usage_report.rate_limits.limits // []
        | def window($kind): map(select(.kind == $kind))[0] | if . then {percent: (.percent | round), resets_at} else null end;
        {at: (now | todate), session: window("session"), week: window("weekly_all")} | select(.session and .week)')
    # Happens now and then. The next try is in 15 minutes: asking again soon only makes it worse.
    [ -n "$limits" ] || fail "Claude Code did not tell the limits this time"
    mkdir -p "$DIR"
    printf '%s' "$limits" > "$DIR/limits.new"
    mv "$DIR/limits.new" "$DIR/limits.json"
    echo "$(date '+%F %T') $limits"
    [ -z "$1" ] || curl -fsS --max-time 20 --retry 3 --retry-connrefused -H 'Content-Type: application/json' \
        -d "$limits" "$1/api/webhook/$HOOK" || fail "Home Assistant did not take them"
}

# launchd listens at the port and starts this for each request, with the
# connection as input and output. Whatever is asked, the answer is the same.
serve() {
    end=$(printf '\r')
    patience=
    [ "$(uname)" != Darwin ] || patience='-t 5'     # not every sh has it
    lines=0
    while [ $lines -lt 50 ] && IFS= read -r $patience line && [ -n "${line%"$end"}" ]; do lines=$((lines + 1)); done
    status='200 OK'
    body=$(cat "$DIR/limits.json" 2> /dev/null) || { status='503 Service Unavailable'; body='{}'; }
    printf 'HTTP/1.1 %s\r\nContent-Type: application/json\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s' \
        "$status" "${#body}" "$body"
}

# Writes what launchd should do and starts it. $1: name, $2: arguments, $3: when.
agent() {
    stop "$1"
    cat > "$AGENTS/$1.plist" << END
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>Label</key><string>$1</string>
    <key>ProgramArguments</key>
    <array><string>/bin/sh</string><string>$DIR/claude_usage.sh</string>$2</array>
    $3
</dict>
</plist>
END
    # It may still be busy with stopping the one before.
    launchctl bootstrap "gui/$(id -u)" "$AGENTS/$1.plist" 2> /dev/null || {
        sleep 2
        launchctl bootstrap "gui/$(id -u)" "$AGENTS/$1.plist"
    }
}

# That it was not running is no error.
stop() {
    launchctl bootout "gui/$(id -u)/$1" 2> /dev/null || true
}

install() {
    [ "$(uname)" = Darwin ] || fail "Only for macOS. Elsewhere see the README."
    refresh "$1" > /dev/null
    mkdir -p "$AGENTS"
    [ "$0" -ef "$DIR/claude_usage.sh" ] || cp "$0" "$DIR/claude_usage.sh"
    agent "$REFRESH" "<string>background</string><string>$1</string>" \
        "<key>RunAtLoad</key><true/><key>StartInterval</key><integer>900</integer><key>ProcessType</key><string>Background</string>"
    agent "$SERVE" "<string>serve</string>" \
        "<key>inetdCompatibility</key><dict><key>Wait</key><false/></dict>
    <key>Sockets</key><dict><key>Listeners</key><dict>
        <key>SockServiceName</key><string>$PORT</string><key>SockType</key><string>stream</string>
        <key>Bonjour</key><array><string>desk-organizer</string></array>
    </dict></dict>"
    jq -r '"Ready. 5 hours: \(.session.percent)%, week: \(.week.percent)%."' "$DIR/limits.json"
    if [ -n "$1" ]; then
        echo "Home Assistant has them, and gets new ones every 15 minutes."
    else
        address=$(ipconfig getifaddr en0 || ipconfig getifaddr en1 || true)
        echo "Now switch on Claude in the settings of the board."
        echo "Only if it does not find this computer, enter the address there: ${address:-$(scutil --get LocalHostName).local}"
    fi
}

url=${2:-}
url=${url%/}
case "$url" in
    '') ;;
    *[!A-Za-z0-9.:/_-]* | *:) fail "This address has characters that do not belong there" ;;
    http://* | https://*) ;;
    *) fail "The address of Home Assistant looks like http://homeassistant.local:8123" ;;
esac
case "${1:-}" in
    install) install "$url" ;;
    refresh) refresh "$url" ;;
    background) refresh "$url" > "$DIR/last.log" 2>&1 ;;
    serve) serve ;;
    uninstall)
        for name in "$REFRESH" "$SERVE"; do
            stop "$name"
            rm -f "$AGENTS/$name.plist"
        done
        for file in claude_usage.sh last.log limits.json limits.new; do rm -f "$DIR/$file"; done
        rmdir "$DIR" 2> /dev/null || true
        echo "Removed." ;;
    *) sed -n '2,15s/^# \{0,1\}//p' "$0" ;;
esac
