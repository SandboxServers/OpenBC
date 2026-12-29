# END-08: A tie on time ends the same way, with no winner. Simultaneous kills and an empty team are untried.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Force tie, reciprocal kills, score plus time expiry and empty team

**It passes when:** Compare resolution order, tie policy, end reason, frozen scores and single debrief

## Proof

Three pairs (tie 1, read from the wire): time runs out with nothing between the two: same end message (time), no winner from either. Whether both or one die in the ram is by chance on both. Not tried: two kills at once with a frag limit, score and time in one tick, an empty team.

**Test or tool:** tests/test_networked_battle.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | tie-on-time | tie 1 4a9425f5 | 214226a next2 db897f169853 | Inconclusive | Both die in a ram or one does, then the time runs out: the same death messages and the same end (reason: time), no winner named by either. The clock differs as known (END-15) |
| 2026-12-28 | tie-on-time | tie 1 4a9425f5 | 214226a next2 db897f169853 | Inconclusive | Both die in a ram or one does, then the time runs out: the same death messages and the same end (reason: time), no winner named by either. The clock differs as known (END-15) |
| 2026-12-28 | tie-on-time | tie 1 4a9425f5 | 214226a next2 db897f169853 | Inconclusive | Both die in a ram or one does, then the time runs out: the same death messages and the same end (reason: time), no winner named by either. The clock differs as known (END-15) |
