#!/bin/sh
# Tells the desk organizer how much of the limits of your Claude plan is used, and
# whether Claude Code waits for you or has finished. Only percentages, times and
# the names of project folders leave this computer. Claude Code tells them itself
# (`claude -p /usage` and `claude agents --json`), which sends no message to a
# model and uses up nothing. This script never sees its sign-in or what is said in
# a session, and it changes no settings of Claude Code.
#
#   claude_usage.sh install http://homeassistant.local:8123    macOS: to Home Assistant
#   claude_usage.sh install                                    macOS: straight to the board
#   claude_usage.sh uninstall
#   claude_usage.sh connect http://homeassistant.local:8123    a new secret address in there
#   claude_usage.sh pair                                       lets in another board
#   claude_usage.sh unpair                                     forgets all boards
#   claude_usage.sh refresh                                    the limits once, for cron elsewhere
#   claude_usage.sh watch                                      keeps an eye on the sessions
#   claude_usage.sh serve                                      answers one request, for inetd
#
# To Home Assistant this computer only sends, and nothing here can be reached from
# outside. Straight to the board it has to listen at a port. Then only a board that
# it knows gets an answer: the first one that asks within half an hour after
# `install` or `pair`.
#
# It needs Claude Code, signed in with a Pro or Max plan, and jq, which is part
# of macOS 15 and later.
set -eu

PORT=8765                               # the same as in firmware/src/main.cpp
OLD_HOOK=desk_organizer_claude          # was the same for everybody before 0.12.0
SCRIPT=4                                # the same as in firmware/src/data/state.h
PACKAGE=2                               # raised when the file for Home Assistant changes
SOURCE=https://raw.githubusercontent.com/Hydralo/t5-epaper-desk-organizer/development
REFRESH=desk-organizer.claude-usage     # every 15 minutes
SERVE=desk-organizer.claude-serve       # when the board asks
WATCH=desk-organizer.claude-watch       # all the time
case "$(uname)" in
    Darwin) DIR="$HOME/Library/Application Support/desk-organizer" ;;
    *) DIR="${XDG_CACHE_HOME:-$HOME/.cache}/desk-organizer" ;;
esac
AGENTS="$HOME/Library/LaunchAgents"
FILES="$DIR/for Home Assistant"
# launchd starts programs with hardly any PATH.
PATH="$HOME/.local/bin:/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:$PATH"

fail() {
    echo "$1" >&2
    exit 1
}

read_limits() {
    command -v claude > /dev/null || fail "Claude Code (the claude command) is not installed"
    command -v jq > /dev/null || fail "jq is not installed"
    # Your hooks are for real sessions, not for this. Outside of any project.
    report=$(cd / && claude -p /usage --output-format stream-json --verbose --no-session-persistence \
        --settings '{"disableAllHooks":true}' < /dev/null) || fail "Claude Code failed. Is it signed in?"
    limits=$(printf '%s\n' "$report" | jq -c 'select(.usage_report) | .usage_report.rate_limits.limits // []
        | def window($kind): map(select(.kind == $kind))[0] | if . then {percent: (.percent | round), resets_at} else null end;
        {script: '$SCRIPT', at: (now | todate), session: window("session"), week: window("weekly_all")} | select(.session and .week)')
    # Happens now and then. The next try is in 15 minutes: asking again soon only makes it worse.
    [ -n "$limits" ] || fail "Claude Code did not tell the limits this time"
    mkdir -p "$DIR"
    printf '%s' "$limits" > "$DIR/limits.new"
    mv "$DIR/limits.new" "$DIR/limits.json"
    echo "$(date '+%F %T') $limits"
}

# Also tells Home Assistant that this computer is still there, so it goes on
# without new limits.
refresh() {
    trouble=
    (read_limits) || trouble=yes
    ! read_home || send || trouble=yes
    [ -z "$trouble" ] || exit 1
}

# --- to Home Assistant -------------------------------------------------------

# Four lines: the address of Home Assistant, the secret part of the address in
# there, whether to send the names of folders, and which file is in there. $1: the
# file with these lines.
read_home() {
    url=
    hook=
    names=
    package=
    { IFS= read -r url && IFS= read -r hook && IFS= read -r names; IFS= read -r package || true; } 2> /dev/null < "${1:-$DIR/home}" || true
    [ -n "$names" ]
}

# What to go on with: what is in use, or what an earlier try has begun. A new kind
# of file gets a new address, so it shows whether the old one was replaced.
read_connection() {
    read_home || true
    [ "$package" != "$PACKAGE" ] || return 0
    before=$names
    if read_home "$DIR/home.new" && [ "$package" = "$PACKAGE" ]; then return 0; fi
    hook=
    names=$before
}

# Prints the status of the answer, 000 if there is none. The secret does not go
# into the arguments, which every program can see. $1: which address, then
# arguments for curl.
call() {
    at=$1
    shift
    printf 'url = "%s/api/webhook/%s"\n' "$url" "$at" |
        curl -q -s -o /dev/null -w '%{http_code}' --connect-timeout 10 --max-time 20 "$@" -K - || true
}

# Sends the limits and, if somebody is watching, the sessions.
send() {
    [ -s "$DIR/limits.json" ] || return 1
    read_news
    printf '%s\n%s\n' "$(cat "$DIR/limits.json")" "${news:-null}" | jq -sc --arg names "$names" '.[0] + {claude: (.[1]
        | if . == null then null else del(.news) | if $names == "yes" then . else del(.project, .done.project, .sessions[]?.project) end end)}' \
        > "$DIR/message.$$" || return 1
    status=$(call "$hook" -H 'Content-Type: application/json' --data-binary "@$DIR/message.$$")
    rm -f "${DIR:?}/message.$$"
    if [ "$status" != 200 ]; then
        echo "Home Assistant did not take it ($status)" >&2
        return 1
    fi
    : > "$DIR/sent"
}

