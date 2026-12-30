# OpenBC Tools

## Tool Inventory

| Tool | Type | Purpose |
|------|------|---------|
| `manifest.c` → `openbc-hash.exe` | C (built by `make all`) | Hash manifest CLI: generate, verify, hash-string, hash-file |
| `scrape_bc.py` | Python 3 | Extract ship/projectile data from BC reference scripts → `data/vanilla-1.1/` |
| `scrape_maps.py` | Python 3 | Planets, suns, asteroids and nebulae of the maps → `data/vanilla-1.1/maps/` |
| `compare_traces.py` | Python 3 | Compare OBCTRACE binary logs vs reference payloads |
| `gs_query.py` | Python 3 | GameSpy query diagnostic tool |
| `ahk/bc-test.ahk` | AutoHotkey v2 | Automate real BC client for manual integration testing ([see README](ahk/README.md)) |

## openbc-hash.exe

Hash manifest CLI tool. Built from `tools/manifest.c` by `make all`.

```
# Generate a manifest from a BC install (not over vanilla-1.1.json, see below)
./build/openbc-hash.exe generate /path/to/bc/install -o manifests/my-install.json

# Verify a game directory against a manifest
./build/openbc-hash.exe verify manifests/vanilla-1.1.json /path/to/bc/install

# Hash a single string (StringHash -- 4-lane Pearson)
./build/openbc-hash.exe hash-string "scripts/ships/Hardpoints/galaxy.py"

# Hash a single file (FileHash -- rotate-XOR)
./build/openbc-hash.exe hash-file /path/to/file.pyc
```

Files of any length are hashed as the original does: against a stock client's own answers, all of `manifests/vanilla-1.1.json` checks out on a stock game.

## roster_table.py

The standing sweep over all ships: `python tools/roster_table.py --original RUN... --before
RUN... --after RUN...` takes runs of the scenes roster1 to roster4 (the original's, ours
on the last batch, ours on the new one, three of each) and says for every ship whether
the new build is better, the same, worse or mixed. It exits 1 if any is worse or mixed.
`-v` lists the new differences.

## script_values.py

