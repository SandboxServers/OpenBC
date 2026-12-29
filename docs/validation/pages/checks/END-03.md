# END-03: Shots into a dying ship damaged more on the original than on ours; this needs trying again on a current build.

[All checks](../README.md) > [Death, scoring and next round](../categories/death-scoring-and-next-round.md) > END-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Keep firing into dying ship and wreck, join during both phases

**It passes when:** Compare damageability, collisions, splash, cleanup and no duplicate points

## Proof

Replays of both deaths scenes and teams: after a ship is lost the original's report goes on losing systems (down to 16 to 90 percent), ours kept them at 100. After a ram the wrecks have all shields at 0 on the original; on ours the Sovereign kept its shields. To do: retest on a current build

**Finding:** seen

**Test or tool:** tests/test_networked_battle.c

**Fixed or seen in:** 62465f8
