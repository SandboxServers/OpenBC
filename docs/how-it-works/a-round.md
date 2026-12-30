# A round from creation to restart

A round starts when players arrive, ends when a limit is reached or the starbase falls, and is followed by a new one
30 seconds later unless the host turns that off. Here it is as seen by someone who joins halfway.

## Before you arrive

The host picks the mission, the star system and the limits, and starts the server. In the starbase mission the server
puts the starbase in place. While nobody is there, the round clock doesn't run down. The original's clock starts with
its server, so a first round on ours runs longer. That difference is on purpose
([END-15](../validation/pages/checks/END-15.md)).

## You join halfway

The server checks your files and sends the settings. Then you get the round as it stands: the mission rules, the
scores, including those of players who have left, every ship, the torpedoes in flight and the holes in the hulls. You
pick a ship and fly. [What happens when a player joins](a-player-joins.md) has each step.

## Someone wins

| Why the round ends | When |
|---|---|
| Time | The time limit runs out. While the starbase is burning, the server waits for it. |
| Score or kills | A player or team reaches the limit. |
| Starbase destroyed | Starbase mission only, once it has burned out. |
| Friendly fire | Only if the host chose the strict mode. |

The server sends everyone an end message with the reason. It names no winner; the players' games show the result from
the scores they already hold. (That last part is inferred from the message's contents.)

A match on time with equal scores ends with no winner, as far as it has been compared
([END-08](../validation/pages/checks/END-08.md)).

## The results

Your game shows the results, and nobody can fire. A kill that lands just after the end still counts, except in the
starbase mission after the starbase has died. Someone who joins now waits for the next round.

## The next round

After 30 seconds the server starts again by itself (`--restart-after` changes this; 0 turns it off, and then no new
round starts while anyone stays). Then:

1. Everyone is told to restart.
2. Scores, kills, deaths, teams and torpedoes are cleared, and leftover ships are removed.
3. The starbase comes back, and the clock starts afresh.
4. Waiting players are let in, and everyone picks a ship again.

If everyone leaves after a round, the server resets at once. The original stays locked until its host is restarted
([END-09](../validation/pages/checks/END-09.md)).

## What is and isn't shown

| What | State |
|---|---|
| Rounds ending at the score and kill limits | In progress: matched, but not tried landing exactly on the limit ([END-07](../validation/pages/checks/END-07.md)) |
| Ending on the clock and restarting | Matched ([END-16](../validation/pages/checks/END-16.md)) |
| Starbase destroyed | In progress: ends the round as on the original; time running out and near-simultaneous deaths are still to try ([MODE-07](../validation/pages/checks/MODE-07.md)) |
| Restarting with things still in flight | In progress: a burning wreck works alike; held beams and torpedoes across a restart are untried ([END-11](../validation/pages/checks/END-11.md)) |
| A next round starting on its own | Not shown in a paired test yet ([END-14](../validation/pages/checks/END-14.md)) |
| The starbase's explosion at the end | A gap: the original's blast does damage as the round ends, ours doesn't ([DAMAGE-06](../validation/pages/checks/DAMAGE-06.md)) |

## Next steps

- [Follow one torpedo](a-shot.md)
- [When a match ends](../papers/matches/end.md), the technical paper
- [Game modes and scoring](../reference/game-modes-and-scoring.md)

*Applies to the main branch. There are no releases yet.*
