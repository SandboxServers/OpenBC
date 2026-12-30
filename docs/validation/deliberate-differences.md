# Deliberate differences from the original

One list of what OpenBC does differently on purpose, or does differently with no decision
yet. "Open" means that no recorded decision was found: it is not a reason against the
difference. Defects of the original that are not copied are in
[original-defects.md](original-defects.md); measured rows are in [checks.csv](checks.csv).

## Decided

| Id | Difference | Original | OpenBC | Decided by | Reason | Record |
|---|---|---|---|---|---|---|
| DIFF-01 | A returning player's score | New player number, score starts at zero | Kept by name | the owner, 2026-12-27 | The original's scripts say it was meant to be kept | JOIN-22. The grader reads past exactly this at a return ("returner's score", tools/stock_controls.py): ours shows the old row where every original has nothing; anything more or less is a difference. The kept score counts toward the round's limit (points, or kills in a kill-limit game), so a round with a returning player can end sooner than on the original; the grader reads past exactly the score messages of the ships that were then not destroyed (seen with a score limit in scene evening; a kill limit was not flown) |
| DIFF-02 | A hardpoint file the player lacks | Compares only files both have, lets the player in | Refused | the owner, 2026-12-28 | The original's way lets a player delete a `.pyc` and supply a `.py` unseen | JOIN-06 |
| DIFF-03 | A changed file in `Scripts/Multiplayer` | Offers its own copy (OK or Cancel) | Refused, naming the file | the owner, 2026-12-28 | We ship no game files to offer | JOIN-20 |
| DIFF-04 | Joining after a round has ended | Closed until the operator starts the host anew | Newcomers wait while the results are shown and come in with the next round | the owner, 2026-12-28 | A dedicated server should not have to be restarted to fill its seats | END-17, JOIN-09, original-defects.md |
| DIFF-05 | Bans | The address the client states | Also the address its packets come from | the owner, 2026-12-28 | A client can state any address | JOIN-13 |
| DIFF-15 | Settings (0x00), GameInit (0x01) and UISettings (0x16) sent by a player | The connected host seems to act on them (read in the source, not tried) | Dropped | OpenBC takeover (coordinating session), 2026-12-28 | Obeying would let any player change the game for all | messages-host-only-from-player; `tests/test_relay_shapes.c` (work/kind16-fixture 9d73192) |

## Open

| Id | Difference | Original | OpenBC | What is known | Record |
|---|---|---|---|---|---|
| DIFF-06 | Player numbers | 2 to 126 | 2 to 110; 111 and up go to those refused at the door | The code states the ranges, not why the split is here | `include/openbc/player_ids.h` |
| DIFF-07 | Host names in the ban list | Looked up at every connect | Looked up at the start and after the list has changed while nobody is in | The code's reason: a slow lookup stops the one thread, and anybody can send a connect. No decision recorded | JOIN-13 |
| DIFF-08 | A ban list that cannot be opened | Bans nobody | Keeps the list as last read | Read from the source, not measured | JOIN-13 |
| DIFF-09 | An empty server after a round | Locks up until restarted | Stays open | Recorded as "on purpose", nobody named | END-09 |
| DIFF-10 | A player straight back from the same address | With the same connect key (the lab's games) they wait until 15 s after leaving. With a new one (a real game through the menus) within that time, the return mostly fails or takes long, often with bogus entries in its player list or a crash of the returning game | Taken at once, except within 2 s of a disconnect (a rate limit of ours, issue #49) | Copying either would help nobody; seen on the original in runs at 5, 10, 13 and 16 s. No decision asked for | JOIN-12 |
| DIFF-11 | Torpedo rate | No limit known | Damage is not counted for more than one torpedo per 0.3 s on average, bursts of 8 allowed; the shot is still shown to all | Whether a stock ship's volleys can reach it is being checked (ship sweeps) | `server_dispatch.c` |
| DIFF-12 | Collision reports | Not checked against the ships' distance, as far as recorded | Refused when the ships are too far apart | Anti-cheat | `docs/game-systems/collision-rate-limiting.md` |
| DIFF-13 | Clearing a wreck before the new ship is announced | The wreck stays | Taken off the other players' screens before the new ship is announced, unless `--keep-wrecks` or `clear_wrecks = false` | Hides a defect the original has. Decided by the owner on 2026-12-28. The same at a round restart: there the original's game passes over ships while removing them (original-defects.md), and ours also has a kept one deleted. The grader reads the new ship `NAME1` of an original as the player's ("restart ghost", tools/stock_controls.py) | SPAWN-09, MODE-02 |
| DIFF-14 | Administration | The host's menus and dialogs | Command line, `server.toml` and the ban list file | No list of the original's host actions has been compared yet | OPS-01 |
| DIFF-16 | The new-player notice after a second "ready" | Sends it twice to that player: its host lists them twice in its recipient lists from then on | Sends it once | A fault of the original: seen as the second notice; read from its source, that player then gets everything relayed twice and their own relayed messages back, others are not affected. No decision recorded. A stock client says ready once | JOIN-08 |
| DIFF-17 | The event "mission started" after every new ship | Never sends it, and its players' games freeze in a busy fight | Follows each new ship it tells a player of with the event, for nobody in particular, unless `--no-fresh-music` or `fresh_music = false` | Hides a defect the original's client has (its combat music, original-defects.md): the music's check starts again with one handler. 3 flights with it, 32 to 39 new ships, no stop over 0.26 s; 3 without, all froze. Decided by the owner on 2026-12-29 | `server_send.c`, `tests/test_send.c` |
| DIFF-18 | The address a player is told under | Passes on the address the player's game reports | Tells each player under an address of its own, made from the seat, in a range nobody has | Players don't learn each other's addresses. Games talk through the server, so none is needed. Decided by the owner on 2026-12-29 | `server_handshake.c`, `tests/test_late_join.c` |
| DIFF-22 | Points for a kill | In about half the runs counts part of the killing hit's leftover twice (+39 to +69 points measured with a torpedo; a phaser kill could add a few, not measured) | Counts it once | Proposed by combat and OpenBC takeover, awaiting the owner: we don't count twice by chance. Why the original does it only sometimes is not known | original-defects.md, JOIN-21 |
| DIFF-23 | The shove of a torpedo or pulse bolt on a server-owned ship (the captains') | The host pushes a ship hit on the hull by 0.01 x the bolt's speed over the ship's mass (a photon on a shuttle: 0.013 units/s); phasers none | Not applied. Players' ships: their own reports rule there, and the original's effect was 0.01 units on a shuttle (three recordings) | Proposed by combat and OpenBC takeover, awaiting the owner | ShipClass.cpp#L2393 |
