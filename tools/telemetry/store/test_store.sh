#!/bin/sh
# Tries cap.sh and the guards on a second store beside the real one, and takes it away.
# Run on the store's machine, from a folder holding setup.sh, cap.sh, server.xml, schema.sql.
set -eu
# From a copy of its own: setup.sh writes the configuration a store's container reads.
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
cp "$here/setup.sh" "$here/cap.sh" "$here/server.xml" "$here/schema.sql" "$work/"
chmod 755 "$work"
cd "$work"
export NAME=openbc-clickhouse-test PORT=18124 MANIFEST_MIN=0
fails=0
trap 'sh setup.sh remove >/dev/null 2>&1 || true; rm -rf "$work"' EXIT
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
    ask "INSERT INTO openbc.events (ts, run, source, event, proc, seq, n)
         SELECT now64(6) - INTERVAL $1 DAY, '$2', 'server',
                ['tick', 'ship.state', 'hit', 'kill'][number % 4 + 1], 7, number + 1,
                map('took_us', toFloat64(rand()), 'x', toFloat64(rand()))
         FROM numbers(40000)"
}
fill 10 old; fill 10 evidence; fill 3 recent; fill 0 today
ask "INSERT INTO openbc.keep (run, why) VALUES ('evidence', 'test')"

# A batch as the server sends it, and again, as when the answer was lost.
send() {
    printf '%s\n' '{"ts":"2026-01-01 00:00:00.000001","proc":99,"run":"twice","source":"server","event":"producer.start","seq":1}' \
        '{"ts":"2026-01-01 00:00:00.000002","proc":99,"run":"twice","source":"server","event":"tick","seq":2,"n":{"took_us":5}}' |
    { { printf 'X-ClickHouse-User: writer\nX-ClickHouse-Key: '; cat secrets/writer; echo; } > head.tmp
      curl -sS --fail-with-body -H @head.tmp --data-binary @- "http://127.0.0.1:$PORT/?query=INSERT%20INTO%20openbc.events%20FORMAT%20JSONEachRow&input_format_skip_unknown_fields=1&async_insert=1&wait_for_async_insert=1&async_insert_deduplicate=1&deduplicate_blocks_in_dependent_materialized_views=1&insert_deduplication_token=99-1"
      rm head.tmp; }
}
send; send
check "a batch sent twice is stored once" 2 "SELECT count() FROM openbc.events WHERE run = 'twice'"
check "and summed once by minute" 1 "SELECT sum(ticks) FROM openbc.tick_minute WHERE run = 'twice'"
# Growing by 100 an hour towards a ceiling of 1000, at 200: eight hours left.
ask "TRUNCATE TABLE openbc.store_health"
ask "INSERT INTO openbc.store_health (ts, room_bytes, ours_bytes, cap_bytes, stopped)
     VALUES (now() - 3600, 100000, 100, 1000, 0), (now(), 100000, 200, 1000, 0)"
check "the hours until the ceiling are told" 8 "SELECT round(hours_left) FROM openbc.store_forecast"
ask "TRUNCATE TABLE openbc.store_health"
check "and by event" 2 "SELECT sum(rows) FROM openbc.event_minute WHERE run = 'twice'"
check "and for its producer" 2 "SELECT sum(rows) FROM openbc.producer_minute WHERE run = 'twice'"
ask "ALTER TABLE openbc.events DELETE WHERE run = 'twice' SETTINGS mutations_sync = 1"
for t in tick_minute event_minute producer_minute producers; do ask "DELETE FROM openbc.$t WHERE run = 'twice'"; done

# One that died: it last said 10 rows told, and 2 arrived.
ask "INSERT INTO openbc.events (ts, run, source, event, proc, seq, n) VALUES
     (now64(6) - INTERVAL 1 HOUR, 'died', 'server', 'producer.start', 5, 1, map()),
     (now64(6) - INTERVAL 1 HOUR, 'died', 'server', 'telemetry.heartbeat', 5, 0, map('told', 10))"
