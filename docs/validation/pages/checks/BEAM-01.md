# BEAM-01: Phaser levels are reported the same, also switched during fire; one short press did 0.39 percent more hull damage on ours in two of three pairs.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Switch through all levels before and during continuous fire

**It passes when:** Compare damage, drain, duration, minimum firing charge, cooldown and replication

## Proof

**Undrawn, not proven the same as drawn:** 3 of the 6 runs listed here (scene beamlevels) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Levels set before firing: each phaser level set is reported the same, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: switching during continuous fire; drain and damage by level fights-m0 MB1-3 (beamlevels, d9c16759), undrawn: one matched, two to be confirmed by that hull figure.

**Test or tool:** tests/test_weapon_cadence.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-beamlevels-MB1-BEAM-01"></a>beamlevels-MB1-BEAM-01<br><a id="run-beamlevels-MB2-BEAM-01"></a>beamlevels-MB2-BEAM-01<br><a id="run-beamlevels-MB3-BEAM-01"></a>beamlevels-MB3-BEAM-01 | 2027-01-01 | levels switched while firing | beamlevels 1 77a56be6 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Inconclusive | one pair matched; in two, after the first short press, Beta has 99.61 percent hull where the originals have 100 |
| <a id="run-z1-controls"></a>z1-controls<br><a id="run-z2-controls"></a>z2-controls<br><a id="run-z3-controls"></a>z3-controls | 2026-12-27 | levels set before firing | controls 2 d438f5d5 | original 1.1 dedicated server | 3b2e4b5 (bin25) | Matched | Each phaser level set is reported the same |
