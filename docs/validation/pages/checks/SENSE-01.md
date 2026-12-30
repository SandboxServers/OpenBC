# SENSE-01: Ships find, identify and lose each other at the same distances and after the same 4 seconds on both servers. An identified ship stays visible beyond range.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-01

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Approach detection and identification boundaries slowly then leave and return

**It passes when:** Compare contact, range, known status, identification delay, loss and reacquisition

## Proof

**Undrawn, not proven the same as drawn:** 9 of the 12 runs listed here (scene approach, leaveback) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Scenes approach 1 and leaveback 2, three pairs each on a lab node, no teleports: in range at 2393 (2400), near at 1192, identified 4.0 s later; flying away, out of range and near at 2405 with the ship still visible and known. Alike in all flights. Earlier sense1 runs used 'beside' moves and count only as like for like. Runs rows made

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-lw1-leaveback"></a>lw1-leaveback<br><a id="run-lw2-leaveback"></a>lw2-leaveback<br><a id="run-lw3-leaveback"></a>lw3-leaveback | 2026-12-29 | flown away past range | leaveback 2 6bbe4fcf | 81d884e1922c | e2d19788 leave far f14b919438a5 | Matched | every step reads the same on both (tools/sense_table.py): out of range and near at 3125, still visible and known; identified 4.0 s after near |
| <a id="run-lv1-leaveback"></a>lv1-leaveback<br><a id="run-lv2-leaveback"></a>lv2-leaveback<br><a id="run-lv3-leaveback"></a>lv3-leaveback | 2026-12-29 | flown away, version 1 | leaveback 1 80128b70 | 81d884e1922c | e2d19788 leave and off f14b919438a5 | Matched | every step reads the same on both (tools/sense_table.py): seen, near and known while flying out to 1960 |
| <a id="run-ap1-approach"></a>ap1-approach<br><a id="run-ap2-approach"></a>ap2-approach<br><a id="run-ap3-approach"></a>ap3-approach | 2026-12-29 | flown in, no teleports | approach 1 f265f962 | 81d884e1922c | e2d19788 approach f14b919438a5 | Matched | every step reads the same on both (tools/sense_table.py): range 2400; near at about 1192; identified 4.0 s after |
| <a id="run-so1-sense1"></a>so1-sense1<br><a id="run-so2-sense1"></a>so2-sense1<br><a id="run-so3-sense1"></a>so3-sense1 | 2026-12-28 | Sovereign at distances | sense1 2 8e9e6497 | 81d884e1922c | c57a110 (sweeps-bin-5) c5674883c692 | Inconclusive | Range, visible, near, far, known and the target the same at all 21 steps (tools/sense_table.py) |