ask "INSERT INTO openbc.events (ts, run, source, event, proc, seq) VALUES
     (now64(6) - INTERVAL 1 HOUR, 'died', 'server', 'log', 5, 2)"
check "a lost tail of one gone silent is counted" 8 "SELECT rows_missing FROM openbc.producer_health WHERE run = 'died'"
ask "ALTER TABLE openbc.events DELETE WHERE run = 'died' SETTINGS mutations_sync = 1"
for t in tick_minute event_minute producer_minute producers; do ask "DELETE FROM openbc.$t WHERE run = 'died'"; done

# A modded flight is told apart, and left out of what is compared.
ask "INSERT INTO openbc.events (ts, run, source, event, proc, seq, s) VALUES
     (now64(6), 'modded', 'server', 'producer.start', 6, 1, map('mod', 'A Mod 1.0')),
     (now64(6), 'modded', 'alpha', 'producer.start', 8, 1, map())"
check "a modded flight says its mod" "A Mod 1.0" "SELECT mod FROM openbc.modded WHERE run = 'modded'"
check "and is left out whole" 0 "SELECT count() FROM openbc.unmodded_events WHERE run = 'modded'"
check "also of the sums" 0 "SELECT count() FROM openbc.unmodded_event_minute WHERE run = 'modded'"
check "a stock flight stays" 40000 "SELECT count() FROM openbc.unmodded_events WHERE run = 'recent'"
ask "INSERT INTO openbc.doubled (run, why) VALUES ('recent', 'a test')"
check "a run held twice is left out of raw sums" 0 "SELECT count() FROM openbc.unmodded_events WHERE run = 'recent'"
check "and its rows are all still there" 40000 "SELECT count() FROM openbc.events WHERE run = 'recent'"
ask "DELETE FROM openbc.doubled WHERE run = 'recent'"
ask "ALTER TABLE openbc.events DELETE WHERE run = 'modded' SETTINGS mutations_sync = 1"
for t in tick_minute event_minute producer_minute producers; do ask "DELETE FROM openbc.$t WHERE run = 'modded'"; done

sh cap.sh keep by-hand "a test"
check "a flight can be kept by hand" 1 "SELECT count() FROM openbc.keep WHERE run = 'by-hand'"

sh cap.sh
check "old detail is gone" 0 "SELECT count() FROM openbc.events WHERE run = 'old' AND event IN ('tick', 'ship.state')"
check "old events stay" 20000 "SELECT count() FROM openbc.events WHERE run = 'old'"
check "a kept flight stays whole" 40000 "SELECT count() FROM openbc.events WHERE run = 'evidence'"
check "recent detail stays" 40000 "SELECT count() FROM openbc.events WHERE run = 'recent'"
check "ticks are not counted twice" 40000 "SELECT sum(ticks) FROM openbc.tick_minute"
check "minute sums stay" 40000 "SELECT sum(rows) FROM openbc.event_minute WHERE run = 'old'"
check "a kept flight's manifest is met" 4 "SELECT countIf(complete) FROM openbc.kept_check WHERE run = 'evidence'"
check "a producer's gaps are counted" 0 "SELECT rows_missing FROM openbc.producer_health WHERE run = 'recent'"
check "health is told" 0 "SELECT stopped FROM openbc.store_health ORDER BY ts DESC LIMIT 1"

