# Stock parity: where it stands

Written by `python tools/validation.py report`. Do not edit; change [checks.csv](checks.csv) or [runs.csv](runs.csv).

**0 of 326 checks are closed.** 28 runs are on record.

## By milestone

| | Checks | Open | In progress | Matched | Different | Inconclusive | Excluded | Deviation |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| M0 Trust the laboratory | 10 | 1 | 9 |  |  |  |  |  |
| M1 Host compatibility | 33 | 29 | 3 |  | 1 |  |  |  |
| M2 World consistency | 102 | 95 | 3 |  | 4 |  |  |  |
| M3 Ship simulation | 35 | 32 | 3 |  |  |  |  |  |
| M4 Combat simulation | 82 | 72 | 3 |  | 7 |  |  |  |
| M5 Multiplayer completeness | 32 | 26 | 4 |  | 1 | 1 |  |  |
| M6 Release qualification | 32 | 30 | 2 |  |  |  |  |  |
| **All** | **326** | **285** | **27** |  | **13** | **1** |  |  |

## Confirmed differences

| Check | | What is known | Issue |
|---|---|---|---|
| JOIN-12 | Lose host or one client during combat and reconnect after timeout | A leaving player stays on the list, no explosion or death, and the number is used again. Losing the host is not tried yet | #216 |
| MODE-05 | Confirm Mission4, Mission5 and any other shipped selections by menu and launch | Mission5 is now known as a team mode, with its rule for lost attackers; it has no starbase yet. The data for Mission4, which the game does not have, is gone | #215 |
| SPAWN-04 | Join during held beam, tractor, torpedo and pulse flight | Ours does not tell a late joiner of torpedoes in flight; the reference sends them | #211 |
| SPAWN-05 | Join after repeated hull hits and during death | Ours does not tell a late joiner of holes in a hull | #212 |
| VIEW-01 | Cross 170, 228 and 343 in both directions at just below, equal and above | Ours sends ten updates a second at every distance (Astra: 101 in 10 s at 80, 200, 280 and 400). The original sends fewer from 170, 228 and 343 on | #210 |
| VIEW-02 | Compare self, target, uninvolved distant third party, shipless and separate system | Ours treats every viewer alike. The reference keeps the full rate for the own ship and the target, and sends a viewer without a ship less | #210 |
| BEAM-07 | Hold the beam of each ship on a Sovereign from behind and from the side | Nine runs (k-teams, k-mates, k-frags): on ours the Sovereign's aft tubes fall to 17 to 24 percent, on the original they stay whole. Each ship has its own hit radius for beams, 0.08 to 0.25. Ours uses 0.25 for all. The kept runs show the difference and no check asks for it | #219 |
| TRACT-02 | Hold stationary and moving targets of unequal mass | Tractor beams are passed on, but have no effect on the server's own ships | #213 |
| TRACT-03 | Tow while accelerating, braking and banking | As TRACT-02 | #213 |
| TRACT-04 | Pull across shortest and longest legal range | As TRACT-02 | #213 |
| TRACT-05 | Push against opposing thrust and through maximum reach | As TRACT-02 | #213 |
| DAMAGE-01 | Shoot center, limb, gaps and nacelles on rotated hulls before and after local damage | Points for one kill: about 1430 to 1700 on the original, 1427 to 1590 on ours. The Sovereign's inside gives way one heavy torpedo too early on ours in half the runs (run k-teams, issue #214). Two pairs on one map: 1522 and 1700 points on the original, 2050 both times on ours; 81 s against 140 s in the first. Our hull shapes were too coarse, so shots never reached the systems inside. Finer ones put that right | #214 |
| DAMAGE-08 | Hit the hull next to a system that lies outside the model, such as the Sovereign's Aft Tractor 1 | The same nine runs: the original loses the Sovereign's Aft Tractor 1, ours at most 5 percent of it. The original moves the point where such a system is hurt to the surface of the hull. Ours tests its listed position | #219 |

## Could not be settled yet

| Check | | What is known | Issue |
|---|---|---|---|
| MODE-04 | Mission3 faction selection with each side and ship class | Not run yet. Learned in Mission2: the original's team missions build a score line for the player at the host's own PC. A dedicated host has none, so the script fails when a player joins or leaves. In a window the original then opens a console and stands still until somebody types resume; on a full screen it should go on (from the source, not tried). That stopped every team scene in the lab. The lab's host now steps over the error, and two original clients played a team game to the end of the scene; three pairs of repeats have run since (MODE-03). Found on the way and fixed: a self-destruct gave the other team a kill, and the team choice did not come back to its sender |  |

