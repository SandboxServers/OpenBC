# CLOAK-05: Cloaking under torpedo fire shows like damage, but too few runs to decide. Tractor, ramming and splash are untried.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cloak under lock with homing shot, beam and tractor active. Ram or take splash while hidden

**It passes when:** Record which contacts, effects, shots and locks survive and when each client can retarget

## Proof

A Sovereign fires torpedoes, then phasers, at a Warbird that cloaks under fire (scene cloakfire, enf1 to enf6, three pairs, build b4d7a10): hull loss alike on both screens. The first torpedo arrives about 1.9 s after it is fired and the cloak order came 1.8 to 2.1 s after, so it lands as the shields drop: it took the rear face on the original 1, 1 and 2 torpedoes and on ours 1, 0 and 1. Three pairs can neither confirm nor rule out a difference; our torpedo steering and hiding follow the reference. To do: the same with the order well before and well after an arrival, many times, with packets; a tractor held on a ship that cloaks; a ram and splash while hidden

**Test or tool:** tests/test_cloak_shield_delay.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | cloakfire | cloakfire 1 487577e1 | b4d7a10 (eng) d277839d2244 | Inconclusive | Cloaking under torpedo then phaser fire: hull loss alike; the first torpedo arrives as the shields drop, and whether it finds them up differs from run to run |
| 2026-12-28 | cloakfire | cloakfire 1 487577e1 | b4d7a10 (eng) d277839d2244 | Inconclusive | Cloaking under torpedo then phaser fire: hull loss alike; the first torpedo arrives as the shields drop, and whether it finds them up differs from run to run |
| 2026-12-28 | cloakfire | cloakfire 1 487577e1 | b4d7a10 (eng) d277839d2244 | Inconclusive | Cloaking under torpedo then phaser fire: hull loss alike; the first torpedo arrives as the shields drop, and whether it finds them up differs from run to run |