# One byte too much: the oldest detail left goes (that of 'recent'), nothing else.
most=$(ask "SELECT sum(bytes_on_disk) - 1 FROM system.parts WHERE database = 'openbc' AND active")
CAP_BYTES=$most sh cap.sh
check "at the ceiling the oldest detail goes" 20000 "SELECT count() FROM openbc.events WHERE run = 'recent'"
check "today's is left" 40000 "SELECT count() FROM openbc.events WHERE run = 'today'"
CAP_BYTES=1 sh cap.sh >/dev/null
check "a hard ceiling leaves only what is kept" 0 "SELECT count() FROM openbc.events WHERE tier < 2"
check "and says it can drop no more" 1 "SELECT over_cap FROM openbc.store_health ORDER BY ts DESC, over_cap DESC LIMIT 1"
check "nothing is left in the dropping table" 0 "SELECT count() FROM openbc.dropping"
# As a run cut short between saving and emptying leaves it: the saved rows still there.
ask "INSERT INTO openbc.dropping SELECT * REPLACE (toUInt8(tier - 2) AS tier) FROM (
         SELECT * FROM openbc.events WHERE tier >= 2)"
saved=$(ask "SELECT count() FROM openbc.events WHERE tier >= 2")
sh cap.sh >/dev/null
check "a cut-short run saves nothing twice" "$saved" "SELECT count() FROM openbc.events WHERE tier >= 2"
# One recording loaded under two names, both kept: the second is not taken for the first.
ask "INSERT INTO openbc.keep (run, why) VALUES ('twin-a', 'test'), ('twin-b', 'test')"
for twin in twin-a twin-b; do
    ask "INSERT INTO openbc.events (ts, run, source, event, proc, seq)
         SELECT toStartOfDay(now64(6) - INTERVAL 21 DAY) + number, '$twin', 'server', 'tick', 77, number + 1
         FROM numbers(100)"
    sh cap.sh >/dev/null
done
check "both are kept" "100	100" "SELECT countIf(run = 'twin-a'), countIf(run = 'twin-b') FROM openbc.events WHERE tier = 3"
ask "ALTER TABLE openbc.events DELETE WHERE run IN ('twin-a', 'twin-b') SETTINGS mutations_sync = 1"
for t in keep manifest kept_seen; do ask "DELETE FROM openbc.$t WHERE run IN ('twin-a', 'twin-b')"; done

# The writer of the rescue refused, as a full disk refuses it.
ask "INSERT INTO openbc.keep (run, why) VALUES ('full', 'test')"
fill 20 full; fill 19 nobody
cp cap.sh cap.whole
sed 's/INSERT INTO openbc.events SELECT/INSERT INTO openbc.no_room SELECT/' cap.whole > cap.sh
sh cap.sh >/dev/null 2>&1
cp cap.whole cap.sh
check "what cannot be saved stays" 40000 "SELECT count() FROM openbc.events WHERE run = 'full'"
check "and a day with nothing kept still goes" 20000 "SELECT count() FROM openbc.events WHERE run = 'nobody'"
check "with nothing left in between" 0 "SELECT count() FROM openbc.dropping"
ask "ALTER TABLE openbc.events DELETE WHERE run IN ('full', 'nobody') SETTINGS mutations_sync = 1"
for t in keep manifest kept_seen; do ask "DELETE FROM openbc.$t WHERE run = 'full'"; done
check "kept detail is never dropped" 20000 "SELECT count() FROM openbc.events WHERE tier = 3"
check "nor a kept flight's kills and hits" 20000 "SELECT count() FROM openbc.events WHERE tier = 2"
check "a kept flight is still whole" "4	4" "SELECT countIf(complete), count() FROM openbc.kept_check WHERE run = 'evidence'"
# A kept flight of its own that loses rows.
ask "INSERT INTO openbc.keep (run, why) VALUES ('lost', 'test')"
fill 0 lost
sh cap.sh >/dev/null
check "another kept flight is whole" "4	4" "SELECT countIf(complete), count() FROM openbc.kept_check WHERE run = 'lost'"
ask "ALTER TABLE openbc.events DELETE WHERE run = 'lost' AND event = 'hit' AND seq < 100 SETTINGS mutations_sync = 1"
sh cap.sh >/dev/null
sh cap.sh >/dev/null
check "a kept flight that lost rows is told" "3	4" "SELECT countIf(complete), count() FROM openbc.kept_check WHERE run = 'lost'"
ask "ALTER TABLE openbc.events DELETE WHERE run = 'lost' AND event = 'kill' SETTINGS mutations_sync = 1"
sh cap.sh >/dev/null
check "also when all of a kind are gone" "2	4" "SELECT countIf(complete), count() FROM openbc.kept_check WHERE run = 'lost'"
ask "ALTER TABLE openbc.events DELETE WHERE run = 'lost' SETTINGS mutations_sync = 1"
for t in keep manifest kept_seen; do ask "DELETE FROM openbc.$t WHERE run = 'lost'"; done

