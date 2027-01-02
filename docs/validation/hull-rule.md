# When a ship (HULL) check closes

Agreed on 1 January 2027 (reviewed by evidence engineering, agreed by the orchestrator) for flights
made from then on; it judges no flight made before. One build is used for all 15 ships, named before
the first judged flight and fixed until the last pair is flown. It covers the 15 HULL rows
in progress; HULL-cardfreighter is excluded already (no player can choose it).

## Flights and grade

- Three pairs, fixed: 3 drawn flights on each server, one build, one pilot. Every flight counts.
- Each pair is graded by `stock_controls.py --compare`, with the two other original runs as
  `--scatter` and the two other of ours as `--again`. A ship's pair matches when no step in its
  listed range (its join and death steps included) shows DIFFERS or unclear, and no run-level or
  world-check reading does; only another ship's range may keep the run from MATCHED. An
  unconfirmed difference in the range counts. All three of a ship's pairs have to match.
- A roster scene holds four ships. Before flying, each ship's step range is listed with the
  scene. A difference in a ship's range is that ship's.
- `roster_table.py` only helps to find where to look.
- The scene's tolerances (hull 3, shield 5) are a first guess. Before the judged flights, three
  original flights of the new scene version settle them: the largest difference among the three,
  never wider than now. The scene then gets a new version, and those three are not judged.

## What has to happen, on the original

A thing that happens on neither server proves nothing. In the original's three runs each weapon
group fires, each of the six faces is hit and drops, the volley with shields off lands on the hull,
a damaged part
regains condition, the ship dies and the next one appears, and each ability below does what it does. Where the
original does not show it, that part of the row stays open.

| Part of the check | Scene | Ours passes if |
|---|---|---|
| Availability, team | none: the menu and species tables of the game's scripts | each ship is offered as species 1 to 15, and its side is the script's |
| Spawn, species | roster scene, link tapped | the creation message each server sends a late joiner has the same class, species, layout and order of parts; each state byte within the original's three, widened by 1; the original's readable state agrees with its own message |
| Child ids, order, count, max hp | roster scene, pilot order `census`, record `part` | every game (both players, and the original's host) writes each part's name, object id (counted from the ship's) and max condition as the ship appears; ours' players have the same as the original's. Our server has no such view: its max hp is shown only by damage agreeing |
| Maneuver | roster scene: fly and turn | paths included in the grade |
| Every weapon group | roster scene: each group the ship has, fired | grade |
| Six faces, hull, damage, repair | roster scene: one volley a face, one with shields off, then the waits | grade; each face falls on both |
| Die, respawn | roster scene: the next ship is taken after a death | grade; the new ship has full parts |
| Join late, snapshot | roster scene: `leave Alpha`, `join Alpha` | grade at the joiner's steps |
| Cloak | Bird of Prey, Vor'cha, Warbird, Kessok Heavy, Kessok Light: `cloak 1`, wait, `cloak 0`, wait | state, and what the other player sees |
| Tractor | Akira, Ambassador, Galaxy, Nebula, Sovereign, Shuttle, Vor'cha, Warbird, Marauder, Keldon, Cardassian Hybrid: tractor on at a target where the ship's own emitter reaches (ahead; astern for the Keldon, whose emitters point only down and aft), fly, off | target held and moved alike |
| Arcs | new scene: 26 directions around the ship (faces, edges, corners of a cube), one distance, phasers, then torpedoes, then pulse where it has it | in the shooter's own `banks` record (which bank is firing, at every tick) the same banks fire in each direction as on the original; tubes by their counts. A bank the original never fires, or never holds back, over the 26 leaves the row open until it is read (directions are added before flying if a bank may be missed) |
| Unavailable selections | none | written in the row |

A difference that is found is a finding and stays on the row until it is explained or mended; it is
not widened away.

## A part that cannot be read in a run that did its steps

`stock_controls.py --compare` skips a reading that the paired run or a `--scatter` run lacks, marks
the step unclear with a line that names the reading and the run, and grades the step's other
readings as usual. (A gap in an `--again` run marks nothing.) So:

- The run is never replaced. One more pair is flown and every run stays: four pairs, each compared
  with the three other original runs as `--scatter` and the three other of ours as `--again`. All
  four, the extra one included, have to match as above.
- The run's other readings are judged in those comparisons. A step that is unclear only by the line
  naming that reading and that run does not stop a match; any other unclear line or difference does.
- The missing reading is judged by comparing the three pairs that give it, the run's own pair left
  out, each with the two other of them as `--scatter` and `--again`. None may show a difference or
  an unclear in it.
- Where more than one run lacks a reading, pairs are added the same way until three pairs give it,
  at most two pairs in all; beyond that the row stays open.
- If more of our runs than of the original's lack the same reading, that is a finding and the row
  stays open: a reading can also be empty because our server never sent it.
