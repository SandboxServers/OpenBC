# Manage storage and deletion

The telemetry store deletes old detail by itself. Recordings, logs and farm results mostly don't get deleted by
anything, so their disks fill until somebody acts.

## The telemetry store

`cap.sh` runs every five minutes on the store's machine.

| Rows | Kept |
|---|---|
| Events such as shots, hits, kills, joins, rounds, warnings | until the store reaches its ceiling, 300 GB |
| Detail of every tick and message | 7 days, or less at the ceiling |
| Flights listed in `openbc.keep` | until removed by hand |
| Sums by minute | not deleted by `cap.sh` |
| Machine load | 365 days |
| Store health | 90 days |

At the ceiling the oldest detail goes first, then the oldest events. The store takes no rows while its disk has less
than 200 GB free.

A flight is kept when its result is `crash` or `difference`, when a verdict names it as not passed, or by hand:

```bash
sh cap.sh keep <run> "why"
```

Keep a flight **before** its detail is 7 days old. A kept flight can't get deleted rows back.

## Everything else

| What | Who deletes it |
|---|---|
| Telemetry files and spool files | nobody. Writing stops when the disk is nearly full |
| Lab recordings | nobody. They're outside the repository |
| Long runs | nobody. A run stops below its disk floor |
| A worker's recordings | the worker, once the scheduler has them |
| A machine's `worker.log` and load file | one older copy is kept beyond 20 MB |
| Mission Control's history samples | after 60 days |

We found no automatic deletion of the results folders that the scheduler writes.

## Before you delete

1. Is the run named in [runs.csv](../validation/runs.csv), [closures.csv](../validation/closures.csv) or a release?
   Then it is evidence. Without it the result can't be graded again.
2. Is it the only record of a crash or difference?
3. Server logs in a build folder are the host's records. Don't clean them away with a build.

## Forecast

Mission Control shows hours of room at the pace of the last six hours and warns below 24. The pace changes with the
number of fights, so read it again after you start a campaign.

## Related

- [Telemetry settings and retention](../telemetry/README.md#how-long-things-are-kept)

*Applies to: `tools/telemetry/store/`, `tools/farm/` and `tools/mission_control/`.*