# A flight's file handed in from the machine that flew it (store.py, beside this or above).
loader=$here/store.py
[ -f "$loader" ] || loader=$here/../store.py
if [ -f "$loader" ]; then
    seq 1 300000 | awk '{printf "{\"ts\":\"%s 00:00:01.%06d\",\"proc\":5,\"run\":\"handed/try1\",\"source\":\"server\",\"event\":\"tick\",\"seq\":%d}\n", day, $1, $1}' day="$(date -u +%F)" > rows.jsonl
    head -n 100000 rows.jsonl | zstd -q -o half.jsonl.zst
    zstd -q rows.jsonl -o whole.jsonl.zst
    printf '{"url":"http://127.0.0.1:%s","user":"writer","password":"%s"}' "$PORT" "$(cat secrets/writer)" > writer.json
    hand() {
        python3 -c 'import sys, importlib.util as u
s = u.spec_from_file_location("store", sys.argv[1]); m = u.module_from_spec(s); s.loader.exec_module(m)
m.SLICE = 70000     # several parts, as a run of hundreds of millions of rows has
who, files = m.config("writer.json"), [sys.argv[2]]
n = m.lines_in(who, files); print(n, m.hand_in(who, files, "handed/try1", n))' "$loader" "$1"
    }
    got=$(hand half.jsonl.zst); check "a file handed in is all there" "100000 100000" "SELECT '$got'"
    got=$(hand whole.jsonl.zst); check "one cut off is made whole" "300000 300000" "SELECT '$got'"
    hand whole.jsonl.zst >/dev/null
    check "and none twice" 300000 "SELECT count() FROM openbc.events WHERE run = 'handed/try1'"
    ask "ALTER TABLE openbc.events DELETE WHERE run = 'handed/try1' SETTINGS mutations_sync = 1"
    rm rows.jsonl half.jsonl.zst whole.jsonl.zst writer.json
fi

# The check is stored but its note in the manifest is not: what was wanted is still wanted.
ask "INSERT INTO openbc.keep (run, why) VALUES ('unnoted', 'test')"
fill 0 unnoted
sh cap.sh >/dev/null
ask "DELETE FROM openbc.manifest WHERE run = 'unnoted'"
ask "ALTER TABLE openbc.events DELETE WHERE run = 'unnoted' AND event = 'kill' SETTINGS mutations_sync = 1"
sh cap.sh >/dev/null
check "a check whose note failed is remembered" "3	4" "SELECT countIf(complete), count() FROM openbc.kept_check WHERE run = 'unnoted'"
ask "ALTER TABLE openbc.events DELETE WHERE run = 'unnoted' SETTINGS mutations_sync = 1"
for t in keep manifest kept_seen; do ask "DELETE FROM openbc.$t WHERE run = 'unnoted'"; done

ask "INSERT INTO openbc.manifest (run, proc, source, event, rows, first_seq, last_seq)
     VALUES ('unseen', 1, 'server', 'tick', 10, 1, 10)"
check "a kept flight not yet counted is listed" "1	1	0" "SELECT count(), countIf(complete IS NULL), max(toUnixTimestamp(checked)) FROM openbc.kept_check WHERE run = 'unseen'"
ask "DELETE FROM openbc.manifest WHERE run = 'unseen'"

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
