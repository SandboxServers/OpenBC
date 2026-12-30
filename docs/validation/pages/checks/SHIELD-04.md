# SHIELD-04: A player in the stock game cannot move shield charge between facings: there is no reinforce, balance or redistribute action.

[All checks](../README.md) > [Shields](../categories/shields.md) > SHIELD-04

> [!NOTE]
> **Prefinal**: this check is out of reach in dedicated multiplayer, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Use every reachable reinforce, balance and redistribute action with uneven reserves

**It passes when:** Compare donor faces, recipients, limits, conservation and timing

## Proof

Read, not flown: ShieldClass::RedistributeShields has no caller in the game's code nor in any of its scripts (only the script wrapper in App.py), and no event, key or menu reaches it (ShieldClass.cpp, ShieldsDisplay.cpp, Bridge scripts). Nothing else passes charge between facings: what a full raised facing has no use for is lost (Update ignores BoostShield's leftover), what a full lowered one has no use for goes back to the battery. Ours does both (bc_combat_shield_tick, charge_lowered_shields). A mod's script could call the function; no mod was looked at for it.

**Test or tool:** tests/test_combat_damage.c
