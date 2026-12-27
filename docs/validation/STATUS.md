# Stock parity: where it stands

Written by `python tools/validation.py report`. Do not edit; change [checks.csv](checks.csv) or [runs.csv](runs.csv).

**2 of 339 checks are closed.** 96 runs are on record.

## By milestone

| | Checks | Open | In progress | Matched | Different | Inconclusive | Excluded | Deviation |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| M0 Trust the laboratory | 15 | 2 | 13 |  |  |  |  |  |
| M1 Host compatibility | 35 | 29 | 5 |  |  |  |  | 1 |
| M2 World consistency | 102 | 94 | 4 |  | 4 |  |  |  |
| M3 Ship simulation | 37 | 31 | 4 |  | 2 |  |  |  |
| M4 Combat simulation | 83 | 71 | 9 |  | 3 |  |  |  |
| M5 Multiplayer completeness | 35 | 25 | 7 |  | 1 | 1 |  | 1 |
| M6 Release qualification | 32 | 28 | 4 |  |  |  |  |  |
| **All** | **339** | **280** | **46** |  | **10** | **1** |  | **2** |

## Confirmed differences

| Check | | What is known | Issue |
|---|---|---|---|
| MODE-05 | Confirm Mission4, Mission5 and any other shipped selections by menu and launch | Mission5 is now known as a team mode, with its rule for lost attackers; it has no starbase yet. The data for Mission4, which the game does not have, is gone | #215 |
| SPAWN-04 | Join during held beam, tractor, torpedo and pulse flight | Ours does not tell a late joiner of torpedoes in flight; the reference sends them | #211 |
| SPAWN-05 | Join after repeated hull hits and during death | Ours does not tell a late joiner of holes in a hull | #212 |
| VIEW-01 | Cross 170, 228 and 343 in both directions at just below, equal and above | Ours sends ten updates a second at every distance (Astra: 101 in 10 s at 80, 200, 280 and 400). The original sends fewer from 170, 228 and 343 on | #210 |
| VIEW-02 | Compare self, target, uninvolved distant third party, shipless and separate system | Ours treats every viewer alike. The reference keeps the full rate for the own ship and the target, and sends a viewer without a ship less | #210 |
| REPAIR-04 | Disable, damage, depower and restore repair facilities during work | Ours goes on repairing while the system is switched off: 10000 to 10166.7 in 10 s either way. The original stops, by the source. Which control of the client can switch it off is not known | #222 |
| SHIELD-07 | Drain two facings, then lower shields for 20 s, and repeat with a 20 s cloak, reading both batteries | Off, but not disabled, shields still fill from the batteries, main first. SHIELD-03 and SHIELD-05 vary power and switching but do not measure charge while off. Ours takes it from the backup battery only and gives nothing when that is empty. The original's host charges a player's ship in full even with empty batteries, by the source; not measured there yet | #223 |
| BEAM-07 | Hold the beam of each ship on a Sovereign from behind and from the side | Nine runs (k-teams, k-mates, k-frags): on ours the Sovereign's aft tubes fall to 17 to 24 percent, on the original they stay whole. Each ship has its own hit radius for beams, 0.08 to 0.25. Ours uses 0.25 for all. The kept runs show the difference and no check asks for it | #219 |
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
| LAB-02 | Run controls, deaths, frags, time, teams, mates and late separately | Three pairs of all seven scenes. As on the original: time, controls (z), deaths (a). The kill limit gives the points of the original now (a-frags: 11204 to 11239, 11181 to 11254 there). Team games are the same but for points on which the original itself varies. A leaving player is to be run again (JOIN-12) |  |
| LAB-03 | Inject empty log, wrong scene, missing player, pilot error, skipped action, zero kills and 95 vs 1 percent hull | tests/test_stock_controls.py, 26 cases: other health, pilot errors, skipped or other steps, a missing player, no kills, rounds that never end, more than the original's own scatter, different maps, and a game log that is empty or stops for 10 s all fail |  |
| LAB-04 | Compare pilot with manual play and clock assistance off | Clock: after 13.6 days up the original without the helper runs in steps of 1/8 s and gives other results (run own1, own2). To do: the same within hours of a restart, and a person at the controls. To do as well: a person and the pilot, both with the original clock |  |
| LAB-05 | Replay the first differing shot from a clean spawn | Six scenes replayed by two bots on both servers (k*-bots9). First lasting difference: in teams, mates and frags the Sovereign's Aft Tractor 1, then its aft tubes (BEAM-07, DAMAGE-08); in both deaths scenes the systems of a ship that is already lost (END-03); in controls Aft Tractor 1 again, but there ours is the one that is hurt first. Later the replays part ways: in frags the original counts two kills of the Sovereign and ours seven, in k2-deaths none and one; not explained. In frags the original's host stops in the second round, three times out of three (k1-frags-bots9 to -bots11): a script error of the original (see original-defects.md), set off because the replay leaves old ships behind that only our server had destroyed. To do: replays that keep to one ship a player. compare_battles.py lists lasting differences from the first on, with what the players did before it (11 test cases). Valentine, first at 32.0 s: other shields of one ship hit after two torpedoes. Replays by two bots gave nothing from the original, wrong map; repeats are queued |  |
| LAB-06 | Record stock dedicated menu and clean client controls from launch to debrief | Every option, value and default from the scripts: stock-menus.md. Not on our server: a password (HOST-11), boot and ban (HOST-12). To do: click through it on a running game |  |
| LAB-07 | Give every scene its own required steps, players, hits and outcome, and grade in three parts: valid, right event, right number | docs/validation/scenes.json and stock_controls.py: valid run, right event, right number, each by itself. The five cases of the review now fail or are inconclusive, also on copies of the real runs, and the real sh4 to sh6 still match (71 test cases). To do: a run against a server of ours without hull damage has to come out different |  |
| LAB-08 | Tie every verdict to one pair of runs: check, variant, builds, data, pilot and clock helper, with inputs, expected result and tolerance from a scene file | validation.py takes three pairs with the same variant, build, scene, data, pilot and helper. New runs write all that to run.json; older ones do not have it, and count without. To do: the first check closed by it |  |
| LAB-09 | Run every Python test and the record check with one command, make test-lab | make test-lab runs the five scripts and the record check, and fails when a script runs nothing. The script behind it ran on Windows; make itself on Linux and macOS still to do |  |
| LAB-10 | Run all test programs, then look for servers still running and ports still taken | On Linux the smoke test stopped the shell and not the server it had started: two servers were left after every run, 118 on the lab PC. Now the shell becomes the server, and the test waits for its end |  |
| HOST-08 | Run limit 2 in score and kill modes, repeat both unlimited | Ours answers 20000, -2 and 2; unlimited kills not queried. Labels not seen on an original client |  |
| JOIN-01 | Join first, middle and last seats then attempt one extra | Staged fight empty_then_full: a server for 3 takes 2 of 4 bots. Not compared with the original. With two seats the original and ours both take two clients and turn the third away (d2 to d4) |  |
| JOIN-04 | Join three identical names, preoccupied suffix and mixed case | test_world_convergence: Rook, rook, Rook become Rook, rook1, Rook2, the rule of the reference. Not seen on original clients |  |
| JOIN-12 | Lose host or one client during combat and reconnect after timeout | Three pairs of late (c-): leaving is as on the original, with explosion, death and the number free again. Only the old score, given back on purpose, differs (JOIN-22). The original leaves a player from the same address waiting for about 15 s after they left, OpenBC takes them at once. Losing the host is not tried yet | #216 |
| JOIN-15 | Fill the server, end a round and fail the file check, then join with a stock client. Save the refusal on the wire. Then trigger every other reason 0 to 5 | A refusal is transport message 4 with a reason and the player's ID; no row covers it, and ours sends game message 0x04, which no original reads. A full server matches in three pairs: same text, same time. The other reasons are still to do | #220 |
| MODE-03 | Mission2 team deathmatch with two allies and one enemy | Two players, one on each side and both on one: three pairs each, twice (k-, z-teams and -mates), all but the points of a kill the same, on which the original itself gives 1429 to 1698. Three players, changing sides and the winner are to do | #200 |
| SPAWN-06 | Miss a spawn, verify, request current object twice, then request a retired ID after respawn | test_restart_authorization: the number of a lost ship brings no other. Not compared with the original |  |
| MOTION-05 | Reverse two full samples at times 3.0 and 4.1 with X 0 and 6, then duplicate | test_world_convergence: a late update no longer undoes a newer one. Not compared with the original |  |
| MOTION-06 | Reorder separate speed, direction, up, offset and whole samples, lose baseline then recover | test_world_convergence: heading and position are timed apart. Speed, up and a lost whole position are not covered |  |
| MOTION-07 | Apply opposing engine thrust, collision and tractor together | The host of the original pushes its own copies apart when they meet, without damage; OpenBC does so too now (tests/test_registry.c). To do: thrust, collision and tractor together |  |
| POWER-02 | Run sustained overload to main depletion, backup depletion, then remove load | In a replay of Valentine the same ships run low as in the recording, by other amounts (run valentine-run7). Needs a controlled drain on both servers. Do it with a ship that stands still and is not shot at, with set demands, and read both batteries at regular times. Do not tune anything to the Valentine replay |  |
| REPAIR-03 | Promote waiting job, demote active one, repeat during completion | test_registry: a waiting job goes first, one being worked on last. Not compared with the original |  |
| REPAIR-07 | Hurt a hull a little, stop firing and watch it for a minute, with and without other damaged systems | After the shield scene our hull recovers from 92.2 to 93.3 percent in all three runs; the original ends at 91.4 to 92.2. The formula for the speed is the same, so look at what is on the list and in which order: ours lists damaged systems by number, the original in the order they were hit |  |
| SHIELD-05 | Lower and raise manually during attack, alerts and generator loss | Scene shields, three pairs (sh4 to sh6): lowered with the alert level, shot at, raised, shot at again: the same at every step. Before, our server never applied message 0x0A. A client may keep the switch to itself, by a flag the original never sets: then the host does not know, on both servers. To do: generator loss. The generator disabled and repaired, and the switch used apart from the alert level, are still to do | #217 |
| BEAM-02 | Sweep each arc edge, origin and aim point, including Akira firing at level Galaxy at range 28 | Asked an original host what each of the 75 banks of all ships can hit in 2000 directions: OpenBC says the same in every one (tests/fixtures/phaser_arcs.txt, tests/test_held_weapons.c). To do: starting and stopping at the edge of an arc between two moving ships |  |
| ORD-05 | Repeat same shot against stationary, crossing, accelerating, braking and turning targets | test_held_weapons: torpedoes allow for acceleration, as in the reference. Not compared with the original |  |
| TRACT-02 | Hold stationary and moving targets of unequal mass | Marauder on a Galaxy at rest and flying off (z-tow): same pull and same top speed under the beam. The client tells of the beam only by chance, on both servers. To do: other pairs of ships | #213 |
| TRACT-03 | Tow while accelerating, braking and banking | The beam works on the server since 7a31228, and pulls as on the original in TRACT-02. This case itself is to do | #213 |
| TRACT-04 | Pull across shortest and longest legal range | The beam works on the server since 7a31228, and pulls as on the original in TRACT-02. This case itself is to do | #213 |
| TRACT-05 | Push against opposing thrust and through maximum reach | The beam works on the server since 7a31228, and pulls as on the original in TRACT-02. This case itself is to do | #213 |
| DAMAGE-03 | Overkill small part, hit destroyed part again, repeat on parent and critical part | test_combat_damage: damage a lost system had no health for hits once more. Not compared with the original |  |
| CONTACT-05 | Approach planet or star, dwell, leave, then impact if possible | Three pairs each on a planet and a star (z-planet, z-sun): shots stop at the planet, touching it destroys the ship, and the glow of the star burns shields as on the original. To do: other planets and stars, landing slowly | #218 |
| CONTACT-06 | Enter, remain, overlap and exit nebula volumes | Three pairs in one nebula for a minute (z-nebula): the same. To do: going in and out, overlapping nebulae, the other maps | #218 |
| END-01 | Initiate, cancel if available, repeat, disconnect and take lethal fire during countdown | Same in one paired run; cancel, disconnect and lethal fire are not covered |  |
| END-03 | Keep firing into dying ship and wreck, join during both phases | Replays of both deaths scenes and teams: after a ship is lost the original's report goes on losing systems (down to 16 to 90 percent), ours keeps them at 100. After a ram the wrecks have all shields at 0 on the original; on ours the Sovereign keeps its shields |  |
| END-07 | Reach finite score just below, exactly and just above threshold, repeat by kills | Three pairs (k-frags): the first round passes 10000 points with the seventh kill on both servers. To do: exactly at the limit and just below it |  |
| END-09 | Wait empty beyond limit, first join, first spawn, final departure, late reentry | Staged fight empty_then_full. The original locks up until its operator restarts it; ours stays open on purpose |  |
| END-13 | Score one thing at a time: shields only, part through a shield, a system only, a destroyed system again, far too much damage, two attackers, damage repaired before the kill, own team, fractions, and a collision after shots | The points are for the full damage of every hit, also for what a lost system had no health for, which hits again. With that, kills pay as on the original in three pairs of deaths and frags (a-). To do: the cases of this check one at a time |  |
| END-14 | Start a server with a time limit, join after 0, 20 and 70 s, and let the round end and the next one start by itself | The time scene asks for the restart itself, so it does not show that rounds restart alone |  |
| NET-08 | Silence a client for 25, 35, 44 and 46 s in a match; then let it send but never acknowledge for 60 s; also stop one before it has an ID | NET-06 names timeout only in general after a short outage. No check has the limits or the case of one-way loss. 36 s of silence match in three pairs. 44 and 46 s, and a client that never acknowledges, are still to do | #221 |
| NET-10 | Stop the server in lobby, combat and results, with 0 and 30 percent loss | NET-07 names shutdown only as part of a soak; nothing checks what the clients see. Stopping during a game matches in three pairs, without loss on the line. Lobby, results and loss are still to do | #221 |
| OPS-02 | Choose explicit stock data and manifest, then ambiguous, absent, oversized or incomplete registry | test_registry: data that does not fit is refused. Absent and incomplete data are not covered |  |
| OPS-04 | Run auto restart default 30 seconds, custom delay, disabled zero, early restart and everyone leaving | Staged fight next_round, with a delay of 3 s. The default, 0, early restart and everybody leaving are not covered |  |
| AUDIT-01 | Review the source index and follow callees, event registration, role guards and timers for each relevant path | All 1,598 functions read and given a disposition, 33 of them in gaps that are now checks. To do: the paths they left open |  |
| AUDIT-02 | Diff every observed message and script event against wire rows and engine dispatch, including generic event subtypes | 61 messages and 24 forwarded events compared with our server, the checks and the documents. To do: correct the documents and names it found wrong |  |
| AUDIT-03 | Review reconstructed functions marked incomplete or disputed and stock bugs affecting online play | 63 marked defects read, those that touch a match in original-defects.md. To do: the open ones, and the disputed functions |  |

