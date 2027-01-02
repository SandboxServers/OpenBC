# Campaign missions (experimental)

The server can load and run a mission that isn't a multiplayer one. **No mission of the original's campaign runs whole yet.** This page is for anyone trying one.

## Switching it on

- `--scripts <your game folder>`. The mission's scripts must be on the list of known scripts, as for mods.
- A game mode file in the data folder, `gamemodes/<last part of the mission's name>.json`: `{"script": "<the mission's module>", "teams": false, "by_script": true}`.
- Start with `-m <the mission's module>`.

## The campaign's own ships and stations

Multiplayer data lacks ships the campaign uses. Make the data from your own game:

```
python tools/mod_data.py "<your game folder>" -o campaign-data
```

Then add the station and single-system maps that come with the server. On Linux and macOS:

```
cp data/vanilla-1.1/maps/stations-*.json data/vanilla-1.1/maps/single-*.json campaign-data/maps/
```

On Windows:

```
copy data\vanilla-1.1\maps\stations-*.json campaign-data\maps\
copy data\vanilla-1.1\maps\single-*.json campaign-data\maps\
```

Put your game mode file into `campaign-data/gamemodes`, and start with `--data campaign-data --all-systems --stations --torpedo-fix`. A ship that is still missing is named in the log when the mission starts; the campaign's variants of another ship (its stronger Bird of Prey, for one) are not made by the tool yet, and a mission that wants one stops. What the tool writes comes from your game: keep it to yourself.

A game needs to understand what the server tells it (lines, goals, cutscenes). Original games don't.

## How it behaves

- The mission starts when the first captain has a ship. That captain is "the player"; if they leave, whoever has been there longest takes over.
- Who joins later is told the open goals and a running cutscene.
- When the last captain has left, it starts over for whoever comes next.
- A mission that has ended stays ended.

## The captain's screen

Calls of a mission that only draw on the captain's own screen (the bridge menus and their buttons) are taken and do nothing: no multiplayer game can be told of them. A choice the original offers through such a button is not offered.

## What is left out

A mission goes on without these. The server's log names each one when it happens.

| Left out | What you miss |
|---|---|
| friendly fire limits | Nobody is warned for shooting friends, and it never loses the mission. |
| warping to other regions | The mission follows the lead captain to another region, and ships the computer flies warp between regions. Parts of a mission that expect more of a warp (its warp button, ships of other regions that act there) do not happen. Start the server with `--all-systems --torpedo-fix` so the regions are real places: without it, a player who joins later never sees a ship that has left. |
| the viewscreen | A caller is heard and not seen. |
| a ship's explosion, as the mission sets it | The explosion hurts those near it as any other does. |
| which targets the mission wants its ships to prefer | Enemy and allied ships may go after another target than in the original. |
| sensors | The mission does not react to a ship being identified or coming into range. |
| knowing that a captain fired | The mission does not react to you opening fire, only to what is hit. |
| the bridge menus' orders to the crew | You cannot hail anybody or ask your officers. |
| the starbase's limited stock of torpedoes | It does not run out. |
| the mission's torpedo limits | Captains carry the full load. |
| saving the game | A mission that stops, or a server that does, begins it again from its start. |

What a mission's plot needs is not left out. A mission that makes a ship safe from harm stops there, because the server cannot yet. For testing, `--story-try` goes on all the same; the ship can then be destroyed.

**Anything else the server lacks stops the mission**, and the game and the log say what it was. So a mission that keeps running lacks nothing but what is listed here.
