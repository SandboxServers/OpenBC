-- The telemetry store. Ours and the original's are told in the same columns, so that one
-- query compares them. Safe to run again.
CREATE DATABASE IF NOT EXISTS openbc;

-- Everything that happened, one row each. `n` and `s` hold what belongs to one kind of
-- event only; docs/telemetry/events.md lists them.
CREATE TABLE IF NOT EXISTS openbc.events
(
    ts        DateTime64(6, 'UTC') CODEC(Delta, ZSTD(1)),
    run       String,                       -- the flight: its recording folder or job
    machine   LowCardinality(String),
    server    LowCardinality(String),       -- 'ours' or 'stock'
    scene     LowCardinality(String),
    build     LowCardinality(String),
    source    LowCardinality(String),       -- which program told it: 'server', 'bot', ...
    seq       UInt64 CODEC(Delta, ZSTD(1)), -- per source and run: a hole is a lost row
    tick      UInt64 CODEC(Delta, ZSTD(1)),
    game_time Float64 CODEC(ZSTD(1)),
    event     LowCardinality(String),
    slot      Int16 DEFAULT -1,
    other     Int16 DEFAULT -1,             -- the second player of a thing between two
    conn      UInt32,                       -- one connection, from its first packet to its last
    trace     UInt64,                       -- the cause: what one packet or one shot led to
    -- Identities. (proc, seq) is one event's id; parent is the seq, of the same proc, of the
    -- event this one's trace began with. ship and shot are numbers never used again within
    -- a proc (object numbers and projectile slots are); 0 = none. conn is a connection.
    proc      UInt64,                       -- the process instance; openbc.producers says which
    parent    UInt64,
    ship      UInt32,
    ship_other UInt32,
    shot      UInt32,
    n         Map(LowCardinality(String), Float64) CODEC(ZSTD(3)),
    s         Map(LowCardinality(String), String) CODEC(ZSTD(3)),
    -- How long it is kept (2 and 3: copies of 0 and 1 of a kept flight). 0: what happened (shots, hits, kills, joins, rounds, warnings),
    -- dropped only at the ceiling. 1: the detail of every tick and message, kept a few days.
    -- 2, 3: a flight in openbc.keep, never dropped by cap.sh.
    tier      UInt8 DEFAULT if(event IN ('ship.state', 'ship.systems', 'shot.state',
        'bot.ship', 'bot.view', 'bot.move', 'tick', 'msg.in', 'msg.out', 'msg.ack',
        'msg.queued', 'msg.queued.system', 'msg.queued.unreliable', 'net.packet.in',
        'net.packet.out', 'net.packet.handled', 'game.in', 'game.handled', 'tractor.hold')
        OR (event = 'log' AND n['level'] > 2), 1, 0)
)
ENGINE = MergeTree
PARTITION BY (toYYYYMMDD(ts), tier)     -- cap.sh drops whole partitions
ORDER BY (event, run, slot, ts);        -- one ship's states lie together and pack well

-- One row per process that told anything: what is the same for all its rows.
CREATE TABLE IF NOT EXISTS openbc.producers
(
    proc     UInt64,
    run      String,
    source   LowCardinality(String),
    server   LowCardinality(String),
    machine  LowCardinality(String),
    scene    LowCardinality(String),
    build    LowCardinality(String),
    started  DateTime64(6, 'UTC'),
    binary   String,                       -- a hash of the program's file
    tags     Map(LowCardinality(String), String)   -- campaign, pair, scene_revision, ...
)
ENGINE = ReplacingMergeTree
ORDER BY (run, proc);

CREATE MATERIALIZED VIEW IF NOT EXISTS openbc.producers_fill TO openbc.producers AS
SELECT proc, run, source, server, machine, scene, build, ts AS started, s['binary'] AS binary,
       mapFilter((k, v) -> k != 'binary', s) AS tags
FROM openbc.events
WHERE event = 'producer.start' AND tier < 2;

