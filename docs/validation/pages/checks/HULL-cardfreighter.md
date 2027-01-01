# HULL-cardfreighter: No player of the original can get this ship: its menu stops one short of it. Forced in by our test pilot, our server took it, the original's menu script failed.

[All checks](../README.md) > [Ship roster](../categories/ship-roster.md) > HULL-cardfreighter

> [!NOTE]
> **Prefinal**: this check is out of reach in dedicated multiplayer, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** cardfreighter — Establish availability and team. Spawn, maneuver, fire every group, take damage, repair, die, respawn and join late

**It passes when:** Verify species, shape, child IDs, arcs, all six faces, special abilities, HP and snapshots. Document unavailable selections

## Proof

Out of reach in dedicated multiplayer. Audit 31 December of the stock game's scripts: the ship menu makes buttons for species 1 to 15 only (Multiplayer/MissionMenusShared.py:1060, range(1, MAX_FLYABLE_SHIPS), SpeciesToShip.py:51 = 16; CARDFREIGHTER = 16), g_iSpecies is set only by those buttons (SelectSpecies, line 1732) and no mission script creates a freighter. Forced by the pilot (scene kind16, branch work/ship-kind16), one pair: the original's menu script fails on 16, ours takes the ship; only a changed client could ask for it.

**Test or tool:** data/vanilla-1.1/ships/cardfreighter/ship.json
