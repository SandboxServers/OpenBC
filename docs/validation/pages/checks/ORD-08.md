# ORD-08: Pulse cannons tapped, held and blocked behaved the same in test flights; the energy and damage figures were not compared by flight.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Tap and hold aimed and dumb pulse through arc limits and obstructing hull

**It passes when:** Compare pulse launch, delay, energy, damage scaling, hit and creation at all viewers

## Proof

31 December, combat damage, scene tracks 1, three flights a server (farm combat-tracks/trkc*), with a pilot newer than the references', so not table evidence. Cannons tapped, held, out of arc and with a third ship in the way: the same, 3 of 3.

**Test or tool:** tests/test_held_weapons.c
