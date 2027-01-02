# INT-04: Joining as two ships explode gave the newcomer the same ships and scores in undrawn runs; drawn runs joined too late to test it.

[All checks](../README.md) > [Interactions](../categories/interactions.md) > INT-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join while two ships explode at once

**It passes when:** The newcomer gets the right ships, scores and wrecks, and nothing twice

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 6 runs listed here (scene joinboom) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 JG1-3 and JD1-3 (joinboom, undrawn): deaths 0 to 2 s after the newcomer was listed; the newcomer's own screen read by hand shows the same scores, and the same ships and wrecks except where one original game missed a wreck. JF1-3 (drawn) do not count: both deaths 10 to 20 s before the join. The grader compares only the two first players' screens.

**Test or tool:** tools/staged_fights.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-joinboom-JG1-INT-04"></a>joinboom-JG1-INT-04<br><a id="run-joinboom-JG2-INT-04"></a>joinboom-JG2-INT-04<br><a id="run-joinboom-JG3-INT-04"></a>joinboom-JG3-INT-04 | 2027-01-01 | two ships explode as the newcomer arrives | joinboom 4 031c85ac | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | same players, ships and scores on all screens, all three matched |
| <a id="run-joinboom-JF1-INT-04"></a>joinboom-JF1-INT-04<br><a id="run-joinboom-JF2-INT-04"></a>joinboom-JF2-INT-04<br><a id="run-joinboom-JF3-INT-04"></a>joinboom-JF3-INT-04 | 2027-01-01 | two ships explode as the newcomer arrives | joinboom 4 031c85ac | original 1.1 dedicated server 81d884e1922c | d9c16759 | Inconclusive | drawn; not the case the check asks for: both ships had died 10 to 20 s before the newcomer was listed (a drawn game joins slowly), so the screens agreeing shows nothing about joining during the explosions |
