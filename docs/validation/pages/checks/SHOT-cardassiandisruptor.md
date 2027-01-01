# SHOT-cardassiandisruptor: Only Cardassian bases carry this weapon, and no multiplayer game of the original puts one there.

[All checks](../README.md) > [Projectile inventory](../categories/projectile-inventory.md) > SHOT-cardassiandisruptor

> [!NOTE]
> **Prefinal**: this check is out of reach in dedicated multiplayer, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** cardassiandisruptor — Identify every stock launcher and ammo slot. Fire at stationary, lateral and turning targets, then miss

**It passes when:** Compare launcher, speed, guidance, lifespan, impact, damage, depletion and observer creation. Document unused definitions

## Proof

Out of reach in dedicated multiplayer. Audit 31 December of the stock game's scripts: only ships/Hardpoints/cardoutpost.py, cardstarbase.py and cardstation.py name Tactical.Projectiles.CardassianDisruptor. No multiplayer mission or map creates an outpost, the Cardassian starbase or station, or a Kessok mine: the only ship a mission script creates is FedStarbase (Multiplayer/Episode/Mission5/Mission5.py:1447); Mission1-3 and 5 create the player's ship from the menu; no file under Systems/Multi*, Albirea or Poseidon names one. A player's ship comes only from the menu, species 1 to 15 (MissionMenusShared.py:1060, MAX_FLYABLE_SHIPS=16; g_iSpecies is set only by those buttons and Mission3's reset to 0).

**Test or tool:** data/vanilla-1.1/projectiles/cardassiandisruptor.json