# What Home Assistant needs to listen to this computer.
write_package() {
    mkdir -p "$FILES"
    (umask 077 && cat > "$FILES/desk_organizer_claude.yaml") << END
# Limits and sessions of Claude Code for the desk organizer, sent by
# claude_usage.sh. Belongs into the folder \`packages\`, next to
# desk_organizer.yaml. The webhook_id is a secret: who knows it can send numbers.

template:
  - triggers:
      - trigger: webhook
        webhook_id: $hook
        allowed_methods: [POST]
        local_only: true
    conditions: >
      {{ trigger.json is defined and trigger.json is mapping
         and (trigger.json.session | default({})).percent | default('') | is_number
         and (trigger.json.week | default({})).percent | default('') | is_number }}
    sensor:
      - name: Desk organizer Claude
        unique_id: desk_organizer_claude
        icon: mdi:gauge
        device_class: timestamp
        state: "{{ now().isoformat() }}"
        attributes:
          script: "{{ trigger.json.script | default(0) | int(0) }}"
          heard: "{{ now().isoformat() }}"
          # As it came, for the board: it checks everything itself. The rest is for
          # sensor.desk_organizer and firmware before 0.13.0.
          data: "{{ trigger.json if trigger.json | to_json | length < 4000 else none }}"
          at: "{{ (trigger.json.at | default('') | string | as_datetime(now()) | as_local).isoformat() }}"
          session: >
            {% set resets = trigger.json.session.resets_at | default('', true) | string | as_datetime(none) %}
            {{ dict(percent=[[trigger.json.session.percent | int, 0] | max, 100] | min,
                    resets_at=(resets | as_local).isoformat() if resets else none) }}
          week: >
            {% set resets = trigger.json.week.resets_at | default('', true) | string | as_datetime(none) %}
            {{ dict(percent=[[trigger.json.week.percent | int, 0] | max, 100] | min,
                    resets_at=(resets | as_local).isoformat() if resets else none) }}
          claude: >
            {% macro time(text) %}{% set t = text | default('', true) | string | as_datetime(none) %}{{ (t | as_local).isoformat() if t else '' }}{% endmacro %}
            {% set c = trigger.json.claude | default(none) %}
            {% if c is mapping %}
              {% set done = c.done | default(none) %}
              {{ dict(waiting=[[c.waiting | default(0) | int(0), 0] | max, 99] | min,
                      project=(c.project | default('', true) | string)[:40],
                      since=time(c.since), newest=time(c.newest),
                      done=dict(project=(done.project | default('', true) | string)[:40], at=time(done.at)) if done is mapping else none) }}
            {% else %}{{ none }}{% endif %}
END
}

# A stranger gets 200 for an address that is not there, so only 405 is a proof:
# this address exists, but wants something else than GET.
connected() { [ "$(call "$1")" = 405 ]; }

