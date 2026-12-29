#!/bin/sh
# Tries cap.sh and the guards on a second store beside the real one, and takes it away.
# Run on the store's machine, from a folder holding setup.sh, cap.sh, server.xml, schema.sql.
set -eu
cd "$(dirname "$0")"
export NAME=openbc-clickhouse-test PORT=18124
fails=0
trap 'sh setup.sh remove >/dev/null 2>&1 || true' EXIT
sh setup.sh >/dev/null
ask() {
    { cat secrets/admin; echo; } | docker exec -i "$NAME" sh -c 'read -r CLICKHOUSE_PASSWORD;
        export CLICKHOUSE_PASSWORD; exec clickhouse-client --user admin --query "$1"' sh "$1"
}
check() {   # what, wanted, query
    got=$(ask "$3")
    if [ "$got" = "$2" ]; then echo "  ok   $1"; else echo "  FAIL $1: wanted $2, got $got"; fails=1; fi
}
fill() {    # days ago, run
    ask "INSERT INTO openbc.events (ts, run, source, event, seq, n)
         SELECT now64(6) - INTERVAL $1 DAY, '$2', 'server',
                ['tick', 'ship.state', 'hit', 'kill'][number % 4 + 1], number,
                map('took_us', toFloat64(rand()), 'x', toFloat64(rand()))
         FROM numbers(40000)"
}
fill 10 old; fill 10 evidence; fill 3 recent; fill 0 today
ask "INSERT INTO openbc.keep (run, why) VALUES ('evidence', 'test')"

sh cap.sh
check "old detail is gone" 0 "SELECT count() FROM openbc.events WHERE run = 'old' AND event IN ('tick', 'ship.state')"
check "old events stay" 20000 "SELECT count() FROM openbc.events WHERE run = 'old'"
check "a kept flight stays whole" 40000 "SELECT count() FROM openbc.events WHERE run = 'evidence'"
check "recent detail stays" 40000 "SELECT count() FROM openbc.events WHERE run = 'recent'"
check "ticks are not counted twice" 40000 "SELECT sum(ticks) FROM openbc.tick_minute"
check "minute sums stay" 40000 "SELECT sum(rows) FROM openbc.event_minute WHERE run = 'old'"
check "health is told" 0 "SELECT stopped FROM openbc.store_health ORDER BY ts DESC LIMIT 1"

# One byte too much: the oldest detail left goes (that of 'recent'), nothing else.
most=$(ask "SELECT sum(bytes_on_disk) - 1 FROM system.parts WHERE database = 'openbc' AND active")
CAP_BYTES=$most sh cap.sh
check "at the ceiling the oldest detail goes" 20000 "SELECT count() FROM openbc.events WHERE run = 'recent'"
check "today's is left" 40000 "SELECT count() FROM openbc.events WHERE run = 'today'"
CAP_BYTES=1 sh cap.sh >/dev/null
check "a hard ceiling takes all but what is kept" 20000 "SELECT count() FROM openbc.events WHERE tier != 2"
check "kept detail is never dropped" 20000 "SELECT count() FROM openbc.events WHERE tier = 2"

# A reserve of more than half the free disk is not yet a full disk.
free=$(ask "SELECT intDiv(free_space + keep_free_space, 1073741824) FROM system.disks WHERE name = 'default'")
KEEP_FREE_GB=$((free * 6 / 10)) sh setup.sh >/dev/null
check "no alarm while the reserve is not reached" 0 "SELECT stopped FROM openbc.store_now"

# A disk with too little left: nothing more is written, what is there can be read.
KEEP_FREE_GB=1000000 sh setup.sh >/dev/null
if fill 0 full 2>/dev/null; then echo "  FAIL a full disk still takes rows"; fails=1
else echo "  ok   a full disk takes no rows"; fi
check "and is still read" 20000 "SELECT count() FROM openbc.events WHERE tier = 2"
check "a full disk raises the alarm" 1 "SELECT stopped FROM openbc.store_now"
got=$({ cat secrets/reader; echo; } | docker exec -i "$NAME" sh -c 'read -r CLICKHOUSE_PASSWORD;
    export CLICKHOUSE_PASSWORD; exec clickhouse-client --user reader --query "SELECT stopped FROM openbc.store_now"')
if [ "$got" = 1 ]; then echo "  ok   which the reader can see"; else echo "  FAIL the reader sees $got"; fails=1; fi
[ "$fails" = 0 ] && echo "the store holds" || echo "the store does NOT hold"
exit $fails
