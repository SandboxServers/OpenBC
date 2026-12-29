#!/bin/sh
# Keeps the store in bounds; setup.sh has cron run it every five minutes.
#  - The detail of every tick (tier 1) is kept DETAIL_DAYS days (7), except for the flights
#    in openbc.keep, whose detail is moved to tier 2 and stays.
#  - The store takes at most CAP_GB (300): the oldest detail goes first, then the oldest
#    events, then today's detail. Kept flights are never dropped here.
#  - It tells openbc.store_health how full things are.
set -eu
cd "$(dirname "$0")"
# One run at a time: they share the dropping table.
exec 9>cap.lock
flock -n 9 || exit 0
NAME=${NAME:-openbc-clickhouse}
CAP_BYTES=${CAP_BYTES:-$((${CAP_GB:-300} * 1000000000))}
DETAIL_DAYS=${DETAIL_DAYS:-7}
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
           AND partition LIKE '%,$1)' HAVING d != 0 AND d ${2:-<} toYYYYMMDD(now())"
}
# Saves the kept flights' rows of what is in openbc.dropping, to tier + 2, and empties it.
# The rows are chosen inside, so that "tier" there is the column.
rescue() {
    for t in 0 1; do
        ask "INSERT INTO openbc.events SELECT * REPLACE (toUInt8($t + 2) AS tier) FROM (
                 SELECT * FROM openbc.dropping
                 WHERE tier = $t AND run IN (SELECT run FROM openbc.keep)
                   AND (proc, seq, ts, event) NOT IN (   -- saved by a run that was cut short
                       SELECT proc, seq, ts, event FROM openbc.events
                       WHERE tier = $t + 2 AND run IN (SELECT run FROM openbc.keep)))"
    done
    ask "TRUNCATE TABLE openbc.dropping"
}
# Drops one day of one tier. It is moved away first, in one step: what arrives meanwhile
# makes a new partition, and nothing is deleted that was not looked at.
drop() {
    ask "ALTER TABLE openbc.events MOVE PARTITION ID '$1-$2' TO TABLE openbc.dropping"
    rescue
    echo "$(now) $3: dropped tier $2 of $1"
}
# What each kept flight held, written while it is whole; a flight only ever gains rows.
manifest() {
    ask "INSERT INTO openbc.manifest (run, proc, source, event, rows, first_seq, last_seq)
         SELECT run, proc, source, event, uniqExact(seq, ts), min(seq), max(seq)
         FROM openbc.events
         WHERE run IN (SELECT run FROM openbc.keep)
         GROUP BY run, proc, source, event" || echo "$(now) could not write the manifest"
}

ask "INSERT INTO openbc.keep (run, why)
     SELECT run, result FROM openbc.flights WHERE result IN ('crash', 'difference')
       AND run NOT IN (SELECT run FROM openbc.keep)" || true
ask "INSERT INTO openbc.keep (run, why)
     SELECT DISTINCT arrayJoin(runs) AS run, concat('verdict ', verdict) FROM openbc.verdicts
     WHERE lower(verdict) NOT IN ('pass', 'same') AND run NOT IN (SELECT run FROM openbc.keep)" || true

rescue      # what a run that was cut short left there
manifest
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