# Waits until Home Assistant listens at the secret address in `home.new`, and no
# more at the one that everybody knows. Then `home.new` becomes `home`.
join() {
    mkdir -p "$DIR"
    chmod 700 "$DIR"
    [ -n "$hook" ] || hook=desk-organizer-$(od -An -N32 -tx1 /dev/urandom | tr -d ' \n')
    if [ -z "$names" ]; then
        names=no
        if [ -t 0 ]; then
            echo "May the screen say in which project folder Claude waits? Then the names of"
            printf "these folders go to Home Assistant, which keeps them for days. [y/N] "
            IFS= read -r answer || answer=
            case "$answer" in [Yy]*) names=yes ;; esac
        fi
    fi
    (umask 077 && printf '%s\n%s\n%s\n%s\n' "$url" "$hook" "$names" "$PACKAGE" > "$DIR/home.new")
    status=$(call "$hook")
    case "$status" in
        200 | 405) ;;
        000) broken "Home Assistant" "Nothing answers at $url. Is the address right?" ;;
        *) broken "Home Assistant" "$url answers with $status. Enter the address that ends up there, without a detour" ;;
    esac
    ok "Home Assistant answers"
    told_old=
    told_new=
    seconds=0
    while :; do
        new=
        old=
        connected "$hook" && new=yes
        connected "$OLD_HOOK" && old=yes
        [ -z "$new" ] || [ -n "$old" ] || break
        if [ -z "$new" ] && [ -z "$told_new" ]; then
            told_new=yes
            write_package
            echo "Waiting for Home Assistant, for half an hour at most"
            echo "  1. Copy desk_organizer_claude.yaml into the folder packages in Home Assistant,"
            echo "     over the old one if there is one. It is here:"
            echo "     $FILES"
            echo "  2. In Home Assistant open Developer tools, YAML, and reload \"Template entities\"."
            [ "$(uname)" != Darwin ] || open "$FILES" 2> /dev/null || true
        fi
        if [ -n "$old" ] && [ -z "$told_old" ]; then
            told_old=yes
            mkdir -p "$FILES"
            echo "  The old desk_organizer.yaml is still at work. It takes numbers from everybody."
            if curl -q -fsSL --max-time 20 -o "$FILES/desk_organizer.yaml" "$SOURCE/homeassistant/desk_organizer.yaml" 2> /dev/null; then
                echo "  Replace it with the new one from the same folder, then reload as above."
            else
                echo "  Replace it with $SOURCE/homeassistant/desk_organizer.yaml, then reload as above."
            fi
            [ "$(uname)" != Darwin ] || open "$FILES" 2> /dev/null || true
        fi
        [ $seconds -lt 1800 ] || broken "Home Assistant" "It does not listen yet, so nothing was switched over. Do the steps above and run this again"
        sleep 5
        seconds=$((seconds + 5))
    done
    mv "$DIR/home.new" "$DIR/home"
    for file in desk_organizer_claude.yaml desk_organizer.yaml; do rm -f "${FILES:?}/$file"; done
    rmdir "$FILES" 2> /dev/null || true
    ok "Home Assistant listens at a secret address"
    if [ "$names" = yes ]; then ok "Names of project folders: sent"; else none "Names of project folders: not sent"; fi
}

# A new secret address, for example when somebody has seen the old one.
connect() {
    [ -n "$url" ] || fail "Which address? claude_usage.sh connect http://homeassistant.local:8123"
    to=$url
    echo "Connecting"
    read_home "$DIR/home.new" && [ "$package" = "$PACKAGE" ] || { hook=; names=; }
    url=$to
    join
    if [ -s "$DIR/limits.json" ]; then
        if send; then ok "Limits and sessions: sent"; else remark "Home Assistant did not take the numbers"; fi
    fi
    the_end "Done"
}

