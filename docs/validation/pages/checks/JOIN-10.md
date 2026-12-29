# JOIN-10: A player who waits before choosing a ship is treated as on the original, however long they wait in the tries made.

[All checks](../README.md) > [Admission and identity](../categories/admission-and-identity.md) > JOIN-10

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Join before choosing a ship, wait idle then spawn after others

**It passes when:** Match player number, transport ID, slot and object ranges without conflating them

## Proof

Three pairs (tools/stock_roster.py --waiting): the first player takes no ship for half a minute, the second joins and flies, then the first takes one. On both servers the players are numbers 2 and 3 and their ships keep the number ranges of the order they joined in (0x3FFFFFFF and 0x4003FFFF), not of the order they flew in; while idle one byte of nothing goes each way every 5 s. fights-m1-waiting, q1 to q3. Held longer once (fights-m1-idle, i1): 150 s in ship selection, past our 45 s silence limit; the client stayed, was still listed and then took a ship on both servers, with no gap over 5.03 s either way

**Test or tool:** tests/test_join_flow.c

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-waiting-q1"></a>waiting-q1<br><a id="run-waiting-q2"></a>waiting-q2<br><a id="run-waiting-q3"></a>waiting-q3 | 2026-12-28 | one waits without a ship, the other flies first |  | original 1.1 dedicated server 81d884e1922c | work/m1-host, quiet line (likely e36f1a2) | Matched | player numbers 2 and 3, ship numbers 0x3FFFFFFF and 0x4003FFFF, a byte of nothing each way every 5 s while idle |

## What changed since

- c7d3d8c Server: a changed multiplayer script is refused like any other file (JOIN-20)
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- 2ee18d5 Second review of #228: no packet that cannot be read in the log, bans outlive a failed lookup, tests and tools clean up after an interrupt
- e0e4c86 Who did damage and then left is still credited when the ship dies
