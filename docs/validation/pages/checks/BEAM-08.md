# BEAM-08: Beams do no damage while the shooter's sensors are out, on both. Sensor range, nebulae and the tractor are untried.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Hold a phaser and a tractor beam while the own sensors become disabled or go off, and while the target moves beyond sensor range, in the open and in a nebula

**It passes when:** The host stops the damage while the target is not seen and goes on when it is, at the same moments as the original, though the firing client may go on firing

## Proof

Phasers held on a Sovereign without shields while the shooter's sensors go to 0 and back (scene blindbeam 1): the shooter's own game goes on firing its banks, and the host's losses all but stop until the sensors are back. Original, 2 runs with the shields down: hull 92.55 at the end, aimed engine 71.0 to 71.4; ours 2 runs: 92.55 and 70.6; ours without the rule (0593457), 2 runs: 86.7 to 87.1 and 47.8 to 48.6. So it matters for a stock player. To do: sensors damaged or switched off, sensor range, nebulae, the tractor beam in the same run. Scene blindbeam 2, nine pairs on next2 322a169, shields up and down: all matched. To do: a tractor beam, a target beyond sensor range, a nebula

**Finding:** fixed

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** e2a7a74

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-mn1"></a>mn1<br><a id="run-mn3"></a>mn3<br><a id="run-mn6"></a>mn6<br><a id="run-mn9"></a>mn9 | 2026-12-28 | blindbeam 2 | blindbeam 2 5c373c4d | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 10 steps, 3 runs of the original |
| <a id="run-mn2"></a>mn2<br><a id="run-mn4"></a>mn4<br><a id="run-mn5"></a>mn5<br><a id="run-mn7"></a>mn7<br><a id="run-mn8"></a>mn8 | 2026-12-28 | blindbeam 2 | blindbeam 2 5c373c4d | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 10 steps, 6 runs of the original |
