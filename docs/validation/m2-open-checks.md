# The last four open checks of M2: scenes and limits

Three scenes cover MOTION-03, SPAWN-01, SPAWN-02 and VIEW-07, and this page says what
counts as a pass. It was written on 2026-12-31, before any of the three was flown.

Each scene is flown three times on the original server and three times on ours, on one
build (Friday's frozen one), so 18 flights. A flight that did not do its steps (an order
not answered as the scene says, a game that crashed, a ship never there) is flown again
and counts neither way. Values are read on every screen that has them.

"Within the original's" below means: inside the lowest and highest of the original's
three runs, widened on each side by the margin given.

## MOTION-03, scene `m2engines`

One ship flies full ahead for 15 s, turns about its up axis for 8 s, and stops, six
times: with another ship's tractor beam on it, whole, with the impulse engines asked for
125 percent, for 25 percent, damaged to 60 percent and at 10 percent (disabled). The
25 percent is what is asked for, not an empty battery; that is POWER-03's flight. The
engines are repaired while the ship flies, on both servers alike.

Read from the owner's track and the other player's (one row a second):

| Reading, for each of the six parts | Ours passes if |
|---|---|
| Top speed: the median speed of the last 5 s of `fly 100` | within the original's, margin 2% or 0.1 units/s |
| Acceleration: speed 3 s after `fly 100` | within the original's, margin 10% or 0.3 units/s |
| Braking: speed 3 s after `fly 0` | within the original's, margin 10% or 0.3 units/s |
| Rate of turn: how fast the direction of travel turns over the last 4 s of the turn | within the original's, margin 5% or 1 degree/s |
| The other player's screen: its top speed for this ship | within the owner's own of the same run, margin 5% |

The parts also have to be told apart on the original: if a part's top speed is not
outside the whole ship's range there, that part shows nothing about its cause, and the
result says so. The rows start at different moments after an order, so the two readings
at 3 s are coarse; a miss on them alone calls for two more flights on each server.

## SPAWN-01, scene `m2spawn` (Mission2)

One player waits at the ship menu, then takes a ship. A third comes in at the very spot of
the first. The other two leave and come back at the same moment, placed by the game
itself.

| Reading | Ours passes if |
|---|---|
| While one waits at the menu | every screen lists them, and none has a ship for them |
| Place and facing of each new ship | every screen has it where its owner has it, within 1 unit |
| Team, player number, ship numbers | the same on every screen, and no number twice |
| Hull and shields after the ship at the same spot | within the original's, margin 5 points of hull, 6 of shield |
| After coming back together | both get in, both see both new ships, no leftover of the old ones |

Cancelling and choosing again at the menu is not flown: the game sends nothing before
Start is pressed (`MissionMenusShared.py`, the ship window only sets the chosen species).
The places the game picks are its own draw, so they are not compared between servers.

### Version 3: the two returners near each other (set 1 January 2027, before flying)

The scene puts Beta at `0 60 0` and Gamma at `0 72 0`, at their first join and at their
return; Alpha stays at the origin. Three pairs, drawn, link tapped.

Version 3 created the two 6.4 s apart in its first pair (one game loads slower), so no run of it
counts. Version 4, set before flying it: they wait at the ship menu and are given their ships one
after the other; the rules below are unchanged.

| Reading | A run counts if |
|---|---|
| The two returners' creation | within 1 s of each other |
| Where they appear | within 20 units of each other, not overlapping, and the pilot moved neither (no "moved over" in its log) |

| Reading | Ours passes if, in every counting run |
|---|---|
| Listed and seen | every screen lists both and shows both ships |
| Place and facing | every screen within 1 unit of the owner's own |
| Team, player number, ship numbers | alike on every screen, no number twice |
| Hull and shields | within the original's, margin 5 points of hull, 6 of shield |
| The old ships | nothing of them on any screen |

## SPAWN-02 and VIEW-07, scene `m2damaged` (link tapped)

