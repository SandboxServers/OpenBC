# ORD-01: The chosen torpedo type is reported the same. Changing it during a reload, and other ships, are untried.

[All checks](../README.md) > [Torpedoes, pulse weapons and tracking](../categories/torpedoes-pulse-weapons-and-tracking.md) > ORD-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cycle every ammunition type before, during and after reload, switch back

**It passes when:** Compare unloaded rounds, inventory, ready count, selected type and observer display

## Proof

Ammunition switched before firing: the ammunition chosen is reported the same (Vor'cha), in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: during and after a reload, every type, other ships

**Test or tool:** tests/test_held_weapons.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 | ammunition switched before firing | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | The ammunition chosen is reported the same (Vor'cha) |
| 2026-12-27 | ammunition switched before firing | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | The ammunition chosen is reported the same (Vor'cha) |
| 2026-12-27 | ammunition switched before firing | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | The ammunition chosen is reported the same (Vor'cha) |
