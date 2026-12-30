#!/bin/sh
# Puts the servers on another image, built before with build.sh.
#   sh update.sh <tag>            players are told, and each server moves when its round ends
#                                 or nobody is on it
#   sh update.sh <tag> --anyway   all at once, after a last word to those playing
# Undone with: sh rollback.sh
# Telling players needs remote administration (secrets/<service>/rcon.secret, see README.md), python3
# and rcon.py here. Without it an update is refused while people are playing.
# OPENBC_SERVERS in .env names those that are to run ("dm tdm uvn def"); the others are left
# alone.
# Settings: OPENBC_WAIT_MINUTES (25) for a round to end, OPENBC_POLL_SECONDS (5),
# OPENBC_LAST_WORD_SECONDS (10).
set -eu
cd "$(dirname "$0")"
[ $# -ge 1 ] || { echo "usage: update.sh <tag> [--anyway]" >&2; exit 2; }
new=$1
anyway=${2:-}
docker image inspect "openbc-server:$new" >/dev/null 2>&1 || { echo "no image openbc-server:$new: docker load or sh build.sh" >&2; exit 1; }
[ -f .env ] || : > .env
old=$(sed -n 's/^OPENBC_TAG=//p' .env)
rcon_py=rcon.py
[ -f "$rcon_py" ] || rcon_py=../../tools/rcon.py

setting() { v=$(sed -n "s/^$1=//p" .env); echo "${v:-$2}"; }
upper() { echo "$1" | tr a-z A-Z; }
game_port() {
    case $1 in dm) setting OPENBC_PORT_DM 22101 ;; tdm) setting OPENBC_PORT_TDM 22102 ;;
               uvn) setting OPENBC_PORT_UVN 22103 ;; def) setting OPENBC_PORT_DEF 22104 ;; esac
}
rcon_port() {
    case $1 in dm) setting OPENBC_RCON_PORT_DM 22211 ;; tdm) setting OPENBC_RCON_PORT_TDM 22212 ;;
               uvn) setting OPENBC_RCON_PORT_UVN 22213 ;; def) setting OPENBC_RCON_PORT_DEF 22214 ;; esac
}
# rcon <service> <command words>: the answer; fails where there is no remote administration.
rcon() {
    name=$1
    shift
    secret=$(docker compose exec -T "$name" cat /run/openbc-secret/rcon.secret 2>/dev/null) || return 1
    [ -n "$secret" ] || return 1
    OPENBC_RCON_SECRET=$secret python3 "$rcon_py" --port "$(rcon_port "$name")" "$@" 2>/dev/null
}
running_on() {      # the image a service runs, nothing if it does not run
    id=$(docker compose ps -q "$1" 2>/dev/null) || return 0
    [ -z "$id" ] || docker inspect -f '{{if .State.Running}}{{.Config.Image}}{{end}}' "$id"
}
people_on() {       # a number, or ? when the server does not answer
    if said=$(rcon "$1" players); then
        printf '%s\n' "$said" | grep -c '^player ' || true
    else
        docker compose exec -T "$1" /opt/openbc/openbc-probe "$(game_port "$1")" 2>/dev/null || echo '?'
    fi
}
move() { OPENBC_TAG=$new docker compose up -d "$1"; }
remember() {
    { grep -v '^OPENBC_TAG' .env || true
      echo "OPENBC_TAG=$new"
      if [ -n "$old" ] && [ "$old" != "$new" ]; then echo "OPENBC_TAG_BEFORE=$old"
      else grep '^OPENBC_TAG_BEFORE=' .env || true; fi
    } > .env.new
    mv .env.new .env
}

servers=$(setting OPENBC_SERVERS "dm tdm uvn def")
servers=${servers#\"}
servers=${servers%\"}

pending=
for s in $servers; do
    [ "$(running_on $s)" = "openbc-server:$new" ] || pending="$pending $s"
done
[ -n "$pending" ] || { remember; echo "all servers are on $new"; exit 0; }

# Before anything is changed: whoever is playing can be told, or nothing happens.
told=
for s in $pending; do
    [ -n "$(running_on $s)" ] || continue
    [ "$(people_on $s)" != 0 ] || continue
    if [ "$anyway" = --anyway ]; then
        rcon $s say "This server restarts for an update in a moment. It is back in about a minute." >/dev/null && told="$told $s" || true
    else
        rcon $s say "This server restarts for an update when this round ends. It is back in about a minute." >/dev/null ||
            { echo "not updated: people on $s (or it does not answer), and they cannot be told. --anyway updates all the same" >&2; exit 1; }
        told="$told $s"
    fi
done
remember

if [ "$anyway" = --anyway ]; then
    [ -z "$told" ] || sleep "${OPENBC_LAST_WORD_SECONDS:-10}"
    for s in $pending; do move $s; done
    exit 0
fi

poll=${OPENBC_POLL_SECONDS:-5}
waited=0
limit=$((${OPENBC_WAIT_MINUTES:-25} * 60))
while :; do
    left=
    for s in $pending; do
        if [ -z "$(running_on $s)" ] || [ "$(people_on $s)" = 0 ]; then
            move $s
        elif said=$(rcon $s status) && printf '%s\n' "$said" | grep -q '^round ended'; then
            move $s
        else
            left="$left $s"
            # for those who came in since, every two minutes
            [ $((waited % 120)) -ge "$poll" ] || [ $waited = 0 ] ||
                rcon $s say "This server restarts for an update when this round ends. It is back in about a minute." >/dev/null || true
        fi
    done
    pending=$left
    [ -n "$pending" ] || break
    [ $waited -lt $limit ] || { echo "not updated, the round did not end:$pending. Run again, or with --anyway" >&2; exit 1; }
    sleep "$poll"
    waited=$((waited + poll))
done
echo "all servers are on $new"
