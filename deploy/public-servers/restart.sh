#!/bin/sh
# Restarts a server that has been up too long, one at a time. Run it from cron, every ten
# minutes:   sh restart.sh
# The game time a joining player is handed grows with the server's uptime while somebody is
# always on, and the original game counts it ever more coarsely after some days.
#   OPENBC_RESTART_AFTER_HOURS   (48)  from then on: as soon as no person is on it
#   OPENBC_RESTART_LATEST_HOURS  (120) from then on: at a round's end, with the players told
# Both can be set in .env. A run restarts one server at most, waits until it is healthy, and
# does nothing while another server is not, or while update.sh is at work.
# Telling players needs remote administration, as for update.sh: without it a server with
# people on it is left alone.
set -eu
cd "$(dirname "$0")"
[ -f .env ] || : > .env
. ./common.sh
lock try || exit 0

after=$(($(setting OPENBC_RESTART_AFTER_HOURS 48) * 3600))
latest=$(($(setting OPENBC_RESTART_LATEST_HOURS 120) * 3600))
poll=${OPENBC_POLL_SECONDS:-5}
WARNING="This server restarts when this round ends. It is back in about a minute."

health() {
    id=$(docker compose ps -q "$1" 2>/dev/null) || return 0
    [ -z "$id" ] || docker inspect -f '{{if .State.Running}}{{.State.Health.Status}}{{end}}' "$id"
}
up_seconds() {
    started=$(docker inspect -f '{{.State.StartedAt}}' "$(docker compose ps -q "$1")")
    echo $(($(date +%s) - $(date -d "$started" +%s)))
}
say_line() { echo "$(date -u +%Y-%m-%dT%H:%M:%SZ) restart.sh: $*"; }
restart() {                                 # <service> <why>
    say_line "$1 restarts: $2"
    docker compose restart -t 15 "$1" >/dev/null 2>&1
    waited=0
    while [ "$(health $1)" != healthy ]; do
        [ $waited -lt 180 ] || { say_line "$1 is not healthy after its restart" >&2; exit 1; }
        sleep "$poll"
        waited=$((waited + poll))
    done
    say_line "$1 is back"
    exit 0
}

for s in $servers; do
    [ "$(health $s)" = healthy ] || exit 0  # one is down, starting or sick: leave the rest be
done

# An empty one first: nobody is cut off by it.
overdue=
for s in $servers; do
    up=$(up_seconds $s)
    [ $up -ge $after ] || continue
    [ "$(people_on $s)" != 0 ] || restart $s "up $((up / 3600)) hours and nobody on it"
    [ $up -lt $latest ] || overdue="$overdue $s"
done

for s in $overdue; do
    rcon $s say "$WARNING" >/dev/null ||
        { say_line "$s is overdue, has people on it and they cannot be told: left alone"; continue; }
    say_line "$s is overdue and has people on it: waiting for the round's end"
    waited=0
    limit=$(($(setting OPENBC_WAIT_MINUTES 25) * 60))
    while [ $waited -lt $limit ]; do
        [ "$(people_on $s)" != 0 ] || restart $s "overdue, and the last person left"
        if said=$(rcon $s status 2>/dev/null) && printf '%s\n' "$said" | grep -q '^round ended'; then
            restart $s "overdue, at the round's end"
        fi
        sleep "$poll"
        waited=$((waited + poll))
        [ $((waited % 120)) -ge "$poll" ] || rcon $s say "$WARNING" >/dev/null || true
    done
    say_line "$s: the round did not end; tried again at the next run"
    exit 0
done
