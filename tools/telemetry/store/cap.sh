#!/bin/sh
# Keeps the store in bounds; setup.sh has cron run it every five minutes.
#  - The detail of every tick (tier 1) is kept DETAIL_DAYS days (7), except for the flights
#    in openbc.keep, whose detail is moved to tier 2 and stays.
#  - The store takes at most CAP_GB (300): the oldest detail goes first, then the oldest
#    events, then today's detail. Kept flights are never dropped here.
#  - It tells openbc.store_health how full things are.
set -eu
cd "$(dirname "$0")"
# One run at a time: they share the dropping table. "sh cap.sh keep RUN [why]" keeps a
# flight; it waits for a running cleanup, so that no day goes while it is being noted.
exec 9>cap.lock
if [ "${1:-}" = keep ]; then flock 9; else flock -n 9 || exit 0; fi
NAME=${NAME:-openbc-clickhouse}
CAP_BYTES=${CAP_BYTES:-$((${CAP_GB:-300} * 1000000000))}
DETAIL_DAYS=${DETAIL_DAYS:-7}
MANIFEST_MIN=${MANIFEST_MIN:-60}
ask() {
    { cat secrets/admin; echo; } | docker exec -i "$NAME" sh -c 'read -r CLICKHOUSE_PASSWORD;
        export CLICKHOUSE_PASSWORD; exec clickhouse-client --user admin --query "$1"' sh "$1"
}
now() { date -u +%FT%TZ; }
size() { ask "SELECT sum(bytes_on_disk) FROM system.parts WHERE database = 'openbc' AND active"; }
health() {   # $1: 1 if over the ceiling with nothing left to drop
    ask "INSERT INTO openbc.store_health
         SELECT now(), free_space, (SELECT sum(bytes_on_disk) FROM system.parts
                WHERE database = 'openbc' AND active), $CAP_BYTES, free_space < 1000000000, $1
         FROM system.disks WHERE name = 'default'" || echo "$(now) could not tell the health"
}
# The oldest day that has this tier, days before today unless $2 says otherwise.
oldest() {
    ask "SELECT min(toUInt32(extract(partition, '[0-9]{8}'))) AS d FROM system.parts
         WHERE database = 'openbc' AND table = 'events' AND active
           AND partition LIKE '%,$1)' AND partition_id NOT IN ($skip) HAVING d != 0 AND d ${2:-<} toYYYYMMDD(now())"
}
# Saves the kept flights' rows of what is in openbc.dropping, to tier + 2, and empties it.
# The rows are chosen inside, so that "tier" there is the column. Fails if the store has
# no room to save them; they stay where they are then.
rescue() {
    for t in 0 1; do
        ask "INSERT INTO openbc.events SELECT * REPLACE (toUInt8($t + 2) AS tier) FROM (
                 SELECT * FROM openbc.dropping
                 WHERE tier = $t AND run IN (SELECT run FROM openbc.keep)
                   AND (run, proc, seq, ts, event) NOT IN (   -- saved by a run that was cut short
                       SELECT run, proc, seq, ts, event FROM openbc.events
                       WHERE tier = $t + 2 AND (run, toDate(ts)) IN (
                           SELECT run, toDate(ts) FROM openbc.dropping)))" ||
            return 1
    done
    ask "TRUNCATE TABLE openbc.dropping"
}
# Drops one day of one tier. It is moved away first, in one step: what arrives meanwhile
# makes a new partition, and nothing is deleted that was not looked at. A day with nothing
# to keep needs no room to go. One whose kept rows cannot be saved is put back, and passed
# over until the next run, so that other days can still make room.
skip="''"
drop() {
    ask "ALTER TABLE openbc.events MOVE PARTITION ID '$1-$2' TO TABLE openbc.dropping"
    if [ "$(ask "SELECT count() FROM openbc.dropping
                  WHERE run IN (SELECT run FROM openbc.keep)")" = 0 ]; then
        ask "TRUNCATE TABLE openbc.dropping"
    elif ! rescue; then
        ask "ALTER TABLE openbc.dropping MOVE PARTITION ID '$1-$2' TO TABLE openbc.events"
        skip="$skip, '$1-$2'"
        echo "$(now) $3: no room to save the kept flights of tier $2 of $1, put back"
        return 0
    fi
    echo "$(now) $3: dropped tier $2 of $1"
}
# Counts each kept flight and notes what it held, while it is whole; a flight only ever gains
# rows. A row is its number in its program (a bit each, so hundreds of millions fit in memory);
# those with number 0 are told apart by their time.
manifest() {
    ask "INSERT INTO openbc.kept_seen
             (run, proc, source, event, rows_wanted, rows_here, first_seq, last_seq)
         SELECT run, proc, source, event, greatest(max(noted), max(found)), max(found),
                min(low), max(high)
         FROM (SELECT run, proc, source, event, toUInt64(0) AS noted,
                      groupBitmapIf(seq, seq > 0) + uniqExactIf(ts, seq = 0) AS found,
                      toUInt64(min(seq)) AS low, toUInt64(max(seq)) AS high
               FROM openbc.events
               WHERE run IN (SELECT run FROM openbc.keep)
               GROUP BY run, proc, source, event
               UNION ALL
               SELECT run, proc, source, event, max(rows), toUInt64(0), min(first_seq), max(last_seq)
               FROM openbc.manifest GROUP BY run, proc, source, event
               UNION ALL
               -- what an earlier check wanted, should its note in the manifest have failed
               SELECT run, proc, source, event, max(rows_wanted), toUInt64(0), min(first_seq),
                      max(last_seq)
               FROM openbc.kept_seen GROUP BY run, proc, source, event)
         GROUP BY run, proc, source, event
         SETTINGS max_threads = 2" &&
    ask "INSERT INTO openbc.manifest (run, proc, source, event, rows, first_seq, last_seq)
         SELECT run, proc, source, event, rows_here, first_seq, last_seq
         FROM openbc.kept_seen FINAL WHERE rows_here >= rows_wanted AND rows_here > 0" ||
        echo "$(now) could not check the kept flights"
}

