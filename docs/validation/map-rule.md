# When a star system (MAP) check closes: a proposed rule

Proposed on 1 January 2027 for flights made after it is agreed; it judges no flight made before.
To be reviewed by evidence engineering and agreed by the orchestrator. It covers the nine MAP rows.

## Flights and grade

As in [the ship rule](hull-rule.md): three pairs, fixed, drawn (unless evidence engineering has agreed in writing, before the first judged
flight, that the part's readings are the same undrawn), one build and one pilot named before
the first judged flight; each pair graded MATCHED by `stock_controls.py --compare` with the other two
original runs as `--scatter` and the other two of ours as `--again`; the scene's tolerances settled
from three unjudged original flights first; a reading that cannot be taken, and more pairs, as the
ship rule says.

**Placement.** The game's script (`MissionMenusShared.FindGoodLocation`) draws each axis as
`GetRandomNumber(200) - 100` and takes the first of 50 draws where `IsLocationEmptyTG` says the ship's
radius fits (after that it steps away from such a draw until it does). So a place at spawning is judged
by this test and not by a tolerance: every spawn in all six runs (first appearance, respawn, rejoin,
restart) lies in that box, or is accounted for by the stepping, and clear of every body of the map.

**Tolerances settled** (1 January 2027, before any judged flight): three unjudged original flights per
map (`tol-maptour`, version 3) differ from each other in no reading, so the scenes' tolerances stand.

**The first round is set aside** (2 January 2027, agreed by evidence engineering). Pair 1 of all nine maps
(`mapj1`, pilot 9169b6c08aa0) was flown with a pilot that loses lines of a game's own record (mostly at
`leave`, in games of both servers), fixed by #528. The reason is the lost lines, not what the runs showed;
the runs stay on file as Invalid, and a difference seen in an intact one is said with the result: before
grading against scatter runs, maps 2, 4, 5, 7, 8 and 9 showed the other player's view of a jumped ship
off its path, and map 6 shields read 99.67 to 99.73 on the original against 100 on ours. All 54 flights
are flown again with the map branch's pilot 8b4b18e401a9 and our server of main af0b9d44 (named here, before
the first of them).

## Parts of the check

A thing that happens on neither server proves nothing: each part below has to happen in the
original's three runs, else it stays open.

| Part | How | Ours passes if |
|---|---|---|
| Availability for each mission | script audit, and the four missions flown per map (next row) | nothing excludes a map for a mission |
| Browse, label, index | scenes `mapq<map>m<mission>`: the server list's question, each map with missions 1, 2, 3 and 5; the game's `map` line | the same map name, index and mission on both |
| Join, spawn together | tour scene, both players | both are in the set and see each other |
| Landmarks, set | tour scene: the `body` records (setup `bodies`) and the `in` records of each place; maps 8 and 9 warp to every place | each game lists the same bodies and names the same set |
| Hazards | maps 4, 7, 8 and 9: a ship just outside a sun's reach, then inside it; maps 5 and 6: a ship inside a nebula | nothing happens outside and the same happens inside (damage or death); the sensors' shortening and map 6's own damage alike |
| Obstruction | maps 1 and 6: an asteroid between the two; maps 2 and 7: a planet between | what is fired hurts the target, or does not, alike |
| Die, respawn | `beta selfdestruct`, then the next ship | as the grade has it |
| Rejoin | `leave Beta`, `join Beta` | the joiner is in the same system and sees what the host has |
| Restart | `restart`, then both spawn again | both ships appear, in the box |

A part a player can reach is flown or the row stays In progress. Only a part shown impossible is
excluded, with its proof: the asteroid fields of map 7, if the game's own list of bodies shows no
asteroid there in all three original runs. Maps with several suns (map 4) have one flown; a difference
there, or in how the server names a sun, reopens the others.