-- What each producer has sent, by minute: small, so that asking about its health does not go
-- through every event. Its rows are numbered from 1 without a gap; seq 0 is the sender's own.
CREATE TABLE IF NOT EXISTS openbc.producer_minute
(
    minute     DateTime('UTC'),
    run        String,
    source     LowCardinality(String),
    proc       UInt64,
    rows       SimpleAggregateFunction(sum, UInt64),
    max_seq    SimpleAggregateFunction(max, UInt64),
    first_ts   SimpleAggregateFunction(min, DateTime64(6, 'UTC')),
    last_ts    SimpleAggregateFunction(max, DateTime64(6, 'UTC')),
    ended      SimpleAggregateFunction(max, UInt8),
    told       SimpleAggregateFunction(max, Float64),     -- rows told, said at the end
    beat_told  SimpleAggregateFunction(max, Float64),     -- and at the last heartbeat
    lost       SimpleAggregateFunction(max, Float64),     -- as the producer counted, in all
    ring       SimpleAggregateFunction(max, Float64),     -- fullest share of its buffer
    delay_ms   SimpleAggregateFunction(max, Float64),     -- oldest event when sent
    rows_per_s SimpleAggregateFunction(max, Float64)
)
ENGINE = AggregatingMergeTree
PARTITION BY toYYYYMM(minute)
ORDER BY (run, proc, source, minute);

ALTER TABLE openbc.producer_minute
    ADD COLUMN IF NOT EXISTS beat_told SimpleAggregateFunction(max, Float64) AFTER told;
-- made anew each time, so that a change to it reaches a store that is running
DROP VIEW IF EXISTS openbc.producer_minute_fill;
CREATE MATERIALIZED VIEW openbc.producer_minute_fill TO openbc.producer_minute AS
SELECT toStartOfMinute(ts) AS minute, run, source, proc,
       countIf(seq > 0) AS rows,
       max(seq) AS max_seq,
       min(ts) AS first_ts,
       max(ts) AS last_ts,
       max(toUInt8(event = 'telemetry.end')) AS ended,
       maxIf(n['told'], event = 'telemetry.end') AS told,
       maxIf(n['told'], event = 'telemetry.heartbeat') AS beat_told,
       maxIf(n['lost'], event IN ('telemetry.heartbeat', 'telemetry.end')) AS lost,
       maxIf(n['ring_peak'] / n['ring_size'], event = 'telemetry.heartbeat') AS ring,
       maxIf(n['lag_ms'], event = 'telemetry.heartbeat') AS delay_ms,
       maxIf(n['sent_rows'] / n['seconds'],
             event = 'telemetry.heartbeat' AND n['seconds'] > 0) AS rows_per_s
FROM openbc.events
WHERE tier < 2
GROUP BY minute, run, source, proc;

-- Telemetry about telemetry. Each producer: is it there, what has arrived, what is missing.
-- "now" is the worst of the last minute heard from.
CREATE OR REPLACE VIEW openbc.producer_health DEFINER = admin SQL SECURITY DEFINER AS
SELECT run, source, proc,
       min(first_ts) AS first_ts, max(last_ts) AS last_ts,
       max(ended) = 1 AS ended,
       NOT ended AND last_ts > now() - INTERVAL 20 SECOND AS connected,
       NOT ended AND NOT connected AS silent,          -- started, never said goodbye
       sum(rows) AS rows_here,
       -- a lost tail: said at the end, or for one gone silent at its last heartbeat (a connected
       -- one still has rows on the way)
       greatest(toUInt64(max(max_seq)), toUInt64(max(told)),
                if(silent, toUInt64(max(beat_told)), 0)) AS rows_told,
       greatest(toInt64(rows_told) - toInt64(rows_here), 0) AS rows_missing,
       if(rows_told = 0, 1, least(rows_here / rows_told, 1)) AS reconstructable,
       max(lost) AS lost_at_producer,
       max(ring) AS ring_worst,
       argMax(ring, minute) AS ring_now,
       max(delay_ms) AS delay_worst_ms,
       argMax(delay_ms, minute) AS delay_now_ms,
       argMax(rows_per_s, minute) AS rows_per_s_in_all
