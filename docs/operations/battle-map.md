# Read a recorded battle

The battle page draws one flight again from what the server told the telemetry store. It is a picture of the server's
rows, not of any player's screen.

## Who is who

- A ship has its own number. A player can fly several ships, one after another.
- A player is told apart by connection, since a seat can be given to somebody else.
- Names need a sign-in, and are only readable if the flight recorded personal data. Otherwise they are codes.

## Where things are drawn

- The view is three-dimensional and you can turn it. A distance on your screen is not a distance in the game.
- Positions are thinned to one per time step, from 0.2 s for a short flight up to 30 s for a very long one. Between
  two steps the page moves ships evenly. Don't read a path or a moment finer than the step.
- A ship set somewhere else is not slid there.
- Hull, shields and battery are per cent of the most the ship was seen with, which may not be its full value.

## What's missing

| You see | Why it can be |
|---|---|
| A ship vanishes and comes back | no row for more than a few steps |
| No hits or losses in an original's flight | its recordings don't tell them: "not known", not none |
| A list says it was cut short | the page reads at most a set number of rows of each kind |
| A player's view beside the server's is empty | only our bots tell what they saw, and nothing is compared across a gap |

"Ship left" and "ship lost" differ: a player who leaves takes the ship along.

## Time

Our server's flights run on game time. The original's run on the wall clock from their first row, because no usable
game time is recorded. Don't lay the two side by side to the second. See
[Time alignment and missing observations](../testing/clocks.md).

## Modded and unfinished flights

A modded flight is marked, and left out of the day's totals. A flight that sent nothing for 20 s no longer counts as
live; one that never said it ended is treated as over after six hours.

## Related

- [Follow telemetry to storage](collector.md)

*Applies to: `tools/mission_control/`.*
