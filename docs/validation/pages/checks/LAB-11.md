# LAB-11: Game windows can be minimised and several fights run at once without changing the results.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-11

> [!WARNING]
> **To renew, not final.** This check is shown another way, but code every game runs through has changed since. It is not known to be wrong; it is not confirmed on the current code.

**How it is known:** Measured: counted over many runs.

## What is checked

**Do:** Run one scene windowed and minimized, and alone and beside five others, on the same server

**It passes when:** Steps a second, time between shots, recharge and results stay within the scatter of runs made alone

## Proof

Shown by `statistics`: Time between shots of one weapon on the original server, from the object's own shots: six loaded runs at 9 to 32 game processes and three with nothing else flying (tools/shot_times.py, fights-m0-reload). The shortest and middle times are the same

Original server only, clock helper, windows normal and minimized (fights-20261227-lab11, -lab11b, -nine). On a quiet PC, alone and six at once: 10 reports a second while firing, the same phaser drain and fill, 6 bank starts, Alpha's hull after the ram 93.7 to 94.9. Twelve at once: the same rates while firing but pauses of up to 28 s while loading. With starts 15 s apart and up to 9 drawn and 7 undrawn fights: 10 a second, pauses 2.5 s at most, hull 93.7 to 94.5. A ram in which Alpha loses no hull happened 2 times in 24 at twelve, 2 in 24 in the last mix, 1 in 10 on 26 December and 0 in 18 on the quiet PC: too few to lay it to the load. Time between shots of one weapon, original server, scene reload (fights-m0-reload, tools/shot_times.py), 9 to 32 game processes on the PC. Vor'cha torpedo tubes: 36 intervals in six runs (v1 to v3, a1 to a3), 30.01 to 31.05 s. Sovereign tubes: 24 intervals in three runs at 27 processes (l1 to l3), 40.24 to 40.88 s. Cannon volleys: 24 to 26 pulses a run in the first 30 s, the same place in the six runs within 0.33 s. Then three runs with no other fight or build on the PC (alone-0424 r2 and r3, alone-0429 r1; one game left open by another session, not flying): 18 Vor'cha tube intervals, 30.02 to 30.36 s, and the cannon pulses in the same place in the three within 0.10 s. The loaded runs have the same shortest and middle time, and a longer longest one Under load again on current tools (2026-12-30, e283e1d, three drawn minimized runs): torpedo intervals 30.02 to 31.04 s, as before. Undrawn with OPENBC_NO_DRAW=64 one run gives 30.02 to 30.03 s; with 1, a picture a second, each tube fires once (four runs), a setting not to be used. The quiet-PC runs follow the sitting (sitting.md).

**Note:** Astra's review of 6683ce6

## Paired runs

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-lab11-alone"></a>lab11-alone | 2026-12-28 | time between shots with nothing else on the PC |  | original 1.1 dedicated server 81d884e1922c | 31c0e1b | Matched | Then three runs with no other fight or build on the PC (alone-0424 r2 and r3, alone-0429 r1; one game left open by another session, not flying): 18 Vor'cha tube intervals, 30.02 to 30.36 s, and the cannon pulses in the same place in the three within 0.10 s. The loaded runs have the same shortest and middle time, and a longer longest one |

## Runs of the original alone

openbc-server was not in these. They show what the original does, not that ours does the same.

| Runs | Date | Variant | Scene | Original build | OpenBC build | Result | What was seen |
|---|---|---|---|---|---|---|---|
| <a id="run-lab11-loaded-e283e1d"></a>lab11-loaded-e283e1d | 2026-12-30 | time between shots of the same weapon under load |  | original 1.1 dedicated server 81d884e1922c | none, original only | Inconclusive | current tools, three runs beside other sessions' games: 18 torpedo intervals 30.02 to 31.04 s, the original host saw 34 shots in each, cannon pulses in the same places; undrawn with OPENBC_NO_DRAW=64 the same; with 1 each tube fires once (a wrong setting) |
| <a id="run-lab11-4"></a>lab11-4 | 2026-12-28 | time between shots of the same weapon under load |  | original 1.1 dedicated server 81d884e1922c | none, original only | Inconclusive | Vor'cha torpedo tubes 30.01 to 30.04 s in six runs but for first intervals up to 31 s (v1 to v3, a1 to a3), Sovereign tubes 40.2 to 40.9 s in three at 27 (l1 to l3); cannon volleys at the same seconds after the first in all six, within 0.3 s until the torpedoes begin |
| <a id="run-lab11-3"></a>lab11-3 | 2026-12-27 | rams with starts 15 s apart, up to 9 drawn and 7 undrawn fights |  | original 1.1 dedicated server | not applicable | Inconclusive | 10 reports a second, pauses 2.5 s at most; 2 of 24 rams with no hull lost |
| <a id="run-lab11-2"></a>lab11-2 | 2026-12-27 | arcs and ram, six minimized, twelve normal and minimized |  | original 1.1 dedicated server | not applicable | Inconclusive | Six minimized as alone; at twelve one ram of twelve in each batch with no hull lost, pauses up to 28 s while loading |
| <a id="run-lab11-1"></a>lab11-1 | 2026-12-27 | arcs and ram, normal and minimized, alone and six at once |  | original 1.1 dedicated server | not applicable | Inconclusive | Alone and six at once normal give the same tick rate, phaser rates and bank starts; ram hulls overlap |

## What changed since

- 15991ae Live telemetry, torpedoes that fly on, joining through the menus, and the grader's last rules
- 2ced1b3 Warp starts reach the others, the owner has the server's window, settings do what they say
- 2ee18d5 Second review of #228: no packet that cannot be read in the log, bans outlive a failed lookup, tests and tools clean up after an interrupt
- 4752018 Remove a wreck that keeps others from seeing the next ship right
- --keep-wrecks leaves it
