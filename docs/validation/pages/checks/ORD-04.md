# ORD-04: Fore, aft, no target, moving shooter, crossing target, no hit on own ship: the same.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Launch untargeted, selected unguided and guided from forward and aft tubes

**It passes when:** Compare muzzle transform, inherited velocity, permitted arcs, initial lead and parent immunity

## Proof

Scenes salvos (v1) and salvosmoving (v2), 3 runs a side (farm combat-ord/od*, of*), d93e8ea4, 1 January: same way and speed, same shield damage on the crossing ship; own shields stayed whole with launches inside them.

**Test or tool:** tests/test_held_weapons.c