# What Claude Code says about its sessions, and what this script remembered of
# them, become what it should remember now. It does not say since when a session
# waits. `busy` that lasted turns into `done`, unless a question was refused: then
# you are there. `done` is over when the session goes on or ends. `ended` is the
# same for the list, however short it was.
SESSIONS='
    (now | floor) as $now | (.[0].sessions? // {}) as $before
    | {sessions: (.[1] | map(select(.sessionId // .id)
        | (if .status == "waiting" or (.status == null and .state == "blocked") then "waiting"
           elif .status == "busy" or (.status == null and .state == "working") then "busy" else "idle" end) as $is
        | $before[.sessionId // .id] as $was
        | {key: (.sessionId // .id), value: {
            is: $is, for: ({"permission prompt": "permission", "sandbox request": "permission", "input needed": "answer"}[.waitingFor // ""] // ""),
            name: (.cwd // "" | if . == env.HOME then "" else split("/")[-1] // "" end),
            since: (if $was.is == $is then $was.since else $now end),
            began: (if $is == "idle" then null else $was.began // $now end),
            done: (if $is != "idle" then null elif $was.is == "busy" and $now - $was.began >= 120 then $now else $was.done end),
            ended: (if $is != "idle" then null elif $was.is and $was.is != "idle" then $now else $was.ended end)}}
        ) | from_entries)}'
# What the board gets of it: who has been waiting for longer than half a minute,
# the longest one by name, and who has finished last. Then the five most
# important sessions: who waits, who works, who has finished, and who has not been
# asked anything yet. A question that is younger than half a minute still counts
# as work.
NEWS='
    (now | floor) as $now
    | [.sessions[] | select(.is == "waiting" and $now - .since >= 30)] as $waiting
    | [.sessions[] | select(.done)] as $done
    | {waiting: ($waiting | length)}
    + ($waiting | if . == [] then {} else {project: min_by(.since).name, since: (map(.since) | min | todate), newest: (map(.since) | max | todate)} end)
    + ($done | if . == [] then {} else max_by(.done) | {done: {project: .name, at: (.done | todate)}} end)
    + {sessions: (($waiting | sort_by(.since) | map({is: "waiting", for, since, name}))
        + ([.sessions[] | select(.is == "busy" or (.is == "waiting" and $now - .since < 30))] | sort_by(.began) | map({is: "busy", since: .began, name}))
        + ([.sessions[] | select(.ended)] | sort_by(-.ended) | map({is: "done", since: .ended, name}))
        + [.sessions[] | select(.is == "idle" and (.ended | not)) | {is: "open", name}]
        | .[0:5] | map({is, for, since: (.since | if . then todate else null end), project: .name[0:40]} | with_entries(select(.value != null))))}'

look() {
    list=$(cd / && claude agents --json < /dev/null 2> /dev/null) || return 0
    remembered=$(cat "$DIR/sessions.json" 2> /dev/null) || remembered=
    printf '%s\n%s\n' "${remembered:-null}" "$list" | jq -sc "$SESSIONS" > "$DIR/sessions.new" 2> /dev/null || return 0
    mv "$DIR/sessions.new" "$DIR/sessions.json"
    news=$(jq -c "$NEWS" "$DIR/sessions.json")
    [ "$news" != "$told" ] || return 0
    told=$news
    printf '{"news":%s,%s\n' "$(date +%s)" "${news#?}" > "$DIR/news.new"
    mv "$DIR/news.new" "$DIR/news.json"
}

# Every 5 seconds, or once a minute while no board asks. For Home Assistant every
# 10 seconds: nobody knows here whether a board asks there.
watch() {
    mkdir -p "$DIR"
    told=
    sent=
    while :; do
        look
        if read_home; then
            if [ "$told" = "$sent" ]; then sleep 10
            elif send 2> /dev/null; then sent=$told; sleep 10
            else sleep 60; fi
            continue
        fi
        [ -n "$(find "$DIR/asked" -mmin -30 2> /dev/null)" ] && pause=5 || pause=60
        # In small steps: a board may turn up.
        while [ $pause -gt 0 ]; do
            sleep 5
            pause=$((pause - 5))
            [ ! "$DIR/asked" -nt "$DIR/sessions.json" ] || pause=0
        done
    done
}

# Sets `news` to what was noticed last, or to nothing if nobody is watching.
read_news() {
    news=
    [ -z "$(find "$DIR/sessions.json" -mmin +3 2> /dev/null)" ] || return 0
    IFS= read -r news 2> /dev/null < "$DIR/news.json" || news=
}

# The first board that asks while the door is open gets in, and closes it. A board
# has a code of its own, made from the key in its chip. Moving the file is what
# only one of several can do.
admitted() {
    [ ${#code} -eq 64 ] || return 1
    case "$code" in *[!0-9a-f]*) return 1 ;; esac
    while IFS= read -r known_board; do
        [ "$known_board" != "$code" ] || return 0
    done 2> /dev/null < "$DIR/boards"
    door_open && mv "$DIR/pairing" "$DIR/pairing.$$" 2> /dev/null || return 1
    rm -f "${DIR:?}/pairing.$$"
    echo "$code" >> "$DIR/boards"
}

door_open() {
    IFS= read -r until 2> /dev/null < "$DIR/pairing" && [ "$(date +%s)" -lt "$until" ]
}

refuse() {
    # Firmware before 0.10.0 has no code. Let pair() tell.
    [ -n "$code" ] || [ -z "$board" ] || ! door_open || : > "$DIR/outdated"
    printf 'HTTP/1.1 403 Forbidden\r\nContent-Type: application/json\r\nContent-Length: 2\r\nConnection: close\r\n\r\n{}'
    exit 0
}

# launchd listens at the port and starts this for each request, with the
# connection as input and output. The board says which news it has already,
# "GET /?news=1766700000". Then the answer waits until there are others, or for
# three quarters of a minute: 40 rounds take a little longer than 40 seconds.
serve() {
    umask 077
    end=$(printf '\r')
    patience=
    [ "$(uname)" != Darwin ] || patience='-t 5'     # not every sh has it
    IFS= read -r $patience request || request=
    lines=0
    code=
    board=
    while [ $lines -lt 50 ] && IFS= read -r $patience line && [ -n "${line%"$end"}" ]; do
        lines=$((lines + 1))
        line=${line%"$end"}
        case "$line" in
            [Xx]-[Dd]esk-[Oo]rganizer:*) code=${line#*:}; code=${code# } ;;
            [Uu]ser-[Aa]gent:*ESP32*) board=yes ;;
            [Oo]rigin:*) code=; board=; break ;;    # a page in a browser
        esac
    done
    case "$request" in 'GET '*) ;; *) code= ;; esac
    admitted || refuse
    known=
    case "$request" in *[?]news=[0-9]*) known=${request#*news=}; known=${known%%[!0-9]*} ;; esac
    { : > "$DIR/asked"; } 2> /dev/null || true
    read_news
    seconds=0
    while [ -n "$known" ] && [ $seconds -lt 40 ]; do
        case "$news" in "{\"news\":$known,"*) ;; *) break ;; esac
        sleep 1
        seconds=$((seconds + 1))
        read_news
    done
    status='200 OK'
    body=$(cat "$DIR/limits.json" 2> /dev/null) || { status='503 Service Unavailable'; body='{}'; news=; }
    [ -z "$news" ] || body="${body%?},\"claude\":$news}"
    size=$(printf '%s' "$body" | wc -c)             # in bytes, not in letters
    printf 'HTTP/1.1 %s\r\nContent-Type: application/json\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s' \
        "$status" "$size" "$body"
}

# --- installing --------------------------------------------------------------

remarks=0
ok() { echo "  ✓ $1"; }
none() { echo "  – $1"; }
remark() {
    echo "  ! $1"
    remarks=$((remarks + 1))
}
broken() {
    echo "  ✗ $1"
    echo "$2" >&2
    exit 1
}
the_end() {
    case $remarks in
        0) echo "$1." ;;
        1) echo "$1, with 1 remark." ;;
        *) echo "$1, with $remarks remarks." ;;
    esac
}
running() { launchctl print "gui/$(id -u)/$1" > /dev/null 2>&1; }

