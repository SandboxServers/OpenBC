# HOST-06: The server browser shows the same players, names and order after joins and leaves. Respawns are not tried.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Query after slot holes, rename, same names, respawn and departure

**It passes when:** Dedicated entry, human count, scores, teams and roster order agree with UI

## Proof

Three pairs (q8 to q10): two of one name (the second gets a 1), the first leaving, another taking the free seat: count, names and order the same, and Dedicated Server gone from the first player on. Respawn not flown; the answer holds no scores or teams

**Finding:** checked

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 2b93227
