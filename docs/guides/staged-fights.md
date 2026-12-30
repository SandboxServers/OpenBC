# Staged fights and the original game

Fights that run with nobody at the PC and check who was hurt, and by how much.

## Bots only

    python tools/staged_fights.py --bin build-win --out fights/ [--minutes 60]

Each fight has a server of its own and they run at the same time. What a hit
should do is worked out in the script from the ship data, apart from the server's
code. `results.tsv` has a line for every check; each fight's folder has its logs
and the tracks `compare_tracks.py` reads.

### How a captain flies and fires (`--mind`)

It flies about as fast as people do. For each manoeuvre it draws a place among five players
of two recorded games, and takes the speed they had there: by the way it goes past its
target, and near or far. Standing still is a manoeuvre of its own.

It fires torpedoes where the game's own pilot would: only with the point aimed at, carried
on for the torpedo's flight, within 10 degrees of a tube. Its attack run turns to where the
torpedo would meet the target. Pulse weapons lead the target as the original does.

It keeps a distance. For each manoeuvre it draws one from those people fired at in a
recorded game of two (half beyond 17 km, a quarter beyond 31), farther for long beams, from
the near half more often for a ship with cannons or a quick turn. Nearer than that, it opens
out and comes in from another side, and it leaves a crowd. How far it fires follows the
ship's banks and the torpedo's flight. In bot fights ships stay about half again as far
apart; against a replayed game of five players torpedo hits fell by more than half.

Against captains before this, in bot fights: about as many torpedo hits a minute, a larger
share of those fired, and captains harder to kill. A bot with `--orders` or a behaviour of its
own is not changed.

## With the original game (Windows)

    python tools/staged_fights.py --bin build-win --out fights/ --stock LAB \
        --launcher build-win/openbc-play.exe

LAB is a folder with two separate copies of the game, `dedi` and `client`. Use
copies: `stock_lab.py` adds a script to them and tidies their `options.cfg`. Put
`127.0.0.1` in their `masterserver.txt`, or the test server is listed publicly.

This flies the original client against bots, on our server and on the original
one, and then the bots against each other on the original server. The fights run
one after another, because the original client only joins port 22101.

`python tools/make_lab.py LAB NEW` makes another such folder for fights side by side.
It shares the data and sounds with the first, so it takes about 30 MB, not 550.

How it works:

- The game hosts with `-Dedicated -Mission Mission1` and joins with
  `-Client -IP ADDRESS -Name NAME`, and runs on without the focus.
- It loads `scripts/Local.py` (ours: `tools/stock_pilot/Local.py`) by itself. That
  file is not in the checksum exchange.
- Scripts may not open files, so orders and reports go through the game's own
  settings files, `orders.cfg` and `pilot.cfg`.
- Timers made before the game's clock starts are moved by twice the PC's uptime
  (see the comment in `Local.py`).
- The original server takes one player from each IP address. Bots on the same PC
  use `--from 127.0.0.2`, and count up from there. macOS has only 127.0.0.1 unless
  more are added.

## Without a graphics card (Windows)

With `OPENBC_NO_DRAW=64` in the environment every game the lab starts through the
launcher draws nothing: the clock DLL stands in for DirectDraw and Direct3D 7,
accepts every call and draws none. No graphics driver is loaded. The scripts need no
other change, and `run.json` records it as `no_draw`.

The number is how many pictures a second the game may hand over. It matters because
the game has no clock of its own for this: it takes a step on every turn of its
loop, and handing over the picture is what holds a turn up. Measured with drawing on
the PC the lab runs on, 2026-12-27, three games on one map for 20 to 40 s, five times:

| | Pictures a second | Turns a second |
|---|---|---|
| Original client | 64.3 to 64.7 | about 80 |
| Original server | 64.4 to 64.6 in four runs, about 4900 in the first | about 80 in the runs that counted turns |

The one fast run of the server is not explained. 64 is one picture every tick of
Windows' timer (15.6 ms).

Without drawing: 64.0 pictures and about 80 turns a second, about 1 % of a core or
less a game instead of 4 to 13 %, and 69 MB instead of about 105.

