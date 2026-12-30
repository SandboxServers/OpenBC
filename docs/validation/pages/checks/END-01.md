# END-01: Self-destruct matched in one paired run. Cancelling, leaving and being killed during the countdown are untried.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Initiate, cancel if available, repeat, disconnect and take lethal fire during countdown

**It passes when:** Compare authority, timing, cancellation, cause and one death

## Proof

Same in one paired run; cancel, disconnect and lethal fire are not covered

**Test or tool:** tests/test_networked_battle.c
