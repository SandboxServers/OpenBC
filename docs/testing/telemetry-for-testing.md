# Use telemetry in testing

Telemetry records everything a server or bot does, event by event, so that you can put a test run together again and
ask why two runs differ. It's off until you name a place for it, and nothing is sent anywhere by default.

## When you need it

Use it when a grader says two runs differ and the logs don't say why, or when you want to see the server's tick times.

## Record one server to a file

```bash
./build/openbc-server --telemetry file:telemetry.jsonl.zst --telemetry-run my-flight --no-master
```

A name ending in `.zst` is packed. If you name a folder, make it first: the server doesn't. `openbc-bot` takes the same `--telemetry` options.

> [!IMPORTANT]
> With `--telemetry-personal`, names, addresses, message bytes and chat are recorded as they are. Without it they're
> replaced by a keyed hash. The lab's runners turn it on, so treat their files as private.

## Record lab runs

Put a file named `telemetry.on` in the `data` folder beside your programs (`<bin-folder>\data\telemetry.on`).
`stock_controls.py`, `bot_fight.py` and `long_run.py` then start our server and bots with telemetry:

| File contents | Where it goes |
|---|---|
| empty | a file in the run's folder |
| a path to a settings file on the flying machine, `{"url": ..., "user": ..., "password": ...}` | that store, with a spool file in the run's folder while the store doesn't answer |

Keep the settings file outside the repository.

On the test farm a run's rows stay in its files. The store takes them only if the folder you submit with `--bin` also
holds `data/telemetry.store` (empty). That goes for both lines of the table. `data/telemetry.off` only stops the farm
from switching telemetry on by itself: a `telemetry.on` beside it still records.

## Follow one shot to its damage

A torpedo or pulse has its own number, `shot`, on its launch, flight, hit and damage. `proc` and `seq` name one event,
and `trace` ties together what one packet or shot led to. A ship has its own number too, `ship`.

```bash
python tools/telemetry/store.py --config <settings-file> ask "SELECT ts, game_time, event, ship, ship_other, shot, n FROM openbc.events WHERE run = 'my-flight' AND shot = <number> ORDER BY ts"
```

Expect `shot.launch`, `shot.state` while it flies, `shot.end`, and where it did damage a `hit`. The `shield.absorb` and
`damage.system` rows of that moment may not carry the number: find them by ship and time. A missing step is either something that didn't happen or a row that didn't arrive: check the
loss counters first. Phaser damage has no flying shot; look for `phaser.damage` and `hit` by ship and time. The fields
are in [events.md](../telemetry/events.md).

Keep two times apart. `game_time` is the server's, and says what the rules saw. `ts` is the machine's clock, and says
when a row was made. The original's rows are on the games' clock with hull in per cent. Line the two servers up by
events, not by time of day. See [Time alignment and missing observations](clocks.md).

## When counts disagree

| You see | Check |
|---|---|
| The server's log and the store differ | `telemetry.lost`, gaps in `seq`, a spool file not yet loaded |
| A run has rows but no `telemetry.end` | it was cut off: the tail can't be counted |
| Two flights share a run name | tell them apart by `proc` |
| Totals include odd numbers | modded flights: query the `unmodded_` views |

Don't settle a difference from a store with missing rows. Fly again.

## Get the original's side

The original server sends no telemetry. The lab's pilot writes logs, and this turns them into the same events ours
tell:

```bash
python tools/telemetry/stock.py <run-folder> --out original.jsonl
```

Hull and shields come in per cent here, because the original tells no points. For finer detail, set these before a run:

| Variable | Adds |
|---|---|
| `OPENBC_PILOT_TRACE=1` | every step instead of every second, with velocity, facing, systems and power |
| `OPENBC_PACKET_LOG=1` | every datagram that game sends and gets, in `<name>.packets.trace`. It holds addresses |

## Store and ask

A store is a ClickHouse in docker on a Linux machine, listening on that machine's loopback address only.

1. Copy the files in [tools/telemetry/store](../../tools/telemetry/store) to the machine, and in that folder run:

   ```bash
   sh setup.sh
   ```

   It makes the passwords in `secrets/`, for a user that may only add rows and one that may only read.

2. To reach it from elsewhere, keep a tunnel open over ssh:

   ```bash
   python tools/telemetry/tunnel.py <ssh-host-name>
   ```

3. Load files, and ask:

   ```bash
   python tools/telemetry/store.py --config <settings-file> load original.jsonl telemetry.jsonl.zst
   python tools/telemetry/store.py --config <settings-file> ask "SELECT event, count() FROM openbc.events GROUP BY event"
   ```

Instead of `--config` you can set `OPENBC_TELEMETRY_STORE`. To remove the store and all it holds, run
`sh setup.sh remove`.

The events and their fields are in [events.md](../telemetry/events.md). What isn't recorded yet is in
[coverage.md](../telemetry/coverage.md). For modded runs, query the `unmodded_` views, so that a mod's rows aren't
counted as the stock game's.

## What it costs the server

The game thread only copies each event into memory, and never waits for a disk or the network. If writing can't keep up,
rows are dropped and `telemetry.lost` says how many. A test shows that the server sends the same bytes with telemetry off
and on. To measure the cost on your machine (Windows):

```bash
python tools/telemetry/cost.py <bin-folder> <new-folder>
```

## Check that it works

The file grows while the server runs, and `store.py ask` returns rows after a load. If rows were lost, the server's log
says so when it stops.

## Related

- [Telemetry settings and retention](../telemetry/README.md)
- [Follow telemetry to storage](../operations/collector.md)
- Before you share a file, see [Privacy and telemetry](../host/privacy-and-telemetry.md)
- [Compare OpenBC with the original](compare-with-the-original.md)

*Applies to: openbc-server, openbc-bot and `tools/telemetry/`.*
