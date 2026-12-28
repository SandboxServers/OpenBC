# Stock parity: where it stands

Written by `python tools/validation.py report`. Do not edit; change [checks.csv](checks.csv) or [runs.csv](runs.csv).

**4 of 340 checks are closed.** 203 runs are on record.

## By milestone

| | Checks | Open | In progress | Matched | Different | Inconclusive | Excluded | Deviation |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| M0 Trust the laboratory | 15 | 1 | 14 |  |  |  |  |  |
| M1 Host compatibility | 35 | 29 | 5 |  |  |  |  | 1 |
| M2 World consistency | 102 | 93 | 9 |  |  |  |  |  |
| M3 Ship simulation | 37 | 25 | 11 | 1 |  |  |  |  |
| M4 Combat simulation | 83 | 64 | 18 |  | 1 |  |  |  |
| M5 Multiplayer completeness | 36 | 25 | 7 | 1 | 1 | 1 |  | 1 |
| M6 Release qualification | 32 | 28 | 4 |  |  |  |  |  |
| **All** | **340** | **265** | **68** | **2** | **2** | **1** |  | **2** |

## Seen on a build, not fixed

| Check | | Build | What is known | Issue |
|---|---|---|---|---|
| MODE-05 | Confirm Mission4, Mission5 and any other shipped selections by menu and launch | 1b76482 | Mission5 is a team mode with its own rule for lost attackers; ours has no starbase for it. The data for Mission4, which the game does not have, is gone | #215 |
| DAMAGE-01 | Shoot center, limb, gaps and nacelles on rotated hulls before and after local damage | 78a3b6d | Hull falls as on the original. In the match, 29 s into the second attack, the warp core is at 30 to 34 percent on both (u1 to u6 of ours, m1 to m3) and the first kill takes 33 s on ours, 33 to 83 s on the original; it was 79 to 82 s on 1b76482 (hull shapes resurveyed with a point of the hull in every cell, 78a3b6d). Still different in ram then attack, 13 pairs (t1 to t13 against q1 to q10 and r1 to r3): 30 s after the ram the core is at 10 to 18 percent on ours and 2 to 12 on the original, and the kill is slow (60 to 77 s against 31 to 34) 6 times of 13 against 2 of 13, which may be chance. One pulse of the pair catches a thin part aft every time on ours, only sometimes on the original | #214 |
| END-03 | Keep firing into dying ship and wreck, join during both phases | 62465f8 | Replays of both deaths scenes and teams: after a ship is lost the original's report goes on losing systems (down to 16 to 90 percent), ours kept them at 100. After a ram the wrecks have all shields at 0 on the original; on ours the Sovereign kept its shields. To do: retest on a current build |  |

## Fix in place, not yet checked against the original

