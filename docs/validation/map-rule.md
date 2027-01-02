# When a star system (MAP) check closes: a proposed rule

Proposed on 1 January 2027 for flights made after it is agreed; it judges no flight made before.
To be reviewed by evidence engineering and agreed by the orchestrator. It covers the nine MAP rows.

## Flights and grade

As in [the ship rule](hull-rule.md): three pairs, fixed, drawn, one build and one pilot named before
the first judged flight; each pair graded MATCHED by `stock_controls.py --compare` with the other two
original runs as `--scatter` and the other two of ours as `--again`; the scene's tolerances settled
from three unjudged original flights first; a reading that cannot be taken, and more pairs, as the
ship rule says.

Where a ship appears is drawn at random by the game (within 100 units on each axis, clear of every
body), so a place at spawning is judged as a range: each spawn of ours lies in that box and inside
no body, as the original's do.

## Parts of the check

A thing that happens on neither server proves nothing: each part below has to happen in the
original's three runs, else it stays open.

| Part | How | Ours passes if |
|---|---|---|
| Availability for each mission | script audit: the four missions build the system list from SpeciesToSystem | nothing excludes a map for a mission |
| Browse, label, index | the server list (`tools/stock_queries.py`) and the game's `map` line | same name and index on both |
| Join, spawn together | tour scene, both players | both are in the set and see each other |
| Landmarks, set | tour scene: the `bodies` and `in` records of each place; maps 8 and 9 warp to every place | each game lists the same bodies and names the same set |
| Hazards | maps 4 and 7: a ship inside a sun's atmosphere; maps 5 and 6: a ship inside a nebula | the sun's damage (maps 4 and 7), the sensors' shortening (5 and 6) and map 6's own damage happen alike |
| Obstruction | maps 1 and 6: an asteroid between the two; maps 2 and 7: a planet between | what is fired hurts the target, or does not, alike |
| Die, respawn | `beta selfdestruct`, then the next ship | as the grade has it |
| Rejoin | `leave Beta`, `join Beta` | the joiner is in the same system and sees what the host has |
| Restart | `restart`, then both spawn again | both ships appear, in the box |

Not covered: the sun as an obstruction (too large to fire across), the sun of maps 8 and 9
(70000 units out), the asteroid fields of map 7 (the data has no bodies for them), and missions
2, 3 and 5 in flight beyond the script audit. Each is written in its row.
