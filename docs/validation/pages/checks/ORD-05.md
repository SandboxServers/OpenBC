# ORD-05: Our own test shows torpedoes lead an accelerating target. Not compared with the original.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Repeat same shot against stationary, crossing, accelerating, braking and turning targets

**It passes when:** Measure acceleration lead, homing delay, turn limit, miss distance and first hit

## Proof

test_held_weapons: torpedoes allow for acceleration, as in the reference. Not compared with the original

**Test or tool:** tests/test_held_weapons.c