FROM (SELECT run, source, proc, minute, min(first_ts) AS first_ts, max(last_ts) AS last_ts,
             max(ended) AS ended, max(told) AS told, max(beat_told) AS beat_told, sum(rows) AS rows, max(max_seq) AS max_seq, max(lost) AS lost,
             max(ring) AS ring, max(delay_ms) AS delay_ms, max(rows_per_s) AS rows_per_s
      FROM openbc.producer_minute GROUP BY run, source, proc, minute)
GROUP BY run, source, proc;

-- Rows sent here are only counted, by the store's answer, and kept nowhere (store.py).
CREATE TABLE IF NOT EXISTS openbc.counting (line String) ENGINE = Null;

-- Where the rows of a file that was loaded in part wait, to be told from those already
-- there. Emptied by time.
CREATE TABLE IF NOT EXISTS openbc.incoming AS openbc.events
ENGINE = MergeTree ORDER BY (run, proc, seq);
ALTER TABLE openbc.incoming ADD COLUMN IF NOT EXISTS arrived DateTime('UTC') DEFAULT now();
ALTER TABLE openbc.incoming MODIFY TTL arrived + INTERVAL 1 DAY;

-- A flight in openbc.keep is kept whole: every row of it, events and detail alike.
-- The manifest is what it held when it was kept; kept_check says whether it still does.
CREATE TABLE IF NOT EXISTS openbc.manifest
(
    run       String,
    proc      UInt64,
    source    LowCardinality(String),
    event     LowCardinality(String),
    rows      UInt64,
    first_seq UInt64,
    last_seq  UInt64,
    ts        DateTime('UTC') DEFAULT now()
)
ENGINE = ReplacingMergeTree(rows)       -- a flight only ever gains rows
ORDER BY (run, proc, event);

-- What cap.sh last found of each kept flight. Counting takes every row of it, too much to
-- do for every reader (300 million rows in one hour of 64 captains), so it is done there.
CREATE TABLE IF NOT EXISTS openbc.kept_seen
(
    run         String,
    proc        UInt64,
    source      LowCardinality(String),
    event       LowCardinality(String),
    rows_wanted UInt64,
    rows_here   UInt64,
    first_seq   UInt64,
    last_seq    UInt64,
    ts          DateTime('UTC') DEFAULT now()
)
ENGINE = ReplacingMergeTree(ts)
ORDER BY (run, proc, source, event);

-- A flight in the manifest that no check has counted yet, as on a store just brought up to
-- date, is listed too: neither whole nor damaged (NULL), checked at 0.
CREATE OR REPLACE VIEW openbc.kept_check DEFINER = admin SQL SECURITY DEFINER AS
SELECT run, proc, source, event, rows_wanted, toNullable(rows_here) AS rows_here,
       toNullable(rows_here >= rows_wanted) AS complete, ts AS checked
FROM openbc.kept_seen FINAL
UNION ALL
SELECT run, proc, source, event, max(rows), CAST(NULL, 'Nullable(UInt64)'),
       CAST(NULL, 'Nullable(UInt8)'), toDateTime(0, 'UTC')
FROM openbc.manifest
WHERE (run, proc, event) NOT IN (SELECT run, proc, event FROM openbc.kept_seen)
GROUP BY run, proc, source, event;

-- The flights kept whole: evidence in docs/validation, crashes, differences.
-- cap.sh adds those the flights and verdicts tables name; anybody who writes may add more.
CREATE TABLE IF NOT EXISTS openbc.keep
(
    run  String,
    why  String,
    ts   DateTime('UTC') DEFAULT now()
)
ENGINE = ReplacingMergeTree(ts)
ORDER BY run;

-- How full the store and its disk are, told by cap.sh. stopped = 1 is an alarm: nothing
-- more is being written.
CREATE TABLE IF NOT EXISTS openbc.store_health
(
    ts         DateTime('UTC'),
    room_bytes UInt64,          -- what the disk still takes before the store stops
    ours_bytes UInt64,          -- what the store takes of it
    cap_bytes  UInt64,
    stopped    UInt8
)
ENGINE = MergeTree
ORDER BY ts
TTL ts + INTERVAL 90 DAY;

