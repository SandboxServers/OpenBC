# CLOAK-06: A newcomer sees a hidden ship the same on both. Joining during the fade in or out is not tried.

[All checks](../README.md) > [Cloaking and visibility](../categories/cloaking-and-visibility.md) > CLOAK-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Join during fade, fully hidden and appearing

**It passes when:** Compare visibility, targeting, gear, health and correction after first full cycle

## Proof

Somebody joins while it is fully hidden: the newcomer sees the same cloak state, gear and health, also after the decloak, in three pairs (scene cloaks 3, cn1-cloaks to cn3-cloaks). To do: joining during the fade and while appearing, targeting

**Test or tool:** tests/test_cloak_shield_delay.c

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | somebody joins while it is fully hidden | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | The newcomer sees the same cloak state, gear and health, also after the decloak |
| 2026-12-28 | somebody joins while it is fully hidden | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | The newcomer sees the same cloak state, gear and health, also after the decloak |
| 2026-12-28 | somebody joins while it is fully hidden | cloaks 3 853399bb | work/combat-damage 15a6f8f (combat8) a477528773c3 | Matched | The newcomer sees the same cloak state, gear and health, also after the decloak |