if [ "${1:-}" = keep ]; then
    case "${2:-}${3:-}" in
        ''|*[!A-Za-z0-9._\ -]*) echo "usage: sh cap.sh keep RUN [why]" >&2; exit 2 ;;
    esac
    ask "INSERT INTO openbc.keep (run, why) VALUES ('$2', '${3:-by hand}')"
    exit 0
fi

# Nothing is dropped unless what is to be kept was noted: a failure here ends the run.
ask "INSERT INTO openbc.keep (run, why)
     SELECT run, result FROM openbc.flights WHERE result IN ('crash', 'difference')
       AND run NOT IN (SELECT run FROM openbc.keep)"
ask "INSERT INTO openbc.keep (run, why)
     SELECT DISTINCT arrayJoin(runs) AS run, concat('verdict ', verdict) FROM openbc.verdicts
     WHERE lower(verdict) NOT IN ('pass', 'same') AND run NOT IN (SELECT run FROM openbc.keep)"

# what a run that was cut short left there; without room for it nothing else is moved there
if [ "$(ask "SELECT count() FROM openbc.dropping")" != 0 ]; then
    rescue || { echo "$(now) no room to empty openbc.dropping"; health 1; exit 1; }
fi
# The count reads every kept row, minutes of work for billions of them: hourly is enough.
# It only takes note; what is kept is safe from dropping whether counted or not.
if [ -z "$(find manifest.stamp -mmin "-$MANIFEST_MIN" 2>/dev/null)" ]; then
    touch manifest.stamp
    manifest
fi
while :; do
    day=$(oldest 1)
    [ -n "$day" ] && [ "$day" -lt "$(date -u -d "-$DETAIL_DAYS days" +%Y%m%d)" ] || break
    drop "$day" 1 "older than $DETAIL_DAYS days"
done
over=0
while [ "$(size)" -gt "$CAP_BYTES" ]; do
    if day=$(oldest 1) && [ -n "$day" ]; then drop "$day" 1 "over the ceiling"
    elif day=$(oldest 0) && [ -n "$day" ]; then drop "$day" 0 "over the ceiling"
    elif day=$(oldest 1 '<=') && [ -n "$day" ]; then drop "$day" 1 "over the ceiling"
    elif day=$(oldest 0 '<=') && [ -n "$day" ]; then drop "$day" 0 "over the ceiling"
    else
        over=1
        echo "$(now) over the ceiling with only kept flights and sums left"
        break
    fi
done
health $over