`python tools/script_values.py <bc-scripts-dir>` runs each hardpoint script against a
stand-in App and holds our ship data against every value the script set on a system it
registers. A system a script registers that our data lacks is a difference too (ship-level
properties and places aside; names must be the game's own). It exits 1 if
anything differs. Run it after changing ship data.

## scrape_bc.py

Extracts ship stats and projectile data from Bridge Commander reference scripts. Parses the auto-generated Python hardpoint files using regex (doesn't import them, since they depend on the BC runtime).

```
# Extract from reference scripts directory
python3 tools/scrape_bc.py <bc-scripts-dir> --stock -o data/vanilla-1.1/   # leave --stock out for a mod
```

**Check the diff before committing regenerated data:** the `part` numbers in `ships/*/serialization.json` come from packet captures of stock clients, not from the scripts. The scraper does not know them and drops them.

Output: JSON with 16 flyable ships (hull, shields, subsystems, weapon hardpoints) and 15 projectile types (damage, speed, lifetime, guidance).

## scrape_maps.py

```
python3 tools/scrape_maps.py <bc-scripts-dir> <bc-install-dir> -o data/vanilla-1.1/
```

Runs the map scripts with a stand-in for the game, and writes what they place to `maps/system-N.json`, N being the number of the map in `SpeciesToSystem.py`. It works for the maps of a mod too. The scripts are really run: only use it on ones you trust.

## compare_traces.py

Compares OpenBC's OBCTRACE binary output against reference payloads from the Valentine's Day battle trace. Used to verify wire-format compatibility byte-by-byte.

```
python3 tools/compare_traces.py battle_trace.bin
```

Reference payloads are embedded in the script, extracted from the Valentine's Day battle trace.

## gs_query.py

GameSpy query diagnostic tool. Sends QR1 queries to an OpenBC server and validates the response format.

```
# Query localhost (default)
python3 tools/gs_query.py

# Query a specific server
python3 tools/gs_query.py 192.168.1.100 22101
```

Tests direct queries, broadcast queries, and response field parsing.

## ahk/bc-test.ahk

AutoHotkey v2 script that automates a real BC 1.1 client for manual integration testing. See [ahk/README.md](ahk/README.md) for setup, hotkeys, and calibration.

## Ship tracks: what the server held and what the player saw

`openbc-server --track` and `openbc-bot --track` write one line per ship update, hit and death. A stock client's packet trace can be turned into the same format:

```
python tools/trace_to_track.py packet_trace.log client.tsv   # stock client's trace -> track
python tools/compare_tracks.py client.tsv                    # list hits and losses
python tools/compare_tracks.py server.tsv client.tsv         # one game, both sides: where do they differ?
python tools/compare_tracks.py --runs openbc.tsv stock.tsv   # two games: how hard did hits land?
```

`trace_to_track.py` works on a trace from any host, stock or OpenBC, and reports how many messages it could not read. That number should be 0; one cut-off message at the end of a session is normal.

`run_timing.py RUN...` says how fast a recorded run's game went: ticks a second, the longest
pause, shots, how fast the phasers drain and fill and how evenly the target moved. It is for
holding runs made normal, minimized or many at once against each other (LAB-11).

`stock_join.py LAB --launcher openbc-play.exe --out DIR` starts the client at the main menu
and joins through the game's own LAN browser, on this PC only, and notes what the list showed.

`modded_install.py LAB/dedi Remastered.zip OUT [--orion Orion.zip]` makes a lab with a mod
(BC Remastered, or Orion Delta on top of it) from a lab seat that runs and the mod's own
archives. The archives and what is made from them stay on this machine.

`pyc15.py FILE.pyc` gives the lines of one of the game's compiled scripts back as source,
without running it: for mods that ship their ship and weapon files compiled only.

`mod_data.py GAMEFOLDER -o OUT [--mode Mission21]` makes what the server needs for a modded
game out of the installed game: ships and projectiles by the numbers the mod counts them by,
maps, missions, timings and the file hashes. It reads the mod's scripts and never runs them
(`script_reader.py`, `mission_script.py`).
Start the server with `--data OUT --manifest OUT/hashes.json`, and with `-m` for the mission.
The server refuses to start a mission whose settings could not be read, and says why.
`OUT/report.txt` says which missions it read, what was left out and why. Start the game once
with the mod before this: only then are its scripts there as the players' are checked. OUT is
made from the mod's files: keep it on your own machine.

## Every kind of message at once

```bash
python tools/message_audit.py FOLDER... --cache DIR --original messages.tsv --out report.md
```

Takes every run made with `--tap` below the folders and says, for each kind of message
and for the original and OpenBC: who was passed a client's message and whether it came
back to the sender, what the server sent of its own and to whom, reliably or not, how
long, which bytes differ, the order to a player joining, and whether one sender's
messages arrive in the order sent. Recipients that are not who was in the game are
counted with the runs they are in. `--since` leaves out recordings of ours older than a
fix, `--skip` a scene by name. A recording can lack a packet its reader got, so a few
misses on both sides are the tap's.
Over the campaign's sessions (those that kept packet captures), as data:

```bash
python tools/campaign_audit.py B:/openbc/farm/campaign --state B:/openbc/message-audit/campaign
```

Each session is read once; `findings.json` in the state folder says where the messages of
the two servers differ and which of that is new (exit 1 then). With sessions of one server
only there is nothing to compare and it says so.

## Ship and weapon sweeps

Scenes `roster1` to `roster4` take the fifteen ships the original's menu offers, one after
another in one game: each fires its weapon groups, is shot on its six shield faces and
through the rear one, flies, is seen by a player who joins again, and dies. `shots1` to
`shots3` fire every launcher and ammunition at a Sovereign at rest, crossing and turning.

`shot_report.py RUN...` says what each screen had in flight in each step (the pilot's order
`shots=1`): script, number, damage, measured speed and how long it was seen. With
`--compare ORIGINAL... -- OURS` it names what is outside the original's runs.

## Replaying a recorded battle

A packet trace of a battle on an original server can be played into OpenBC, and what
the two servers told the players compared:

```bash
python tools/read_trace.py packet_trace.log messages.tsv     # every message, in order
openbc-server -p 23700 --no-master --data data/vanilla-1.1
openbc-replay --join 127.0.0.1:23700 --in messages.tsv --out ours.tsv [--seconds 300]
python tools/compare_battles.py messages.tsv ours.tsv [--until S] [--ship ID]
```

To keep a short replay of the first difference, add `--cut short.tsv`: the recording up
to where the difference has shown, for `openbc-replay --in short.tsv` against a freshly
started server.

`openbc-replay` joins as each of the players and sends what they sent, when they sent
it. The players do not react to our server, so once a ship dies at another moment the
two battles part ways. The original differs from its own recording by about as much:
to see how much is chance, play the battle into an original server too, with

    openbc-replay ... --from 127.0.0.2 --answers manifests/vanilla-1.1-answers.txt

It takes one player from an address, so the players get addresses counting up from
that one, and it wants the answers to its file checks that a real game would give.

`openbc-server --record sent.tsv` writes down what players send in the same format, so
any game played on OpenBC can be played again, on either server.

## Hull shapes

`hull_shapes.py` writes `ships/*/hull.json` from a measurement of the running game
(`stock_lab.py LAB dedi --survey 2`): the box around each hull, and which cells of a
grid over it the hull passes through. The server uses them to find where a shot lands. It also
collides ships by them: as the original does, it fills 0.15-unit cubes where a hull
passes and inside it, and asks whether the smaller ship's hull reaches into one.
Parts thinner than the usual spacing of the lines are missed; `--rays 160` finds more.

`shield_box.py` measures the box each shield bubble is made from, from hits on an
original host's shields, and adds it to `hull.json`. Run it again after `hull_shapes.py`.

`damage_points.py` does the same for the places where shots hurt each system
(`--survey 1`). A system outside the hull is hurt on the hull.

With `--survey 6` the game writes down where 400 lines meet the hull of each ship. A
seventh of them are in `tests/fixtures/hull_lines.txt`, and `test_hit_places` checks our
answers against them: 3 % are more than 0.2 off.

With `--survey 7` it writes down which of 2000 directions each phaser bank of each ship can
hit. All of them are in `tests/fixtures/phaser_arcs.txt`, and `test_held_weapons` checks
ours: all 75 banks are the same in every direction.

The copies the lab starts are silent. The order `sound=1` lets one be heard.

## openbc-play (Windows, for players)

Starts the stock client with clocks that begin near zero. Windows counts its
clocks from boot, and after some days up the client's game clock gets coarse: it
moves in steps of 1/8 second after 12 days, and the game stutters on any server.
Restarting Windows also cures it.

    openbc-play.exe "C:\path\to\game.exe" [game options]

Or drop the game's .exe onto it. `openbc-clock.dll` must be in the same folder. No
game file is read or changed; Windows' own clock functions are replaced in the
running game only. If the picture misbehaves, `--keep-qpc` before the path leaves
the performance counter alone, but that is the clock behind the stutter.
Source: `tools/steady_clock/`, test: `tests/test_client_clock.c`.

**Broken, do not use or merge (2026-12-29):** all 6 flights with `--music-fix` stopped
right after the game's start, without a tick or a frame. Likely, not shown: the
import hook in `site.py` does not suit the game's Python 1.5. It was tested only
against a Python 3 stand-in.

`--music-fix` before the path (or `OPENBC_MUSIC_FIX=1`) is for the client that
stands still longer and longer as new ships appear: the combat music's range check
adds its event handlers again with every new enemy ship. It needs the folder
`openbc-scripts` beside `openbc-play`. The music goes on; no game file is changed.
Leave it off where the game is to be the original as it is.

For tests the same DLL can have the game draw nothing (`OPENBC_NO_DRAW`), or record
how often it hands over a picture (`OPENBC_FRAME_LOG`): see
[staged fights](../docs/guides/staged-fights.md#without-a-graphics-card-windows).
