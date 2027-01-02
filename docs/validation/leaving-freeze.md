# Leaving a game with a time limit: the window game that stops

The fault and its place in the original are in [original-defects.md](original-defects.md).
These are the runs, of 2026-12-31. A run is named batch/job; the recordings are the lab's.

## The one rate

Natural leaving, without the cure: **6 of 108 on machine-c** (1 in 18), the one machine where it
showed; 0 of 46 on machine-a and machine-b. With the cure: 0 of 48 on machine-c.

At 6 in 108, none in 48 happens by chance about 1 time in 16, so the 48 alone do not prove the
cure. The forced tick below does.

| Batch | Scene | Machine | Stopped | Which |
|---|---|---|---|---|
| dk3 | dockreplaced, dockafterstations, dockaftertonight | machine-c | 1 of 3 | dk1-dockreplaced |
| dk4 | dockreplaced | machine-c | 0 of 3 | |
| dk7 | leavenewer, leavesame | machine-c | 3 of 30 | n314, n315, n320 (leavenewer) |
| dk8 | leavefirst, leaveplain | machine-c | 1 of 48 | nb14 (leavefirst) |
| dk9 | leavenewer | machine-c | 1 of 24 | tb20 |
| dk4, dk5, dk6 | dockreplaced, dockaftersame, dockafterplain, dockafterstations, leavenewer, leavesame | machine-a, machine-b | 0 of 46 | |
| n48 | leavefirst, with the cure (2189b82d) | machine-c | 0 of 48 | p48 |

Without any file: 0 of 26 natural leavings, too few to say from natural runs.
The stopped games stood in the game's Python console; tb20's console text is
`UpdateTimeLeftHandler` > `UpdateTimeLeftDisplay`: `'None' object has no attribute 'GetNthChild'`.

## The forced tick

The pilot queues one tick of the countdown just before leaving (`tomenuqueued`).

| Build | Scene | Server | Result |
|---|---|---|---|
| without the cure | queuebare (nothing caught) | original | stopped, 2 of 2 |
| without the cure | queuebare | ours | stopped, 1 of 1 |
| without the cure | queueplain (error caught by the pilot) | original, ours | the error, 1 of 1 each |
| without the cure | queuefirst | ours | the error, 1 of 1 |
| with the cure | queuefirst | ours | no error, 2 of 2 |
| with the cure | queueolder | ours | no error, 1 of 1 |
| with the cure's build, no file | queueplain | ours | the error, 1 of 1, as expected |

Before leaving every game counted one tick a second, with no file, with the file and with a
newer one taken over an older (scenes tick*, 8 runs): the file adds no countdown.