| Check | | Build | What is known | Issue |
|---|---|---|---|---|
| SPAWN-04 | Join during held beam, tractor, torpedo and pulse flight | 4d49f99 | Ours did not tell a late joiner of torpedoes in flight; it does now. In a game, join during torpedo fire: the original sends the joiner 1 to 2 torpedoes (three runs), ours 1 (one run); test torpedo_object_as_the_original. To do: repeated pairs, and held beam, tractor and pulse flight (fights-life) | #211 |
| SPAWN-05 | Join after repeated hull hits and during death | 4d49f99 | Ours did not tell a late joiner of holes in a hull; it does now. In a game the original tells 36 holes in three runs of the scene holes, ours 32 to 35 in four counting runs; the difference is in how many shots landed before the join, not in what is kept. Not compared hole by hole. To do: that, a third smaller radius the original sent once, and a join during death (fights-life) | #212 |
| VIEW-01 | Cross 170, 228 and 343 in both directions at just below, equal and above | 6b8203d | Before 6b8203d ours sent ten updates a second at every distance. Now a ship is told of less often from 170, 228 and 343 units on, as the original does (Astra counted 100, 50, 20 and 10 in 10 s on 1b76482). To do: paired runs against the original at and around the three distances | #210 |
| VIEW-02 | Compare self, target, uninvolved distant third party, shipless and separate system | 6b8203d | Before 6b8203d ours treated every viewer alike. Now the own ship is at the full rate and a viewer without a ship is told nothing until the next spawn. A player's target is left out on purpose: the original's host never learns it. To do: paired runs with a third player, a shipless one and a target chosen but not shot at | #210 |
| REPAIR-04 | Disable, damage, depower and restore repair facilities during work | bd6f8d6 | Before bd6f8d6 ours went on repairing while the repair system was switched off. No control of the stock client switches it off, so this comes from the reference. To do: paired runs of damage, depowering and restoring | #222 |
| REPAIR-07 | Hurt a hull a little, stop firing and watch it for a minute, with and without other damaged systems | bd6f8d6 | Before bd6f8d6 the hull came before most systems in the list of repairs; nacelles could not be hurt before 6e85cbf. To do: repeat the shield scene's last minute, where ours recovered from 92.2 to 93.3 percent and the original ended at 91.4 to 92.2 |  |
| SHIELD-07 | Drain two facings, then lower shields for 20 s, and repeat with a 20 s cloak, reading both batteries | bd6f8d6 | Before bd6f8d6 lowered shields filled from the backup battery only and cloaked ones not at all. Now as in the reference. To do: paired runs reading both batteries | #223 |
| BEAM-07 | Hold the beam of each ship on a Sovereign from behind and from the side | 6e85cbf | Before 6e85cbf every beam hit had a radius of 0.25 and the Sovereign's aft tubes fell to 17 to 24 percent, where the original keeps them whole (k runs). Each bank now has its script's radius. To do: paired runs that look at the systems, which no scene's verdict does yet | #219 |
| DAMAGE-08 | Hit the hull next to a system that lies outside the model, such as the Sovereign's Aft Tractor 1 | 6e85cbf | Before 6e85cbf a system outside the hull was tested where it is listed; the original moves the point to the hull, and so loses the Sovereign's Aft Tractor 1. To do: paired runs that look at the systems | #219 |

## Fixed, and checked against the original

