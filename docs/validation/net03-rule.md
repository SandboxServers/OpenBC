# NET-03: join and death bursts over a line that loses and reorders: the rule, written before the first flight

Scene `netburst`: team deathmatch with 6 computer captains that join as players and fly by themselves, so that a join sends a burst of large messages. Alpha is in;
Beta joins, leaves and joins again three more times; between, three new rounds (every ship goes and comes at once) and
twice both players destroy their ships at the same moment. Build d93e8ea4, undrawn.

The line (the lab's, between games and server, the same for both servers): one way late by 20 to 180 ms, so that packets
overtake each other, with 3 % lost (cell A), or 10 % lost and 2 % twice (cell B). Control: no delay, no loss.
A run counts only if its wire record shows the delay and the loss that were asked for. 5 runs per server and cell.

Measured per run, from the games' own logs:
1. Complete world: 10 s after each join and each new round, do both games list the same ships by name and number?
2. Time from the joiner's flying to the first moment it lists every ship Alpha lists.
3. Join failed, player dropped, game hung or fallen.

Ours fails a cell if it has an incomplete world, a failed join, a drop, a hang or a crash at a rate the original does not
have in that cell, or if its median time in 2 is more than 0.5 s above the original's, or its worst more than 2 s above.
A failure is repeated once with other chances of the line before it is reported as ours.

Changed before grading: the first 30 runs asked for 8 computer ships, which only modded games have, so none appeared
and only the two players' ships existed. They are a small-world sample, not this rule's test.
