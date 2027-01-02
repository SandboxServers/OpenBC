# NET-04: the credit for a kill by beam

Ours was seen to give 105 points in 2 of 9 runs of scenes netbacklog and netbacklogfree, where
the original gave 114 to 119. That was chance, where the last hit fell. Flown with repair off,
a smaller steady difference shows: ours gives 1 to 3 points less for the same kill. It is open,
small, and nothing was mended.

## Rule, set before flying (commit fdda1ef7)

The same kill with Beta's hull at six values 12.5 apart (600 to 662.5), over one half-second
lump of beam damage (75), repair system destroyed, one pair each (scenes netcredit1 to
netcredit6). The figure is Alpha's score. Means within 3 points of each other: chance.

## First set, 1 January (build d93e8ea4, undrawn): repair was on

| Beta's hull | 600 | 612.5 | 625 | 637.5 | 650 | 662.5 | mean |
|---|---|---|---|---|---|---|---|
| ours | 114 | 115 | 115 | 110 | 122 | 121 | 116.2 |
| original | 114 | 113 | 115 | 111 | 121 | 125 | 116.5 |

The kill counts the whole of its last hit, also what the hull no longer had. So the score moves
with where the last lump falls, on both servers (110 to 125 here). The runs with 105 had the
hull left before a lump at about one lump, which then killed with almost nothing over.

The step that should have destroyed the repair system named it wrongly and failed, on both.
A second set failed the same way (the Galaxy calls the part `Engineering`).

## Third set: repair off, every run valid (scenes version 3)

| Beta's hull | 600 | 612.5 | 625 | 637.5 | 650 | 662.5 | mean |
|---|---|---|---|---|---|---|---|
| ours | 60 | 73 | 72 | 71 | 70 | 68 | 69.0 |
| original | 61 | 75 | 75 | 73 | 73 | 71 | 71.3 |

Inside the rule (means 2.3 apart), but ours is the lower in all six pairs. The original's
half-second hits of a held beam are 75.0 to 77.6: each takes what has run past the half second.
Ours are 75.0 and carry the rest to the next. The damage over time is the same, but a kill counts
the whole of its last hit, so ours comes out lower. Read from the hits of both; not mended.
