# What the original's multiplayer menus offer (LAB-06)

Read from the original's scripts (`MultiplayerMenus.py`, `MissionMenusShared.py` and each
mission's `...Menus.py`). On a running game only the way in from a cold start has been
clicked through (`tools/stock_join.py`).

## Host

| Option | Values | Default | On our server |
|---|---|---|---|
| Player name | up to 15 letters; hidden for a dedicated server | the last used | none: no player of its own |
| Game name | up to 30 letters | "My Game", then the last used | `-n`, `name` |
| Password | up to 15 letters | empty, then the last used | **none**; the browser is always told there is none (HOST-11) |
| Internet or LAN | one of the two; LAN is off for modems | Internet | `--no-master` for LAN only |
| Dedicated server | on or off | off | always |
| Game | Mission1, 2, 3, 5 | the last mission set | `-m` |

## Before the round

| Option | Values | Default | On our server |
|---|---|---|---|
| Time limit | none, 5 to 45 minutes in fives; Mission5 has no "none" | none; Mission5: 20 | `--time-limit`, any number |
| Score limit | none, 1 to 10, shown as 10,000 to 100,000 points | none | `--frag-limit`, any number |
| Player limit | 2 to 8 | 8 | `--max`, 1 to 9 seats with the server's own, default 6: the browser lists 0/5 where the original lists 0/8 |
| Star system | 9: Multi1 to Multi7, Albirea, Poseidon | none: must be chosen | `--system`, default 1 |
| Ship | the 15 that can be flown | none: must be chosen | the client's choice |
| Team | Mission2, 3 and 5 | | the client's choice |

- A dedicated host can start as soon as a system is chosen; a host who plays needs a ship too.
- Missions 1 to 3 count points for the limit. A limit in kills is in the scripts, but no
  mission switches it on. Mission5 leaves the score limit's button working, though its
  scripts say it has no such limit.
- Host and client both drop the other after 45 seconds of silence.

## During and after

| Option | For whom | On our server |
|---|---|---|
| Player list with score, kills and deaths in the options window | everyone | the client's own |
| Boot a player | the host | **none** (HOST-12) |
| Ban a player's address, which also boots | the host, not for itself | **none** (HOST-12) |
| Restart at the end of a round | the host | by itself after `--restart-after` seconds |

## Client

Player name and password (15 letters each), direct join by address, Internet or LAN list,
refresh, and sorting by name, type, players and ping.
