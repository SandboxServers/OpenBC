# SENSE-03: A nebula bends the distance sensors measure, through a fault of the original: a ship may be lost at half range or seen much farther. Our server's ships and captains now do the same.

[All checks](../README.md) > [Sensors, tactical selection and automation](../categories/sensors-tactical-selection-and-automation.md) > SENSE-03

> [!WARNING]
> **In progress. This is not final.** Part of it is shown. Not final. What follows is the proof so far.

**How it is known:** Measured in paired games, not complete.

## What is checked

**Do:** Check probe and scan controls if selectable, including inside a nebula

**It passes when:** Identify local-only effects, reveal radius, duration, shared contact and cleanup

## Proof

**Undrawn, not proven the same as drawn:** 21 of the 33 runs listed here (scene nebula3, nebula4, nebula5, 2 more) flew without a drawn screen, where that is not shown to read the same as a drawn one. These say nothing yet about players who see the game.

Source: SetClass::GetDistance adds (factor-1) x the part inside, per nebula; SphereDistanceModifier::ModifyDistance takes one length from the far end, so the part can be negative. Flown on the original, map 5 at 0.5: target in the nebula lost at 1167 (formula 1158), watcher inside kept a ship to 2887 (formula: never lost); scene nebula7 3 flights: from the middle a ship 5000 away is identified, the reverse sees nothing; at 2 (changed lab copy, mod neb2, 3 flights) the exact reverse, so a distance below zero is real. Server: bc_world_seen_distance, tests with computed numbers (work/nebula-rule). Probe button greyed. To do: a server-flown ship seen flying; scans

**Note:** Only maps 5 and 6 have nebulae. A watcher inside read ships in range even at 5000; why is not known

**Test or tool:** tools/stock_controls.py

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-ps1-probe1"></a>ps1-probe1<br><a id="run-ps2-probe1"></a>ps2-probe1<br><a id="run-ps3-probe1"></a>ps3-probe1 | 2026-12-29 | probe version 2 | probe1 2 349b17cd | 81d884e1922c | 53602b3 probe reveal bcb8caf17cd7 | Different | The owner sees a far ship through the probe at 800, knows it at 400 and keeps it at 1500, alike on both (sense_table.py); the other player sees the probe on the original server only (new pilot order 'probe') |
| <a id="run-pr1-probe1"></a>pr1-probe1<br><a id="run-pr2-probe1"></a>pr2-probe1<br><a id="run-pr3-probe1"></a>pr3-probe1 | 2026-12-29 | probe version 1 | probe1 1 8b667c57 | 81d884e1922c | 53602b3 probe bcb8caf17cd7 | Different | The other player's sensors list the probe at 1500 on the original server and never on ours, which drops the probe's 0x02 (server.log); the owner's side alike; the probe stays at its launch point (new pilot order 'probe') |
| <a id="run-nf1-nebula1"></a>nf1-nebula1<br><a id="run-nf2-nebula1"></a>nf2-nebula1<br><a id="run-nf3-nebula1"></a>nf3-nebula1 | 2026-12-29 | nebula limits | nebula1 2 3b5b43c8 | 81d884e1922c | 53602b3 nebula limits bcb8caf17cd7 | Inconclusive | Alike at all 11 steps: seen at 1150, not at 1250; at 125 percent not at 1450 or 1550, range shown 3000; near once set stayed at 650 and 1150 (tools/sense_table.py) |
| <a id="run-ne51-nebula5"></a>ne51-nebula5<br><a id="run-ne52-nebula5"></a>ne52-nebula5<br><a id="run-ne53-nebula5"></a>ne53-nebula5 | 2026-12-29 | watcher in nebula moving | nebula5 1 d7c7402f | 81d884e1922c | 1a90960b nebula watcher moves e56fffed86eb | Inconclusive | every step reads the same on both (tools/sense_table.py): the sensor lists after each move |
| <a id="run-ne1-nebula1"></a>ne1-nebula1<br><a id="run-ne2-nebula1"></a>ne2-nebula1<br><a id="run-ne3-nebula1"></a>ne3-nebula1 | 2026-12-29 | nebula version 1 | nebula1 1 80542b64 | 81d884e1922c | 53602b3 nebula bcb8caf17cd7 | Inconclusive | Visible, near, far, known and the range alike at all 10 steps: in the nebula seen at 1100, not at 2300 or 2600, not at 2600 at 125 percent (tools/sense_table.py) |
| <a id="run-nd41-nebula4"></a>nd41-nebula4<br><a id="run-nd42-nebula4"></a>nd42-nebula4<br><a id="run-nd43-nebula4"></a>nd43-nebula4 | 2026-12-29 | nebula control | nebula4 1 8867edd2 | 81d884e1922c | 1a90960b nebula control e56fffed86eb | Inconclusive | every step reads the same on both (tools/sense_table.py): the sensor lists after each move |
| <a id="run-nc31-nebula3"></a>nc31-nebula3<br><a id="run-nc32-nebula3"></a>nc32-nebula3<br><a id="run-nc33-nebula3"></a>nc33-nebula3 | 2026-12-29 | watcher in nebula, version 2 | nebula3 2 b22ca3ee | 81d884e1922c | 1a90960b nebula line e56fffed86eb | Inconclusive | every step reads the same on both (tools/sense_table.py): the sensor lists after each move |
| <a id="run-nb31-nebula3"></a>nb31-nebula3<br><a id="run-nb32-nebula3"></a>nb32-nebula3<br><a id="run-nb33-nebula3"></a>nb33-nebula3 | 2026-12-29 | watcher in nebula, version 1 | nebula3 1 877b6c57 | 81d884e1922c | 1a90960b nebula watcher e56fffed86eb | Inconclusive | every step reads the same on both (tools/sense_table.py): the sensor lists after each move |

## Runs of the original alone

openbc-server was not in these. They show what the original does, not that ours does the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-nf61-nebula6"></a>nf61-nebula6<br><a id="run-nf62-nebula6"></a>nf62-nebula6<br><a id="run-nf63-nebula6"></a>nf63-nebula6 | 2026-12-29 | watcher in and out of nebula | nebula6 1 175ae1f1 | 81d884e1922c | none | In progress | lost at 4900, seen and near again at 5000; readings after moves (formula in SetClass::GetDistance) |
| <a id="run-n71-nebula7"></a>n71-nebula7<br><a id="run-n72-nebula7"></a>n72-nebula7<br><a id="run-n73-nebula7"></a>n73-nebula7 | 2026-12-29 | nebula both ways, factor 0.5 | nebula7 1 d35175ea | 81d884e1922c | none | In progress | watcher inside identifies a ship 5000 away; the other way round sees nothing |
| <a id="run-m21-nebula7"></a>m21-nebula7<br><a id="run-m22-nebula7"></a>m22-nebula7<br><a id="run-m23-nebula7"></a>m23-nebula7 | 2026-12-29 | nebula both ways, factor 2 (changed lab copy) | nebula7 1 d35175ea | 81d884e1922c | none | In progress | exactly reversed: the outer ship identifies the inner one, which sees nothing |
