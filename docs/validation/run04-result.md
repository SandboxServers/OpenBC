# RUN-04: melee at all seats: result (build d93e8ea4, undrawn, 2027-01-01)

Rule: `run04-rule.md`. Scene `melee8`, 5 runs per server, all run to the end. Graded by `run04-grade.py`.

**Ours does not differ from the original on any point of the rule.**

| | Ours (5 runs) | Original (5 runs) |
|---|---|---|
| Knock at the full server turned away, "Too many players." | 5 | 5 |
| A current ship missing after a join or the new round (of 15 checks) | 0 | 1 |
| Both games told the round is over, and flying in the next | 5 | 5 |
| Kills and deaths the same in both games at the round's end | 5 | 5 |
| Damage points the same in both games | 0 | 0 |
| Drop, hang or crash | 0 | 0 |

The damage points differ in every run on both servers, and only by entries for players who had already left: the game
that came back lacks them. In each run the staying game's own death count equals the times it saw itself die.

Not tried: victory by score instead of time, and anything drawn.
