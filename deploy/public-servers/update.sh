#!/bin/sh
# Puts the servers on another image, built before with build.sh.
#   sh update.sh <tag>            refused while people are playing: there is no way yet to tell them
#   sh update.sh <tag> --anyway   though people are playing
# Undone with: sh rollback.sh
set -eu
cd "$(dirname "$0")"
[ $# -ge 1 ] || { echo "usage: update.sh <tag> [--anyway]" >&2; exit 2; }
new=$1
docker image inspect "openbc-server:$new" >/dev/null 2>&1 || { echo "no image openbc-server:$new: sh build.sh <commit>" >&2; exit 1; }
old=$(sed -n 's/^OPENBC_TAG=//p' .env 2>/dev/null || true)
[ "$new" != "$old" ] || { echo "already on $new" >&2; exit 0; }
if [ -n "$old" ] && [ "${2:-}" != --anyway ]; then
    busy=
    for pair in dm:DM:22101 tdm:TDM:22102 uvn:UVN:22103 def:DEF:22104; do
        name=${pair%%:*} mode=${pair#*:}
        port=$(sed -n "s/^OPENBC_PORT_${mode%:*}=//p" .env)
        port=${port:-${pair##*:}}
        [ -n "$(docker compose ps -q "$name" 2>/dev/null)" ] || continue
        people=$(docker compose exec -T "$name" /opt/openbc/openbc-probe "$port" 2>/dev/null || echo "?")
        [ "$people" = 0 ] || busy="$busy $name:$people"
    done
    [ -z "$busy" ] || { echo "not updated, people in (or no answer):$busy" >&2; exit 1; }
fi
touch .env
{ grep -v '^OPENBC_TAG' .env || true; echo "OPENBC_TAG=$new"; [ -z "$old" ] || echo "OPENBC_TAG_BEFORE=$old"; } > .env.new
mv .env.new .env
docker compose up -d
