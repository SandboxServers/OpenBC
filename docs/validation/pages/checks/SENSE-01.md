# SENSE-01: Ships find, identify and lose each other at the same distances and after the same 4 seconds on both servers. An identified ship stays visible beyond range.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Approach detection and identification boundaries slowly then leave and return

**It passes when:** Compare contact, range, known status, identification delay, loss and reacquisition

## Proof

Scenes approach 1 and leaveback 2, three pairs each on a lab node, no teleports: in range at 2393 (2400), near at 1192, identified 4.0 s later; flying away, out of range and near at 2405 with the ship still visible and known. Alike in all flights. Earlier sense1 runs used 'beside' moves and count only as like for like. To do: runs rows for these flights

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-so1-sense1"></a>so1-sense1<br><a id="run-so2-sense1"></a>so2-sense1<br><a id="run-so3-sense1"></a>so3-sense1 | 2026-12-28 | Sovereign at distances | sense1 2 8e9e6497 | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | Range, visible, near, far, known and the target the same at all 21 steps (tools/sense_table.py) |
