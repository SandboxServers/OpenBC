# Sizing and performance

The server is small: a PC that's on anyway is enough for a full game among friends.

## What we measured

One short run on Linux (under WSL) on a fast desktop processor, with eight [bots](../reference/command-line-options.md#openbc-bot)
fighting on the same PC:

| What | About |
|---|---|
| Memory | 20 MB |
| Processor | 3 percent of one core |
| Network, both directions together | 30 kB a second (under 0.3 Mbit a second) |
| Log at the normal level | 15 kB a minute |

Bots aren't stock games, and a run of two minutes isn't an evening. We haven't measured a small computer, such as a
single-board one, or a game across the internet.

## What matters more

- A player's delay comes from the line between you. A wired connection on the server PC helps.
- The server holds at most eight players. For another game, run a second server with its own `-p` port and `--no-lan`.
- A PC that goes to sleep ends the game. Turn sleep off.

## Measure your own

Start the server with `--tick-report`. Once a minute it logs how long its ticks took. A tick has 33 milliseconds, so
`0 over 33 ms` is what you want.

## Related

- [Troubleshooting](troubleshooting.md#the-game-stutters)

*Applies to the main branch (there are no releases yet), on Windows and Linux.*
