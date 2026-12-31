#!/bin/sh
# The health check: asks the server what a browser asks. A server that has not answered
# three times running is hung: it is ended, and Docker starts the container again.
#   health.sh [port]     (default: OPENBC_GAME_PORT)
folder=${OPENBC_LOG_FOLDER:-/var/log/openbc}
count=${OPENBC_RUN_FOLDER:-/run/openbc}/unanswered      # in memory: a new start, a new count
if "${OPENBC_PROBE:-/opt/openbc/openbc-probe}" "${1:-$OPENBC_GAME_PORT}" >/dev/null; then
    rm -f "$count"
    exit 0
fi
n=$(($(cat "$count" 2>/dev/null || echo 0) + 1))
echo "$n" > "$count"
[ "$n" -ge 3 ] || exit 1
echo "$(date -u +%FT%TZ) hung" >> "$folder/restarts.txt"
for p in /proc/[0-9]*; do
    [ "$(cat "$p/comm" 2>/dev/null)" = openbc-server ] && kill -KILL "${p#/proc/}"
done
exit 1
