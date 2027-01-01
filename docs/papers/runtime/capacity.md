# Limits and resource budgets

A server holds at most 16 players, and each table and queue inside it has a fixed ceiling; how much PC that
takes has been measured only briefly.

For a host: an ordinary PC that stays on is expected to be enough. That rests on a short measurement, not on an
evening of play.

Read at commit `b1a00877`, the seats at `b05ba09f`. Read, not run. Numbers and order checked against ed287389; what has
changed since was read at `7fba138b`.

## Ceilings in the code

| What | Ceiling | From |
|---|---|---|
| Seats | 9 by default, 17 at most, one of them the server's | `BC_DEFAULT_SEATS`, `BC_MAX_PLAYERS` |
| Ship places | 82: the seats, the starbase and up to 64 more ships of the server's own | `BC_SHIP_SLOTS` |
| Ship types, projectile types in the data | 255 each | `BC_MAX_SHIPS`, [ship_data.h](../../../include/openbc/ship_data.h) |
| Systems per ship | 128 | `BC_MAX_SUBSYSTEMS` |
| Phaser banks, torpedo tubes per ship | 96, 32 | `ship_data.h` |
| Torpedoes and bolts in flight | 512 | [torpedo_tracker.h](../../../include/openbc/torpedo_tracker.h) |
| Holes remembered per ship | 128 | [server_state.h](../../../include/openbc/server_state.h) |
| Packet | 512 bytes | [transport.h](../../../include/openbc/transport.h) |
| Waiting reliable messages per player | 4096 entries and 512 KiB; more are dropped and reported | [reliable.h](../../../include/openbc/reliable.h) |
| Messages held to restore order, per player | 512 | [inbox.h](../../../include/openbc/inbox.h) |
| Message put together from parts | 32 parts, 16 KiB | `inbox.h` |
| Manifest: files per folder, subfolders, files per subfolder | 512, 64, 512 | [manifest.h](../../../include/openbc/manifest.h) |
| Map numbers | 1 to 99 | `OBC_SYSTEM_MAX` |
| Silence before a player is dropped | 45 s | `BC_SILENCE_LIMIT_MS` |
| Time to join | 30 s for the first file answer (60 with a mod), 3 min for all checks | [reliable.h](../../../include/openbc/reliable.h) |
| Torpedoes and bolts passed on per player | 512 at once, then 12 a second | [server_dispatch.c](../../../src/server/server_dispatch.c) |
| Reliable message given up | 6 minutes | [server_send.c](../../../src/server/server_send.c) |
| Settings file | 1 MiB | [config.c](../../../src/server/config.c) |
| Master servers, modules | 16 each | [config.h](../../../include/openbc/config.h) |

The data set must fit these ceilings; a mod's larger ship or ship list does not.

## Memory set aside for output

| Queue | Size | Only when |
|---|---:|---|
| Console | 256 KiB | Always |
| Log file | 8 MiB | A log file is written |
| Track | 8 MiB | `--track` |
| Recording | 4 MiB | `--record` |
| Telemetry ring | 8 MiB | Telemetry on |

## Measured

The measurement is recorded in [sizing and performance](../../host/sizing-and-performance.md): about three minutes on
Linux under WSL on a fast desktop, eight bots on the same PC, 19 MB of memory, about 2.5% of one core, 29 kB/s both
directions together (from a second run) and 7 kB a minute of log. Bots are not stock games. Nothing was measured on a
small computer or across the internet.

Telemetry takes far more disk than the log: its [own page](../../telemetry/README.md) gives about 11 MB a minute,
unpacked, for two ships.

## Arithmetic, not measurement

Sixteen players at the ceiling of 512 KiB of waiting reliable messages are 8 MiB. That is a bound from the figures
above, not a memory use that was observed.

## Boundary behaviour

For most rows, what happens at the ceiling plus one has not been exercised for this page. Where the text above says
dropped, that is read from the code. The next experiment: fill each table by one past its ceiling in a test, and
check that the server says so and goes on. To size a PC, run `--tick-report` through a long game with stock games and
look for ticks over 33 ms.

## Keeping this right

Reopened by a change to any constant named here, or by a new measurement.
