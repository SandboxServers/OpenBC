# DAMAGE-08: Systems outside the hull are now placed as on the original; after one ramming a rear tractor still ends worse on ours, cause unknown.

[All checks](../README.md) > [Hit resolution and destructive geometry](../categories/hit-resolution-and-destructive-geometry.md) > DAMAGE-08

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Hit the hull next to a system that lies outside the model, such as the Sovereign's Aft Tractor 1

**It passes when:** The same system loses health on both hosts

## Proof

Before 6e85cbf a system outside the hull was tested where it is listed; the original moves the point to the hull, and so loses the Sovereign's Aft Tractor 1. To do: paired runs that look at the systems. Observed difference, its cause inferred (the Valentine battle's recorded messages cut at 39.5 s, three times into each server, fights-m0-lab05, programs of 31c0e1b; a Galaxy rammed): hull and all other systems end alike, but Aft Tractor 1 has 31 percent left on the original and 0 on ours, and the Bridge 4 points less on ours. No shot causes it: each is one more collision report counted on ours. Those three reports lie 0.002, 0.005 and 0.003 game units inside the reach (1.75 for the tractor). Computing in the original's order and precision changes nothing. A ship radius 0.3 percent larger (4.38 for the measured 4.3665) would give 32 and 53 percent; the radius read on the original at spawn is 4.3665, so which input differs is not identified. Not tuned for

**Finding:** fixed

**Note:** Found by the source audit of 2026-12-27

**Issue:** 219

**Fixed or seen in:** 6e85cbf
