# Deliberate differences from the original

One list of what OpenBC does differently on purpose, or does differently with no decision
yet. "Open" means that no recorded decision was found: it is not a reason against the
difference. Defects of the original that are not copied are in
[original-defects.md](original-defects.md); measured rows are in [checks.csv](checks.csv).

## Decided

| Difference | Original | OpenBC | Decided by | Reason | Record |
|---|---|---|---|---|---|
| A returning player's score | New player number, score starts at zero | Kept by name | Steve, 2026-12-27 | The original's scripts say it was meant to be kept | JOIN-22 |
| A hardpoint file the player lacks | Compares only files both have, lets the player in | Refused | Steve, 2026-12-28 | The original's way lets a player delete a `.pyc` and supply a `.py` unseen | JOIN-06 |
| A changed file in `Scripts/Multiplayer` | Offers its own copy (OK or Cancel) | Refused, naming the file | Steve, 2026-12-28 | We ship no game files to offer | JOIN-20 |
| Joining after a round has ended | Closed until the operator starts the host anew | Newcomers wait while the results are shown and come in with the next round | Steve, 2026-12-28 | A dedicated server should not have to be restarted to fill its seats | END-17, JOIN-09, original-defects.md |
| Bans | The address the client states | Also the address its packets come from | Steve, 2026-12-28 | A client can state any address | JOIN-13 |

## Open

| Difference | Original | OpenBC | What is known | Record |
|---|---|---|---|---|
| Player numbers | 2 to 126 | 2 to 110; 111 and up go to those refused at the door | The code states the ranges, not why the split is here | `include/openbc/player_ids.h` |
| Host names in the ban list | Looked up at every connect | Looked up at the start and after the list has changed while nobody is in | The code's reason: a slow lookup stops the one thread, and anybody can send a connect. No decision recorded | JOIN-13 |
| A ban list that cannot be opened | Bans nobody | Keeps the list as last read | Read from the source, not measured | JOIN-13 |
| An empty server after a round | Locks up until restarted | Stays open | Recorded as "on purpose", nobody named | END-09 |
| Reconnecting at once from the same address | A player who left waits about 15 s | Taken at once, except within 2 s of a disconnect (a rate limit of ours, issue #49) | | JOIN-12, `server_handshake.c` |
| Torpedo rate | No limit known | Damage is not counted for more than one torpedo per 0.3 s on average, bursts of 8 allowed; the shot is still shown to all | Whether a stock ship's volleys can reach it is being checked (ship sweeps) | `server_dispatch.c` |
| Collision reports | Not checked against the ships' distance, as far as recorded | Refused when the ships are too far apart | Anti-cheat | `docs/game-systems/collision-rate-limiting.md` |
| Clearing a wreck before the new ship is announced | The wreck stays | Off unless `OPENBC_CLEAR_WRECK` is set: a trial | Would hide a defect the original has | SPAWN-09 |
| Administration | The host's menus and dialogs | Command line, `server.toml` and the ban list file | No list of the original's host actions has been compared yet | OPS-01 |
