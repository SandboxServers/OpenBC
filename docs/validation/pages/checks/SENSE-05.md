# SENSE-05: Phasers aimed at a single system mostly damage the same things on both servers, but when aimed at the warp core ours damages a different system from the original. Destroyed parts are not tried.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-05

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Aim hull, child system, damaged and destroyed part then switch hulls

**It passes when:** Check aim offset, legal selection, line of sight, range, actual impact and clearing stale part

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene aimparts) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Scene aimparts 5, three pairs (fights-sweeps aq81 to aq83, build 22db5c8e): aim sensor array, port warp, warp core, switch ships and back. Fire messages and positions identical on both; warp core volleys damage other systems on ours (3 of 3). Cause, from the combat damage stream: our hull's cell grid counts the beam's hit on the neck (y 0.66), the original's host logs it at 0.035 0.398 0 and damages core, sensor and cloak; the aim bytes are right. Not mended yet. Versions 1 to 4 had shields up and measured nothing. Not tried: destroyed part, range and line of sight

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-aq81-aimparts"></a>aq81-aimparts<br><a id="run-aq82-aimparts"></a>aq82-aimparts<br><a id="run-aq83-aimparts"></a>aq83-aimparts | 2026-12-30 | aimed phasers: sensor, warp nacelle, warp core, switch ships | aimparts 5 fa0680aa | 81d884e1922c | 22db5c8e aim parts 8ef76cdcd12e | Different | sensor and nacelle volleys damage the same systems; after aiming at the warp core the original damages other systems than after the nacelle, ours the same ones as after the nacelle |