## Different on purpose

| Check | | What is known | Issue |
|---|---|---|---|
| JOIN-22 | Get points, leave, and join again under the same name | The original keeps scores by player number and gives a returning player a new one, so the score starts at zero. Its scripts say it was meant to be kept. Ours keeps it by name. Decided 2026-12-27 | #216 |
| END-15 | Compare when the clock of the first round starts | From the first flight to the end of a 60 s round: 50 to 52 s on the original, whose clock runs from the start of the server, and 59 s on ours (runs k-time) |  |

## Latest runs

| Run | Check | Date | Build | Result | |
|---|---|---|---|---|---|
| z3-sun | CONTACT-05 | 2026-12-27 | 3b2e4b5 (bin25) | Matched | Shields after every 5 s for a minute, at most 0.4 percent outside the three originals |
| z3-nebula | CONTACT-06 | 2026-12-27 | 3b2e4b5 (bin25) | Matched | Hull and shields after every 5 s for a minute, at most 0.4 percent outside the three originals |
| z1-tow | TRACT-02 | 2026-12-27 | 3b2e4b5 (bin25) | Matched | The beam pulls at 2.34 a second and holds the ship to a speed of 5.4 of 6.3, as on the original (y1, y2). The battery drains 2 percent slower than there, by its double updates |
| z2-tow | TRACT-02 | 2026-12-27 | 3b2e4b5 (bin25) | Matched | The beam pulls at 2.34 a second and holds the ship to a speed of 5.4 of 6.3, as on the original (y1, y2). The battery drains 2 percent slower than there, by its double updates |
| z3-tow | TRACT-02 | 2026-12-27 | 3b2e4b5 (bin25) | Matched | The client kept the beam to itself, so the server does not know of it, the same as in all three originals |
| a1-deaths | LAB-02 | 2026-12-27 | d751882 (bin26) | Matched | 7 steps. |
| a1-frags | LAB-02 | 2026-12-27 | d751882 (bin26) | Inconclusive | 9 steps. 11204 points when the round ends, 11181 to 11254 on the original; its spread is wider than the limit of 35 |
| a2-deaths | LAB-02 | 2026-12-27 | d751882 (bin26) | Matched | 7 steps. |
| a2-frags | LAB-02 | 2026-12-27 | d751882 (bin26) | Different | 9 steps, the first that differs is 'do attack until Beta'. 11208 points when the round ends, 11181 to 11254 on the original. Beta was back 8 s after the kill, on the original not: a wreck burns for 5 to 15 s by chance, so version 2 waits longer |
| a3-deaths | LAB-02 | 2026-12-27 | d751882 (bin26) | Matched | 7 steps. |
| a3-frags | LAB-02 | 2026-12-27 | d751882 (bin26) | Inconclusive | 9 steps. 11239 points when the round ends, 11181 to 11254 on the original; its spread is wider than the limit of 35 |
| b1-match | RUN-01 | 2026-12-27 | 884d789 (bin27) | Different | 26 steps, the first that differs is 'do attack until Beta'. All events as on the original. The ram is about 10 % harder, so Beta spins further and dies some 45 s later, with more points for the kill |
| c1-ram | MOTION-07 | 2026-12-27 | 884d789 (bin27) | Matched | 6 steps. Within the limit, but about 2.4 points of hull harder in every pair: the host of the original brakes its copy of the rammer before the players notice the contact |
| c1-late | JOIN-12 | 2026-12-27 | 884d789 (bin27) | Different | 13 steps, the first that differs is 'join Beta'. Only the return differs: OpenBC gives the player their old score back, on purpose (JOIN-22) |
| b2-match | RUN-01 | 2026-12-27 | 884d789 (bin27) | Different | 26 steps, the first that differs is 'do attack until Beta'. All events as on the original. The ram is about 10 % harder, so Beta spins further and dies some 45 s later, with more points for the kill |
| c2-ram | MOTION-07 | 2026-12-27 | 884d789 (bin27) | Matched | 6 steps. Within the limit, but about 2.4 points of hull harder in every pair: the host of the original brakes its copy of the rammer before the players notice the contact |
| c2-late | JOIN-12 | 2026-12-27 | 884d789 (bin27) | Different | 13 steps, the first that differs is 'join Beta'. Only the return differs: OpenBC gives the player their old score back, on purpose (JOIN-22) |
| b3-match | RUN-01 | 2026-12-27 | 884d789 (bin27) | Different | 26 steps, the first that differs is 'do attack until Beta'. All events as on the original. The ram is about 10 % harder, so Beta spins further and dies some 45 s later, with more points for the kill |
| c3-ram | MOTION-07 | 2026-12-27 | 884d789 (bin27) | Matched | 6 steps. Within the limit, but about 2.4 points of hull harder in every pair: the host of the original brakes its copy of the rammer before the players notice the contact |
| c3-late | JOIN-12 | 2026-12-27 | 884d789 (bin27) | Different | 13 steps, the first that differs is 'join Beta'. Only the return differs: OpenBC gives the player their old score back, on purpose (JOIN-22) |