-- 1: the store is over its ceiling with nothing left that may go.
ALTER TABLE openbc.store_health ADD COLUMN IF NOT EXISTS over_cap UInt8;

-- The disk as it is now, readable when it is too full to write store_health: the alarm.
CREATE OR REPLACE VIEW openbc.store_now DEFINER = admin SQL SECURITY DEFINER AS
-- free_space already has the reserve taken off: 0 means the reserve has been reached.
SELECT free_space AS room_bytes, keep_free_space AS kept_free_bytes,
       (SELECT sum(bytes_on_disk) FROM system.parts WHERE database = 'openbc' AND active) AS ours_bytes,
       free_space < 1000000000 AS stopped,
       (SELECT argMax(over_cap, ts) FROM openbc.store_health) AS over_cap
FROM system.disks WHERE name = 'default';

-- Smaller on the disk, measured on ten minutes of a campaign: 31.6 bytes a row became 27.7.
ALTER TABLE openbc.events
    MODIFY COLUMN trace CODEC(Delta, ZSTD(1)),
    MODIFY COLUMN parent CODEC(Delta, ZSTD(1)),
    MODIFY COLUMN proc CODEC(ZSTD(1)),
    MODIFY COLUMN conn CODEC(ZSTD(1)),
    MODIFY COLUMN ship CODEC(ZSTD(1)),
    MODIFY COLUMN game_time CODEC(Gorilla, ZSTD(1)),
    MODIFY COLUMN n CODEC(ZSTD(6)),
    MODIFY COLUMN s CODEC(ZSTD(6));

-- How long until the store drops its oldest detail to stay under its ceiling (or its disk
-- is full), at the rate of the last six hours. NULL: not growing. The dashboard's alarm is
-- hours_left < 24.
CREATE OR REPLACE VIEW openbc.store_forecast AS
SELECT argMax(ours_bytes, ts) AS used, argMax(cap_bytes, ts) AS ceiling,
       (toInt64(argMax(ours_bytes, ts)) - toInt64(argMin(ours_bytes, ts)))
           / greatest(dateDiff('second', min(ts), max(ts)), 1) * 3600 AS bytes_per_hour,
       if(bytes_per_hour > 0,
          least(greatest(toInt64(ceiling) - toInt64(used), 0), toInt64(argMax(room_bytes, ts)))
              / bytes_per_hour, NULL) AS hours_left
FROM openbc.store_health
WHERE ts > now() - INTERVAL 6 HOUR;

-- Rows and time taken by minute, which stay when the detail has gone.
CREATE TABLE IF NOT EXISTS openbc.event_minute
(
    minute  DateTime('UTC'),
    run     String,
    source  LowCardinality(String),
    server  LowCardinality(String),
    event   LowCardinality(String),
    slot    Int16,
    rows    SimpleAggregateFunction(sum, UInt64),
    took_us SimpleAggregateFunction(sum, Float64)
)
ENGINE = AggregatingMergeTree
PARTITION BY toYYYYMM(minute)
ORDER BY (run, minute, source, server, event, slot);

CREATE MATERIALIZED VIEW IF NOT EXISTS openbc.event_minute_fill TO openbc.event_minute AS
SELECT toStartOfMinute(ts) AS minute, run, source, server, event, slot,
       count() AS rows, sum(n['took_us']) AS took_us
FROM openbc.events
WHERE tier < 2          -- a kept copy was counted when it first came
GROUP BY minute, run, source, server, event, slot;

-- The server's ticks by minute, for the screens that ask about many flights.
CREATE TABLE IF NOT EXISTS openbc.tick_minute
(
    minute   DateTime('UTC'),
    run      String,
    machine  LowCardinality(String),
    server   LowCardinality(String),
    scene    LowCardinality(String),
    build    LowCardinality(String),
    ticks    SimpleAggregateFunction(sum, UInt64),
    took_us  SimpleAggregateFunction(sum, Float64),
    worst_us SimpleAggregateFunction(max, Float64),
    late     SimpleAggregateFunction(sum, UInt64)
)
ENGINE = AggregatingMergeTree
PARTITION BY toYYYYMM(minute)
ORDER BY (run, minute, machine, server, scene, build);

