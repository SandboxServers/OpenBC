# When a ship (HULL) check closes: a proposed rule

Proposed on 1 January 2027 for flights made after it is agreed; it judges no flight made before.
To be reviewed by evidence engineering and agreed by the orchestrator.

Three flights on each server, drawn, one build, one pilot. One rule for the 15 ships.
"Agrees" means what it means elsewhere: `stock_controls.py --compare` with the two other original
runs as scatter and the two other of ours as confirmation finds no confirmed difference in the
steps where the ship is the one looked at. `roster_table.py` only helps to find where to look.

| Part of the check | Scene | Ours passes if |
|---|---|---|
| Availability, team | none: the menu and species tables of the game's scripts (done for the three excluded rows) | each ship is offered as species 1 to 15, and its side is the script's |
| Spawn, species, child ids, order, count, max hp | roster scene, link tapped | the creation message each server sends a late joiner has the same class, species, layout and parts; state bytes within what the original's three differ among themselves; the original's readable state agrees with its own message |
| Maneuver | roster scene: fly and turn | agrees, paths included |
| Every weapon group | roster scene: each group the ship has, fired | agrees |
| Six faces, damage, repair | roster scene: one volley a face, then the waits | agrees; each face falls on both or neither |
| Die, respawn | roster scene: the next ship is taken after a death | agrees; the new ship has full parts |
| Join late, snapshot | roster scene: `leave Alpha`, `join Alpha` | agrees at the joiner's steps |
| Special abilities | new steps for ships that have them: cloak and decloak (Bird of Prey, Vor'cha, Warbird), tractor on a target (ships with a projector) | agrees: state, what the other screen sees |
| Arcs | new scene: the target at angles inside and outside each bank's arc, one bank or tube asked at a time | the same emitter fires, or none, at every angle |
| Unavailable selections | none | written in the row |

A difference that is found is a finding and stays on the row until it is explained or mended; it is
not widened away. Where the original's own three runs differ, the existing grade already allows it.

## A part that cannot be read in a run that did its steps

Such a run is never replaced, and its other readings count. The part it cannot give is judged on
the other runs where at least three of the original's give it, and the row names the run.
Otherwise one more pair is flown and every run so far stays.
