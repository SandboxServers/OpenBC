# How much the original varies against itself

The ground for the tolerances in [scenes.json](scenes.json). Written by hand around the
output of `python tools/stock_scatter.py FOLDERS`, from the recorded runs of the original
of 27 December 2026 (fights-20261226 and fights-20261227-m0), without the batch flown
twelve at once (tag n, see below). Runs of different builds of our pilot are together;
the original server and client are one and the same throughout.

A range is the largest minus the smallest value of one number at one step on one screen.
`place` is a ship's position in game units, `hull` and `shield` are percent of the full
value, `points` are score points. Only numbers that something happened to are counted.

| Scene | Runs | Number | Places | Middle range | Widest | Allowed |
|---|---:|---|---:|---:|---:|---:|
| arcs 1 | 6 | place | 36 | 0.0 | 2.9 | 3 |
| controls 2 | 9 | hull | 2 | 0.4 | 0.4 | 2 |
| controls 2 | 9 | place | 140 | 0.0 | 8.9 | 3 |
| controls 2 | 9 | shield | 4 | 1.4 | 4.4 | 4 |
| deaths 1 | 14 | place | 28 | 0.0 | 0.0 | 3 |
| deaths 1 | 14 | points | 8 | 152.0 | 152.0 | 35 |
| frags 1 | 6 | place | 36 | 0.0 | 0.0 | 3 |
| frags 1 | 6 | points | 4 | 230.5 | 425.0 | 35 |
| late 1 | 4 | place | 24 | 0.0 | 0.1 | 3 |
| late 2 | 3 | place | 24 | 0.0 | 2.0 | 3 |
| match 1 | 6 | place | 101 | 0.0 | 2.0 | 3 |
| match 1 | 6 | points | 8 | 280.0 | 1088.0 | 35 |
| mates 1 | 3 | place | 28 | 0.0 | 0.0 | 3 |
| mates 1 | 3 | points | 8 | 283.0 | 283.0 | 35 |
| mates 1 | 3 | shield | 2 | 2.9 | 5.1 | 4 |
| ram 1 | 7 | hull | 4 | 1.0 | 1.2 | 2 |
| ram 1 | 7 | place | 24 | 0.0 | 0.3 | 3 |
| shields 1, switch kept back | 10 | hull | 2 | 1.2 | 1.2 | 2 |
| shields 1, switch kept back | 10 | place | 40 | 0.0 | 0.0 | 3 |
| shields 1, switch kept back | 10 | shield | 12 | 5.1 | 7.1 | 4 |
| shields 1, switch announced | 5 | hull | 12 | 0.4 | 2.0 | 2 |
| shields 1, switch announced | 5 | place | 40 | 0.0 | 0.0 | 3 |
| shields 1, switch announced | 5 | shield | 6 | 0.1 | 2.1 | 4 |
| teams 1 | 6 | place | 28 | 0.0 | 0.0 | 3 |
| teams 1 | 6 | points | 8 | 267.0 | 267.0 | 35 |
| teams 1 | 6 | shield | 2 | 2.0 | 2.1 | 4 |
| time 1 | 6 | place | 12 | 0.0 | 0.0 | 3 |

## What follows from it

- **At rest the original puts a ship in the same place every time**, so the grader's 3
  units at rest are generous. Under way (scene controls, fly and turn) runs are up to 8.9
  apart, which the rule for a flying ship covers.
- **Points are not a number with a tolerance.** One kill scores anything within some
  hundred points, in the match up to 1088, against 35 allowed. A value near any one run
  of the original passes; where the runs are further apart than 35 the step is unclear,
  and in the runs recorded here a scene with kills stays `INCONCLUSIVE`, its widest range
  being over 35; other runs of the original can close one either way. Comparing
  points needs a rule about the range of many runs, or what goes into them (damage),
  before those scenes can close a check.
- **Shields vary more than the 4 points allowed** where the shield switch was kept back
  (7.1) and in a team game (5.1): the same applies.
- **Hull agrees to 2 points or less** in every scene.
- **Twelve fights at once is not safe.** With the batch `n` the ram's hulls are 7.1 apart
  instead of 1.2, one ship not losing hull at all. It has happened since at every load but the quiet PC with six or fewer (0 of 18), so it is not shown to come from load (LAB-11).

**The original sometimes spares the rammer.** In 5 of 77 rams of the scene ram, and 7 of 96
of the scene ramhits (fights-20261227-hits), the ship that flies into the other loses no hull
or shields while the other is hurt as usual, never the other way round. A client reports the
hit on its own ship and the host applies the reports; what the host raises itself does no
damage. In all 7 the rammer's client raised no collision at all, so it sent nothing: the loss
is on the client, and the host has nothing to copy. Why that client misses the contact is not
known. 48 rams with a relay between clients and host (--tap) had none; every report a client
raised was on the wire and applied.

No tolerance was changed: a scene that has been flown keeps its numbers.
