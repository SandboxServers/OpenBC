# SENSE-01: Two ships find and identify each other at the same distances and after the same 4 seconds on our server as on the original. Not yet tried with ships flying across those distances.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Approach detection and identification boundaries slowly then leave and return

**It passes when:** Compare contact, range, known status, identification delay, loss and reacquisition

## Proof

Scene sense1 2, three pairs: detection within 2400, identification within 1200, loss and reacquisition, an identified ship staying visible beyond range, the same at every step. Identification takes 4.0 s after coming within 1200, in all six runs. To do: ships were placed, not flown across the boundaries

**Test or tool:** tools/stock_controls.py

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-28 | Sovereign at distances | sense1 2 8e9e6497 | c57a110 (sweeps-bin-5) c5674883c692 | Matched | Range, visible, near, far, known and the target the same at all 21 steps (tools/sense_table.py) |
| 2026-12-28 | Sovereign at distances | sense1 2 8e9e6497 | c57a110 (sweeps-bin-5) c5674883c692 | Matched | Range, visible, near, far, known and the target the same at all 21 steps (tools/sense_table.py) |
| 2026-12-28 | Sovereign at distances | sense1 2 8e9e6497 | c57a110 (sweeps-bin-5) c5674883c692 | Matched | Range, visible, near, far, known and the target the same at all 21 steps (tools/sense_table.py) |
