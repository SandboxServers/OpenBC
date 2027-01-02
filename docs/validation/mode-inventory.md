# Multiplayer missions and maps: inventory (MODE-01)

Taken 2 January 2027. "Read" means from the original's scripts, its rebuilt source or our
source; "flown" means seen in a run.

## The missions, in menu order

The original's menu has one button for each folder under `Scripts/Multiplayer/Episode`,
sorted by title (`MultiplayerWindow::BuildMissionMenu`, read). The title comes from each
folder's `...Name.py`, which takes it from `data/TGL/MultiplayerMissions.tgl`.

| Order | Label | Folder and script (`Multiplayer.Episode.X.X`) | List name | Teams | Restrictions |
|---|---|---|---|---|---|
| 1 | Death Match | `Mission1` | DM | none | none |
| 2 | Defend the Starbase! | `Mission5` | DEF | two, attackers and defenders | a time limit is required (20 minutes unless changed); no score limit of its own; a starbase stands on the map |
| 3 | Team Death Match | `Mission2` | TDM | two | none |
| 4 | UFP vs. Non-UFP Death Match | `Mission3` | UVN | two | each side's menu offers only its side's ships; the host checks nothing (read, not flown: MODE-04) |

There is no `Mission4`. The language file has text for "Turkey Shoot" and "The Border
Skirmish" with no script behind it, so neither is on the menu (read).

Options common to all (read, `stock-menus.md`): time limit none or 5 to 45 minutes in fives,
score limit none or 1 to 10 (10,000 to 100,000 points), 2 to 8 players, one of nine maps.

## The maps

Nine, by number: 1 to 7 are `Multi1` to `Multi7`, 8 is Albirea (`Albirea3`), 9 is Poseidon
(`Poseidon2`). Every mission's menu offers all nine; no script ties a map to a mission (read).

## Entry, flown

| Missions | Maps | Runs | Result |
|---|---|---|---|
| Mission1 | 1 to 9 | earlier scenes | entered |
| Mission2, 3, 5 | 1 to 9 | `entrym{2,3,5}map{1..9}` 1, one run a server, build af0b9d44, undrawn, `B:/openbc/fights-life/me1-*` | 27 of 27 alike: both clients in, on the same set, with the same two players |

## Choices only on a command line

- The original's menu is the only way to choose a mission there. What a hand-edited
  settings file or a mod's folder adds is not part of this inventory.
- Ours: `-m` takes the script's name, `--system` 1 to 9 (higher only as a mod counts them),
  `--time-limit` and `--frag-limit` any number (the original's menu only offers the steps
  above), `--maps` and `--maps-shuffled` for a map each round (the original has nothing
  like it).
- Ours accepts a mission only if `data/gamemodes/<name in lower case>.json` describes it,
  or it is one of the original's four.

## The two Mission3 files

`data/vanilla-1.1/gamemodes/` holds both `mission3.json` and `faction-deathmatch.json` with
the same script. Only `mission3.json` is read for the mode (`bc_mode_load` opens
`<mission name in lower case>.json`, read); it names the faction of side 0.
`faction-deathmatch.json` is a description like the other three files and decides nothing; it
stays because the data's manifest lists it. No change of behaviour is proposed.
