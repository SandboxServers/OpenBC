# SHOT-pulsedisruptor: At a standing, turning and circling Galaxy without shields, 15 and 60 away, as many bolts hit on ours as on the original. Speed, steering and lifetime are not compared one by one.

[All checks](../README.md) > [Projectile inventory](../categories/projectile-inventory.md) > SHOT-pulsedisruptor

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** pulsedisruptor — Identify every stock launcher and ammo slot. Fire at stationary, lateral and turning targets, then miss

**It passes when:** Compare launcher, speed, guidance, lifespan, impact, damage, depletion and observer creation. Document unused definitions

## Proof

Fired in the roster scenes and, for ships that carry it, the weapon scenes shots1 3, shots2 2 and shots3 3 (stationary, crossing and turning targets), 3 runs each. To do: its own speed, guidance and lifespan are not compared one by one; two torpedo readings on a Sovereign differ in shots2 and shots3 (with combat) 30 December, scenes pulsehit15 and pulsehit60 (tags VI and VJ, 3 pairs each, flown undrawn): a Bird-of-Prey, every damage event logged by the original's host (pilot with a scoring log, handed in with --new-pilot) and by our server. Hits of bolts fired, original and ours: standing 162/162 and 162/162 at both distances; turning 148/148 and 150/150 at 15, 144/148 and 144/148 at 60; circling 91/91 and 93/93 at 15, 60/110 and 63/110 at 60. This bolt has no guidance, as every stock one; a mod's guided bolt takes another branch of the original and is not covered.

**Test or tool:** data/vanilla-1.1/projectiles/pulsedisruptor.json
