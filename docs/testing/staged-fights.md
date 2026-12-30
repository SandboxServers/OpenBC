# Run fights with nobody at the PC

Fights can run unattended and check who was hurt and by how much. Bots can do it with no game installed. Stock games
can do it too, if you have a [lab](build-the-lab.md).

| You want | Use | Needs the game |
|---|---|---|
| Check damage numbers against the ship data | `tools/staged_fights.py` | no, unless you add `--stock` |
| Compare one build with another, many times | `tools/bot_fight.py` | no |
| Find leftovers after players come and go | `tools/soak.py` | no |
| Hours of fighting, to find crashes | `tools/long_run.py` (Windows) | only with `--watch`, `--original` or `--second` |
| Stock games only, to see what ends the original server | `tools/stock_fight.py` | yes, and Windows |
| Stock games doing fixed steps | [`tools/stock_controls.py`](compare-with-the-original.md) | yes, and Windows |

## What each route can show

| Route | At most you can say | You can't say |
|---|---|---|
| Bots only | our server follows the rules the script works out, survives, leaves nothing behind | that a stock game or the original does the same |
| Stock games against bots | what a stock game is told and does on each server | that two people would see it |
| Stock games, drawn, compared | the two servers match for that scene and build | anything about other scenes |
| Undrawn or faster | the same as drawn, for a scene [proven that way](rendering.md) | anything about the screen, or an unproven scene |

## Fly bots only

Build first, then:

```bash
python tools/staged_fights.py --bin <bin-folder> --out <new-folder>
```

Add `--minutes 60` to repeat rounds, `--only <names>` to pick fights and `--seed <n>` to change the chances. Each fight
has a server of its own, and they run at once. What a hit should do is worked out in the script from the ship data,
apart from the server's code. `results.tsv` has `passed`, `failed` or `unavailable` for each check, and the script exits
with 1 if anything failed. Each fight's folder has its logs and tracks.

To compare one build with another, fly the same seed with each:

```bash
python tools/bot_fight.py --bin <bin-folder> --out <new-folder> --port <port> --seed <n>
```

To check for things left behind, such as a seat or a ship:

```bash
python tools/soak.py --bin <bin-folder> --out <new-folder> --seconds 180 --seed 1
```

## Fly the stock game against bots

This needs your own copy of the game and Windows.

```powershell
python tools\staged_fights.py --bin <bin-folder> --out <new-folder> --stock <lab-folder> --launcher <bin-folder>\openbc-play.exe
```

It flies the stock game against bots on openbc-server and on the original server, then bots against each other on the
original server. The fights run one after another, because the stock game only joins port 22101.

The original server takes one player from each address, so bots on the same PC use `--from 127.0.0.2` and up.

## Draw nothing and go faster

With `OPENBC_NO_DRAW=64` and the launcher, a game draws nothing. With `OPENBC_GAME_SPEED=<n>` as well, a second lasts
*n* game seconds, for the games, our server, the bots and the runner.

```powershell
$env:OPENBC_NO_DRAW = "64"
$env:OPENBC_GAME_SPEED = "2"
```

A speed other than 1 goes without `--link`, `--lose`, `--own-clock` and `--manual`.

Don't assume a faster or undrawn run plays the same. Each scene earns it:

| Step | How it's flown |
|---|---|
| 1 | drawn |
| 2 | not drawn, at speed 1 |
| 3 | not drawn and faster |

`tools/ladder.py` flies the runs each step still lacks and grades them. `tools/proof_judge.py` judges whether a scene
is the same undrawn, and `tools/compare_drawn.py <folder>` compares undrawn or faster runs with the others. Where each
scene stands is in [scene-steps.md](../validation/scene-steps.md). The limits for each scene's speed are in
[speed-limits.json](../validation/speed-limits.json).

A faster run has two verdicts: it kept up, and it stayed within its scene's limit for halts. A run that misses either
counts neither way. Where the limit allows the speed and the run didn't keep it, the runner exits with 3: fly it again
without looking at its result, and record every try.

Anything that's about the screen itself, such as menus or effects, needs a drawn game.

## Long runs

```powershell
python tools\long_run.py --bin <bin-folder> --out <new-folder> --hours 1 --seed 1
```

Eight bots come and go, sometimes with their line cut, on one server. Add `--watch <lab-folder>` to seat a stock game
that only looks on, `--second <lab-folder>` for a second stock game that fights and leaves, and `--original <lab-folder>`
to use the original server. It stops when the file `stop` appears in the output folder, or when the disk has less than
100 GB free. To check afterwards whether everybody saw the server's world:

```bash
python tools/long_run_check.py <run-folder> <new-folder>
```

## Traps that crash a stock game

Both happened in these fights, and both would hit a player's game too:

- A message of type 0x00 that's only `00 02`. Send the single byte `0x02` when idle.
- A torpedo message naming a tube that the ship doesn't have. The game doesn't check.

## Related

- [Run the test farm](test-farm.md)
- [Grade an endurance campaign](endurance.md)
- [Staged fights and measured values](../guides/staged-fights.md)

*Applies to: `tools/staged_fights.py`, `tools/bot_fight.py`, `tools/soak.py`, `tools/long_run.py` and `tools/ladder.py`.*
