# SENSE-03: A nebula bends the distance sensors measure, through a fault of the original: a ship may be lost at half range or seen much farther. Our server's ships and captains now do the same.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Check probe and scan controls if selectable, including inside a nebula

**It passes when:** Identify local-only effects, reveal radius, duration, shared contact and cleanup

## Proof

Source: SetClass::GetDistance adds (factor-1) x the part inside, per nebula; SphereDistanceModifier::ModifyDistance takes one length from the far end, so the part can be negative. Flown on the original, map 5 at 0.5: target in the nebula lost at 1167 (formula 1158), watcher inside kept a ship to 2887 (formula: never lost); scene nebula7 3 flights: from the middle a ship 5000 away is identified, the reverse sees nothing; at 2 (changed lab copy, mod neb2, node2, 3 flights) the exact reverse, so a distance below zero is real. Server: bc_world_seen_distance, tests with computed numbers (work/nebula-rule). Probe button greyed. To do: a server-flown ship seen flying; scans

**Note:** Only maps 5 and 6 have nebulae. A watcher inside read ships in range even at 5000; why is not known

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-ps1-probe1"></a>ps1-probe1<br><a id="run-ps2-probe1"></a>ps2-probe1<br><a id="run-ps3-probe1"></a>ps3-probe1 | 2026-12-29 | probe version 2 | probe1 2 349b17cd | 81d884e1922c | 53602b3 probe reveal bcb8caf17cd7 | Different | The owner sees a far ship through the probe at 800, knows it at 400 and keeps it at 1500, alike on both (sense_table.py); the other player sees the probe on the original server only (new pilot order 'probe') |
| <a id="run-pr1-probe1"></a>pr1-probe1<br><a id="run-pr2-probe1"></a>pr2-probe1<br><a id="run-pr3-probe1"></a>pr3-probe1 | 2026-12-29 | probe version 1 | probe1 1 8b667c57 | 81d884e1922c | 53602b3 probe bcb8caf17cd7 | Different | The other player's sensors list the probe at 1500 on the original server and never on ours, which drops the probe's 0x02 (server.log); the owner's side alike; the probe stays at its launch point (new pilot order 'probe') |
| <a id="run-nf1-nebula1"></a>nf1-nebula1<br><a id="run-nf2-nebula1"></a>nf2-nebula1<br><a id="run-nf3-nebula1"></a>nf3-nebula1 | 2026-12-29 | nebula limits | nebula1 2 3b5b43c8 | 81d884e1922c | 53602b3 nebula limits bcb8caf17cd7 | Inconclusive | Alike at all 11 steps: seen at 1150, not at 1250; at 125 percent not at 1450 or 1550, range shown 3000; near once set stayed at 650 and 1150 (tools/sense_table.py) |
| <a id="run-ne1-nebula1"></a>ne1-nebula1<br><a id="run-ne2-nebula1"></a>ne2-nebula1<br><a id="run-ne3-nebula1"></a>ne3-nebula1 | 2026-12-29 | nebula version 1 | nebula1 1 80542b64 | 81d884e1922c | 53602b3 nebula bcb8caf17cd7 | Inconclusive | Visible, near, far, known and the range alike at all 10 steps: in the nebula seen at 1100, not at 2300 or 2600, not at 2600 at 125 percent (tools/sense_table.py) |
