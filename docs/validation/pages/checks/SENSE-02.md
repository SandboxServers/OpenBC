# SENSE-02: Sensor power, sensors off and sensors damaged by phasers change what a ship sees alike on both servers. Where a damaged array loses a ship is not yet measured.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Damage, switch off, restore and boost sensors mid-identification

**It passes when:** Compare visibility, lock, selection, targeting and cancellations on both clients

## Proof

**Undrawn, not proven the same as drawn:** 15 of the 18 runs listed here (scene approach125, approach50, approachoff, burnleave) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Scenes approach50, approach125 and approachoff 1, three pairs each, no teleports. 50 percent: near at 590; 125: in range at 2995, visible from 3300 (above 120 percent); off: nothing seen down to 862, seen and identified once back at 100. Alike on both. burnleave 1 did not hit. burnleave 2 (bm1 to bm3): range falls with each volley from 1600, original to 1148, 1148, 1060, ours to 1136 in all three; hull 57.65, 57.65, 49.41 against 56.47, 56.47, 56.86. No difference: on average ours took slightly less (hull left 56.6 against 54.9) and the two overlap volley by volley; the late spread is whether one more volley's tail lands (read by the combat stream too). The array is repaired on the way out, so where a damaged array loses a ship is not measured. To do: that; the sense2 readings came after 'beside' moves

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-sv3-sense2"></a>sv3-sense2 | 2026-12-29 | sensors boosted and burned | sense2 6 7c07046c | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | Above 120 percent an unknown ship is seen; identification broken off still completes; range after the burns 979 on the original, 1023 on ours |
| <a id="run-sv2-sense2"></a>sv2-sense2 | 2026-12-29 | sensors boosted and burned | sense2 6 7c07046c | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | Above 120 percent an unknown ship is seen; identification broken off still completes; range after the burns 1054 on the original, 1029 on ours |
| <a id="run-sv1-sense2"></a>sv1-sense2 | 2026-12-29 | sensors boosted and burned | sense2 6 7c07046c | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | Above 120 percent an unknown ship is seen; identification broken off still completes; range after the burns 966 on the original, 1042 on ours |
| <a id="run-lv1-approachoff"></a>lv1-approachoff<br><a id="run-lv2-approachoff"></a>lv2-approachoff<br><a id="run-lv3-approachoff"></a>lv3-approachoff | 2026-12-29 | sensors off and back on | approachoff 1 c6473c01 | 81d884e1922c | e2d19788 leave and off f14b919438a5 | Matched | every step reads the same on both (tools/sense_table.py): nothing seen down to 862 while off; seen and identified once back at 100 |
| <a id="run-bm1-burnleave"></a>bm1-burnleave<br><a id="run-bm2-burnleave"></a>bm2-burnleave<br><a id="run-bm3-burnleave"></a>bm3-burnleave | 2026-12-29 | sensors burned by phasers | burnleave 2 320d5540 | 81d884e1922c | e2d19788 burned 2 f14b919438a5 | Inconclusive | on both the range falls in steps with each volley from 1600: original ends at 1148, 1148, 1060, ours at 1136 three times; flown away it reads 1600 again |
| <a id="run-bl1-burnleave"></a>bl1-burnleave<br><a id="run-bl2-burnleave"></a>bl2-burnleave<br><a id="run-bl3-burnleave"></a>bl3-burnleave | 2026-12-29 | sensors burned, version 1 (no hit) | burnleave 1 5c788d48 | 81d884e1922c | e2d19788 burned f14b919438a5 | Inconclusive | the phasers never hit: range stayed 1600 |
| <a id="run-ap1-approach50"></a>ap1-approach50<br><a id="run-ap2-approach50"></a>ap2-approach50<br><a id="run-ap3-approach50"></a>ap3-approach50 | 2026-12-29 | sensor power 50 | approach50 1 a1815e40 | 81d884e1922c | e2d19788 approach f14b919438a5 | Matched | every step reads the same on both (tools/sense_table.py): range 1200, near by 500 |
| <a id="run-ap1-approach125"></a>ap1-approach125<br><a id="run-ap2-approach125"></a>ap2-approach125<br><a id="run-ap3-approach125"></a>ap3-approach125 | 2026-12-29 | sensor power 125 | approach125 1 aa3a57da | 81d884e1922c | e2d19788 approach f14b919438a5 | Matched | every step reads the same on both (tools/sense_table.py): range 3000; visible from 3300, near from about 2645 |
