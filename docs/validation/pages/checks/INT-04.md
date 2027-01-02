# INT-04: Joining just as two ships explode gives the newcomer the same ships and scores as on the original.

[All checks](../README.md) > [Interactions](../categories/interactions.md) > INT-04

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Join while two ships explode at once

**It passes when:** The newcomer gets the right ships, scores and wrecks, and nothing twice

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 6 runs listed here (scene joinboom) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 JF1-3 (joinboom 4, drawn) and JG1-3 (undrawn), d9c16759: all matched.

**Test or tool:** tools/staged_fights.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-joinboom-JG1-INT-04"></a>joinboom-JG1-INT-04<br><a id="run-joinboom-JG2-INT-04"></a>joinboom-JG2-INT-04<br><a id="run-joinboom-JG3-INT-04"></a>joinboom-JG3-INT-04 | 2027-01-01 | two ships explode as the newcomer arrives | joinboom 4 031c85ac | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | same players, ships and scores on all screens, all three matched |
| <a id="run-joinboom-JF1-INT-04"></a>joinboom-JF1-INT-04<br><a id="run-joinboom-JF2-INT-04"></a>joinboom-JF2-INT-04<br><a id="run-joinboom-JF3-INT-04"></a>joinboom-JF3-INT-04 | 2027-01-01 | two ships explode as the newcomer arrives | joinboom 4 031c85ac | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | drawn; same players, ships and scores on all screens, graded with all three originals: matched on all three |
