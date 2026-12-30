# SENSE-01: Two ships find and identify each other the same on both servers when moved by the lab. How far that is, is not established: moving ships that way does not dependably update what sensors list.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Approach detection and identification boundaries slowly then leave and return

**It passes when:** Compare contact, range, known status, identification delay, loss and reacquisition

## Proof

Scene sense1 2, three pairs: the same readings on both servers at every step. The steps move ships with 'beside', after which the original's sensor lists were later seen to lag or flip, so the distances (2400, 1200) and the 4 s rest on the source, not on these runs. Flown without moves (rangeopen, original only): lost at 2407. To do: identification and loss flown, both servers

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-so1-sense1"></a>so1-sense1<br><a id="run-so2-sense1"></a>so2-sense1<br><a id="run-so3-sense1"></a>so3-sense1 | 2026-12-28 | Sovereign at distances | sense1 2 8e9e6497 | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | Range, visible, near, far, known and the target the same at all 21 steps (tools/sense_table.py) |
