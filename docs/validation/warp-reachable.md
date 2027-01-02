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

## First flights, and a fault in the measure (1 January 2027)

The rule above counts a drop. In `warpwin*` the ship starts with 3 points of hull, and a hit on a
warping ship lifts the hull to the floor of 1 %, so a hit shows as a rise. Counted as a drop the
mend fails. Counted as any change of hull or shields, 0.3 to 4 s after the warp message:

| | `warpwin1` | `warpwin2` |
|---|---|---|
| original, earlier recordings | 13 of 23 | 10 of 23 |
| ours with the mend | 3 of 9 | 1 of 10 |
| ours before it (`c24bc48a`) | 0 of 5, both scenes | |

Torpedoes reach the warping ship on ours now. Ours shows fewer hits than the original: beams do
not reach it (DIFF-47), which may be the whole of the gap; that has not been separated.

## Second rule, set before the flights of `warphittorp` and `warphitpulse`

The flights above stay as they are and close nothing.

Alpha is a healthy Galaxy without a shield generator, so a hit lowers its hull. Beta, 20 behind,
fires torpedoes (`warphittorp`) or pulse shots (`warphitpulse`) as Warp is pressed. No beam fires:
DIFF-47 holds beams back on purpose, and they are judged in scenes of their own. 20 runs a side of
each scene, not drawn.

A run counts if Alpha sends its warp message and Beta sends a torpedo fire message (0x19) within
4 s after it (pulses are fired by the same message). A run is hit if, 0.3 to 4 s after the warp
message, Alpha's hull or a shield face falls on the server's own track (`server.tsv`) and on
Alpha's screen (`alpha.tsv`). On ours the server's log must name the hit as well.

| Reading, each scene on its own | Pass |
|---|---|
| The scene shows the thing: the original's runs that are hit | at least 8 of its counting runs |
| Ours against the original, share of counting runs that are hit | Fisher's exact test, two-sided, p of 0.05 or more, and ours at least half the original's share |

Twenty a side can tell 57 % from 20 % about two times in three, not a smaller gap.

### Changed after the two probe rounds, before any judged flight

The probe rounds (`B:/openbc/farm/warphit`, version 1) are not counted. They showed that the warp
message leaves 2 to 7 s after the Warp button on both servers, so one volley often came too early,
and that pulse shots go out as message `0x1A`, not `0x19`.

- Version 2 of both scenes: single shots every 1.5 s from 1.5 s after the button.
- A run counts if Alpha sends its warp message and Beta sends a fire message (`0x19` for torpedoes,
  `0x1A` for pulse shots) within 4 s after it.
- **Torpedoes: 30 runs a side. Pulse: 20 a side.** Flying stops at that number whatever comes out.
- The judged flights fly build `2bf2e6d0` (this mend with main merged in), in
  `B:/openbc/farm/warphit-judged`; the crash scenes again in `B:/openbc/farm/warpgap-judged`.

### The one warp stay with the player's own fire on

`ka1-warpgap2` (build `142c87df`, cut short by its time limit): Beta, a Vor'cha, had the fire keys
held by its standing order to attack. Its game sent StopFiring 1 s before StartWarp and no
StartFiring after it, so no phaser beam was on; it sent pulse shots while in the warp set, and
neither game stopped. The reading "own beam on" there comes from the system's `IsFiring`, which is
the held trigger. The mend changes nothing a game is sent about firing.

## Judged flights: torpedoes fail, pulse shots pass (1 January 2027, `2bf2e6d0`)

| Scene | Flown a side | Original: hit of counting | Ours: hit of counting | Reading |
|---|---|---|---|---|
| `warphitpulse` | 20 | 11 of 12 | 12 of 12 | pass |
| `warphittorp` | 30 | 7 of 19 | 21 of 22 | **fail**: the original is hit in fewer than 8, and ours differs (it is hit far more often) |

Why, read from the same recordings: on the original's server the warping ship starts to move away
between 1 and 2 s after the warp message (median distance 0 at 1 s, 386 units at 2 s). Ours holds
it in place until about 3 s, and a torpedo launched within 3.5 s keeps the old place. The 3.5 s is
when the original moves the ship to the warp set, not when it stops being reachable.

The twelve crash scenes (`warpgap-judged`) ran all their steps with no game crash. Two of 94 warp
stays had the player's own fire on: held fire keys, pulse shots only, no StartFiring in the warp set.

## Third rule, set before flying the shorter window (1 January 2027)

The mend now counts a warping ship reachable for 1.2 s after the warp message, not 3.5 s. The
original's ship stands until then and is 100 to 140 units off by 1.4 s, so this stands for its
flight path: a named approximation, because flying the path changes no hit from fighting range.

Same scenes (version 2), same counting and hit definitions as above. Torpedoes 50 runs a side,
pulse shots 20, all on one build; flying stops there. Runs with no shot within 4 s of the warp
message do not count (the pilot's volleys are 3 s apart, not 1.5 as written: 35 of the
hundred were lost that way above).

| Reading, each scene on its own | Pass |
|---|---|
| The scene shows the thing: the original's runs that are hit | at least 8 of its counting runs |
| Share of counting runs that are hit | Fisher's exact test, two-sided, p of 0.05 or more |
| Time of the last hit: in each hit run the last fall on the server's record within 0.3 to 4 s | medians at most 0.5 s apart, and no run of ours later than the original's latest by more than 0.3 s |

## Third rule: both scenes pass (`d9db7bc3`, 140 flights, none crashed)

| Scene | Flown a side | Original: hit of counting | Ours: hit of counting | p | Last hit, median (latest): original | ours |
|---|---|---|---|---|---|---|
| `warphittorp` | 50 | 21 of 39 | 25 of 38 | 0.35 | 1.1 s (2.0) | 1.0 s (1.2) |
| `warphitpulse` | 20 | 10 of 15 | 11 of 13 | 0.40 | 1.2 s (1.8) | 0.8 s (1.2) |

Ours stops at 1.2 s; 7 of the original's 21 torpedo hit runs had their last hit later than that.
That is the named approximation showing. The crash scenes were flown on `2bf2e6d0`, before the
window was shortened; the change since is only when a server-side shot can still meet the ship,
nothing a game is sent about firing.
