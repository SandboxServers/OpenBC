# SHOT-quantumtorpedo: 1 January 2027: flight, damage and torpedo counts as the original; what the hits do to shields and parts differs in places. Exact depletion needs a single-shot scene.

[All checks](../README.md) > [Projectile inventory](../categories/projectile-inventory.md) > SHOT-quantumtorpedo

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** quantumtorpedo — Identify every stock launcher and ammo slot. Fire at stationary, lateral and turning targets, then miss

**It passes when:** Compare launcher, speed, guidance, lifespan, impact, damage, depletion and observer creation. Document unused definitions

## Proof

Fired in the roster scenes and, for ships that carry it, the weapon scenes shots1 3, shots2 2 and shots3 3 (stationary, crossing and turning targets), 3 runs each. To do: its own speed, guidance and lifespan are not compared one by one; two torpedo readings on a Sovereign differ in shots2 and shots3 (with combat)

**Test or tool:** data/vanilla-1.1/projectiles/quantumtorpedo.json

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-inv1-shots1-quantumtorpedo"></a>inv1-shots1-quantumtorpedo<br><a id="run-inv2-shots1-quantumtorpedo"></a>inv2-shots1-quantumtorpedo<br><a id="run-inv3-shots1-quantumtorpedo"></a>inv3-shots1-quantumtorpedo | 2027-01-01 | 124a3331 shots1 | shots1 3 e5108d95 | 81d884e1922c | 124a3331 3d65a9068905 | Inconclusive | Speed, turning, life, damage, shots seen and torpedo counts as the original; the scene's impact readings differ: confirmed 51 of 84; ship paths 4 to 5 units off, which is the scene's timing (world consistency, 1 January) |
