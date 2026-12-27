# Stock parity: where it stands

Written by `python tools/validation.py report`. Do not edit; change [checks.csv](checks.csv) or [runs.csv](runs.csv).

**0 of 298 checks are closed.** 19 runs are on record.

## By milestone

| | Checks | Open | In progress | Matched | Different | Inconclusive | Excluded | Deviation |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| M0 Trust the laboratory | 10 | 6 | 4 |  |  |  |  |  |
| M1 Host compatibility | 24 | 20 | 3 |  | 1 |  |  |  |
| M2 World consistency | 102 | 95 | 3 |  | 4 |  |  |  |
| M3 Ship simulation | 32 | 30 | 2 |  |  |  |  |  |
| M4 Combat simulation | 73 | 66 | 2 |  | 5 |  |  |  |
| M5 Multiplayer completeness | 31 | 25 | 3 |  | 1 | 2 |  |  |
| M6 Release qualification | 26 | 24 | 2 |  |  |  |  |  |
| **All** | **298** | **266** | **19** |  | **11** | **2** |  |  |

## Confirmed differences

| Check | | What is known | Issue |
|---|---|---|---|
| JOIN-12 | Lose host or one client during combat and reconnect after timeout | A leaving player stays on the list, no explosion or death, and the number is used again. Losing the host is not tried yet | #216 |
| MODE-05 | Confirm Mission4, Mission5 and any other shipped selections by menu and launch | Mission5 is now known as a team mode, with its rule for lost attackers; it has no starbase yet. The data for Mission4, which the game does not have, is gone | #215 |
| SPAWN-04 | Join during held beam, tractor, torpedo and pulse flight | Ours does not tell a late joiner of torpedoes in flight; the reference sends them | #211 |
| SPAWN-05 | Join after repeated hull hits and during death | Ours does not tell a late joiner of holes in a hull | #212 |
| VIEW-01 | Cross 170, 228 and 343 in both directions at just below, equal and above | Ours sends ten updates a second at every distance (Astra: 101 in 10 s at 80, 200, 280 and 400). The original sends fewer from 170, 228 and 343 on | #210 |
| VIEW-02 | Compare self, target, uninvolved distant third party, shipless and separate system | Ours treats every viewer alike. The reference keeps the full rate for the own ship and the target, and sends a viewer without a ship less | #210 |
| TRACT-02 | Hold stationary and moving targets of unequal mass | Tractor beams are passed on, but have no effect on the server's own ships | #213 |
| TRACT-03 | Tow while accelerating, braking and banking | As TRACT-02 | #213 |
| TRACT-04 | Pull across shortest and longest legal range | As TRACT-02 | #213 |
| TRACT-05 | Push against opposing thrust and through maximum reach | As TRACT-02 | #213 |
| DAMAGE-01 | Shoot center, limb, gaps and nacelles on rotated hulls before and after local damage | Two pairs on one map: 1522 and 1700 points on the original, 2050 both times on ours; 81 s against 140 s in the first. Our hull shapes were too coarse, so shots never reached the systems inside. With finer ones a replay ends after about 80 s. Three pairs are queued | #214 |

## Could not be settled yet

| Check | | What is known | Issue |
|---|---|---|---|
| MODE-03 | Mission2 team deathmatch with two allies and one enemy | The original's team missions build a score line for the player at the host's own PC. A dedicated host has none, so the script fails when a player joins or leaves. In a window the original then opens a console and stands still until somebody types resume; on a full screen it should go on (from the source, not tried). That stopped every team scene in the lab. The lab's host now steps over the error, and two original clients played a team game to the end of the scene; repeats are queued. Found on the way and fixed: a self-destruct gave the other team a kill, and the team choice did not come back to its sender | #200 |
| MODE-04 | Mission3 faction selection with each side and ship class | As MODE-03, in Mission3 |  |

## Under way

