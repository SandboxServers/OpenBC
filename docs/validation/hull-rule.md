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
the ship dies and the next one appears, and each ability below does what it does. Where the
original does not show it, that part of the row stays open.

| Part of the check | Scene | Ours passes if |
|---|---|---|
| Availability, team | none: the menu and species tables of the game's scripts | each ship is offered as species 1 to 15, and its side is the script's |
| Spawn, species | roster scene, link tapped | the creation message each server sends a late joiner has the same class, species, layout and order of parts; each state byte within the original's three, widened by 1; the original's readable state agrees with its own message |
| Child ids, order, count, max hp | roster scene, new pilot record `parts0` | every game (both players, and the original's host) writes each part's name, object id (counted from the ship's) and max condition as the ship appears; ours' players have the same as the original's. Our server has no such view: its max hp is shown only by damage agreeing |
| Maneuver | roster scene: fly and turn | paths included in the grade |
| Every weapon group | roster scene: each group the ship has, fired | grade |
| Six faces, hull, damage, repair | roster scene: one volley a face, one with shields off, then the waits | grade; each face falls on both |
| Die, respawn | roster scene: the next ship is taken after a death | grade; the new ship has full parts |
| Join late, snapshot | roster scene: `leave Alpha`, `join Alpha` | grade at the joiner's steps |
| Cloak | Bird of Prey, Vor'cha, Warbird, Kessok Heavy, Kessok Light: `cloak 1`, wait, `cloak 0`, wait | state, and what the other player sees |
| Tractor | Akira, Ambassador, Galaxy, Nebula, Sovereign, Shuttle, Vor'cha, Warbird, Marauder, Keldon, Cardassian Hybrid: tractor on at a target ahead, fly, off | target held and moved alike |
| Arcs | new scene: 26 directions around the ship (faces, edges, corners of a cube), one distance, phasers, then torpedoes, then pulse where it has it | in the shooter's own `banks` record (which bank is firing, at every tick) the same banks fire in each direction as on the original; tubes by their counts. A bank the original never fires, or never holds back, over the 26 leaves the row open until it is read (directions are added before flying if a bank may be missed) |
| Unavailable selections | none | written in the row |

A difference that is found is a finding and stays on the row until it is explained or mended; it is
not widened away.

## A part that cannot be read in a run that did its steps

Such a run is never replaced, and its other readings count. The part it cannot give is judged on
the other runs where at least three of the original's and three of ours give it, and the row names the run.
Otherwise one more pair is flown and every run so far stays.