| Check | | Build | What is known | Issue |
|---|---|---|---|---|
| JOIN-12 | Lose host or one client during combat and reconnect after timeout | 884d789 | Leaving is as on the original in three pairs of late (c-): explosion, death and the number free again. Only the old score, given back on purpose, differs (JOIN-22). The original leaves a player from the same address waiting about 15 s after they left, OpenBC takes them at once. Losing the host is not tried yet | #216 |
| JOIN-15 | Fill the server, end a round and fail the file check, then join with a stock client. Save the refusal on the wire. Then trigger every other reason 0 to 5 | 91d3d1c | A full server is refused as on the original in three pairs: same text, same time. The other reasons for a refusal are still to do | #220 |
| MODE-03 | Mission2 team deathmatch with two allies and one enemy | 3b2e4b5 | The kill given for a self-destruct and the team choice not sent back are fixed: two players, one on each side and both on one, in three pairs each (z-teams and z-mates), the same but for the points of a kill, on which the original itself gives 1429 to 1698. Three players, changing sides and the winner are to do. Three pairs each of teams and mates on build 96867fb: all events as on the original, the points of the kill within the original's own range, which is wider than the limit (END-13) | #200 |
| POWER-02 | Run sustained overload to main depletion, backup depletion, then remove load | 32e87e7 | A Vor'cha at 125% cloaked until both batteries are empty, then at 25% (scene drain, tools/power_rates.py, figures from the flying client). OpenBC charged a cloaked ship's shields when its client had not said they were off (p2-drain, p3-drain); fixed, then four runs like the original's three (q1-drain, q2-drain, q3-drain, q4-drain): same order, same rates, cloak dropped after 166 s. One ship type only; what others see and a late joiner are POWER-03. How the lowered shields recharge (SHIELD-07, #223) is not measured by this |  |
| SHIELD-05 | Lower and raise manually during attack, alerts and generator loss | cb6be0f | Lowered shields let shots through, as on the original, in three pairs (sh4 to sh6): lowered with the alert level, shot at, raised, shot at again, the same at every step. A client may keep the switch to itself, by a flag the original never sets: then the host does not know, on both servers. To do: generator disabled and repaired, and the switch used apart from the alert level | #217 |
| TRACT-02 | Hold stationary and moving targets of unequal mass | 3b2e4b5 | Marauder on a Galaxy at rest and flying off (z-tow): same pull and same top speed under the beam. The client tells of the beam only by chance, on both servers. To do: other pairs of ships | #213 |
| CONTACT-05 | Approach planet or star, dwell, leave, then impact if possible | 3b2e4b5 | Three pairs each on a planet and a star (z-planet, z-sun): shots stop at the planet, touching it destroys the ship, and the glow of the star burns shields as on the original. To do: other planets and stars, landing slowly | #218 |
| CONTACT-06 | Enter, remain, overlap and exit nebula volumes | 3b2e4b5 | Three pairs in one nebula for a minute (z-nebula): the same. To do: going in and out, overlapping nebulae, the other maps | #218 |
| END-13 | Score one thing at a time: shields only, part through a shield, a system only, a destroyed system again, far too much damage, two attackers, damage repaired before the kill, own team, fractions, and a collision after shots | d751882 | The points are for the full damage of every hit, also for what a lost system had no health for, which hits again. With that, kills pay as on the original in three pairs of deaths and frags (a-). To do: the cases of this check one at a time. The original's points for one and the same kill fall in two groups some 250 apart (teams: 1439 to 1455 and 1628 to 1702). In eight runs with the host's hits written down (scene teamshits) the points are the hits' damage over ten, without the killing torpedo's 1400 in the low runs; in the high runs that torpedo hit a second time with what was left over and both counted. Ours was in the low group three times of three. The cause is which torpedo kills: a hit event counts while the ship lives, the explosion event is queued, so a ship that survives the first torpedo of the last pair adds the second and its overflow. Ours counts the same way; over teams runs ours was high in 2 of 9, the original in 7 of 20. Teams and mates v2 grade points by group (mates matched 6 of 6 pairs, g1 to g6) |  |
| NET-08 | Silence a client for 25, 35, 44 and 46 s in a match; then let it send but never acknowledge for 60 s; also stop one before it has an ID | 91d3d1c | 36 s of silence match in three pairs. 44 and 46 s, and a client that never acknowledges, are still to do | #221 |
| NET-10 | Stop the server in lobby, combat and results, with 0 and 30 percent loss | 91d3d1c | Stopping during a game matches in three pairs, without loss on the line. Lobby, results and loss are still to do | #221 |

## Could not be settled yet

| Check | | What is known | Issue |
|---|---|---|---|
| MODE-04 | Mission3 faction selection with each side and ship class | Not run yet. Learned in Mission2: the original's team missions build a score line for the player at the host's own PC. A dedicated host has none, so the script fails when a player joins or leaves. In a window the original then opens a console and stands still until somebody types resume; on a full screen it should go on (from the source, not tried). That stopped every team scene in the lab. The lab's host now steps over the error, and two original clients played a team game to the end of the scene; three pairs of repeats have run since (MODE-03). Found on the way and fixed: a self-destruct gave the other team a kill, and the team choice did not come back to its sender |  |

## Under way