**Do fights come out the same?** Flown 2026-12-27 on both servers, undrawn runs graded
against drawn ones of the same scene (`tools/compare_drawn.py FOLDER`), games in up to
ten at once:

| Scene | Drawn / undrawn runs per server | Result |
|---|---|---|
| `controls`, `deaths`, `ram` | 3 / 3 | Every undrawn run matched |
| `arcs` | 3 / 3 | Numbers, paths and evidence agree; drawn and undrawn alike leave one step unclear |
| `shields` | 9 / 9 | Agree when grouped by what the original's client did (below) |
| `match` | 8 / 8 | Agree, with ships respawning apart; scores scatter alike drawn and undrawn |

- The original's client reports its shields switch in some runs and not others, because
  the flag that decides it is never given a first value. Switch announced: 7 of 18 drawn
  runs, 15 of 18 undrawn (both servers together). Grade like against like.

The drawn original host turns 64 to more than 700 times a second, the undrawn one a
steady 64. No graded number of the scenes that matched depends on it.

### Faster than real time

With nothing drawn, `OPENBC_GAME_SPEED=N` (with `OPENBC_NO_DRAW=64` and `--launcher`)
makes a second last N seconds for the games, our server, the bots and the runner, and
the games hand over N times as many pictures, so each still covers the same game time.
Every clock the game reads is scaled by the launcher's helper, the network's own
timeouts among them; Windows' own waits with a time limit and the network itself are
not, so `--link` and `--tap` are refused. A run in which a game handed over fewer than
95 % of its pictures says `TOO SLOW` and is not compared, and runs of different speeds
are not held against each other.

Measured 2026-12-27 on a 32-thread PC with ten fights at once, against speed 1:

| Speed | `controls`, `deaths`, `arcs`, `shields` | `ram` |
|---|---|---|
| 2 | same | same |
| 4 | same | same (our server needs hulls surveyed 2026-12-27 or later) |
| 8 | not flown | games fall to 56-58 pictures: the game's own thread is the limit |

`match` and the other scenes are not judged at any speed but 1. Loading takes about 5 s a fight at any
speed. In 1 of 27 fast `deaths` runs on the original (none of 32 at speed 1) the other
two machines saw a respawned ship and its old wreck fly apart. A collision on spawning
in the same place is the likely cause (inferred from the positions).

A sped-up run has two verdicts: it ran to its end ("kept up"), and it kept its
scene's limit ("within limit"). The limits are in `docs/validation/speed-limits.json`:
the highest speed, and the longest a game may halt while flying. A run outside them,
or of a scene without one, counts neither way, match or difference; the grader works
this out from the recorded halts. Where the scene has a limit that allows the speed and
the run did not keep it, the runner exits with 3, and whoever flies it flies it again,
without looking at its result, and writes down every try. A scene without a limit, or
flown faster than its limit, counts neither way and does not exit with 3: flying it
again the same way changes nothing, so fly it at a speed it has.

Anything on the screen itself (menus, the scoreboard as it looks, effects) still
needs a game that draws. What the pilot reads out of the game does not.

## Two original clients: everything a player can do

    python tools/stock_controls.py LAB --launcher build-win/openbc-play.exe \
        --bin build-win --server stock --scene controls --out stock/
    python tools/stock_controls.py LAB ... --server ours --scene controls --out ours/
    python tools/stock_controls.py --compare stock/ ours/ --scatter stock2/ stock3/

An original client does one thing after another as the game's own keys and menus do
it, and what both players see after each step is compared between the two servers. The
other player is a second original client (a third copy of the game, `client2`) or a bot
(`--other bot`).

What is done, what has to happen and how far numbers may be apart is in
[scenes.json](../validation/scenes.json); a version that has been run is not changed any
more. The comparison grades three things, and only `MATCHED` is a match:

- **Valid run:** all steps, players and orders are there, on the scene's map. If not, in
  any of the runs, it says `NO COMPARISON`.
- **Right event:** the right ship, shield or player changed the right way.
- **Right number:** kills, deaths, teams, seats, messages and settings exactly; points and
  health within the scene's tolerance, and never by half of what happened.

