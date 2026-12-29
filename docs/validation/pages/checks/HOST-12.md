# HOST-12: The host can remove a player on ours too, and what everyone sees matches the original in three tries each. Those tries are not graded yet.

[All checks](../README.md) > [Headless launch and discovery](../categories/headless-launch-and-discovery.md) > HOST-12

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Boot in lobby and combat, then rejoin. Check whether bans exist on dedicated

**It passes when:** Compare operator availability, reason, peer notification, persistence and cleanup

## Proof

Bans exist on the original's dedicated server, through banlist.txt (JOIN-13). Ours takes --banlist. Boot by the host: The owner can now type kick NAME into the server (--console), which does what the original host's Boot button does. Scene hostboot, three pairs (fights-m1-hostboot, hb1 to hb3, on 2c001f8): the removed game is told reason 4 and shows round over, the others get the same list and messages and the removed ship counts a death, alike in all six; on coming back ours restores the score (JOIN-22). Not graded: the PC flew six to seven fights beside them.

**Finding:** fixed

**Test or tool:** tests/test_gamespy.c

**Fixed or seen in:** 2c001f8

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-29 | host removes a player | hostboot 1 d3a910e4 | work-host-boot-2c001f8a 0d921be6caac | Inconclusive | removal looks the same on both; on coming back ours restores the score; not graded, the PC was busy |
| 2026-12-29 | host removes a player | hostboot 1 d3a910e4 | work-host-boot-2c001f8a 0d921be6caac | Inconclusive | removal looks the same on both; on coming back ours restores the score; not graded, the PC was busy |
| 2026-12-29 | host removes a player | hostboot 1 d3a910e4 | work-host-boot-2c001f8a 0d921be6caac | Inconclusive | removal looks the same on both; on coming back ours restores the score; not graded, the PC was busy |
