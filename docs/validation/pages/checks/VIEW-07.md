# VIEW-07: Owner and other screen agree while hurt and firing, and each direction carries the same kinds of field as on the original. Waiting for the pilot's proof.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-07

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Owner predicts health, ammunition and power while host sees simultaneous damage

**It passes when:** Determine writer for each field and what returns to owner versus observers

## Proof

1 January, build c24bc48a, m2a (world consistency's flights; read from the recordings by evidence engineering with its own code). All undrawn and the scene is not shown to be the same undrawn, so none of it closes the check. Scene m2damaged, three pairs: after every step owner and other screen agree in hull, parts, ammunition and power, and in shields within 2.75 points on the original and 1.57 on ours (targets differ, being each screen's own). Hull was never hit, so who writes hull and system health is not determined. The kinds of field in the packets were not re-read. 1 January, version 2 of the scene, three drawn flights of each server, all steps done (m2-drawn-world, world consistency's; read again by evidence engineering with its own code). After every step owner and other agree in hull and shields within 8 points, ammunition and power, except 1 s after the host set the hull to half (step 9), where the other screen still shows it whole: one of three on the original, two of three on ours. Needs a longer watch at that step. The kinds of field in the packets were not re-read. 1 January, scene m2damaged version 3 (watches 5 s after the host's damage), three drawn pairs (wt1 to wt3), all steps done: at every reading step owner and other within 0.39 hull and 1.57 shield, ammunition and power alike. Writers, from the tapped packets, alike on both servers: the owner reports place, forward, up, speed, cloak and weapons; the owner gets systems back; the others get place, forward, up, speed, cloak and systems. No undecoded update. Beside the rule, and said openly: at step 3, which is not a reading step, a screen can be 12.9 shield points behind for one row, on the original as on ours (world consistency saw it in 2 of 6 of ours' runs; the second reading found the same, mirrored, in the original's wt2: rows are one a second, taken at different moments around one torpedo hit, and cannot show a lag under about 1 s). The field kinds are alike but not their number: with the ships at rest the original sent the other player 3349 forward and 2322 up updates in the three runs, ours 719 of each (view_packets counts this as known and not judged). Second reading, 1 January, combat damage, from the raw rows: holds (every step end: hull within 0.39, shield 1.57, system health 0.4; ammunition, power and cloak alike; 18 of 18 steps answered; field kinds counted again, none undecoded). 1 January, the orchestrator asked how long that 12.9 point gap lasted: read from all nine pairs of m2damaged (versions 1 to 3, rows one a second), every gap over 5 points is one row and gone in the next, so under 2 s, in 3 of 9 runs of the original and 2 of 9 of ours. Ours lasts no longer than the original's: the check stays Matched. 2 January: waiting for the pilot's proof. Its runs flew pilot 2422efa5d481, 986401, never the farm's reference and with no proof found (2422efa5d481 to be proven); both servers of each pair flew the same one.

**Test or tool:** tests/test_state_authority.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-wt1-m2damaged"></a>wt1-m2damaged<br><a id="run-wt2-m2damaged"></a>wt2-m2damaged<br><a id="run-wt3-m2damaged"></a>wt3-m2damaged | 2027-01-01 | hurt while firing | m2damaged 3 cc0dfcb3 | original 1.1 dedicated server 81d884e1922c | c24bc48a ea4a502b98d9 | Matched | Owner and other within 0.39 hull and 1.57 shield at every reading step, ammunition and power alike, the same field kinds each way. |
| <a id="run-j496bv-11-m2damaged"></a>j496bv-11-m2damaged<br><a id="run-j496bv-21-m2damaged"></a>j496bv-21-m2damaged<br><a id="run-j496bv-31-m2damaged"></a>j496bv-31-m2damaged | 2027-01-01 | hurt while firing | m2damaged 3 cc0dfcb3 | original 1.1 dedicated server 81d884e1922c | 67544883 18c19207a7d2 | Matched | Owner and other within 8 in hull and shields at every reading step, ammunition and power alike; the same field kinds each way (tools/m2_judge.py kinds), on main with #496. |
