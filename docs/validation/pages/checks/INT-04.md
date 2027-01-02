# INT-04: Joining just as two ships explode gives the newcomer the same ships and scores as on the original; drawn pairs are still to close it.

[All checks](../README.md) > [Interactions](../categories/interactions.md) > INT-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join while two ships explode at once

**It passes when:** The newcomer gets the right ships, scores and wrecks, and nothing twice

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene joinboom) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 JG1-3 (joinboom 4, d9c16759), undrawn: three matched.

**Test or tool:** tools/staged_fights.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-joinboom-JG1-INT-04"></a>joinboom-JG1-INT-04<br><a id="run-joinboom-JG2-INT-04"></a>joinboom-JG2-INT-04<br><a id="run-joinboom-JG3-INT-04"></a>joinboom-JG3-INT-04 | 2027-01-01 | two ships explode as the newcomer arrives | joinboom 4 031c85ac | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | same players, ships and scores on all screens, all three matched |
