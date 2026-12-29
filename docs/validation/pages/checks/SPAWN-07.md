# SPAWN-07: Torpedoes of a player who leaves still hit, and nobody is credited, alike on both. A kill by such a torpedo is not tried.

[All checks](../README.md) > [World, lifecycle and recovery](../categories/world-lifecycle-and-recovery.md) > SPAWN-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Leave with slow torpedo airborne, immediate slot reuse and old target lock

**It passes when:** Compare deletion or surviving hit, attribution, lock release and new player's clean state

## Proof

Scene torpedoleave, 3 flights each (fights-world/r7a*, bin10): torpedoes in the air when their ship's player leaves still hit (Alpha's lowest shield facing 95-97 to 89), Alpha's target lock clears, nobody is credited, and a newcomer joining at once changes nothing; the same on ours and the original. Not tried: a torpedo from a leaver that kills, or a newcomer on the same seat

**Test or tool:** tests/test_ship_init_parity.c
