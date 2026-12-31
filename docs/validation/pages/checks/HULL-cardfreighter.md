# HULL-cardfreighter: The original does not offer this ship in its menu. Forced in once, our server accepted it.

[All checks](../README.md) > [Ship roster](../categories/ship-roster.md) > HULL-cardfreighter

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** cardfreighter — Establish availability and team. Spawn, maneuver, fire every group, take damage, repair, die, respawn and join late

**It passes when:** Verify species, shape, child IDs, arcs, all six faces, special abilities, HP and snapshots. Document unavailable selections

## Proof

Not selectable in the original: its ship menu offers species 1 to 15 and its script fails on 16. Forced by the pilot (scene kind16, branch work/ship-kind16), one pair: ours takes the ship (species 16)

**Test or tool:** data/vanilla-1.1/ships/cardfreighter/ship.json