| Check | | What is known | Issue |
|---|---|---|---|
| LAB-01 | Run identical stock hosts twice then change only the host to OpenBC | Two runs of the original compared with each other: 28 of 34 control steps the same, 1749 to 1790 points for a kill. Three pairs of each scene are queued |  |
| LAB-02 | Run controls, deaths, frags, time, teams, mates and late separately | Teams, mates and late have run on one map on both servers: 2 of 7, 2 of 7 and 2 of 13 steps differ. Three pairs of controls, deaths, frags and time are running |  |
| LAB-03 | Inject empty log, wrong scene, missing player, pilot error, skipped action, zero kills and 95 vs 1 percent hull | tests/test_stock_controls.py, 26 cases: other health, pilot errors, skipped or other steps, a missing player, no kills, rounds that never end, more than the original's own scatter, different maps, and a game log that is empty or stops for 10 s all fail |  |
| LAB-05 | Replay the first differing shot from a clean spawn | compare_battles.py lists lasting differences from the first on, with what the players did before it (11 test cases). Valentine, first at 32.0 s: other shields of one ship hit after two torpedoes. Replays by two bots gave nothing from the original, wrong map; repeats are queued |  |
| HOST-08 | Run limit 2 in score and kill modes, repeat both unlimited | Ours answers 20000, -2 and 2; unlimited kills not queried. Labels not seen on an original client |  |
| JOIN-01 | Join first, middle and last seats then attempt one extra | Staged fight empty_then_full: a server for 3 takes 2 of 4 bots. Not compared with the original |  |
| JOIN-04 | Join three identical names, preoccupied suffix and mixed case | test_world_convergence: Rook, rook, Rook become Rook, rook1, Rook2, the rule of the reference. Not seen on original clients |  |
| SPAWN-06 | Miss a spawn, verify, request current object twice, then request a retired ID after respawn | test_restart_authorization: the number of a lost ship brings no other. Not compared with the original |  |
| MOTION-05 | Reverse two full samples at times 3.0 and 4.1 with X 0 and 6, then duplicate | test_world_convergence: a late update no longer undoes a newer one. Not compared with the original |  |
| MOTION-06 | Reorder separate speed, direction, up, offset and whole samples, lose baseline then recover | test_world_convergence: heading and position are timed apart. Speed, up and a lost whole position are not covered |  |
| POWER-02 | Run sustained overload to main depletion, backup depletion, then remove load | In a replay of Valentine the same ships run low as in the recording, by other amounts (run valentine-run7). Needs a controlled drain on both servers |  |
| REPAIR-03 | Promote waiting job, demote active one, repeat during completion | test_registry: a waiting job goes first, one being worked on last. Not compared with the original |  |
| ORD-05 | Repeat same shot against stationary, crossing, accelerating, braking and turning targets | test_held_weapons: torpedoes allow for acceleration, as in the reference. Not compared with the original |  |
| DAMAGE-03 | Overkill small part, hit destroyed part again, repeat on parent and critical part | test_combat_damage: damage a lost system had no health for hits once more. Not compared with the original |  |
| END-01 | Initiate, cancel if available, repeat, disconnect and take lethal fire during countdown | Same in one paired run; cancel, disconnect and lethal fire are not covered |  |
| END-07 | Reach finite score just below, exactly and just above threshold, repeat by kills | The one paired run never reached the limit on either server. That it counts ten thousands of points comes from the original scripts and test runs of ours. The scene now starts Alpha afresh after each kill, to get there |  |
| END-09 | Wait empty beyond limit, first join, first spawn, final departure, late reentry | Staged fight empty_then_full. The original locks up until its operator restarts it; ours stays open on purpose |  |
| OPS-02 | Choose explicit stock data and manifest, then ambiguous, absent, oversized or incomplete registry | test_registry: data that does not fit is refused. Absent and incomplete data are not covered |  |
| OPS-04 | Run auto restart default 30 seconds, custom delay, disabled zero, early restart and everyone leaving | Staged fight next_round, with a delay of 3 s. The default, 0, early restart and everybody leaving are not covered |  |

## Latest runs

| Run | Check | Date | Build | Result | |
|---|---|---|---|---|---|
| e1-controls | LAB-02 | 2026-12-27 | c483f14 | Inconclusive | 29 of 34 steps the same |
| f-controls | LAB-02 | 2026-12-27 | before b143b03 | Inconclusive | 31 of 34 steps the same |
| f-time | LAB-02 | 2026-12-27 | before b143b03 | Inconclusive | 3 of 3 steps the same |
| f-deaths | DAMAGE-01 | 2026-12-27 | before b143b03 | Inconclusive | 4 of 6 steps the same; 2071 points against 1749 for the torpedo kill |
| f-frags | END-07 | 2026-12-27 | before b143b03 | Inconclusive | The limit of 10000 points was never reached: 5960 on the original, 4221 on ours after ten minutes |
| f-frags | DAMAGE-01 | 2026-12-27 | before b143b03 | Inconclusive | 2071 points against 1790 for the kill in the next round |
| f-teams | MODE-03 | 2026-12-27 | before b143b03 | Inconclusive | No client got a ship on the original |
| valentine-trace | POWER-02 | 2026-12-27 | not applicable | Inconclusive | Reserve of one ship down to 190 of 255, main battery to 226, over 888 reports |
| e-f-stock-scatter | LAB-01 | 2026-12-27 | not applicable | Inconclusive | 28 of 34 control steps the same; a kill scored 1767 and 1749 |
| f-bots | LAB-05 | 2026-12-27 | e4d2dc3 | Inconclusive | The original reported no ship, no death and no score |
| team-bots | MODE-03 | 2026-12-27 | bot of 9270a89 or earlier | Inconclusive | Joined, got a ship on team 1 and was seen by the host in both |
| valentine-run7 | POWER-02 | 2026-12-27 | e4d2dc3 | Inconclusive | Lowest main and reserve of 255, original \| ours: Sovereign 0/64 \| 0/73, Galaxy 56/165 \| 27/138, Vor'cha 226/190 \| 204/167, Nebula 214/254 \| 246/254. Shield loss 5369 \| 6155, systems lost 110 \| 93, deaths 10 \| 8 |
| g-mates-stock | MODE-03 | 2026-12-27 | not applicable | Inconclusive | Both joined, fought, died and got new ships; the host logged its script error once and went on |
| g-mates | MODE-03 | 2026-12-27 | 9270a89 or earlier (bin15) | Different | 5 of 7 steps the same. After a self-destruct ours gave the other team a kill, the original nobody; the original sends the team choice back to its sender, ours did not |
| g-mates | DAMAGE-01 | 2026-12-27 | 9270a89 or earlier (bin15) | Different | Killed after 81 s and 1522 points on the original, 140 s and 2050 points on ours |
| g2-teams | MODE-03 | 2026-12-27 | e4d2dc3 (bin16) | Different | 5 of 7 steps the same. The same two differences as in g-mates: a kill given for a self-destruct, and the team choice not sent back |
| g2-teams | DAMAGE-01 | 2026-12-27 | e4d2dc3 (bin16) | Different | 1700 points on the original, 2050 on ours |
| fine-test | DAMAGE-01 | 2026-12-27 | e4d2dc3 (bin16), hull grid 48 x 80 x 48 | Inconclusive | Target dead at 147.4 s and 2050 points with the old shapes, at 88.1 s and 1403 points with the finer ones; in the fight on the original 81 s after its ship appeared, and 1522 points |
| g2-late | JOIN-12 | 2026-12-27 | fe7caec (bin17) | Different | 11 of 13 steps the same. On ours the leaver stays on the list, the ship vanishes without an explosion or a death, and the number is used again |
