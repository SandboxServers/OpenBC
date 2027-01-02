# INT-04: A newcomer saw the same ships and scores after two ships exploded. Joining while they explode looks alike in undrawn runs; it is still to be flown with graphics.

[All checks](../README.md) > [Interactions](../categories/interactions.md) > INT-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join while two ships explode at once

**It passes when:** The newcomer gets the right ships, scores and wrecks, and nothing twice

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 9 runs listed here (scene joinboom) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

fights-m0 JF1-3 (joinboom 4, drawn) and JG1-3 (undrawn), d9c16759: all matched. 2 January, after a review remark on PR #563: the grader reads only Alpha's and Beta's screens. Evidence engineering then read the newcomer's own record in JF1 to JF3: the same players, ships and scores at both looks on all six runs (ours sends two extra messages 6, not decoded). But the newcomer's game only started 10 to 20 s after both ships had died, so it did not come in while the wrecks were there, which the scene requires. Not shown; the runs do not count for the action. M0 closeout's reading of the undrawn JG1-3 and JD1-3: both ships died 0 to 2 s after the newcomer was listed, so those do test it; scores alike, ships and wrecks alike but for one original run (JD3) whose newcomer missed a wreck, and one pair (JG3) where neither server's newcomer saw one. Read by hand and undrawn, so they do not close the row: drawn runs with the deaths timed to the join are needed, or the scene proven undrawn.

**Test or tool:** tools/staged_fights.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-joinboom-VS1-INT-04"></a>joinboom-VS1-INT-04<br><a id="run-joinboom-VS2-INT-04"></a>joinboom-VS2-INT-04<br><a id="run-joinboom-VS3-INT-04"></a>joinboom-VS3-INT-04 | 2027-01-02 | join as two ships explode, screening | joinboom 5 448bec85 | original 1.1 dedicated server 81d884e1922c | af0b9d44 | Matched | matched, screening |
| <a id="run-joinboom-JG1-INT-04"></a>joinboom-JG1-INT-04<br><a id="run-joinboom-JG2-INT-04"></a>joinboom-JG2-INT-04<br><a id="run-joinboom-JG3-INT-04"></a>joinboom-JG3-INT-04 | 2027-01-01 | two ships explode as the newcomer arrives | joinboom 4 031c85ac | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | same players, ships and scores on all screens, all three matched |
| <a id="run-joinboom-JF1-INT-04"></a>joinboom-JF1-INT-04<br><a id="run-joinboom-JF2-INT-04"></a>joinboom-JF2-INT-04<br><a id="run-joinboom-JF3-INT-04"></a>joinboom-JF3-INT-04 | 2027-01-01 | two ships explode as the newcomer arrives | joinboom 4 031c85ac | original 1.1 dedicated server 81d884e1922c | d9c16759 | Inconclusive | drawn; not the case the check asks for: both ships had died 10 to 20 s before the newcomer was listed (a drawn game joins slowly), so the screens agreeing shows nothing about joining during the explosions |