# Writes what launchd should do and starts it. $1: name, $2: arguments, $3: when,
# $4: what it is good for.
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
        launchctl bootstrap "gui/$(id -u)" "$AGENTS/$1.plist" || true
    }
    running "$1" || broken "$4" "macOS does not start $1. Is it switched off in System Settings, General, Login Items?"
}

# That it was not running is no error.
stop() {
    launchctl bootout "gui/$(id -u)/$1" 2> /dev/null || true
}

install() {
    [ "$(uname)" = Darwin ] || fail "Only for macOS. Elsewhere see docs/claude.md on GitHub."
    echo "Installing"
    command -v jq > /dev/null || broken "jq" "jq is not installed. It is part of macOS 15 and later, or: brew install jq"
    command -v claude > /dev/null || broken "Claude Code" "The claude command is not installed: https://code.claude.com"
    ok "Claude Code $(claude --version < /dev/null | cut -d' ' -f1)"
    mkdir -p "$DIR" "$AGENTS"
    chmod 700 "$DIR"
    if ! problem=$(read_limits 2>&1); then broken "Limits of your plan" "$problem"; fi
    ok "$(jq -r '"Limits of your plan: 5 hours \(.session.percent)%, week \(.week.percent)%"' "$DIR/limits.json")"
    # Without an address it stays as it was. Before 0.12.0 it was only in here.
    to=$url
    [ -n "$to" ] || { { read_home || read_home "$DIR/home.new"; } && to=$url; } ||
        to=$(sed -n 's/.*<string>background<\/string><string>\(http[^<]*\)<.*/\1/p' "$AGENTS/$REFRESH.plist" 2> /dev/null) || to=
    if [ -n "$to" ]; then
        read_connection
        url=$to
        join
    fi
    [ "$0" -ef "$DIR/claude_usage.sh" ] || cp "$0" "$DIR/claude_usage.sh"
    ok "This script copied to $DIR"
    rm -f "${DIR:?}/sent"
    what="New limits every 15 minutes"
    agent "$REFRESH" "<string>background</string>" \
        "<key>RunAtLoad</key><true/><key>StartInterval</key><integer>900</integer><key>ProcessType</key><string>Background</string>" "$what"
    ok "$what: running"
    what="Watching whether Claude waits for you"
    if (cd / && claude agents --json < /dev/null 2> /dev/null) | jq -e 'type == "array"' > /dev/null 2>&1; then
        agent "$WATCH" "<string>watch</string>" \
            "<key>RunAtLoad</key><true/><key>KeepAlive</key><true/><key>ProcessType</key><string>Background</string>" "$what"
        ok "$what: running"
    else
        remark "$what: this Claude Code is too old. Run: claude update, then install again"
    fi
    if [ -n "$to" ]; then
        close_port
        first_message
        the_end "Done"
        echo "On the board, choose Home Assistant under Claude in the settings."
        return
    fi
    what="Answers for the board at port $PORT"
    agent "$SERVE" "<string>serve</string>" \
        "<key>inetdCompatibility</key><dict><key>Wait</key><false/></dict>
    <key>Sockets</key><dict><key>Listeners</key><dict>
        <key>SockServiceName</key><string>$PORT</string><key>SockType</key><string>stream</string>
        <key>Bonjour</key><array><string>desk-organizer</string></array>
    </dict></dict>" "$what"
    # It does not know us, so it has to refuse.
    answer=$(curl -s -o /dev/null -w '%{http_code}' --max-time 10 --retry 3 --retry-connrefused "http://127.0.0.1:$PORT/" 2> /dev/null) || answer=
    [ "$answer" = 403 ] ||
        broken "$what" "Nothing came back. Does another program use the port? See: lsof -nP -iTCP:$PORT"
    ok "$what: tested"
    count_boards
    if [ "$boards" -gt 0 ]; then
        ok "Paired boards: $boards, as before"
    else
        address=$(ipconfig getifaddr en0 || ipconfig getifaddr en1 || true)
        echo "Only if the board does not find this computer, enter the address there: ${address:-$(scutil --get LocalHostName).local}"
        pair
    fi
    the_end "Done"
}

