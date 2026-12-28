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
    n         Map(LowCardinality(String), Float64) CODEC(ZSTD(1)),
    s         Map(LowCardinality(String), String) CODEC(ZSTD(1))
)
ENGINE = MergeTree
PARTITION BY toYYYYMMDD(ts)
ORDER BY (event, run, ts)
TTL toDateTime(ts) + INTERVAL 90 DAY DELETE
SETTINGS ttl_only_drop_parts = 1;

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
ORDER BY (run, minute, machine, server, scene, build)
TTL minute + INTERVAL 365 DAY;

CREATE MATERIALIZED VIEW IF NOT EXISTS openbc.tick_minute_fill TO openbc.tick_minute AS
SELECT toStartOfMinute(ts) AS minute, run, machine, server, scene, build,
       count() AS ticks, sum(n['took_us']) AS took_us, max(n['took_us']) AS worst_us,
       countIf(n['took_us'] > 33000) AS late
FROM openbc.events
WHERE event = 'tick'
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
