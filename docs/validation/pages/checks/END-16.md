# END-16: A round that ends on the clock and restarts behaves like the original.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-16

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but code it rests on has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Let a round with a limit of one minute end on the clock, ask for the next and let that end too

**It passes when:** Both players see each round end and the next begin, and have new ships in it

## Proof

Scene time, three pairs on 0880846 (fights-20261227-m0, q): the same as on the original at every step, with the ships where the original has them. When the round ends is not compared (END-14, END-15)

**Test or tool:** tools/stock_controls.py

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 | time limit | time 1 7af10c8c | 0880846 (m0) 9fa9a59629da | Matched | 3 of 3 steps the same |
| 2026-12-27 | time limit | time 1 7af10c8c | 0880846 (m0) 9fa9a59629da | Matched | 3 of 3 steps the same |
| 2026-12-27 | time limit | time 1 7af10c8c | 0880846 (m0) 9fa9a59629da | Matched | 3 of 3 steps the same |

## What changed since

- 96cd0e3 Mission5: the starbase's death scores and ends the round
- 937becd Server: after the starbase's death nothing counts, the clock's end before it or not
- 48dae8e Telemetry: why a bank may not fire, a beam missed, a shot ended, a ship was lost
- 4752018 Remove a wreck that keeps others from seeing the next ship right
- --keep-wrecks leaves it