## Under way

| Check | | What is known | Issue |
|---|---|---|---|
| LAB-01 | Run identical stock hosts twice then change only the host to OpenBC | Two runs of the original compared with each other: 28 of 34 control steps the same, 1749 to 1790 points for a kill. Three pairs of each scene are queued |  |
| LAB-02 | Run controls, deaths, frags, time, teams, mates and late separately | Three pairs of all seven scenes on one map (runs k-*). Controls and time limit match; deaths, kill limit and team games match but for the points of a kill (DAMAGE-01); a leaving player differs (JOIN-12) |  |
| LAB-03 | Inject empty log, wrong scene, missing player, pilot error, skipped action, zero kills and 95 vs 1 percent hull | tests/test_stock_controls.py, 26 cases: other health, pilot errors, skipped or other steps, a missing player, no kills, rounds that never end, more than the original's own scatter, different maps, and a game log that is empty or stops for 10 s all fail |  |
| LAB-04 | Compare pilot with manual play and clock assistance off | Clock: after 13.6 days up the original without the helper runs in steps of 1/8 s and gives other results (run own1, own2). To do: the same within hours of a restart, and a person at the controls |  |
| LAB-05 | Replay the first differing shot from a clean spawn | Six scenes replayed by two bots on both servers (k*-bots9). First lasting difference: in teams, mates and frags the Sovereign's Aft Tractor 1, then its aft tubes (BEAM-07, DAMAGE-08); in both deaths scenes the systems of a ship that is already lost (END-03); in controls Aft Tractor 1 again, but there ours is the one that is hurt first. Later the replays part ways: in frags the original counts two kills of the Sovereign and ours seven, in k2-deaths none and one; not explained. In frags the original's host stops at the same place in both tries (k1-frags-bots9, -bots10), after the round is over: a script error opens its console and it waits there. compare_battles.py lists lasting differences from the first on, with what the players did before it (11 test cases). Valentine, first at 32.0 s: other shields of one ship hit after two torpedoes. Replays by two bots gave nothing from the original, wrong map; repeats are queued |  |
| LAB-06 | Record stock dedicated menu and clean client controls from launch to debrief | Every option, value and default from the scripts: stock-menus.md. Not on our server: a password (HOST-11), boot and ban (HOST-12). To do: click through it on a running game |  |
| HOST-08 | Run limit 2 in score and kill modes, repeat both unlimited | Ours answers 20000, -2 and 2; unlimited kills not queried. Labels not seen on an original client |  |
| JOIN-01 | Join first, middle and last seats then attempt one extra | Staged fight empty_then_full: a server for 3 takes 2 of 4 bots. Not compared with the original |  |
| JOIN-04 | Join three identical names, preoccupied suffix and mixed case | test_world_convergence: Rook, rook, Rook become Rook, rook1, Rook2, the rule of the reference. Not seen on original clients |  |
| MODE-03 | Mission2 team deathmatch with two allies and one enemy | Two players, one on each side and both on one: three pairs each, all but the points of a kill the same (runs k-teams, k-mates). Three players, changing sides and the winner are to do | #200 |
| SPAWN-06 | Miss a spawn, verify, request current object twice, then request a retired ID after respawn | test_restart_authorization: the number of a lost ship brings no other. Not compared with the original |  |
| MOTION-05 | Reverse two full samples at times 3.0 and 4.1 with X 0 and 6, then duplicate | test_world_convergence: a late update no longer undoes a newer one. Not compared with the original |  |
| MOTION-06 | Reorder separate speed, direction, up, offset and whole samples, lose baseline then recover | test_world_convergence: heading and position are timed apart. Speed, up and a lost whole position are not covered |  |
| POWER-02 | Run sustained overload to main depletion, backup depletion, then remove load | In a replay of Valentine the same ships run low as in the recording, by other amounts (run valentine-run7). Needs a controlled drain on both servers |  |
| REPAIR-03 | Promote waiting job, demote active one, repeat during completion | test_registry: a waiting job goes first, one being worked on last. Not compared with the original |  |
| SHIELD-05 | Lower and raise manually during attack, alerts and generator loss | Scene shields, three pairs (sh4 to sh6): lowered with the alert level, shot at, raised, shot at again: the same at every step. Before, our server never applied message 0x0A. A client may keep the switch to itself, by a flag the original never sets: then the host does not know, on both servers. To do: generator loss | #217 |
| ORD-05 | Repeat same shot against stationary, crossing, accelerating, braking and turning targets | test_held_weapons: torpedoes allow for acceleration, as in the reference. Not compared with the original |  |
| DAMAGE-03 | Overkill small part, hit destroyed part again, repeat on parent and critical part | test_combat_damage: damage a lost system had no health for hits once more. Not compared with the original |  |
| CONTACT-05 | Approach planet or star, dwell, leave, then impact if possible | From the source: on the original's host a planet or sun destroys a ship that touches it (Planet.cpp#L334, ShipClass.cpp#L2634). Our server has neither. To do: a run on both | #218 |
| END-01 | Initiate, cancel if available, repeat, disconnect and take lethal fire during countdown | Same in one paired run; cancel, disconnect and lethal fire are not covered |  |
| END-07 | Reach finite score just below, exactly and just above threshold, repeat by kills | The one paired run never reached the limit on either server. That it counts ten thousands of points comes from the original scripts and test runs of ours. The scene now starts Alpha afresh after each kill, to get there |  |
| END-09 | Wait empty beyond limit, first join, first spawn, final departure, late reentry | Staged fight empty_then_full. The original locks up until its operator restarts it; ours stays open on purpose |  |
| OPS-02 | Choose explicit stock data and manifest, then ambiguous, absent, oversized or incomplete registry | test_registry: data that does not fit is refused. Absent and incomplete data are not covered |  |
| OPS-04 | Run auto restart default 30 seconds, custom delay, disabled zero, early restart and everyone leaving | Staged fight next_round, with a delay of 3 s. The default, 0, early restart and everybody leaving are not covered |  |
| AUDIT-01 | Review the source index and follow callees, event registration, role guards and timers for each relevant path | All 1,598 functions read and given a disposition, 33 of them in gaps that are now checks. To do: the paths they left open |  |
| AUDIT-02 | Diff every observed message and script event against wire rows and engine dispatch, including generic event subtypes | 61 messages and 24 forwarded events compared with our server, the checks and the documents. To do: correct the documents and names it found wrong |  |
| AUDIT-03 | Review reconstructed functions marked incomplete or disputed and stock bugs affecting online play | 63 marked defects read, those that touch a match in original-defects.md. To do: the open ones, and the disputed functions |  |

