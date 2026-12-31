# Telemetry

OpenBC can tell everything it does, event by event, to a file or to a ClickHouse, so that
a session can be put together again afterwards. **It is off.** Nothing is collected and
nothing is sent anywhere until the operator names a place. There is no built-in address.

## Turning it on

    openbc-server --telemetry file:run/telemetry.jsonl --telemetry-run my-flight
    openbc-server --telemetry http://127.0.0.1:8123 --telemetry-user writer

or in `server.toml`:

    [telemetry]
    address  = "file:telemetry.jsonl"
    user     = "writer"          # for http
    password = ""                # or OPENBC_TELEMETRY_PASSWORD; unencrypted, so only to
                                 # 127.0.0.1 unless OPENBC_TELEMETRY_PLAIN_PASSWORD=1
    run      = ""                # names this session; made up if empty
    machine  = ""
    scene    = ""
    build    = ""
    key      = ""                # names and addresses are hashed with it
    personal = false             # see below

`openbc-bot` takes the same `--telemetry...` options. There is no https: across a network,
use a tunnel or a file.

In the lab, a file `data/telemetry.on` among a fight's programs has the runners
(`tools/stock_controls.py`, `tools/bot_fight.py`) start our server and bots with telemetry:
into the run's folder if the file is empty, or to a store if it names a settings file on the
machine flying (`url`, `user`, `password`).

## Modded games

Tag every program of a modded flight `mod=<name version>` (`--telemetry-tag "mod=..."`, or
in `OPENBC_TELEMETRY_TAGS`; no commas). Its rows then hold the mod's name and version and
the numbers, not the mod's texts: weapon, system and map names and refusal texts are
left out, and names and message bytes are told hashed even with `--telemetry-personal`.
The one text of a mod that is told is a ship's class name, as the server read it from its
data, beside the ship's species number (`ship.state`, `ship.lost`): the same number is
another ship in every mod.
For the original's flights, `"mod": "<name version>"` in the flight's `run.json` does the
same when its logs are loaded.

The store has it as `openbc.producers.mod` (empty: the stock game) and lists those flights
in `openbc.modded`. Whatever is compared with the original, or counted as how OpenBC
behaves, reads `openbc.unmodded_events`, `unmodded_event_minute` or `unmodded_tick_minute`;
the tables behind them hold every flight.

## What is collected

See [events.md](events.md): the server's ticks, every packet and message, every ship and
system each tick, shots, hits, kills, joins and leaves, and the log. Nothing is sampled.

With `personal` off (the default), player names, addresses and message bytes are replaced
by a keyed hash, and log lines are told by their format only, without what was filled in.
The key is random for each run unless you set one. With `personal` on, they are told as
they are, including chat. A connect password is never told.

It takes room: unpacked, about 11 MB a minute for a game of two ships, and more with more.
What goes to a store is packed (zstd, level 1). So is a file whose name ends in `.zst`, which
`tools/telemetry/store.py load` hands to the store as it is; the lab's runners name theirs so.
Files from before, `.lz4`, are read as well. If a packed file cannot be written, nothing more is told to it, and the program says so on stderr (not in the server's log file:
its own thread says it, so that the game never waits for it). A file with something else than
zstd frames in it gets none added. The same when the disk has less
than 1024 MB left (`OPENBC_TELEMETRY_KEEP_FREE_MB`), and when the file has reached 4096 MB
(`OPENBC_TELEMETRY_MAX_MB`, 0 for no limit), counting what was in it before; nothing is
ever deleted. A full server writes several GB an hour, most of it a row for every message:
name a new file, or raise the limit, to keep more. The lab's runners set no limit.

When rows go to a store that does not answer, they are written to the file named in
`OPENBC_TELEMETRY_SPOOL` (packed, one file for each program), if that is set, and the store
is asked again every five seconds. The lab's runners set it. Such a file is loaded later
with `tools/telemetry/store.py`. A batch the store took without its answer arriving is in
both.

While a program runs, what its sender has to say (the store silent, a file that cannot be
written, the disk full) goes to stderr only. When it stops, and anything went wrong, one line
in its log says so: rows lost, rows kept and in which file, and since when the store was
silent. All well, no line. While it runs, `telemetry.heartbeat` (`lost`, `spooled_in_all`)
and `telemetry.lost` tell the store the same.

**Runs named `try1` from 05:24 to 06:24 UTC on 29 December 2026** are several flights under
one name (the farm's folders were not yet told apart): tell them apart by producer (`proc`).

## What it costs the server

The thread that does the game only copies each event into a ring of 8 MB and goes on. It
never waits for the network or a disk. A second, lower-priority thread writes the ring
out. If that cannot keep up, rows are dropped, and `telemetry.lost` says how many.

## The original's flights

The original sends nothing. Its pilot script and the lab's runner write files, and
`python tools/telemetry/stock.py FOLDER...` turns a run folder into the same events ours
tell, with `server` saying which server was flown against. A flight against our server that
told nothing of its own gets the server's side from its track file (`server.tsv`), as source
`server track`: ships and systems only, no ticks or messages.

Two finer traces are off unless asked for, by environment variables of the runner:

| Variable | What it adds beside each game's log |
|----------|-------------------------------------|
| `OPENBC_PILOT_TRACE=1` | In the pilot's own log, every step instead of every second (the pilot's `often=1`): each ship's place, velocity, facing, hull, shields and systems, and a `power` line: game time, ship, main battery, backup battery, power output, power dispensed. The game lets its scripts write no file of their own. |
| `OPENBC_PACKET_LOG=1` | `<name>.packets.trace`: every datagram that game sends and gets (microseconds since 1970, game milliseconds, `>` or `<`, the other end, length, bytes in hex). Written by `openbc-clock.dll`, so only for a game started through `openbc-play`. It holds addresses. It is not loaded into the store. A game on a farm's machine takes it back to the farm's scheduler in the run's recording (`data/capture.on` among the programs asks for that). |

Every hit is in the pilot's log already with `survey=5` (on the host). `stock.py` does not
load the packet trace yet.

## The store

`tools/telemetry/store/` sets up a ClickHouse of its own in docker, listening on its
machine's loopback address only, with a writer and a reader. `tools/telemetry/tunnel.py`
reaches it through ssh, `tools/telemetry/store.py` loads files into it and asks it
questions. `tools/telemetry/store/schema.sql` is the schema.

### How long things are kept

| What | Kept |
|---|---|
| Events: shots, hits, kills, joins, leaves, rounds, warnings and errors | until the ceiling |
| Detail of every tick and message (`tier` 1) | 7 days |
| Detail of a flight in `openbc.keep` (`tier` 2) | until removed by hand |
| Sums by minute (`tick_minute`, `event_minute`) | always |

A flight is put in `openbc.keep` by hand (`sh cap.sh keep RUN "why"`, which waits for a running cleanup),
or by the store itself when `flights.result` says `crash` or `difference` or a verdict names
it as not passed. The store takes at most 300 GB: the oldest detail goes first. It takes
no rows while its disk has less than 200 GB free; `SELECT stopped FROM openbc.store_now`
is the alarm for that. A full, stopped or unreachable store costs the game programs rows,
never time. `test_store.sh` tries all of this on a second store beside the real one.

Remove the store and all it holds with `sh setup.sh remove` on its machine.