Two ships fire on each other while one asks its beams for 125 percent and fires
torpedoes. The damaged one cloaks, the other leaves and comes back, then it decloaks.

| Reading | Ours passes if |
|---|---|
| SPAWN-02: the late joiner's screen against the owner's, after `join Beta` and after `cloak 0` | species, name, cloak the same; hull, shields and every system's health within 2 points of the owner's of the same run, or no further apart than in the original's runs |
| VIEW-07: owner's screen against the other's after each step that reads | hull within 8 points, shields within 8 (the scene `latehealth`'s), ammunition and power settings the same |
| VIEW-07: which fields each direction carries, from the tapped packets | the owner's updates and the server's to the owner and to the other carry the same kinds of field on ours as on the original |

The kinds of field are the update's own flag bits (place, place change, forward, up,
speed, systems, weapons, cloak), read by `tools/view_packets.py`'s decoder. A kind that
the original sends in any run and ours sends in none, or the reverse, is a difference.

## Before judging

The readings of MOTION-03 and the field kinds of VIEW-07 need a short script each. It is
committed with a test before the runs are judged, and it takes its rules from this page;
if a rule here turns out not to be computable as written, the page is changed and the
change said in the result, before the original's and ours are compared.

## MOTION-03: a rule proposed on 1 January, for new flights only

The runs of 1 January are judged by the rules above and stay so; this was written after
seeing them and judges none of them. Adopted the same day (the orchestrator) for flights made
after that; the flights of 1 January before it are judged by the rules above.

- Scene: 10 s between each power order and `fly 100`, so that a part measures a steady
  state and not the power still moving (on the original the 25 percent part's top speed
  ran from 0.54 to 1.90 units/s).
- Acceleration and braking, in place of the speed 3 s after the order: the change of
  speed per second between the first and last rows with a speed between 5 and 95 percent
  of that run's top speed. Ours' median within the original's range, margin 10%.
- The other player's screen, in place of "within 5% of the owner's": its top speed over
  the owner's own; ours' median within the original's range of that ratio, margin 0.05.
- Top speed and rate of turn: as above.

## SPAWN-02, scene `m2moving`: joining onto a ship under way

Written on 1 January before it was flown. The host leaves one ship with half its hull and
two hurt systems, the ship flies full ahead, the other player leaves and comes back while
it flies, and then it stops. Three flights on each server. Version 2 (1 January) waits 20 s between the leave and the rejoin, not 5: the lab's client repeats its connect key, and the original did not answer it after 5 s. The readings below are unchanged.

| Reading, the late joiner's screen against the owner's at the same moment | Ours passes if |
|---|---|
| Species, name, ship number, cloak | the same |
| Place, while under way and after stopping | no further apart than in the original's three runs, margin 1 unit |
| Velocity and facing | no further apart than in the original's runs, margin 0.3 units/s and 2 degrees |
| Hull, shields, every system's health | within 2 points, or no further apart than in the original's runs |

## A run that did its steps but has a reading that cannot be taken

Written on 1 January, for flights made after it. Such a run is never replaced, and its
other readings count. The reading it cannot give is judged on the other runs where at
least three of the original's give it, and the result names the run; otherwise one more
pair is flown and every run so far stays.

## SPAWN-02, scene `m2moving`: the place reading at set times

Written on 1 January, after three pairs had been flown and seen, before the pairs it
judges. It replaces the one "Place, while under way" line of the table above; every other
line, and "after stopping", stands. Flights before it stay judged by the table as it was.

The joiner's copy appears far ahead of the ship and closes the gap at over 100 units a
second, then the reading of the largest gap is the first row, and that depends on the
tenth of a second at which the row was written. So the place is read at set times. Rows
are one a second; the time is counted from the joiner's first row with the ship, and the
owner's place is taken at the moment of that row.

| Reading | Ours passes if |
|---|---|
| Gap at 2, 4, 8 and 10 s | each at most the original's largest at that time, margin 1 unit |
| Gap at the first row | at most the original's largest at the first row, margin 25 units (a quarter second of the closing) |

