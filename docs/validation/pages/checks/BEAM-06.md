# BEAM-06: Low-power phasers now damage an unshielded hull as much as on the original. A part with nothing else in reach is untried.

[All checks](../README.md) > [Phasers and bank behavior](../categories/phasers-and-bank-behavior.md) > BEAM-06

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Seen without a run of the original to compare with.

## What is checked

**Do:** Hold phasers at the lowest level on a subsystem, then on bare hull, with the shields down

**It passes when:** The hull loses nothing while another part is in reach and takes the damage when none is

## Proof

Aimed at the impulse engine of a Sovereign without shields (scene lowphasers 3 and 4): at low power the hull of the original loses health all the same (93.3 percent after the burst in both runs where the shields were down), where ours lost none; its host stores a remote player's level and never sets the banks (PhaserSystem.cpp#L462). Ours now spares no hull: three runs gave 93.3 and the engine 73.7, against 93.3 and 73.3 to 74.1. The expected result of this check is what the engine does for the host's own ships, which a dedicated server has none of. To do: a part with nothing else in reach. Scene lowphasers 5, nine pairs on next2 322a169, shields up and down: all matched. To do: the beam aimed at bare hull

**Finding:** fixed

**Note:** Found by the source audit of 2026-12-27

**Fixed or seen in:** 51dbbc4

## Runs with no comparison

These have no run of the original beside them. They show what was seen, not that it is the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-mn4"></a>mn4<br><a id="run-mn8"></a>mn8<br><a id="run-mn9"></a>mn9 | 2026-12-28 | lowphasers 5 | lowphasers 5 405cbdca | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 11 steps, 5 runs of the original |
| <a id="run-mn1"></a>mn1<br><a id="run-mn2"></a>mn2<br><a id="run-mn3"></a>mn3<br><a id="run-mn5"></a>mn5<br><a id="run-mn6"></a>mn6<br><a id="run-mn7"></a>mn7 | 2026-12-28 | lowphasers 5 | lowphasers 5 405cbdca | original 1.1 dedicated server 81d884e1922c | next2 322a169 (bin18), 322a169 (bin18) e82a8aa936ee | Matched | MATCHED: 11 steps, 4 runs of the original |
