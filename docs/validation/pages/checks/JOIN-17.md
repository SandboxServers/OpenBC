# JOIN-17: Every player is told the same names and numbers as on the original, after three fixes.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-17

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Join three players, one with a name already taken. List every transport message 0: sender, player ID, address, name, receivers

**It passes when:** Match receivers, sender echo, number and moment; every list shows every name once

## Proof

Three pairs (roster p1 to p3 against r3 to r5 of the original): every client is told the same names under the same numbers, in the same order and as often, a taken name too, and the browser's answers are the same. Ours had differed in three things, all changed: a taken name went out only numbered, the players already in went oldest first, and each player was sent their own name again every second where the original sends one byte after 5 quiet seconds. What the clients' lists show was not read. fights-m1-roster

**Note:** Found by the source audit of 2026-12-27

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | three clients, one name twice |  | work/m1-host, quiet line (likely e36f1a2) | Matched | every message 0 the same: receivers, numbers, names, order and how often |
| 2026-12-28 | three clients, one name twice |  | work/m1-host, quiet line (likely e36f1a2) | Matched | every message 0 the same: receivers, numbers, names, order and how often |
| 2026-12-28 | three clients, one name twice |  | work/m1-host, quiet line (likely e36f1a2) | Matched | every message 0 the same: receivers, numbers, names, order and how often |
| 2026-12-28 | three clients, one name twice |  | work/m1-host name fix (likely f54abe2) | Different | same names, numbers and order; ours repeats the own name once a second |
| 2026-12-28 | three clients, one name twice |  | work/m1-host name fix (likely f54abe2) | Different | same names, numbers and order; ours repeats the own name once a second |
| 2026-12-28 | three clients, one name twice |  | work/m1-host name fix (likely f54abe2) | Different | same names, numbers and order; ours repeats the own name once a second |

## What changed since

- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ee18d5 Second review of #228: no packet that cannot be read in the log, bans outlive a failed lookup, tests and tools clean up after an interrupt
- e0e4c86 Who did damage and then left is still credited when the ship dies
- 50fcd98 Third review of #228: a ban's name not found is looked up again, long passwords are kept whole, a round over just before a step
