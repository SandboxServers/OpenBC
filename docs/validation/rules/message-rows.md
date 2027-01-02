# The open message rows (TX and RX): what closes one

Written and committed on 1 January 2027, before any recording judged by it was read. Agreed with
evidence engineering. Tools: `tools/message_audit.py` (who is sent what, reliably or not, how long,
in what order) and `tools/message_compare.py` (paired recordings of one scene, field by field).
Both must agree with the rule below; a row says which recordings it was judged from and how many.

## By kind of gap

- **(a) What a message holds:** at least three pairs of recordings (original and ours) of one scene.
  Recipients, reliability, length, count and every field compared. Closed by packets; undrawn is fine.
- **(b) What a message does** (one the server keeps, or an event): a **closed** check that observed
  that effect is cited, with what it saw. It covers the effect only; the rest is judged by (a). With
  no such check the row stays open and names it.
- **(c) In neither server's recordings:** Excluded only with the sender read in the source, no stock
  action reaching it, and the number of tapped recordings searched. Otherwise a scene is flown.
- **(d) A difference the owner decided:** Deviation only for a difference in the Decided table; the rest
  of the message is compared all the same.

## What may differ, and nothing else

| What | Why |
|---|---|
| Object numbers and player numbers | Compared as whose they are |
| A ship's place, facing and speed in 0x02 and 0x03, only for the ships, moments and scenes SPAWN-01 and SPAWN-02 read | Held by those two rows while they stay closed; anything they never saw (a torpedo or station create, a create with speed) is compared field by field |
| The end time in 0x35 | The server's own clock |
| The 0x06 event 0x800015 that ours sends when combat music begins again | Decided (DIFF-17) |
| A count, or the points in 0x36, 0x37, 0x3F and 0x40, by no more than the original's own runs of the same scene differ among themselves | It follows from timing and damage dealt. Only with that spread shown from at least 3 original runs of the scene, and stated in the row |

Any other difference makes the row Different; an explanation does not pass it. State updates (0x1C)
are not judged by these tools.

## The starbase's place and facing (0x02), fixed 2 January 2027 before the runs

Each host draws them anew for every round, so they are compared as two samples, not run by run.

- Runs: scene `starbaserounds`, three pairs, flown after this was committed. Runs read before do not count.
- One sample per round and server: the 0x02 for the starbase as the first player got it.
- Seven numbers: distance from the middle; the three parts of the unit direction from the middle; and the three
  parts of the direction the station's +Y points to after its rotation.
- For each number a two-sided two-sample Kolmogorov-Smirnov test, original against ours. With seven tests the
  level for each is 0.01 / 7. Any p below that, or any rotation that is not of length 1 within 0.001, is a difference.
- At least 18 samples a side; fewer and the row stays open.
- The other fields of the message are compared one by one as before; the object number may differ.
