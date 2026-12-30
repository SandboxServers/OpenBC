# Sizing and performance

The server is small: we expect a PC that's on anyway to be enough for a game among friends. That rests on short tests
with computer players on a fast PC, not on an evening of play.

## What we measured

On 29 December 2026, commit `b1a0087`:

- Linux under WSL, on a desktop PC with 32 logical processors.
- Eight [bots](../reference/command-line-options.md#openbc-bot) with `--mind`, on the same PC, so no real network.
- About three minutes. Other work ran on the PC at the same time.
- Little fighting: one ship was lost.

| What | Result |
|---|---|
| Memory | 19 MB |
| Processor | about 2.5 percent of one core |
| Network, both directions together | 29 kB a second (under 0.3 Mbit a second), from a second run of 75 seconds |
| Log at the normal level | 7 kB a minute |
| Ticks over their 33 ms | none |
| Time a tick took | 0.3 ms on average, 4.2 ms at worst |
| Longest wait from one tick's start to the next | 55 ms |
| Lines or messages dropped from the server's queues | none seen |

An earlier two-minute run of the same kind, whose build wasn't noted, gave 20 MB, 3 percent, 30 kB a second and 15 kB a
minute of log. More fighting means a longer log.

**Not measured:** a small computer such as a single-board one, Windows, a game across the internet, stock games instead
of bots, or hours of running. A person playing across the internet tells you about delay, not about how much the server
can carry.

## Disk

At 7 to 15 kB a minute, a four-hour evening is a few megabytes of log. The server never deletes old logs.
[Telemetry](../telemetry/README.md), if you turn it on, takes far more.

## What matters more

- On Linux, run the Linux server, not the Windows one under Wine. In a quarter of an hour on one machine, with a test
  build flying 64 computer captains and no games connected, the Linux server had no ticks over 33 ms and the Windows one
  under Wine about 7 percent.
- A player's delay comes from the line between you. A wired connection on the server PC helps.
- A server holds eight players by default and 16 at most (`max_players = 17`). Nothing above the eight measured here is in
  these figures. For more than 16, run [a second server](instances.md).
- A PC that goes to sleep ends the game. Turn sleep off.

## Measure your own

Start the server with `--tick-report`. Once a minute it logs a line like this:

```text
[INFO ] [tick] Last minute: 1819 ticks, longest 4233 us, mean 304 us, 0 over 33 ms, longest gap 54594 us; ...
```

Times are in microseconds (`us`); 1000 make a millisecond. Look for:

- `over 33 ms` above 0: a tick took longer than it has.
- A `longest gap` far above 33000: the server, or the PC, stood still for a moment.
- `Lines dropped because their writer fell behind`: the window or the disk couldn't keep up.

## Related

- [Troubleshooting](troubleshooting.md#the-game-stutters)

*Applies to the main branch (there are no releases yet), on Windows and Linux. The measurements are from Linux only.*
