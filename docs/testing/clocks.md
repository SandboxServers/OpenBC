# Time alignment and missing observations

A recording holds several clocks, and none of them is the truth for all the others. Before you say what happened
first, check that both times come from the same clock, or say that you can't tell.

## The clocks

| Where | What the time is | Watch for |
|---|---|---|
| Server log line | hours, minutes, seconds and milliseconds since the server started | the file's name has local time |
| Telemetry `ts` | the machine's own clock, UTC | two machines' clocks differ |
| Telemetry `tick`, `game_time` | the server's tick count and its game time | the original's recordings have no usable game time |
| Track `wall_ms` from the lab | the runner's clock | under acceleration it is game time, see below |
| Game packet log | real microseconds, and the game's own milliseconds | holds addresses |
| Farm `load.tsv` | the scheduler's clock | not the flying machine's |

## Acceleration moves the clock

With `OPENBC_GAME_SPEED=<n>`, programs started through `openbc-play.exe` read a date that runs *n* times as fast from
a shared start. So their timestamps are not the real time of day, and a difference of 2 s at speed 4 is 0.5 s of your
time. Compare times only within one run.

## A clock can spoil the game itself

Without the lab's clock helper, the original on a PC that had been up for 13.6 days ran in steps of 1/8 second and
gave other results ([LAB-04](../validation/pages/checks/LAB-04.md), which is not closed). Use the launcher for every
lab run.

The pilot's lines in a drawn game that went through the main menu move in steps of 128 s. The lab replaces those times
with the moment the line was read, a fraction of a second late.

## Sampling

- The pilot reports about once a second unless `OPENBC_PILOT_TRACE=1` asks for every step.
- The grader counts a ship's row older than 5 s as not there.
- Where a player's view is set beside the server's, both must have run on one machine, since the two are aligned by
  that machine's clock.

## Missing is not zero

| Sign | Means |
|---|---|
| `telemetry.lost` | rows didn't fit the buffer or couldn't be sent |
| a gap in `seq` within one process, after it ended | rows are missing |
| `spooled_in_all` above 0 | rows wait in a file until somebody loads it |
| no `telemetry.end` | the program stopped, or was stopped, without saying how much it told |
| a halted game | it reports nothing while it stands, and pauses while loading have been long |

Write "not observed" or "unknown". Don't conclude that something didn't happen from a stretch with no record.

## Compare two events

1. Name the source and clock of each.
2. Where one run has both on one clock, use that.
3. Otherwise find an event both sides recorded, such as a spawn, and measure from it.
4. State the sampling interval as the uncertainty. An order closer than that isn't shown.

## Related

- [Use telemetry in testing](telemetry-for-testing.md)
- [Follow telemetry to storage](../operations/collector.md)

*Applies to: the server's log, `tools/telemetry/`, `tools/stock_controls.py` and `tools/steady_clock/`.*
