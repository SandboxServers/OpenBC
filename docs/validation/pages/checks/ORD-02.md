# ORD-02: Single, twos, fours, tubes reloading: the same on Sovereign, Galaxy and Akira.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Fire individual tubes, grouped salvo and skew if exposed, including partially ready tubes

**It passes when:** Compare number, tube indices, sequence, offsets, delays and consumption

## Proof

Scenes salvos (v1), salvosgalaxy (v1), salvosakira (v2, trigger held by game time), 3 runs a side (farm combat-ord/od*, oe*, of*), d93e8ea4, 1 January. Akira v1 missed the rule in two orders, one each way: held time uncontrolled.

**Test or tool:** tests/test_held_weapons.c
