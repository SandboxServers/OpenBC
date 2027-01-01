# ORD-09: Read in the code only; no sustained-fire flight yet.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-09

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Run sustained combined pulse and torpedo fire from all peers until cooldown or depletion

**It passes when:** Count live ordnance, expirations, misses, dropped spawns, hits and stable recovery

## Proof

31 December, combat, by reading, not flown: ours holds 512 shots and 12 a second a player, far over stock; in 1,572 test logs the table was never full. To do: eight ships holding fire, hits counted on both.

**Test or tool:** tests/test_held_weapons.c
