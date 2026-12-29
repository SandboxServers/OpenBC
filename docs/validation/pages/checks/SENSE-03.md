# SENSE-03: Inside a nebula a ship sees much less far, the same on our server as on the original. Probes and scans are not yet tried.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Check probe and scan controls if selectable, including inside a nebula

**It passes when:** Identify local-only effects, reveal radius, duration, shared contact and cleanup

## Proof

Scene nebula1 1 and 2 (map 5), three pairs each, every reading alike: at 100 percent seen at 1150 and not at 1250 (range shown stays 2400); at 125 percent not seen at 1450. To do: probes and scans (the pilot has no order for them); where the limit is at 125 percent; map 6's nebula

**Note:** Only maps 5 and 6 have nebulae. Our server's own sight test (bc_ship_sees_target) uses the full range in a nebula, so it is more lenient than a client

**Test or tool:** tools/stock_controls.py

## Paired runs

| Date | Variant | Scene | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|
| 2026-12-29 | nebula limits | nebula1 2 3b5b43c8 | 53602b3 nebula limits bcb8caf17cd7 | Matched | Alike at all 11 steps: seen at 1150, not at 1250; at 125 percent not at 1450 or 1550, range shown 3000; near once set stayed at 650 and 1150 (tools/sense_table.py) |
| 2026-12-29 | nebula limits | nebula1 2 3b5b43c8 | 53602b3 nebula limits bcb8caf17cd7 | Matched | Alike at all 11 steps: seen at 1150, not at 1250; at 125 percent not at 1450 or 1550, range shown 3000; near once set stayed at 650 and 1150 (tools/sense_table.py) |
| 2026-12-29 | nebula limits | nebula1 2 3b5b43c8 | 53602b3 nebula limits bcb8caf17cd7 | Matched | Alike at all 11 steps: seen at 1150, not at 1250; at 125 percent not at 1450 or 1550, range shown 3000; near once set stayed at 650 and 1150 (tools/sense_table.py) |
| 2026-12-29 | nebula version 1 | nebula1 1 80542b64 | 53602b3 nebula bcb8caf17cd7 | Matched | Visible, near, far, known and the range alike at all 10 steps: in the nebula seen at 1100, not at 2300 or 2600, not at 2600 at 125 percent (tools/sense_table.py) |
| 2026-12-29 | nebula version 1 | nebula1 1 80542b64 | 53602b3 nebula bcb8caf17cd7 | Matched | Visible, near, far, known and the range alike at all 10 steps: in the nebula seen at 1100, not at 2300 or 2600, not at 2600 at 125 percent (tools/sense_table.py) |
| 2026-12-29 | nebula version 1 | nebula1 1 80542b64 | 53602b3 nebula bcb8caf17cd7 | Matched | Visible, near, far, known and the range alike at all 10 steps: in the nebula seen at 1100, not at 2300 or 2600, not at 2600 at 125 percent (tools/sense_table.py) |
