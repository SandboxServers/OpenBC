#!/bin/sh
# Puts the servers on another image, built before with build.sh.
#   sh update.sh <tag>            players are told, and each server moves when its round ends
#                                 or nobody is on it
#   sh update.sh <tag> --anyway   all at once, after a last word to those playing
# Undone with: sh rollback.sh
# Telling players needs remote administration (secrets/<service>/rcon.secret, see README.md).
# Without it an update is refused while people are playing.
# Every server of compose.yaml is moved, or those OPENBC_SERVERS names in .env.
# Settings: OPENBC_WAIT_MINUTES (25) for a round to end, OPENBC_POLL_SECONDS (5),
# OPENBC_LAST_WORD_SECONDS (10).
set -eu
cd "$(dirname "$0")"
[ $# -ge 1 ] || { echo "usage: update.sh <tag> [--anyway]" >&2; exit 2; }
new=$1
anyway=${2:-}
[ -f .env ] || : > .env
. ./common.sh
lock wait
# Read only now: another update may have run while this one waited.
old=$(sed -n 's/^OPENBC_TAG=//p' .env)
if [ "$new" = --before ]; then          # rollback.sh
    new=$(sed -n 's/^OPENBC_TAG_BEFORE=//p' .env)
    [ -n "$new" ] || { echo "nothing to go back to" >&2; exit 1; }
fi
docker image inspect "openbc-server:$new" >/dev/null 2>&1 || { echo "no image openbc-server:$new: docker load or sh build.sh" >&2; exit 1; }

move() { OPENBC_TAG=$new docker compose up -d "$1"; }
remember() {
    { grep -v '^OPENBC_TAG' .env || true
      echo "OPENBC_TAG=$new"
      if [ -n "$old" ] && [ "$old" != "$new" ]; then echo "OPENBC_TAG_BEFORE=$old"
      else grep '^OPENBC_TAG_BEFORE=' .env || true; fi
    } > .env.new
    mv .env.new .env
}

pending=
for s in $servers; do
    # One that an override of its own gives another image is not this update's to move.
    image=$(OPENBC_TAG=$new docker compose config --images $s 2>/dev/null) || image=
    [ -z "$image" ] || [ "$image" = "openbc-server:$new" ] ||
        { echo "$s is left alone: it is set to $image"; continue; }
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
        elif said=$(rcon $s status 2>/dev/null) && printf '%s\n' "$said" | grep -q '^round ended'; then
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
