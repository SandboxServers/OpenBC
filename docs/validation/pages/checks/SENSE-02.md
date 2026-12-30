# SENSE-02: Sensor power, and sensors switched off, change what a ship sees the same way on both servers. Sensors damaged by weapons must be flown again.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-02

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Damage, switch off, restore and boost sensors mid-identification

**It passes when:** Compare visibility, lock, selection, targeting and cancellations on both clients

## Proof

Scenes approach50, approach125 and approachoff 1, three pairs each, no teleports. 50 percent: near at 590; 125: in range at 2995, visible from 3300 (above 120 percent); off: nothing seen down to 862, seen and identified once back at 100. Alike on both. burnleave (burned sensors) did not hit: no result. To do: sensor damage, flown; the sense2 readings came after 'beside' moves

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-sv3-sense2"></a>sv3-sense2 | 2026-12-29 | sensors boosted and burned | sense2 6 7c07046c | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | Above 120 percent an unknown ship is seen; identification broken off still completes; range after the burns 979 on the original, 1023 on ours |
| <a id="run-sv2-sense2"></a>sv2-sense2 | 2026-12-29 | sensors boosted and burned | sense2 6 7c07046c | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | Above 120 percent an unknown ship is seen; identification broken off still completes; range after the burns 1054 on the original, 1029 on ours |
| <a id="run-sv1-sense2"></a>sv1-sense2 | 2026-12-29 | sensors boosted and burned | sense2 6 7c07046c | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | Above 120 percent an unknown ship is seen; identification broken off still completes; range after the burns 966 on the original, 1042 on ours |
