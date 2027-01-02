# Compare OpenBC with the original

To see whether openbc-server does what the original server does, run the same scene on both, with the same stock games,
and let the grader compare what the players saw.

You need a [lab](build-the-lab.md), which takes your own legitimate copy of the game and Windows.

![One scene is flown three times or more on the original and on openbc-server. If the runs are fit to judge, the grader compares them against the original's own scatter and says matched, different or to be confirmed. If not, there is no verdict.](images/comparison.drawio.svg)

Fit to judge means the runs are alike and finished, the thing you test happened, and the original agrees with itself.
Otherwise you get `NO COMPARISON` or `INCONCLUSIVE`: fix the cause and fly again. After `TO BE CONFIRMED`, fly two more
of ours. How far the original varies from itself is in [stock-scatter.md](../validation/stock-scatter.md).

For your first time, follow one short example: [Compare one reproducible encounter](first-pair.md).

Before the grader's verdict means anything, the two sides have to be alike: same scene and version, game copy, pilot,
clock helper, kind of other player and link; every step flown; and the original steady against itself. Three runs in
which the thing never happened are three runs of nothing.

## A rejected pair and a usable one

| Record | What happened | Verdict |
|---|---|---|
| `e1-controls` of [LAB-02](../validation/pages/checks/LAB-02.md) | the original ran on map 3 and ours on map 1. 29 of 34 steps came out the same | `Inconclusive`: it proves nothing either way |
| `typed1` to `typed3` of [HOST-10](../validation/pages/checks/HOST-10.md) | same roster script, names and setup on both, every player told the same names | `Matched` for that variant, on that build |

A high share of equal steps doesn't rescue a pair that isn't alike.

## What a scene is

A scene is a fixed list of steps in [scenes.json](../validation/scenes.json): the map, the mission, the ships and their
places, then one order after another, such as "fire phasers" or "leave". Each step says what has to happen and what
has to be the same on both servers. A version of a scene that has been flown is never changed. A new version is added.

A stock game, Alpha, does one thing after another, as the game's own keys and menus do it. The other player, Beta, is a
second stock game (`--other client`, the default) or an OpenBC bot (`--other bot`). After each step, the lab writes down
what each sees. To list the scene names, run:

```bash
python tools/stock_controls.py --help
```

Some scenes, and some steps, need a third player. It comes from another lab, given with `--third <second-lab-folder>`.

## Fly the runs

Commit your changes first, so that the run can be tied to a build. Fly the original at least three times, and yours at
least three times. Every `--out` folder has to be new.

```powershell
python tools\stock_controls.py <lab-folder> --launcher <bin-folder>\openbc-play.exe --bin <bin-folder> --server stock --scene controls --out <runs>\stock1
python tools\stock_controls.py <lab-folder> --launcher <bin-folder>\openbc-play.exe --bin <bin-folder> --server stock --scene controls --out <runs>\stock2
python tools\stock_controls.py <lab-folder> --launcher <bin-folder>\openbc-play.exe --bin <bin-folder> --server stock --scene controls --out <runs>\stock3
python tools\stock_controls.py <lab-folder> --launcher <bin-folder>\openbc-play.exe --bin <bin-folder> --server ours --scene controls --build <commit> --out <runs>\ours1
```

Repeat the last line with `ours2` and `ours3`. To fly several runs at once, give each its own lab, `--port` and
`--lane`.

Our server is started on loopback with `--no-master`. Its data comes from `<bin-folder>\data`, or from the
repository's `data` folder if there's none.

### What one run leaves behind

| File | Holds |
|---|---|
| `alpha.log`, `beta.log` | what each stock game's pilot reported |
| `server.log` | the server's log |
| `server.tsv` and the other `.tsv` files | ship tracks: where every ship was, and its health |
| `sent.tsv` | every message the players sent to our server |
| `steps.json` | each step, the pilot's answer and what each screen had |
| `memory.tsv` | in a scene that measures memory: time, game, bytes of the page file, bytes in memory, written at each step |
| `run.json` | scene, builds, and marks of the data, pilot, clock helper, game scripts and game program |

The marks in `run.json` are how a comparison knows that two runs are alike. To reproduce a recorded result, compare
your `reference_build` and `client_build` with those columns in [runs.csv](../validation/runs.csv): they identify the
`stbc.exe` used.

## Grade them

```bash
python tools/stock_controls.py --compare <runs>/stock1 <runs>/ours1 --scatter <runs>/stock2 <runs>/stock3
```

The first folder is the original, the second is ours, and `--scatter` adds more runs of the original. The command
exits with 0 only for `MATCHED`.

| Verdict | Means |
|---|---|
| `MATCHED` | valid run, right events, right numbers, right paths |
| `DIFFERENT` | something differs, and a further run or the originals confirm it |
| `TO BE CONFIRMED` | something differs that nothing confirms yet. Fly two more of ours and add `--again <run> <run>` |
| `INCONCLUSIVE` | something needed isn't there, or the original's own runs don't agree, or you gave fewer than three of them |
| `NO COMPARISON` | the runs aren't alike, or one didn't finish |

The grader judges three things apart: **valid run** (all steps, players and orders are there, on the scene's map),
**right event** (the right ship, shield or player changed the right way) and **right number** (kills, deaths, teams,
seats and messages exactly; points and health within the scene's tolerance). It also checks that each ship is where the
original had it, and runs the world check below.

### Grade a whole set

One run of ours can always look like some run of the original. To ask how often something happens, grade the sets:

```bash
python tools/set_judge.py <original-run>... --against <our-run>...
```

To ask whether a machine or a faster game clock plays a scene as the reference does, use
`tools/group_judge.py <reference-run>... --against <run>...`. It compares one server with itself, never the two servers.

## Check that both players saw the same world

The grader looks at the end of each step. This looks at the whole run:

```bash
python tools/world_check.py <run-folder>... [--all]
```

It holds what every game and the server said against each other, for places, health and which ships exist. The
allowances are in [world-consistency.md](../validation/world-consistency.md).

## Compare the messages

Add `--tap` to a run to record every packet. The players then go through a relay, and the folder gets `wire.tsv`.

```bash
python tools/wire_view.py <run-folder>
python tools/message_audit.py <folder-with-runs>... --cache <cache-folder> --out report.md
```

The first shows, for each step, what the server told each player. The second says, for every kind of message and for
both servers, who got it, whether reliably, and which bytes differ.

## Replay a recorded game

You can play what the players of one game sent into both servers, with no stock games. Take it from the `sent.tsv` of
any game on openbc-server (made with `openbc-server --record <file>`).

`sent.tsv` holds only what the players sent, so it can't be compared with anything by itself
(`compare_battles.py` says `NO COMPARISON`). The reference is that file joined with what the original answers to it:

The lab is Windows, so use a [Windows build](unit-and-integration-tests.md#build)
(`make -j4 all PLATFORM=Windows CC=gcc` in MSYS2, without `CC=gcc` from WSL). `<bin-folder>` is where its programs are.

1. Replay into the original server, started in your lab:

   ```powershell
   <bin-folder>\openbc-replay.exe --join <original>:<port> --from 127.0.0.2 --answers manifests\vanilla-1.1-answers.txt --in sent.tsv --out original.tsv
   ```

2. Replay into openbc-server, run in its own window:

   ```powershell
   <bin-folder>\openbc-server.exe -p 23700 --no-master --data data\vanilla-1.1
   <bin-folder>\openbc-replay.exe --join 127.0.0.1:23700 --in sent.tsv --out ours.tsv
   ```

3. Join the players' messages with the original's answers, and compare:

   ```powershell
   cmd /c copy /b sent.tsv+original.tsv reference.tsv
   python tools\compare_battles.py reference.tsv ours.tsv
   ```

### From a tapped run

A run flown with `--tap` against the original already holds both sides, so it is its own reference and needs no step 1
or 3. Write its messages out, replay them into openbc-server as in step 2, and compare:

```powershell
python tools\wire_view.py <tapped-run-folder> --messages messages.tsv
<bin-folder>\openbc-replay.exe --join 127.0.0.1:23700 --in messages.tsv --out ours.tsv
python tools\compare_battles.py messages.tsv ours.tsv
```

`openbc-replay` takes at most eight players. A run with more leaves the rest out.

`openbc-replay` joins as each player and sends what they sent, when they sent it. The players don't react, so once a
ship dies at another moment the two games part ways. To see how much is chance, replay into the original twice and
compare those two. Use `--until` and `--ship` to narrow the
comparison, and `--cut short.tsv` to keep only the part up to the first difference.

`tools/read_trace.py <trace> --out <messages>` reads a packet trace of the original server made by a tool that isn't in
this repository.

## Scripts for one question each

These drive the original and openbc-server through one situation. They take a lab, `--launcher`, `--bin`,
`--server ours|stock` and `--out`; several need a second lab as `--third`, and some have a `--compare` form. Run one
with `--help` for its options.

| Script | Question |
|---|---|
| `stock_queries.py` | What does the server browser get told? |
| `stock_host.py` | Defaults, ports and the stages of a round |
| `stock_join.py` | Joining from the main menu through the LAN browser |
| `stock_seats.py` | Two players race for the last seat |
| `stock_roster.py` | What each player is told about the others |
| `stock_leave.py`, `stock_again.py`, `stock_wait.py`, `stock_ready.py` | Leaving, coming back, joining late, slow to be ready |
| `stock_files.py`, `stock_access.py`, `stock_door.py` | Different game files, password and bans, turning away and goodbye |
| `stock_world.py` | Planets, suns and nebulae |

## Test a bad network

`stock_controls.py` puts a relay between the players and the server for these:

| Option | Effect |
|---|---|
| `--link <least> <most>` | packets arrive this many ms late, not all equally |
| `--lose <percent>` | that share of packets is lost, each way |
| `--dup <percent>` | that share arrives twice |
| `--burst <packets>` | with `--lose`, losses come in runs of that length |
| `--cut <at> <seconds>` | nothing gets through for a while |

## Related

- [Variation and replication](statistics.md)
- [When headless or accelerated evidence counts](rendering.md)
- [Time alignment and missing observations](clocks.md)
- [What "proven" means](what-proven-means.md)
- [Read the validation records](read-the-validation-records.md)

*Applies to: `tools/stock_controls.py` and the graders named here, on Windows with Bridge Commander 1.1.*