# With Home Assistant nobody has to reach this computer.
close_port() {
    was=
    if running "$SERVE" || [ -e "$AGENTS/$SERVE.plist" ]; then was=yes; fi
    remove_agent "$SERVE" "Port $PORT for the board"
    for file in boards pairing outdated asked; do rm -f "${DIR:?}/${file:?}"; done
    [ -n "$was" ] || return 0
    if curl -q -s -o /dev/null --max-time 5 "http://127.0.0.1:$PORT/"; then remark "Something still answers at port $PORT. See: lsof -nP -iTCP:$PORT"; fi
    echo "    If your router lets the board reach this computer, remove that rule."
}

# macOS may keep programs in the background from the local network without a word.
first_message() {
    what="First message to Home Assistant from the background"
    seconds=0
    while [ ! -e "$DIR/sent" ] && [ $seconds -lt 60 ]; do
        sleep 1
        seconds=$((seconds + 1))
    done
    if [ -e "$DIR/sent" ]; then ok "$what: arrived"
    else remark "$what: did not arrive. See $DIR/last.log, and Privacy & Security, Local Network in System Settings"; fi
}

count_boards() {
    boards=0
    while IFS= read -r one; do [ -z "$one" ] || boards=$((boards + 1)); done 2> /dev/null < "$DIR/boards" || true
}

