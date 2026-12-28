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
    password = ""                # or OPENBC_TELEMETRY_PASSWORD
    run      = ""                # names this session; made up if empty
    machine  = ""
    scene    = ""
    build    = ""
    key      = ""                # names and addresses are hashed with it
    personal = false             # see below

`openbc-bot` takes the same `--telemetry...` options. There is no https: across a network,
use a tunnel or a file.

## What is collected

See [events.md](events.md): the server's ticks, every packet and message, every ship and
system each tick, shots, hits, kills, joins and leaves, and the log. Nothing is sampled.

With `personal` off (the default), player names, addresses and message bytes are replaced
by a keyed hash, and log lines are told by their format only, without what was filled in.
The key is random for each run unless you set one. With `personal` on, they are told as
they are, including chat. A connect password is never told.

It takes room: see the figures in [cost.md](cost.md).

## What it costs the server

The thread that does the game only copies each event into a ring of 8 MB and goes on. It
never waits for the network or a disk. A second, lower-priority thread writes the ring
out. If that cannot keep up, rows are dropped, and `telemetry.lost` says how many.

## The store

`tools/telemetry/store/` sets up a ClickHouse of its own in docker, listening on its
machine's loopback address only, with a writer and a reader. `tools/telemetry/tunnel.py`
reaches it through ssh, `tools/telemetry/store.py` loads files into it and asks it
questions. `tools/telemetry/store/schema.sql` is the schema.

Remove the store and all it holds with `sh setup.sh remove` on its machine.
