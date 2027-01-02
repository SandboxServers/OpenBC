# RUN-01, cold start to first kill: the rule, written before the first flight

Scene `run01`, build d93e8ea4, undrawn. Each run starts a server and two games from nothing. The games go in through
the stock menus (Join Game, LAN, Start Query, the found game, Start); nothing places a ship, sets a clock or touches the
server. Alpha chats, Beta moves and fires, Alpha destroys Beta, Beta takes a new ship, chats, and is destroyed again.
Free for all, Multi1, ships where the game puts them. Five runs per server.

Passes on ours if, in every run:
1. Both games find the server in the LAN list, join, and fly the ship chosen.
2. The chat arrives at both, both ships move, and fire is seen on both screens.
3. Both games show the first kill, the death, the new ship and the second kill, with the same scoreboard as each other.
4. Nobody is dropped and nothing falls or hangs.
And across the five: kills and deaths as the original's; points within the original's own range widened by 35.
