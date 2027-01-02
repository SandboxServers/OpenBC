# AUDIT-05: the branches, registrations, role guards and timers a dedicated server can reach

Closed 2 January 2027. Tables: [audit-05-code.csv](audit-05-code.csv) (1008 places in the rebuilt game code, 329
reachable) and [audit-05-scripts.csv](audit-05-scripts.csv) (503 places in the scripts multiplayer loads, with the
role-flag reads the first index missed, 114 reachable). Every place carries a check ID or the proof why it needs none.

## The question asked of every place

Can the behaviour this line brings happen on a dedicated multiplayer server?

- The behaviour is judged, not whether the line runs: registering a handler that only a local player's pane, bridge or
  camera can raise is `no`. Saved games, editors, consoles and single-player scripts are `no`.
- A dedicated server has no player ship; computer ships and starbases of stock missions count.
- "Never created" or "never posted" only after looking in the scripts and maps too.
- The operator's own screens count only where something reaches the players through them; the server machine's own
  music and sound do not (nobody in a game can see or hear them; the owner may object).
- A computer ship's warp (SPAWN-10) counts.

## How it was read

Two sessions read every place blind, neither seeing the other's table; evidence engineering settled the differences from
the source (115 in the code, 42 in the scripts). Then one blind sample of 40 from each final table: 1 and 2 answers
differed, where more than 2 would have failed it.

A place marked reachable without a check ID is a registration or engine step whose behaviour is judged where its handler
or timer is made (the reason says so).

## What it found without a check

No pause in multiplayer (HOST-14) and the client's bad-connection notice (NET-15). A computer ship's warp got SPAWN-10.
Switching collisions during a match belongs to RX-COLLISION_ENABLED.

## What it does not cover

- Callees were followed one level, and only from NetFile, MultiplayerGame and the warp sequence.
- The site index is made from the game's own names. The 660 library files (gamespy, netimmerse, python) and the headers
  were checked for those names and have none of their own behaviour under them; their own behaviour is not indexed.
