# Model limitations for imported ships

The server doesn't read models itself. `tools/mod_data.py` makes a hull shape for each ship from the mod's models; a ship
without one is treated as a ball.

## What the server uses

| Data | What it is for | If it is missing |
|---|---|---|
| `hull.json` | where shots meet the hull, and ship-to-ship contact | the ship is a ball |
| `hull.model` | the exact place where a shot meets the hull | shots meet the cells of `hull.json`, up to about a cell off; on BC Remastered's ships one hull hit in twenty then hurt other systems |
| `radius` | size of the ball and of the ship in general | the server guesses from how far the systems reach. `tools/mod_data.py` works it out from the ship's models as the game does: exact for the 16 stock ships measured and for 96 of 99 of BC Remastered's. The other three are asteroids that share one name, and the game gives all of them the size of whichever it loads first |
| system positions | which system a hit hurts | from the ship's scripts |

The file format is in [ship data](../reference/ship-data.md). Stock shapes were measured on a running original with
[`hull_shapes.py`](../../tools/hull_shapes.py) and the lab's pilot, not read from model files. That procedure has not
been tried on mod ships; the data tool's shapes come from the model files.

## What that means in a game

- A shot can count where the model has empty space, or pass where the model has a part sticking out.
- Two ships can touch earlier or later than they look.
- Kill points can differ. In an experimental build, ships without a shape paid fewer points than on the original; the
  fix is now on main, and a smaller gap may remain (see [the study](../papers/studies/scoring-variance.md)).

## Scope of checking

For BC Remastered, what was compared and what still differs is in [its page](remastered.md). For other mods, where shots
hit and when ships collide hasn't been compared with the original.
