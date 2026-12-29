# POWER-05: Switching shields off, changing their power and switching on looks the same, also to a newcomer. Power demand reports are not checked.

[All checks](../README.md) > [Engineering and resource accounting](../categories/engineering-and-resource-accounting.md) > POWER-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Switch off at 75 percent, change allocation while off, then restore and join

**It passes when:** Compare switch state, demand, retained setting, signed spawn representation and periodic updates

## Proof

Shields switched off at 75 percent, set to 50 while off, somebody joins, switched on: switch state and settings the same on both screens, the newcomer's too; raising sets 100, in three pairs (scene recharge 4, rf1-recharge to rf3-recharge). To do: the power demanded and the periodic reports

**Test or tool:** tests/test_power_replication.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | shields switched off at 75 percent, set to 50 while off, somebody joins, switched on | recharge 4 3802d644 | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | Switch state and settings the same on both screens, the newcomer's too; raising sets 100 |
| 2026-12-28 | shields switched off at 75 percent, set to 50 while off, somebody joins, switched on | recharge 4 3802d644 | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | Switch state and settings the same on both screens, the newcomer's too; raising sets 100 |
| 2026-12-28 | shields switched off at 75 percent, set to 50 while off, somebody joins, switched on | recharge 4 3802d644 | work/combat-damage b26517d (combat10) 40ef107ce37b | Matched | Switch state and settings the same on both screens, the newcomer's too; raising sets 100 |