CREATE MATERIALIZED VIEW IF NOT EXISTS openbc.tick_minute_fill TO openbc.tick_minute AS
SELECT toStartOfMinute(ts) AS minute, run, machine, server, scene, build,
       count() AS ticks, sum(n['took_us']) AS took_us, max(n['took_us']) AS worst_us,
       countIf(n['took_us'] > 33000) AS late
FROM openbc.events
WHERE event = 'tick' AND tier < 2
GROUP BY minute, run, machine, server, scene, build;

-- One row per flight, the latest telling wins.
CREATE TABLE IF NOT EXISTS openbc.flights
(
    run        String,
    machine    LowCardinality(String),
    server     LowCardinality(String),
    scene      LowCardinality(String),
    build      LowCardinality(String),
    queue      LowCardinality(String),
    speed      Float32,
    drawn      UInt8,
    started    DateTime64(3, 'UTC'),
    ended      Nullable(DateTime64(3, 'UTC')),
    result     LowCardinality(String),
    halts      UInt32,
    worst_halt_ms Float64,
    note       String,
    told       DateTime64(3, 'UTC') DEFAULT now64(3)
)
ENGINE = ReplacingMergeTree(told)
ORDER BY (run, server);

CREATE TABLE IF NOT EXISTS openbc.machine_load
(
    ts          DateTime64(3, 'UTC') CODEC(Delta, ZSTD(1)),
    machine     LowCardinality(String),
    cpu         Nullable(Float32),
    mem_free_mb Nullable(Float32),
    disk_busy   Nullable(Float32),
    gpu         Nullable(Float32),
    gpu_mhz     Nullable(Float32),
    fights      String,
    games       String
)
ENGINE = ReplacingMergeTree
PARTITION BY toYYYYMM(ts)
ORDER BY (machine, ts)
TTL toDateTime(ts) + INTERVAL 365 DAY;

CREATE TABLE IF NOT EXISTS openbc.verdicts
(
    ts      DateTime64(3, 'UTC'),
    scene   LowCardinality(String),
    build   LowCardinality(String),
    judge   LowCardinality(String),
    verdict LowCardinality(String),
    runs    Array(String),
    said    String
)
ENGINE = MergeTree
ORDER BY (scene, ts);

CREATE TABLE IF NOT EXISTS openbc.builds
(
    ts      DateTime64(3, 'UTC'),
    machine LowCardinality(String),
    build   LowCardinality(String),
    kind    LowCardinality(String),         -- 'build' or 'test'
    name    String,
    ok      UInt8,
    seconds Float64,
    said    String
)
ENGINE = MergeTree
PARTITION BY toYYYYMM(ts)
ORDER BY (build, ts);

-- How fast the store grows and how long its room lasts, from the last day's flights.
CREATE OR REPLACE VIEW openbc.growth DEFINER = admin SQL SECURITY DEFINER AS
SELECT
    (SELECT sum(bytes_on_disk) FROM system.parts WHERE database = 'openbc' AND active) AS ours_bytes,
    (SELECT argMax(cap_bytes, ts) FROM openbc.store_health) AS cap_bytes,
    (SELECT uniqExact(run, minute) / 60 FROM openbc.event_minute
      WHERE minute > now() - INTERVAL 1 DAY AND source = 'server') AS flight_hours_last_day,
    (SELECT sum(rows) FROM openbc.event_minute WHERE minute > now() - INTERVAL 1 DAY) AS rows_last_day,
    (SELECT sum(rows) FROM system.parts WHERE database = 'openbc' AND table = 'events' AND active) AS rows_held,
    (SELECT sum(bytes_on_disk) FROM system.parts
      WHERE database = 'openbc' AND table = 'events' AND active) AS events_bytes,
    if(rows_held = 0, 0, events_bytes / rows_held) AS bytes_per_row,
    if(flight_hours_last_day = 0, 0,
       rows_last_day * bytes_per_row / flight_hours_last_day) AS bytes_per_flight_hour,
    rows_last_day * bytes_per_row AS bytes_per_day,
    -- until the ceiling; from then on the oldest goes
    if(bytes_per_day = 0, NULL, greatest(0, cap_bytes - ours_bytes) / bytes_per_day) AS days_of_room;

