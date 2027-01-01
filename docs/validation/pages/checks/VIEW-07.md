# VIEW-07: Owner and other screen agree while hurt and firing, and each direction carries the same kinds of field as on the original.

[All checks](../README.md) > [What each observer receives](../categories/what-each-observer-receives.md) > VIEW-07

> [!WARNING]
> **To renew, not final.** This check matches the original in paired games, but we can't confirm it on the current build.

**How it is known:** Measured in paired games.

## What is checked

**Do:** Owner predicts health, ammunition and power while host sees simultaneous damage

**It passes when:** Determine writer for each field and what returns to owner versus observers

## Proof

1 January, build c24bc48a, m2a (world consistency's flights; read from the recordings by evidence engineering with its own code). All undrawn and the scene is not shown to be the same undrawn, so none of it closes the check. Scene m2damaged, three pairs: after every step owner and other screen agree in hull, parts, ammunition and power, and in shields within 2.75 points on the original and 1.57 on ours (targets differ, being each screen's own). Hull was never hit, so who writes hull and system health is not determined. The kinds of field in the packets were not re-read. 1 January, version 2 of the scene, three drawn flights of each server, all steps done (m2-drawn-world, world consistency's; read again by evidence engineering with its own code). After every step owner and other agree in hull and shields within 8 points, ammunition and power, except 1 s after the host set the hull to half (step 9), where the other screen still shows it whole: one of three on the original, two of three on ours. Needs a longer watch at that step. The kinds of field in the packets were not re-read. 1 January, scene m2damaged version 3 (watches 5 s after the host's damage), three drawn pairs (wt1 to wt3), all steps done: at every reading step owner and other within 0.39 hull and 1.57 shield, ammunition and power alike. Writers, from the tapped packets, alike on both servers: the owner reports place, forward, up, speed, cloak and weapons; the owner gets systems back; the others get place, forward, up, speed, cloak and systems. No undecoded update. Beside the rule, and said openly: at step 3, which is not a reading step, one screen of ours was 12.9 shield points behind for one row (world consistency saw it in 2 of 6 of ours' runs, 0 of 6 of the original's, and measured it as the lab's reading: a row written under about 70 ms before a reading is not in it, the shot's message passed on as fast as on the original; not re-measured by evidence engineering).

**Test or tool:** tests/test_state_authority.c

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-wt1-m2damaged"></a>wt1-m2damaged<br><a id="run-wt2-m2damaged"></a>wt2-m2damaged<br><a id="run-wt3-m2damaged"></a>wt3-m2damaged | 2027-01-01 | hurt while firing | m2damaged 3 cc0dfcb3 | original 1.1 dedicated server 81d884e1922c | c24bc48a ea4a502b98d9 | Matched | Owner and other within 0.39 hull and 1.57 shield at every reading step, ammunition and power alike, the same field kinds each way. |
