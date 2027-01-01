# SHOT-pulsedisruptor: 1 January 2027: flight, damage and torpedo counts as the original; what the hits do to shields and parts differs in places. Exact depletion needs a single-shot scene.

[All checks](../README.md) > [Projectile inventory](../categories/projectile-inventory.md) > SHOT-pulsedisruptor

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** pulsedisruptor — Identify every stock launcher and ammo slot. Fire at stationary, lateral and turning targets, then miss

**It passes when:** Compare launcher, speed, guidance, lifespan, impact, damage, depletion and observer creation. Document unused definitions

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 9 runs listed here (scene pulsehit15, pulsehit60) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Fired in the roster scenes and, for ships that carry it, the weapon scenes shots1 3, shots2 2 and shots3 3 (stationary, crossing and turning targets), 3 runs each. To do: its own speed, guidance and lifespan are not compared one by one; two torpedo readings on a Sovereign differ in shots2 and shots3 (with combat) 30 December, scenes pulsehit15 and pulsehit60 (tags VI and VJ, 3 pairs each, flown undrawn): a Bird-of-Prey, every damage event logged by the original's host (pilot with a scoring log, handed in with --new-pilot) and by our server. Hits of bolts fired, original and ours: standing 162/162 and 162/162 at both distances; turning 148/148 and 150/150 at 15, 144/148 and 144/148 at 60; circling 91/91 and 93/93 at 15, 60/110 and 63/110 at 60. This bolt has no guidance, as every stock one; a mod's guided bolt takes another branch of the original and is not covered.

**Test or tool:** data/vanilla-1.1/projectiles/pulsedisruptor.json

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-inv1-shots2-pulsedisruptor"></a>inv1-shots2-pulsedisruptor<br><a id="run-inv2-shots2-pulsedisruptor"></a>inv2-shots2-pulsedisruptor<br><a id="run-inv3-shots2-pulsedisruptor"></a>inv3-shots2-pulsedisruptor | 2027-01-01 | 124a3331 shots2 | shots2 2 a75e724f | 81d884e1922c | 124a3331 3d65a9068905 | Inconclusive | Speed, turning, life, damage, shots seen and torpedo counts as the original; the scene's impact readings differ: confirmed 8 of 10: shields 0 and 5, part 31 |
| <a id="run-VJ1-pulsehit60"></a>VJ1-pulsehit60<br><a id="run-VJ2-pulsehit60"></a>VJ2-pulsehit60<br><a id="run-VJ3-pulsehit60"></a>VJ3-pulsehit60 | 2026-12-30 | standing, turning and circling target 60 away | pulsehit60 1 d7ee7b4e | original 1.1 dedicated server 81d884e1922c | bf0aa04a (bin70) be63c81b32bc | Matched | As many bolts hit, by each host log of damage events, within 3 when circling. |
| <a id="run-VI1-pulsehit15"></a>VI1-pulsehit15<br><a id="run-VI2-pulsehit15"></a>VI2-pulsehit15<br><a id="run-VI3-pulsehit15"></a>VI3-pulsehit15 | 2026-12-30 | standing, turning and circling target 15 away | pulsehit15 1 dd16bee3 | original 1.1 dedicated server 81d884e1922c | bf0aa04a (bin70) be63c81b32bc | Matched | As many bolts hit on both, by each host log of damage events. |
