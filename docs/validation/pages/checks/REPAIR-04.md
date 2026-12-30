# REPAIR-04: Ours no longer repairs while the repair system is off. Damaging and unpowering it has not been compared in a game.

[All checks](../README.md) > [Damage control](../categories/damage-control.md) > REPAIR-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Disable, damage, depower and restore repair facilities during work

**It passes when:** Check progress pause, reduced crews, self repair eligibility and resumption

## Proof

Before bd6f8d6 ours went on repairing while the repair system was switched off. No control of the stock client switches it off, so this comes from the reference. To do: paired runs of damage, depowering and restoring

**Finding:** fixed

**Test or tool:** tests/test_repair_completion_events.c

**Issue:** 222

**Fixed or seen in:** bd6f8d6
