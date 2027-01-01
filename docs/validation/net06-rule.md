# NET-06: duel and respawn over a bad line: the rule, written before the first flight

Scene `netduel`: two players. In turn each is left with no shield generator and 1 point of hull, the other fires, the
victim takes a new ship: 12 deaths, 6 each. One outage of 5 s, 200 s after the line starts. Build d93e8ea4, undrawn.

The line (the lab's, between games and server, the same for both servers): one way late by 30 to 50 ms (80 ms there and
back) or 75 to 105 ms (180 ms), 1 % or 3 % of packets lost, each way. Controls: no delay, no loss, no outage.
A run counts only if its wire record shows the delay and the loss that were asked for.

Measured per run, from the games' own logs:
1. Dropped: a player who is no longer in the game at the end. Hung or fallen games.
2. Deaths the other player never saw, and new ships the other player never saw.
3. Duplicates: a score that counts more or fewer kills or deaths than happened.
4. Observer lag: seconds from the victim's own death to the other game seeing it, and from the new ship to the other
   game seeing it. Deaths in the outage or 10 s after it are counted apart.
5. Resync: seconds from the outage's end until each game again receives the other's ship.

Ours fails a cell (one delay and one loss) if it has a drop, a hang, a crash, an unseen death or ship or a wrong score
where the original has none in that cell, or if its median lag or resync is more than 0.5 s above the original's, or
its worst more than 2 s above. A failure is repeated once with other chances of the line before it is reported as ours.
