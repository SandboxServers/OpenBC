# TRACT-04: The tractor beam works on ours, but its shortest and longest range are not tried.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-04

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Pull across shortest and longest legal range

**It passes when:** Measure closing rate, force cap and near-contact behavior

## Proof

The beam works on the server since 7a31228, and pulls as on the original in TRACT-02. This case itself is to do

**Test or tool:** tools/stock_controls.py

**Issue:** 213
