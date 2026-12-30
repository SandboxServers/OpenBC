# SENSE-04: The target keys pick the same ships on both servers, and neither updates a ship more often for being targeted. Friend and enemy keys and losing a target are not yet tried.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Cycle nearest, next, previous, friendly, hostile, clear and switch while holding fire

**It passes when:** Record old versus new target, host processing, update rate, target loss and selected bank

## Proof

**Undrawn, not proven the same as drawn:** Every run listed here (scene targetkeys) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Scene targetkeys 1, three pairs (fights-sweeps tk1 to tk3, build 22db5c8e, three clients, team game, enemy 300 and friend 600 ahead): next, previous, nearest, clear, naming a ship, switching with phasers held: Alpha's target the same after every key. Updates counted from Alpha's packets: 2.0 a second about the ship at 300, 1.1 about the one at 600, targeted or not, though IsUpdateDue reads as if the target got the full rate (inferred: the host is not told the target). Ours spaces the 2 a second updates less evenly (484 to 515 ms, one early at a target change); rate alike. Not tried: friendly and hostile keys, target loss, selected bank

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-tk1-targetkeys"></a>tk1-targetkeys<br><a id="run-tk2-targetkeys"></a>tk2-targetkeys<br><a id="run-tk3-targetkeys"></a>tk3-targetkeys | 2026-12-30 | target keys, enemy 300 and friend 600 | targetkeys 1 ce35f685 | 81d884e1922c | 22db5c8e target keys 8ef76cdcd12e | Matched | Alpha's target after every key the same on both; updates to Alpha 2.0 a second about the ship at 300 and 1.1 about the one at 600, targeted or not |