| Check | | What is known | Issue |
|---|---|---|---|
| LAB-01 | Run identical stock hosts twice then change only the host to OpenBC | The original against itself: controls 28 of 34 steps the same at first, 1749 to 1790 points for a kill. In the recorded scenes ships at rest are in the same place in every run of the original, flying ones up to 9 units apart. How much each scene's numbers vary is in stock-scatter.md. To do: the record of client files, locale and seed, and a rule for points, which vary by hundreds |  |
| LAB-02 | Run controls, deaths, frags, time, teams, mates and late separately | Three pairs of all seven scenes. As on the original: time, controls (z), deaths (a). The kill limit gives the points of the original now (a-frags: 11204 to 11239, 11181 to 11254 there). Team games are the same but for points on which the original itself varies. A leaving player is to be run again (JOIN-12) |  |
| LAB-03 | Inject empty log, wrong scene, missing player, pilot error, skipped action, zero kills and 95 vs 1 percent hull | tests/test_stock_controls.py fails or calls inconclusive: empty, cut or unfinished runs, a missing player, a pilot error, skipped actions, no kills, other maps, a log that stops, a field or ship that is missing or old, a ship in the wrong place and another original server or client |  |
| LAB-04 | Compare pilot with manual play and clock assistance off | Clock: after 13.6 days up the original without the helper runs in steps of 1/8 s and gives other results (run own1, own2). Ready: scene manual and stock_controls.py --manual, see README. To do: a person at the controls (Steve), and the same within hours of a restart |  |
| LAB-05 | Replay the first differing shot from a clean spawn | compare_battles.py --cut writes the recording up to the first lasting difference: of the replayed team game, 3100 of 11043 messages, ending where Beta's system 25 parts at 30.9 s. To do: fly such a cut on both servers, and clocks and object lifetimes |  |
| LAB-06 | Record stock dedicated menu and clean client controls from launch to debrief | Every option, value and default from the scripts: stock-menus.md. From a cold start through the game's own LAN browser (movies, Multiplayer, Join Game, LAN, Start Query, the game, Start, a ship, flying), three times each on the original and on ours (tools/stock_join.py, fights-20261227-join j5 to j7). The row listed is the same, 0/8 players included (j9; ours said 0/5 until the default became eight players). Not on our server: a password (HOST-11), boot and ban (HOST-12). To do: the host's menus and the debrief on a running game |  |
| LAB-07 | Give every scene its own required steps, players, hits and outcome, and grade in three parts: valid, right event, right number | Each scene's verdict holds the run, the events, the numbers, the paths of the ships and the evidence each by itself; Astra's alterations of copies no longer match. A server built wrong on purpose (hits do half their damage to the hull, branch scratch/m0-negative-control) comes out DIFFERENT in three runs of three on scene hull, where the right server matches in three of three. The scene shields did not catch it: in its runs the client kept the shield switch back, so the hull was never hit. A scene proves only what it makes happen |  |
| LAB-08 | Tie every verdict to one pair of runs: check, variant, builds, data, pilot and clock helper, with inputs, expected result and tolerance from a scene file | Pairs add up only if alike in variant, builds, original server and client, mission, map, ships, players, network, scene, data, pilot, helper and records, and none like them differs. END-16 is closed by three such pairs and opens again when one is swapped for an older pair or one of another client, server, build or map (tests/test_validation.py) |  |
| LAB-09 | Run every Python test and the record check with one command, make test-lab | make test-lab runs the five scripts and the record check, and fails when a script runs nothing. The script behind it ran on Windows; make itself on Linux and macOS still to do |  |
| LAB-10 | Run all test programs, then look for servers still running and ports still taken | On the lab PC every game and server is gone and its port free after runs that succeed and after runs made to fail halfway, on either server (fights-20261227-m0b, x1). One game that does not close no longer keeps the others open. On Linux the smoke test stopped the shell and not the server it had started; that is fixed. To do: the test programs' own check on Windows and macOS |  |
| LAB-11 | Run one scene windowed and minimized, and alone and beside five others, on the same server | Original server only, clock helper, windows normal and minimized (fights-20261227-lab11, -lab11b, -nine). On a quiet PC, alone and six at once: 10 reports a second while firing, the same phaser drain and fill, 6 bank starts, Alpha's hull after the ram 93.7 to 94.9. Twelve at once: the same rates while firing but pauses of up to 28 s while loading. With starts 15 s apart and up to 9 drawn and 7 undrawn fights: 10 a second, pauses 2.5 s at most, hull 93.7 to 94.5. A ram in which Alpha loses no hull happened 2 times in 24 at twelve, 2 in 24 in the last mix, 1 in 10 on 26 December and 0 in 18 on the quiet PC: too few to lay it to the load. Not measured: the time from one shot to the next of the same weapon, and torpedoes |  |
| HOST-08 | Run limit 2 in score and kill modes, repeat both unlimited | Ours answers 20000, -2 and 2; unlimited kills not queried. Labels not seen on an original client |  |
| JOIN-01 | Join first, middle and last seats then attempt one extra | Staged fight empty_then_full: a server for 3 takes 2 of 4 bots. Not compared with the original. With two seats the original and ours both take two clients and turn the third away (d2 to d4) |  |
| JOIN-04 | Join three identical names, preoccupied suffix and mixed case | test_world_convergence: Rook, rook, Rook become Rook, rook1, Rook2, the rule of the reference. Not seen on original clients |  |
| SPAWN-03 | Join after movement, damage, repairs, cloak, score and changed settings | A late joiner is sent the score entry of every number of the round, also of players who left, on the original (three runs) and now on ours (tests in test_join_flow). To do: the first frame and first update cycle against a continuous watcher |  |
| SPAWN-06 | Miss a spawn, verify, request current object twice, then request a retired ID after respawn | test_restart_authorization: the number of a lost ship brings no other. Not compared with the original |  |
| MOTION-05 | Reverse two full samples at times 3.0 and 4.1 with X 0 and 6, then duplicate | test_world_convergence: a late update no longer undoes a newer one. Not compared with the original |  |
| MOTION-06 | Reorder separate speed, direction, up, offset and whole samples, lose baseline then recover | test_world_convergence: heading and position are timed apart. Speed, up and a lost whole position are not covered |  |
| MOTION-07 | Apply opposing engine thrust, collision and tractor together | The host of the original pushes its own copies apart when they meet, without damage; OpenBC does so too now (tests/test_registry.c). To do: thrust, collision and tractor together |  |
| SENSE-06 | Cycle every alert level idle, firing and cloaked, compare manual overrides | Alert levels 0 and 2: the level is reported the same, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: every level while firing and cloaked, manual overrides |  |
| POWER-01 | Idle, load each consumer alone then all together, damage generator and conduits in steps | Every consumer at 125 percent together: drawn, delivered and recovered at the same rates, in three pairs (scene drain 1, q1-drain to q3-drain, build 32e87e7). To do: each consumer alone, damaged generator and conduits |  |
| POWER-04 | Sweep each available slider through zero, minimum, 50, 100, 125 and UI maximum then reorder updates | Sliders 0, 50, 100 and 125: the settings are reported the same, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: minimum and UI maximum, reordered updates, what each does to the ship |  |
| REPAIR-03 | Promote waiting job, demote active one, repeat during completion | test_registry: a waiting job goes first, one being worked on last. Not compared with the original |  |
| CLOAK-01 | Engage from raised and lowered shields, attempt on incapable ship | Engage and disengage with shields up: cloak state the same, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: from lowered shields, on a ship that cannot cloak |  |
| CLOAK-03 | Fire each group throughout decloak, then raise shields | Primary fire while cloaked: no shield of the target falls on either, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: firing each group throughout the decloak, raising shields after |  |
| CLOAK-04 | Exhaust power or destroy device while hidden, repair and re-engage | Power exhausted while cloaked: both batteries empty at the same rates and the cloak drops after 166 s, in three pairs (scene drain 1, q1-drain to q3-drain, build 32e87e7). To do: a destroyed device, repair and engaging again, what others and a late joiner see |  |
| FIRE-01 | Tap, hold, release, repeat start and release after switching targets | Primary start and release on one target: phasers on and off and the Sovereign shield falling, the same, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: repeats and release after switching targets |  |
| BEAM-01 | Switch through all levels before and during continuous fire | Levels set before firing: each phaser level set is reported the same, in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: switching during continuous fire; drain and damage by level |  |
| BEAM-02 | Sweep each arc edge, origin and aim point, including Akira firing at level Galaxy at range 28 | Asked an original host what each of the 75 banks of all ships can hit in 2000 directions: OpenBC says the same in every one (tests/fixtures/phaser_arcs.txt, tests/test_held_weapons.c). To do: starting and stopping at the edge of an arc between two moving ships |  |
| ORD-01 | Cycle every ammunition type before, during and after reload, switch back | Ammunition switched before firing: the ammunition chosen is reported the same (Vor'cha), in three pairs (scene controls 2, z1-controls to z3-controls, build 3b2e4b5). To do: during and after a reload, every type, other ships |  |
| ORD-05 | Repeat same shot against stationary, crossing, accelerating, braking and turning targets | test_held_weapons: torpedoes allow for acceleration, as in the reference. Not compared with the original |  |
| TRACT-03 | Tow while accelerating, braking and banking | The beam works on the server since 7a31228, and pulls as on the original in TRACT-02. This case itself is to do | #213 |
| TRACT-04 | Pull across shortest and longest legal range | The beam works on the server since 7a31228, and pulls as on the original in TRACT-02. This case itself is to do | #213 |
| TRACT-05 | Push against opposing thrust and through maximum reach | The beam works on the server since 7a31228, and pulls as on the original in TRACT-02. This case itself is to do | #213 |
| DAMAGE-03 | Overkill small part, hit destroyed part again, repeat on parent and critical part | test_combat_damage: damage a lost system had no health for hits once more. Not compared with the original |  |
| CONTACT-02 | Head-on, glancing, rear-end and unequal masses at low and high relative speed | Rear-end at low speed, unequal masses: where the ships come to rest and what the ram takes, the same, in three pairs (scene ram 1, c1-ram to c3-ram, build 884d789). To do: head-on, glancing, high speed. Where two ships first touch, from 8 sides for four pairs of ships, is within 0.4 units of the original (tools/contact.py) |  |
| CONTACT-03 | Repeat single and multiple contacts, both clients reporting and one delayed | Repeated rams until both die, both clients reporting: deaths, kills and scores the same, in three pairs (scene deaths 1, a1-deaths to a3-deaths, build d751882). To do: one client delayed |  |
| END-01 | Initiate, cancel if available, repeat, disconnect and take lethal fire during countdown | Same in one paired run; cancel, disconnect and lethal fire are not covered |  |
| END-07 | Reach finite score just below, exactly and just above threshold, repeat by kills | Three pairs (k-frags): the first round passes 10000 points with the seventh kill on both servers. To do: exactly at the limit and just below it. Three pairs of frags v2 on 96867fb: rounds end and begin as on the original; points 11198 to 11208 against 11087 to 11192 (END-13) |  |
| END-09 | Wait empty beyond limit, first join, first spawn, final departure, late reentry | Staged fight empty_then_full. The original locks up until its operator restarts it; ours stays open on purpose |  |
| END-14 | Start a server with a time limit, join after 0, 20 and 70 s, and let the round end and the next one start by itself | The time scene asks for the restart itself, so it does not show that rounds restart alone |  |
| OPS-02 | Choose explicit stock data and manifest, then ambiguous, absent, oversized or incomplete registry | test_registry: data that does not fit is refused. Absent and incomplete data are not covered |  |
| OPS-04 | Run auto restart default 30 seconds, custom delay, disabled zero, early restart and everyone leaving | Staged fight next_round, with a delay of 3 s. The default, 0, early restart and everybody leaving are not covered |  |
| AUDIT-01 | Review the source index and follow callees, event registration, role guards and timers for each relevant path | All 1,598 functions read and given a disposition, 33 of them in gaps that are now checks. To do: the paths they left open |  |
| AUDIT-02 | Diff every observed message and script event against wire rows and engine dispatch, including generic event subtypes | 61 messages and 24 forwarded events compared with our server, the checks and the documents. To do: correct the documents and names it found wrong |  |
| AUDIT-03 | Review reconstructed functions marked incomplete or disputed and stock bugs affecting online play | 63 marked defects read, those that touch a match in original-defects.md. To do: the open ones, and the disputed functions |  |
| HULL-sovereign | sovereign — Establish availability and team. Spawn, maneuver, fire every group, take damage, repair, die, respawn and join late | Takes damage, dies, respawns: deaths and new ships the same, in three pairs (scene deaths 1, a1-deaths to a3-deaths, build d751882). To do: firing each group, maneuvering, repair, joining late |  |
| HULL-vorcha | vorcha — Establish availability and team. Spawn, maneuver, fire every group, take damage, repair, die, respawn and join late | Fires, dies, respawns: kills, deaths and new ships the same, in three pairs (scene deaths 1, a1-deaths to a3-deaths, build d751882). To do: team choice, every weapon group alone, repair, joining late |  |

## Matched

| Check | | What is known | Issue |
|---|---|---|---|
| END-16 | Let a round with a limit of one minute end on the clock, ask for the next and let that end too | Scene time, three pairs on 0880846 (fights-20261227-m0, q): the same as on the original at every step, with the ships where the original has them. When the round ends is not compared (END-14, END-15) |  |

## Different on purpose

| Check | | What is known | Issue |
|---|---|---|---|
| JOIN-22 | Get points, leave, and join again under the same name | The original keeps scores by player number and gives a returning player a new one, so the score starts at zero. Its scripts say it was meant to be kept. Ours keeps it by name. Decided 2026-12-27 | #216 |
| END-15 | Compare when the clock of the first round starts | From the first flight to the end of a 60 s round: 50 to 52 s on the original, whose clock runs from the start of the server, and 59 s on ours (runs k-time) |  |

## Latest runs

| Run | Check | Date | Build | Result | |
|---|---|---|---|---|---|
| z2-controls | CLOAK-03 | 2026-12-27 | 3b2e4b5 (bin25) | Matched | No shield of the target falls on either |
| z3-controls | CLOAK-03 | 2026-12-27 | 3b2e4b5 (bin25) | Matched | No shield of the target falls on either |
| q1-drain | CLOAK-04 | 2026-12-27 | 32e87e7 (m0) 2c663d9d3279 | Matched | Both batteries empty at the same rates and the cloak drops after 166 s |
| q2-drain | CLOAK-04 | 2026-12-27 | 32e87e7 (m0) 2c663d9d3279 | Matched | Both batteries empty at the same rates and the cloak drops after 166 s |
| q3-drain | CLOAK-04 | 2026-12-27 | 32e87e7 (m0) 2c663d9d3279 | Matched | Both batteries empty at the same rates and the cloak drops after 166 s |
| q1-drain | POWER-01 | 2026-12-27 | 32e87e7 (m0) 2c663d9d3279 | Matched | Drawn, delivered and recovered at the same rates |
| q2-drain | POWER-01 | 2026-12-27 | 32e87e7 (m0) 2c663d9d3279 | Matched | Drawn, delivered and recovered at the same rates |
| q3-drain | POWER-01 | 2026-12-27 | 32e87e7 (m0) 2c663d9d3279 | Matched | Drawn, delivered and recovered at the same rates |
| c1-ram | CONTACT-02 | 2026-12-27 | 884d789 (bin27) | Matched | Where the ships come to rest and what the ram takes, the same |
| c2-ram | CONTACT-02 | 2026-12-27 | 884d789 (bin27) | Matched | Where the ships come to rest and what the ram takes, the same |
| c3-ram | CONTACT-02 | 2026-12-27 | 884d789 (bin27) | Matched | Where the ships come to rest and what the ram takes, the same |
| a1-deaths | CONTACT-03 | 2026-12-27 | d751882 (bin26) | Matched | Deaths, kills and scores the same |
| a2-deaths | CONTACT-03 | 2026-12-27 | d751882 (bin26) | Matched | Deaths, kills and scores the same |
| a3-deaths | CONTACT-03 | 2026-12-27 | d751882 (bin26) | Matched | Deaths, kills and scores the same |
| a1-deaths | HULL-vorcha | 2026-12-27 | d751882 (bin26) | Matched | Kills, deaths and new ships the same |
| a2-deaths | HULL-vorcha | 2026-12-27 | d751882 (bin26) | Matched | Kills, deaths and new ships the same |
| a3-deaths | HULL-vorcha | 2026-12-27 | d751882 (bin26) | Matched | Kills, deaths and new ships the same |
| a1-deaths | HULL-sovereign | 2026-12-27 | d751882 (bin26) | Matched | Deaths and new ships the same |
| a2-deaths | HULL-sovereign | 2026-12-27 | d751882 (bin26) | Matched | Deaths and new ships the same |
| a3-deaths | HULL-sovereign | 2026-12-27 | d751882 (bin26) | Matched | Deaths and new ships the same |
