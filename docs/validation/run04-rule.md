# RUN-04: melee at all seats: the rule, written before the first flight

Scene `melee8`: Team Deathmatch, eight seats, ten minutes. One game stays. Seven computer captains fill the server and a
second game knocks (it must be turned away as on the original). They go; the second game joins, six captains come, both
players destroy their ships at once, the second leaves and comes back into the freed seat, both destroy at once again,
the time limit ends the round, a new round starts. Build d93e8ea4, undrawn, no bad line. 5 runs per server.

Held against the original:
1. The knock at the full server: turned away, with the same words.
2. After each join and the new round: no current ship missing in either game.
3. At the round's end both games show the same score of every player and team as each other, and count each of the four
   self-destructs the same way as the original's games do.
4. Both games are told the round is over, and both fly again in the next.
5. No drop, hang or crash.

Ours fails if any of these happens on ours more often than on the original. Victory by score rather than time is not
tried here.
