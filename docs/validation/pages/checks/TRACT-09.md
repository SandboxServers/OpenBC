# TRACT-09: Not tested: two battery limits on the tractor beam are decided by each machine from its own copy.

[All checks](../README.md) > [Tractor beams](../categories/tractor-beams.md) > TRACT-09

> [!WARNING]
> **Open. This is not final.** Not looked at yet. What follows is the proof so far.

**How it is known:** Recorded notes, no paired runs.

## What is checked

**Do:** Start a tractor beam at 6 and at 4 percent of the main battery, then hold one while the battery falls through 1 percent with the backup full

**It passes when:** Start refused under 5 percent, beam ends under 1 percent, backup does not count, same moment on host and observers

## Proof

Two limits of the main battery decide on each machine by its own copy. TRACT-01 and TRACT-08 do not name them

**Note:** Found by the source audit of 2026-12-27