-- What measuring costs the server (tools/telemetry/cost.py): one row per run.
CREATE TABLE IF NOT EXISTS openbc.cost
(
    ts       DateTime('UTC') DEFAULT now(),
    build    String,
    machine  LowCardinality(String),
    state    LowCardinality(String),    -- off, file, shipping, gone, saturated
    ticks    UInt32,
    mean_us  Float32,
    p50_us   Float32,
    p95_us   Float32,
    p99_us   Float32,
    longest_us Float32,
    late     UInt32,                    -- ticks over their 33 ms
    cpu_s    Float32,
    peak_mb  Float32,
    kills    UInt32
)
ENGINE = MergeTree
ORDER BY (ts, state);

-- Where cap.sh puts a day it is about to drop: moved in one step, so that no row can
-- arrive between the saving of the kept flights' rows and the dropping.
CREATE TABLE IF NOT EXISTS openbc.dropping AS openbc.events;

-- A batch sent again after a lost answer is taken once, by the table and by the sums
-- filled from it: the sender names each batch. Changes settings only; rows stay.
ALTER TABLE openbc.events MODIFY SETTING non_replicated_deduplication_window = 20000;
ALTER TABLE openbc.producers MODIFY SETTING non_replicated_deduplication_window = 20000;
ALTER TABLE openbc.producer_minute MODIFY SETTING non_replicated_deduplication_window = 20000;
ALTER TABLE openbc.tick_minute MODIFY SETTING non_replicated_deduplication_window = 20000;
ALTER TABLE openbc.event_minute MODIFY SETTING non_replicated_deduplication_window = 20000;

-- A program flown with a mod says so in its tags (mod=<name version>); empty is the stock
-- game. Rows from before the column read as empty.
ALTER TABLE openbc.producers
    ADD COLUMN IF NOT EXISTS mod LowCardinality(String) DEFAULT tags['mod'];

-- The modded flights: one program saying so is enough for the whole flight.
CREATE OR REPLACE VIEW openbc.modded DEFINER = admin SQL SECURITY DEFINER AS
SELECT p.run AS run, max(p.mod) AS mod FROM openbc.producers AS p WHERE p.mod != '' GROUP BY p.run;

-- What is compared with the original, or counted as how OpenBC behaves, leaves modded
-- flights out: ask these. The tables behind them hold every flight.
-- A run whose rows are in openbc.events twice (files sent again before a second sending was
-- caught). Nothing is deleted. The minute tables took the second sending for the same blocks and
-- count it once; what counts or sums raw rows across runs reads unmodded_events, which leaves
-- such a run out, and one run alone is counted by uniqExact(proc, seq, ts).
CREATE TABLE IF NOT EXISTS openbc.doubled
(
    run  String,
    why  String,
    ts   DateTime('UTC') DEFAULT now()
)
ENGINE = ReplacingMergeTree(ts)
ORDER BY run;

CREATE OR REPLACE VIEW openbc.unmodded_events DEFINER = admin SQL SECURITY DEFINER AS
SELECT * FROM openbc.events WHERE run NOT IN (SELECT run FROM openbc.modded)
    AND run NOT IN (SELECT run FROM openbc.doubled);
CREATE OR REPLACE VIEW openbc.unmodded_event_minute DEFINER = admin SQL SECURITY DEFINER AS
SELECT * FROM openbc.event_minute WHERE run NOT IN (SELECT run FROM openbc.modded);
CREATE OR REPLACE VIEW openbc.unmodded_tick_minute DEFINER = admin SQL SECURITY DEFINER AS
SELECT * FROM openbc.tick_minute WHERE run NOT IN (SELECT run FROM openbc.modded);
