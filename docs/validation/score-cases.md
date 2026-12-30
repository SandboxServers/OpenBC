# Who scores what: the cases

The original's rules are the mission scripts' `ObjectKilledHandler`, `DamageHandler`
and `CheckFragLimit`, run by the dedicated host. Scores, kills, deaths and damage are
kept by **player number**; nobody is ever taken out of those lists.

Grade: **flown** = measured on both servers; **source** = read from the original's
scripts only, not flown. A flown case names its check in `checks.csv`.

## One ship destroyed

| Case | Original | Ours | Grade |
|------|----------|------|-------|
| Several players damaged it | Each is given its share of the damage; the last shot's owner also gets the kill | The same | flown (END-04, END-06) |
| A damager was destroyed first | Still credited | The same | flown (END-06) |
| A damager left first | Still credited, under its number | The same | flown, nine pairs (END-06) |
| A damager left and came back first | Credited to the old number; the new one starts at 0 | Credited to the returning player, who keeps the score (JOIN-22, deliberate) | flown, three pairs (scene contribreturns) |
| A damager's number was given to somebody else | The newcomer has the old number's entry | Pending damage is cleared for the number | source; not flown |
| Two players of the same name, one of them gone | Two numbers, two scores | Scores are kept by name: the second is "Name1" while the first is there; if the first has left when the second comes back, the second gets the first's score (a limit of JOIN-22) | ours: read from the code; not flown |
| A damager changed team first | Counts for the team they are on at the death | The same | flown, one pair (scene teamchange) |
| Torpedoes of a player who has left | Hit and hurt, earn nobody anything | The same | flown (SPAWN-07) |
| The victim left while damaged | A death, and the damagers are credited | The same | flown (END-06) |
| Self-destruct or collision, damaged by others | A death, nobody's kill, damagers credited | The same | flown (END-05, END-06) |
| Team game, teammate destroyed | No kill | The same | flown (MODE-02) |
| Mission5, attacker lost to nobody | A kill for the defenders' team | The same | source; unit test |
| Ship replaced without being destroyed | Damage is kept by ship: counts for nobody | The same | source; unit test |

## More than one at a time

| Case | Original | Ours | Grade |
|------|----------|------|-------|
| Two ships destroy each other | Two separate deaths, each handled in turn | The same | flown (rammed scenes) |
| The first of the two reaches the limit | The dedicated host is not sent its own end of the round: it counts the second too and sends the end again | The same | source; unit test. A later kill that reaches the limit after the end was flown (scene lastfrag, three runs). Two in the same ram were never staged on the original (scene doubleloss, eight flights) |
| Time runs out in the tick of a kill | Whichever is handled first | The same order is not proven | source; not flown |
| The starbase is destroyed in the kill that reaches Mission5's limit | The starbase's end wins | The same | source; unit test |

## Which count ends the round

| Mission | Original | Ours |
|---------|----------|------|
| 1 (deathmatch) | Any player's score (limit × 10,000) or kills; reason "score limit" for both | The same |
| 2 and 3 (teams) | A team's score or kills; reason "score limit" for both | The same |
| 5 (starbase) | The defenders' kills only, no score limit; reason "frag limit" | The same (flown at a limit of 1, four pairs) |

A player who left and came back twice can have their points split over the two old
numbers when both are credited while they are away. The round does not end on the sum
until they are back and somebody is destroyed. The original, which starts a returner
at 0, would not end it either.
