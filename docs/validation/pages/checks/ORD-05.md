# ORD-05: Our own test shows torpedoes lead an accelerating target. Not compared with the original.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Repeat same shot against stationary, crossing, accelerating, braking and turning targets

**It passes when:** Measure acceleration lead, homing delay, turn limit, miss distance and first hit

## Proof

test_held_weapons: torpedoes allow for acceleration, as in the reference. Not compared with the original 31 December, combat damage, scene tracks 1, three flights a server (farm combat-tracks/trkc*), with a pilot newer than the references', so not table evidence. Shots at a crossing target speeding up and slowing, and a spread at a crossing target: the same, 3 of 3. Scene spreadcross 1, three a server (combat-tracks/sprb*): damage a salvo alike; inferred, not shown, that the original's host does not delay another player's spread torpedo.

**Test or tool:** tests/test_held_weapons.c