It is `INCONCLUSIVE` where the original's own runs differ or nothing happened on it, and
with fewer than three runs of the original. `run.json` beside a run has what its line in
[runs.csv](../validation/runs.csv) needs. Runs from before it need `--scene NAME`.

| Scene | What is tried |
|---|---|
| `controls` | target, chat, team chat, power sliders, phaser level, torpedo type, alert, phasers, torpedoes and cannons, cloak, repair list, flying |
| `deaths` | self-destruct, killing with weapons, ramming, and coming back |
| `frags`, `time` | a round that ends by kills or by time, a restart, and the next round |
| `teams`, `mates` | a team game against an enemy, and shooting one's own side |
| `shields` | shooting at lowered shields, at raised ones, and at ones without power |
| `late` | a player who joins when much has happened, leaves, and joins again |

What players sent to our server is kept in `sent.tsv`; `openbc-replay` plays it into
either server with nobody but itself (see [tools](../../tools/README.md)).

## Measured on the original server, 2026-12-26

| What | Result |
|---|---|
| Collision, one contact | force / mass x 900 + 500: force 182.62 on an Akira left 6151.9 of 9000 |
| Phaser bank, normal setting | max_damage x 0.5 a second, in lumps every 0.5 s, the rest at the end |
| Banks firing together | one (`SetSingleFire(1)`); the next takes over when it is spent |
| Torpedoes | the damage in the script of the ship's own type: photon 500, Sovereign 550, Keldon 600, Vor'cha and Bird of Prey 1400 |
| Shield recharge | 0.85 of the ship's figure, in steps of about 0.6 s, each facing for itself |
| Kill by weapons | credited to the shooter's player number (slot + 2) |
| A player has no ship | they get few updates, then a one-byte idle message every 5 s |
| Other players' ships | shown up to about 0.8 s late, with turns rounded off; an original client does the same with ours |
| A player leaves | the ship is destroyed |
| Phaser arcs | judged by the point aimed at, the middle of the target's hull: an Akira cannot hit a Galaxy level and dead ahead at 28 units. The limits run from low to high; our data has some reversed, and the loader puts them in order. The angles are taken from the bank's arc, see [weapon system](../game-systems/weapon-system.md) |
| A cloak bit with health | the cloak bit comes first, although its flag is the higher one |
| Dropped beams | now and then a beam of another player's ship stops early, seen once at the moment the server corrected its heading. A bank that has stopped needs its minimum charge to start again. The volley is therefore judged by the charge the banks really spent |
| Part numbers | read from the running game for all 15 ships (`--survey 1`), with the order of the parts; in each `serialization.json` |
| Two contacts | worked out a frame after the report, so a moving ship has moved on a little: which systems are in reach can differ from a calculation |
| Hull shapes | read from the running game for all 15 ships (`--survey 2`); a coarse grid, `hull.json` |
| Where a shot lands | the shields are an ellipsoid of the hull box's shape, sqrt(3) times its size. The facing is the one the hit point is nearest to with the ellipsoid scaled to a ball, so on a flat ship a slightly low shot from ahead meets the bottom shield. What gets through hurts the systems around the hull point the shot goes on to meet |
| Where the server has a ship | a copy that flies after the reported one and trails it in turns, see [server authority](../architecture/server-authority.md) |
| Updates about far ships | full rate to 170 units, half to 228, a fifth to 343, then once a second. OpenBC sends all at the full rate |
| Phaser arcs of all ships | asked from the running game (`--survey 7`): what each of 75 banks can hit in 2000 directions. Ours are the same in all of them |
| Ships that meet | the host pushes its own copies apart, before the players' games notice, see [collisions](../game-systems/collision-detection-system.md) |
| Ship radius | read from the running game for all 15 ships (`--survey 1`) |

## Ways to crash an original game

Both happened in these fights, and both would hit a player's client as well:

- A message of type 0x00 that is only `00 02`. The game takes three bytes of header
  off the length, copies -1 bytes and stops. When idle, send the single byte `0x02`.
- A TorpedoFire whose tube number is not a torpedo tube of that ship. The game does
  not check. Part numbers have to be the original's.
