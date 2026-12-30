# Compare one reproducible encounter

Fly one short scene on the original server and on openbc-server, with the same games and orders, and see whether the
players saw the same thing. This page uses the scene `deaths`: the two ships are lost in several ways and come back.

You need a [lab](build-the-lab.md). [Compare OpenBC with the original](compare-with-the-original.md) explains each
command, file and verdict.

## Decide before you fly

| Part | What it is here |
|---|---|
| Question | Are deaths, kills, points and places the same? |
| Fixed | scene and its version, map, ships, game copy, pilot, clock helper, drawn or undrawn, speed |
| Changed | the server, and nothing else |
| Observer | both players' screens. Add `--third <second-lab-folder>` where a scene needs a bystander |
| Grader | `tools/stock_controls.py --compare`, with the tolerances in [scenes.json](../validation/scenes.json) |
| Not judged | anything the scene doesn't look at, and the original's random seed |

## Fly it

1. Commit your change. The run records the commit you name.
2. Fly the original three times. This is the calibration: it shows how far the original is from itself.

   ```powershell
   python tools\stock_controls.py <lab-folder> --launcher <bin-folder>\openbc-play.exe --bin <bin-folder> --server stock --scene deaths --out <runs>\stock1
   ```

   Repeat with `stock2` and `stock3`.

3. Fly yours three times, with `--server ours --build <commit>` and `--out <runs>\ours1` to `ours3`.
4. Grade:

   ```bash
   python tools/stock_controls.py --compare <runs>/stock1 <runs>/ours1 --scatter <runs>/stock2 <runs>/stock3
   ```

   Grade `ours2` and `ours3` the same way. Only `MATCHED` exits with 0.

## Throw out what doesn't count

A run that can't be compared is not a match and not a difference.

| You see | Do |
|---|---|
| A player never got a ship, a step is missing, a game crashed | Keep the folder, note why, fly another |
| `NO COMPARISON` | Find what isn't alike in the two `run.json` files |
| `INCONCLUSIVE` | Read which value is missing, or where the originals disagree |
| `TO BE CONFIRMED` | Fly two more of yours and add `--again <run> <run>` |
| `DIFFERENT` | Go to [Turn a discrepancy into a regression](regressions.md) |

Don't drop a run because you dislike its result. Record every try.

## Record it

Add one row for each pair to [runs.csv](../validation/runs.csv), whatever came out. The columns are in the
[validation README](../validation/README.md). Keep the run folders: they aren't in the repository, and without them
nobody can grade the pair again.

## What three pairs can show

A difference that happens in 42 % of games shows up in at least one of three pairs four times in five. A rarer one is
likely to slip through. See [Variation and replication](statistics.md).

## Related

- [What "proven" means](what-proven-means.md)
- [When headless or accelerated evidence counts](rendering.md)

*Applies to: `tools/stock_controls.py`, on Windows with Bridge Commander 1.1.*
