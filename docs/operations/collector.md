# Follow telemetry to storage

A program told to send telemetry copies each event into memory and lets a second thread write it out. Under trouble
rows are dropped or parked in a file; the game doesn't wait.

It is off until you name a place. See [Telemetry](../telemetry/README.md) to turn it on.

## The path

| Stage | Holds | Can lose a row when |
|---|---|---|
| The game thread | copies the event into a ring of 8 MB | the ring is full |
| The sending thread | packs batches of up to 1 MB | |
| A file (`file:<path>`) | the rows | the disk has less than 1024 MB left, or writing fails |
| A store (`http://`) | the rows | it doesn't take a batch |
| A spool file (`OPENBC_TELEMETRY_SPOOL`) | batches the store didn't take | the file can't be written, or nobody loads it |

With a spool, a batch the store didn't take goes to the file at once, and the store is asked again after 5 seconds.
Without one, a batch is tried 5 times and then dropped and counted as lost.

The connection is not encrypted. Reach a store on another machine through a tunnel.

## Tell what happened

- `telemetry.heartbeat`, every 5 s: rows told and lost, how full the ring is, delay, rows written to the spool.
- `telemetry.lost`: how many were dropped.
- `telemetry.end`: the final counts. Without it, rows lost at the end can't be counted.
- When a program stops and something went wrong, one line in its log says what.

## An example

This incident is made up. The store's tunnel closes during a fight.

1. The server says once that the store doesn't answer, and names the spool file.
2. The fight goes on. The dashboard's figures for this run stop growing.
3. At the end the log line gives the rows kept in the file.
4. You open the tunnel and load the file:

   ```bash
   python tools/telemetry/store.py --config <settings-file> load <spool-file>
   ```

A batch the store took whose answer got lost is in the store and in the file, so it may be counted twice after a load.

## Before you share a file

With `--telemetry-personal`, names, addresses, message bytes and chat are in it as they are, and the lab's runners turn
that on. Treat such files as private.

## Related

- [Manage storage and deletion](retention.md)
- [Use telemetry in testing](../testing/telemetry-for-testing.md)

*Applies to: `src/shared/telemetry/` and `tools/telemetry/`.*
