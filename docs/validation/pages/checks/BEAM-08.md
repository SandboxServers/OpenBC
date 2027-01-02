# BEAM-08: Beams do no damage and towing goes on while the shooter's sensors are out, as on the original. Sensor range and nebulae are untried.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Hold a phaser and a tractor beam while the own sensors become disabled or go off, and while the target moves beyond sensor range, in the open and in a nebula

**It passes when:** The host stops the damage while the target is not seen and goes on when it is, at the same moments as the original, though the firing client may go on firing

## Proof

**Undrawn, not proven the same as drawn:** 6 of the 15 runs listed here (scene blindtow, towblind) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Phasers held on a Sovereign without shields while the shooter's sensors go to 0 and back (scene blindbeam 1): the shooter's own game goes on firing its banks, and the host's losses all but stop until the sensors are back. Original, 2 runs with the shields down: hull 92.55 at the end, aimed engine 71.0 to 71.4; ours 2 runs: 92.55 and 70.6; ours without the rule (0593457), 2 runs: 86.7 to 87.1 and 47.8 to 48.6. So it matters for a stock player. To do: sensors damaged or switched off, sensor range, nebulae, the tractor beam in the same run. Scene blindbeam 2, nine pairs on next2 322a169, shields up and down: all matched. To do: a tractor beam, a target beyond sensor range, a nebula Scene towblind 2 (30 December, three pairs, tags UP, pilot with --new-pilot): a tractor hold on a slow ship with the holder's sensors switched off and on; the beam lets go and takes hold again on both. Version 1 (UO) flew the held ship too fast for the beam to hold it, and shows nothing. fights-m0 QB1-3 (blindtow, d9c16759), undrawn: towing with the sensors off matched.

**Finding:** fixed

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** e2a7a74

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-blindtow-QB1-BEAM-08"></a>blindtow-QB1-BEAM-08<br><a id="run-blindtow-QB2-BEAM-08"></a>blindtow-QB2-BEAM-08<br><a id="run-blindtow-QB3-BEAM-08"></a>blindtow-QB3-BEAM-08 | 2027-01-01 | tractor with the sensors switched off | blindtow 1 c0edbf33 | original 1.1 dedicated server 81d884e1922c | d9c16759 | Matched | towing goes the same with the shooter's sensors at nothing, all three matched |
| <a id="run-UP2-towblind"></a>UP2-towblind<br><a id="run-UP3-towblind"></a>UP3-towblind | 2026-12-30 | tractor hold with the holder’s sensors off and on | towblind 2 a1de834e | original 1.1 dedicated server 81d884e1922c | 0bf80ace (towblind) 55508a5d4a9a | Inconclusive | The beam lets go and takes hold again on both; ours also had the ships touch just as the sensors went off. |
| <a id="run-UP1-towblind"></a>UP1-towblind | 2026-12-30 | tractor hold with the holder’s sensors off and on | towblind 2 a1de834e | original 1.1 dedicated server 81d884e1922c | 0bf80ace (towblind) 55508a5d4a9a | Matched | The beam lets go with the sensors off and takes hold again with them on, on both. |
| <a id="run-mn1"></a>mn1<br><a id="run-mn3"></a>mn3<br><a id="run-mn6"></a>mn6<br><a id="run-mn9"></a>mn9 | 2026-12-28 | blindbeam 2 | blindbeam 2 5c373c4d | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 10 steps, 3 runs of the original |
| <a id="run-mn2"></a>mn2<br><a id="run-mn4"></a>mn4<br><a id="run-mn5"></a>mn5<br><a id="run-mn7"></a>mn7<br><a id="run-mn8"></a>mn8 | 2026-12-28 | blindbeam 2 | blindbeam 2 5c373c4d | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 10 steps, 6 runs of the original |
