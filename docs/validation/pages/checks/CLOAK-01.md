# CLOAK-01: Cloaking and uncloaking look the same, including on a ship without a device. Cloaking with lowered shields is only partly checked.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Engage from raised and lowered shields, attempt on incapable ship

**It passes when:** Time fade, loss of lock, shield drop, power demand and observer state

## Proof

Engage and disengage with shields up: cloak state the same, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: from lowered shields, on a ship that cannot cloak. Engaged with shields lowered and raised, asked of a ship without a device: cloak state and power settings the same on both screens; the Sovereign has no cloak on either, in three pairs (scene cloaks 3, cn1-cloaks to cn3-cloaks). The other ship's lock on it goes when it cloaks and is back after the decloak, the same in those runs. To do: the shields going down themselves

**Test or tool:** tests/test_cloak_shield_delay.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | engaged with shields lowered and raised, asked of a ship without a device | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | Cloak state and power settings the same on both screens; the Sovereign has no cloak on either |
| 2026-12-28 | engaged with shields lowered and raised, asked of a ship without a device | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | Cloak state and power settings the same on both screens; the Sovereign has no cloak on either |
| 2026-12-28 | engaged with shields lowered and raised, asked of a ship without a device | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | Cloak state and power settings the same on both screens; the Sovereign has no cloak on either |
| 2026-12-27 | engage and disengage with shields up | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | Cloak state the same |
| 2026-12-27 | engage and disengage with shields up | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | Cloak state the same |
| 2026-12-27 | engage and disengage with shields up | controls 2 d438f5d5 | 3b2e4b5 (bin25) | Matched | Cloak state the same |
