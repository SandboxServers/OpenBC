# DAMAGE-03: Our own test shows a destroyed part can be hit once more. Not compared with the original.

[All checks](../README.md) > [Hit resolution and destructive geometry](../categories/hit-resolution-and-destructive-geometry.md) > DAMAGE-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Overkill small part, hit destroyed part again, repeat on parent and critical part

**It passes when:** Account for available HP, excess to hull, disable order and terminal cause

## Proof

test_combat_damage: damage a lost system had no health for hits once more. Not compared with the original

**Note:** b143b03 excess damage

**Test or tool:** tests/test_combat_damage.c
