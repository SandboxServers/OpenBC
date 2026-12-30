# How to repeat the checks that no scene covers

Ten matched checks are not flown by the renewal plan, which flies scenes only. Each is
repeated by hand with the tool below, on a build of today, three runs on each server.

`LAB` and `LAB3` are two copies of the game in the lab, `BIN` holds our programs, `OUT`
is a new folder for each run. Every command takes
`--launcher openbc-play.exe --bin BIN --server ours` or `--server stock`, and runs on the
loopback address only. A result counts for the check it was measured for: one set of
runs may serve several checks only where each has its own reading below.

| Check | Command (after `python tools/`) | What to compare |
|---|---|---|
| HOST-06 | `stock_host.py LAB --third LAB3 --scene states --out OUT`, then `stock_host.py --compare STOCK OURS`; for two players of one name `stock_queries.py LAB --out OUT`, then `stock_queries.py --compare STOCK OURS` | The server browser's answers after a freed slot, a taken seat, two players of one name and a respawn: count, names, order |
| HOST-10 | `stock_roster.py LAB --third LAB3 --names Abcdefghijklmno,Abcdefghijklmno,Pqrstuvwxyzabcd --out OUT` (15 letters), and again with `--names Abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrst,Abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrst,Zyxwvutsrqponmlkjihgfedcbazyxwvutsrqponmlkjihg` (46 letters); `stock_queries.py LAB --out OUT`, once with `--game-name Abcdefghijklmnopqrstuvwxyzabcd --empty-only`; `stock_queries.py --compare STOCK OURS` | What every player is told of names of 15 and of 46 letters, and what the browser is told of a long server name |
| HOST-11 | `stock_access.py LAB --scene password --out OUT` | No password, a wrong one and the right one in other letters: what the client is told, whether a slot is used, the browser's status |
| JOIN-02 | `stock_seats.py LAB --third LAB3 --scene race --out OUT`, and again with `--scene halfway` and `--scene twice` | Who gets the last seat, what the other is told, and how long an abandoned join holds the seat |
| JOIN-04 | `stock_roster.py LAB --third LAB3 --names Rook,rook,ROOK --out OUT`, and again with `Rook1,Rook,rook` and `Rook,Rook,rook` | The names every client is told |
| JOIN-07 | `stock_ready.py LAB --record DIR --out OUT`, again with `--collisions off`; `stock_roster.py LAB --third LAB3 --names Rook,rook,ROOK --out OUT` | The settings message byte for byte but for the game time |
| JOIN-10 | `stock_roster.py LAB --third LAB3 --waiting --out OUT` | Player numbers and the ranges of ship numbers when the first to join takes its ship last |
| JOIN-11 | `stock_leave.py LAB --third LAB3 --stage STAGE --how HOW --out OUT` with `quit` and again with `kill` for the stages selection, alive, dying and results, and with `kill` only for check and ready (there is no menu yet to quit from); `stock_leave.py --compare STOCK OURS` | What those who stay are told, stage by stage |
| JOIN-14 | `stock_host.py LAB --scene altered --alter shields --out OUT`, again with `engine` and `battery` | The altered player is put out within a second with reason 4; the other stays |
| JOIN-17 | `stock_roster.py LAB --third LAB3 --out OUT`; `stock_roster.py --read DIR... --repeats` | Which names every client is told, in which order and how often, and the browser's answers |

`stock_roster.py --read` only prints what was told: hold the printouts of both servers
beside each other. Without `--repeats` a message told twice in the same words is printed once. What the old runs
were given is in [runs.csv](runs.csv); of the 46-letter player names only the 32 letters the
game kept are on record.
