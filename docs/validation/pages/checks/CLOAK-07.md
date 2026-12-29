# CLOAK-07: Ours now waits for repair before a damaged device cloaks, as read from the original; not yet compared in a paired game.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-07

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Damage the cloaking device below its disabled threshold without destroying it, once before engaging and once while hidden, then repair it

**It passes when:** Cloak refused and dropped at the same condition on host and observers, no return to hidden while disabled, cloak possible again after repair

## Proof

Device at half, set by the original host's pilot, then asked to cloak (scene cloakorder 2, enb2, packets): the player's game sends cloak on at once although the device is disabled, the original host leaves the shields up, the others see the device switched on, and the ship cloaks by itself once repair passes the threshold, with no further word from the player. Ours cloaked any device with condition left and took the shields off while the player's screen showed them up; fixed (test_registry: damaged_cloak_waits_for_repair). The fix is not yet held against the original in a paired game, since only the original's host can set a condition. To do: damaged while cloaked

**Finding:** fixed

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** 868e15e
