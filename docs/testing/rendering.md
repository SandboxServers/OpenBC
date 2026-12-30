# When headless or accelerated evidence counts

A run with nothing drawn, or faster than real time, is evidence only for a scene that has been shown to play the same
that way. It is shown per scene, not once for all.

## The three steps

| Step | How it's flown | Held against |
|---|---|---|
| 1 | drawn | the original server |
| 2 | not drawn, speed 1 | step 1 |
| 3 | not drawn, faster | steps 1 and 2 |

`tools/ladder.py` flies what a step still lacks and grades it. [scene-steps.md](../validation/scene-steps.md) says how
far each scene's **counts** reach. The count says nothing about the grades; the lists of scenes that may be flown
undrawn or faster are added to by hand.

`tools/proof_judge.py` decides whether a scene is the same undrawn. It holds three undrawn runs of the original against
three drawn ones: all three have to match. A difference that a second undrawn run repeats means it isn't the same.
Otherwise it stays undecided, with one extension to six and six.

## When a fast run counts neither way

A run faster than real time is judged only if both hold:

- **It kept up.** Each game handed over enough pictures for the game time asked.
- **No halt was longer than the scene's limit** in [speed-limits.json](../validation/speed-limits.json). A scene
  without an entry has no limit, so none of its fast runs count.

A run that misses either is neither a match nor a difference. Where the limit allows the speed and the run didn't keep
it, the runner exits with 3. Fly it again without looking at its result, and record every try.

A speed other than 1 goes without `--link`, `--lose`, `--own-clock` and `--manual`. So a fast run says nothing about a
bad network.

## The machine counts too

A farm machine's runs count only for what it has qualified for: drawn, or a given speed, on a given game copy, with no
more fights beside each other than it was shown with. See [Commission and retire a worker](worker-qualification.md).
A drawn run on the farm that hands over fewer than 55 pictures a second in its middle second is marked too slow.

## What needs a drawn game

Menus, effects, sounds you'd check by eye, and anything else that is about the screen itself.

## Say how it was flown

Write drawn or undrawn, speed, machine and game profile with a result. A scene proven undrawn with the stock game says
nothing about a modded copy.

## Related

- [Run fights with nobody at the PC](staged-fights.md#draw-nothing-and-go-faster)
- [Time alignment and missing observations](clocks.md)

*Applies to: `tools/ladder.py`, `tools/proof_judge.py` and `tools/stock_controls.py`, on Windows.*