## Latest runs

| Run | Check | Date | Build | Result | |
|---|---|---|---|---|---|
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
| k-controls | LAB-02 | 2026-12-27 | 62465f8 with the port helper (bin18) | Matched | 34 steps: 33, 34 and 34 the same or within the scatter of the original. The one difference is an order given before the ship was there, on the original |
| k-time | LAB-02 | 2026-12-27 | 62465f8 with the port helper (bin18) | Matched | 3 of 3 steps the same every time |
| k-deaths | LAB-02 | 2026-12-27 | 62465f8 with the port helper (bin18) | Inconclusive | Kills and deaths the same every time. Points for the kill 1615, 1585, 1596 on the original and 1507, 1580, 1590 on ours: once outside the scatter |
| k-frags | LAB-02 | 2026-12-27 | 62465f8 with the port helper (bin18) | Inconclusive | The round ends on both every time. Points for the kill 1610, 1603, 1600 on the original and 1581, 1497, 1497 on ours; once another number of score messages |
| k-teams, k-mates | MODE-03 | 2026-12-27 | 62465f8 with the port helper (bin18) | Matched | Everything but the points for the kill the same every time: sides, kills, deaths, team points and team kills, the loss for hurting a teammate |
| k-teams, k-mates | DAMAGE-01 | 2026-12-27 | 62465f8 with the port helper (bin18) | Different | Points on the original 1461, 1698, 1428, 1459, 1692, 1701 and on ours 1431, 1429, 1429, 1427, 1430, 1429. Two heavy torpedoes end the fight: ours dies of the first every time, the original of the second in three of six, which is about 240 points more |
| k-late | JOIN-12 | 2026-12-27 | 62465f8 with the port helper (bin18) | Different | 11 of 13 steps the same, the same two differences as in g2-late every time |
| own1, own2 | LAB-04 | 2026-12-27 | none: the original on both sides | Inconclusive | PC up 13.6 days. Without the helper the original counts time in steps of 1/8 s (readings every 1.25 s instead of 1.00). Shields after 5 s of phasers 46 and 75 percent against 86; of the four runs one never finished a ram, Beta died 7 times instead of 4. The points for the kill, 1602 and 1571, are as with the helper |
| sh4 to sh6 | SHIELD-05 | 2026-12-27 | cb6be0f with the shield fix (bin21) | Matched | 10 of 10 steps the same in each pair. In sh1 the client did not announce its switch and the shields stayed up on ours |
