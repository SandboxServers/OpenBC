# SPAWN-03: A late joiner is now sent everyone's score as on the original. What the first moments look like to them is not compared yet.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Join after movement, damage, repairs, cloak, score and changed settings

**It passes when:** Compare first frame and first complete update cycle against a continuous observer

## Proof

A late joiner is sent the score entry of every number of the round, also of players who left, on the original (three runs) and now on ours (tests in test_join_flow). To do: the first frame and first update cycle against a continuous watcher

**Test or tool:** tests/test_ship_init_parity.c