# Waits for a board to introduce itself. serve() lets it in.
pair() {
    ! read_home || fail "This computer sends to Home Assistant, so no board can ask it. To change that: uninstall, then install without an address"
    mkdir -p "$DIR"
    chmod 700 "$DIR"
    count_boards
    before=$boards
    known_came=
    rm -f "${DIR:?}/outdated"
    (umask 077 && echo $(($(date +%s) + 1800)) > "$DIR/pairing")
    echo "Waiting for the board, for half an hour at most"
    echo "  On the board: choose Claude and this computer in the settings and save."
    echo "  Is that done already? Then choose \"Get new data now\" in its menu."
    while door_open; do
        if [ -e "$DIR/outdated" ]; then
            rm -f "${DIR:?}/outdated"
            remark "A board has asked that is older than 0.10.0. Update it first, this goes on waiting"
        fi
        if [ -z "$known_came" ] && [ "$DIR/asked" -nt "$DIR/pairing" ] && door_open; then
            known_came=yes
            none "A board that is paired already has asked, and got its answer. Was it this one? Then press Ctrl-C"
        fi
        sleep 1
    done
    count_boards
    rm -f "${DIR:?}/pairing"
    if [ "$boards" -le "$before" ]; then
        remark "No board came. When it is ready, run: sh \"$DIR/claude_usage.sh\" pair"
        return
    fi
    ok "Board paired. Others get no answer"
}

unpair() {
    count_boards
    rm -f "${DIR:?}/boards" "${DIR:?}/pairing"
    if [ "$boards" -eq 0 ]; then none "Boards: there were none"; else ok "Boards: forgot $boards"; fi
}

# $1: name, $2: what it was good for
remove_agent() {
    if ! running "$1" && [ ! -e "$AGENTS/$1.plist" ]; then
        none "$2: was not there"
        return
    fi
    stop "$1"
    rm -f "${AGENTS:?}/${1:?}.plist"
    tries=0
    while running "$1" && [ $tries -lt 5 ]; do sleep 1; tries=$((tries + 1)); done      # it takes a moment
    if running "$1"; then remark "$2: removed, but it stops only when you log out"; else ok "$2: stopped and removed"; fi
}

uninstall() {
    echo "Removing"
    at_home=
    if read_home || read_home "$DIR/home.new"; then at_home=yes; fi
    if [ "$(uname)" = Darwin ]; then
        remove_agent "$REFRESH" "New limits every 15 minutes"
        remove_agent "$WATCH" "Watching whether Claude waits for you"
        remove_agent "$SERVE" "Answers for the board at port $PORT"
    fi
    if [ -d "$DIR" ]; then
        for file in claude_usage.sh last.log limits.json limits.new sessions.json sessions.new news.json news.new asked boards pairing outdated home home.new sent \
            "for Home Assistant/desk_organizer_claude.yaml" "for Home Assistant/desk_organizer.yaml"; do
            rm -f "${DIR:?}/${file:?}"
        done
        rm -f "${DIR:?}"/message.*
        rmdir "$FILES" 2> /dev/null || true
        if rmdir "$DIR" 2> /dev/null; then ok "The script, its numbers and its log: removed"
        else remark "The script, its numbers and its log: removed. Other files are still in $DIR"; fi
    else
        none "The script, its numbers and its log: were not there"
    fi
    ok "Settings of Claude Code: never changed"
    [ -z "$at_home" ] || remark "In Home Assistant delete packages/desk_organizer_claude.yaml and reload \"Template entities\""
    the_end "Done"
    echo "On the board, switch off Claude in the settings."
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
    install) install ;;
    connect) connect ;;
    refresh)
        [ -z "$url" ] || fail "Without the address. Connect once: claude_usage.sh connect $url"
        refresh ;;
    background) refresh > "$DIR/last.log" 2>&1 ;;
    serve) serve ;;
    watch) watch ;;
    pair) pair; the_end "Done" ;;
    unpair) unpair ;;
    uninstall) uninstall ;;
    *) sed -n '2,25s/^# \{0,1\}//p' "$0" ;;
esac
