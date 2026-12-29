# JOIN-17: Every player is told the same names and numbers as on the original, after three fixes.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-17

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Join three players, one with a name already taken. List every transport message 0: sender, player ID, address, name, receivers

**It passes when:** Match receivers, sender echo, number and moment; every list shows every name once

## Proof

Three pairs (roster p1 to p3 against r3 to r5 of the original): every client is told the same names under the same numbers, in the same order and as often, a taken name too, and the browser's answers are the same. Ours had differed in three things, all changed: a taken name went out only numbered, the players already in went oldest first, and each player was sent their own name again every second where the original sends one byte after 5 quiet seconds. What the clients' lists show was not read. fights-m1-roster

**Note:** Found by the source audit of 2026-12-27

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-roster-p1"></a>roster-p1<br><a id="run-roster-p2"></a>roster-p2<br><a id="run-roster-p3"></a>roster-p3 | 2026-12-28 | three clients, one name twice |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, quiet line (likely e36f1a2) | Matched | every message 0 the same: receivers, numbers, names, order and how often |
| <a id="run-roster-o1"></a>roster-o1<br><a id="run-roster-o2"></a>roster-o2<br><a id="run-roster-o3"></a>roster-o3 | 2026-12-28 | three clients, one name twice |  | original 1.1 dedicated server 81d884e1922c | work/m1-host name fix (likely f54abe2) | Different | same names, numbers and order; ours repeats the own name once a second |

## What changed since

- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- 2ee18d5 Second review of #228: no packet that cannot be read in the log, bans outlive a failed lookup, tests and tools clean up after an interrupt
- e0e4c86 Who did damage and then left is still credited when the ship dies
