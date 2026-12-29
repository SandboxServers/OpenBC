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
    n         Map(LowCardinality(String), Float64) CODEC(ZSTD(3)),
    s         Map(LowCardinality(String), String) CODEC(ZSTD(3)),
    -- How long it is kept. 0: what happened (shots, hits, kills, joins, rounds, warnings),
    -- dropped only at the ceiling. 1: the detail of every tick and message, kept a few days.
    -- 2: detail of a flight in openbc.keep, kept like 0 and longer.
    tier      UInt8 DEFAULT if(event IN ('ship.state', 'ship.systems', 'shot.state',
        'bot.ship', 'bot.view', 'bot.move', 'tick', 'msg.in', 'msg.out', 'msg.ack',
        'msg.queued', 'msg.queued.system', 'msg.queued.unreliable', 'net.packet.in',
        'net.packet.out', 'net.packet.handled', 'game.in', 'game.handled', 'tractor.hold')
        OR (event = 'log' AND n['level'] > 2), 1, 0)
)
ENGINE = MergeTree
PARTITION BY (toYYYYMMDD(ts), tier)     -- cap.sh drops whole partitions
ORDER BY (event, run, slot, ts);        -- one ship's states lie together and pack well

-- The flights whose detail is kept: evidence in docs/validation, crashes, differences.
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

-- The disk as it is now, readable when it is too full to write store_health: the alarm.
CREATE OR REPLACE VIEW openbc.store_now DEFINER = admin SQL SECURITY DEFINER AS
-- free_space already has the reserve taken off: 0 means the reserve has been reached.
SELECT free_space AS room_bytes, keep_free_space AS kept_free_bytes,
       (SELECT sum(bytes_on_disk) FROM system.parts WHERE database = 'openbc' AND active) AS ours_bytes,
       free_space < 1000000000 AS stopped
FROM system.disks WHERE name = 'default';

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
WHERE tier != 2         -- a kept copy was counted when it first came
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
WHERE event = 'tick' AND tier != 2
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
