# RUN-05, each mode to its two ends, in both join orders: the rule, written before the first flight

Scenes `run05-*`, build d93e8ea4, undrawn, two real games, Multi1 (map 3). Modes: free for all (Mission1), team
deathmatch (Mission2), sides (Mission3), starbase (Mission5). Ends: the clock, and the mode's other one (a limit of
two kills; for the starbase, its destruction). Each once with Alpha joining first and once with Beta first, one run per
server: 16 configurations, 32 runs. A round is fought, chat is sent on the results screen, the host asks for a new
round, and in it one ship is destroyed again.

A configuration passes on ours if:
1. Every step answers as the scene says, and no game or server falls, hangs or drops anybody.
2. At the round's end both games show the same winner and scoreboard shape (who has kills and deaths) as the original;
   points within 35 where the fight was the same.
3. Both hear the chat sent on the results screen.
4. In the new round scores start at zero, both fly, no ship of the old round is left, and the kill is scored.
5. The two join orders end alike.

A difference is flown three more times on each server before it is called one.
