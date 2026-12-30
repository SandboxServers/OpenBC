# END-09: The original stays locked after an empty server until restarted; ours stays open on purpose.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-09

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Wait empty beyond limit, first join, first spawn, final departure, late reentry

**It passes when:** Measure clock origin, pause/reset, time remaining, listing and joinability

## Proof

Staged fight empty_then_full. The original locks up until its operator restarts it; ours stays open on purpose

**Note:** b143b03 empty rounds

**Test or tool:** tests/test_networked_battle.c
