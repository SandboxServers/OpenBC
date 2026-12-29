# BEAM-01: Phaser power levels are reported the same. Switching during fire, and drain and damage per level, are untried.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Switch through all levels before and during continuous fire

**It passes when:** Compare damage, drain, duration, minimum firing charge, cooldown and replication

## Proof

Levels set before firing: each phaser level set is reported the same, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: switching during continuous fire; drain and damage by level

**Test or tool:** tests/test_weapon_cadence.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-27 | levels set before firing | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | Each phaser level set is reported the same |
| 2026-12-27 | levels set before firing | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | Each phaser level set is reported the same |
| 2026-12-27 | levels set before firing | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | Each phaser level set is reported the same |
