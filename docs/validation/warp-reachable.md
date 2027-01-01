# DIFF-49: shots reach a ship for the first seconds of its warp

Set on 1 January 2027, before any flight of the mend.

The original's host moves a warping ship to the warp set 3.5 s after the warp begins
(`WarpSequence.py`: 1 s delay, 1 s and 1 s of effect, 0.5 s, for a ship that is not the host's
own). Until then torpedoes and pulse shots reach it. Beams stay stopped from the warp order on
(DIFF-47), so a beam hit in those seconds remains a difference.

A fall is a drop of the warping ship's hull or of a shield face on its own screen, 0.3 to 4 s
after its warp message. A run counts if the ship sends the message and is then alive.

| Flights | Ours passes if |
|---|---|
| `warpwin1`, `warpwin2`: fire ordered after the warp | each scene shows a fall in at least 2 of its counting runs, and none dies more than 1 s after the message |
| `warpshot1`: torpedoes ordered as the warp is pressed | at least half of the counting runs show a fall |
| `warpgap0` to `warpgap10` (flight forensics), pilot silent in warp, two flights each | no game crashes, and no beam is on inside the warp |

The original's own shares, from earlier recordings: `warpwin1` 10 of 23, `warpwin2` 8 of 23,
`warpshot1` 4 of 4. Computer ships that belong to the server exist only on ours; a torpedo of
theirs takes the same path as a player's and is covered by the test in `tests/test_late_join.c`.
