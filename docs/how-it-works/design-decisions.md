# Why openbc-server works the way it does

openbc-server aims to look like the original server to a stock game, while running unattended and shipping no game
files. Where those aims pull apart, the choice is written down.

## The wire protocol is the contract

Players use an unchanged game, so the server speaks what that game expects. This includes odd behaviour: where the
original does something surprising that players can notice, the server does it too unless there's a reason not to.

## The server referees on its own copy

The server has no game engine to lean on, so it keeps its own model of ships, weapons and damage. Your game still
flies your ship, as with the original, so controls feel the same. See [Who decides what](who-decides-what.md).

## No game files

The server needs no installed game. Figures live in data files and file checks use fingerprints. The price: where the
original sends a player its own copy of a changed script, openbc-server can only refuse.

## One small C program, one game loop

The server is written in C, builds with Make, and aims at Windows, Linux and macOS. One loop runs the game on a fixed
33 millisecond grid, because some system clocks tick too coarsely to time each step from the last one.

Logs and recordings are written by separate threads through queues of a fixed size. The console queue holds 256 KiB
and the log file queue 8 MiB. When a queue is full, the server drops the line, counts it, and says so in the log, at
most once a minute. That means a slow disk normally costs you log lines, not game time. It isn't a guarantee: if a
writer thread can't be started, the file is written directly and a slow disk can hold up the game, and the server
warns you. It also logs any tick that takes longer than 33 milliseconds.

## Made to run unattended

Nobody sits at a dedicated server, so it does some things the original doesn't. The dates and reasons come from the
[list of differences we keep on purpose](../validation/deliberate-differences.md). That list records who decided and
why, but no condition for undoing a choice.

| Behaviour | Instead of | Why | Decision |
|---|---|---|---|
| Players who arrive after a round wait for the next one. | The original closes until its operator restarts it. | A full restart shouldn't be needed to fill seats. | DIFF-04, 2026-12-28 |
| A ban also applies to the address the packets come from. | Only the address the game states. | A game can state any address. | DIFF-05, 2026-12-28 |
| After each new ship, players' games are told to start their combat music again. `--no-fresh-music` turns this off. | Nothing is sent. | The original's own game freezes in a long fight. | DIFF-17, 2026-12-29 |
| Each player is told to the others under a made-up address. | The address the player's game reports is passed on. | Players don't learn each other's addresses. | DIFF-18, 2026-12-29 |
| A returning player keeps their score. | It starts at zero. | The original's scripts say it was meant to be kept. | DIFF-01, 2026-12-27 |
| A wreck can be removed early when it would spoil the next ship; `--keep-wrecks` turns this off. | The wreck stays. | A defect of the original can hide or throw the new ship. | DIFF-13, 2026-12-28 |
| With `--mend-first-switch`, a new ship's owner is told once how its systems are switched. Off unless asked. | Nothing is told: a new ship's game may keep its first switch of the shields or the tractor beam to itself. | A defect of the original; off by default so that comparisons with it stay fair. | A-54, 2026-12-31 |

The next round also starts by itself after 30 seconds; `--restart-after 0` turns this off. The server's code says why:
stock games have no button for it. That list has no entry for this one, so no decision record is linked here.

What the original gets wrong and what we do about each is in [defects of the original](../validation/original-defects.md).

## Evidence before claims

Passing our own tests shows that the server does what we meant, not what the original does. A behaviour counts as
matching only when the evidence says so. See [Validation](../validation/README.md) and
[What can legitimately be inferred](../papers/evidence.md).

## Next steps

- [How openbc-server is put together](architecture.md)

*Applies to the main branch. There are no releases yet.*
