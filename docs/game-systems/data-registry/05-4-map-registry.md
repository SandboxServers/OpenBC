# 4. Map Registry


### 4.1 Source

`Multiplayer/SpeciesToSystem.py` defines the map list.

### 4.2 Map Table

| Index | Key | Load Path | Type |
|-------|-----|-----------|------|
| 1 | Multi1 | `Systems.Multi1.Multi1` | Multiplayer |
| 2 | Multi2 | `Systems.Multi2.Multi2` | Multiplayer |
| 3 | Multi3 | `Systems.Multi3.Multi3` | Multiplayer |
| 4 | Multi4 | `Systems.Multi4.Multi4` | Multiplayer |
| 5 | Multi5 | `Systems.Multi5.Multi5` | Multiplayer |
| 6 | Multi6 | `Systems.Multi6.Multi6` | Multiplayer |
| 7 | Multi7 | `Systems.Multi7.Multi7` | Multiplayer |
| 8 | Albirea | `Systems.Albirea.Albirea` | Campaign |
| 9 | Poseidon | `Systems.Poseidon.Poseidon` | Campaign |

- `MAX_SYSTEMS = 10` (entry 0 is UNKNOWN; the players' number for `[game].system` and `--system` is the index above)
- Module load path format: `Systems.{MapName}.{MapName}`
- The `protocol_name` sent in the Settings packet (0x00) is this load path string

### 4.3 Notes

- Map display names (e.g., "Vesuvi System" for Multi1) are not in SpeciesToSystem.py. They are set in each map's own script. Extracting display names requires reading each `Systems/Multi*/Multi*.py` script.
- A client picks its own start: a random place within 100 units of the middle of the map that is empty.
- Albirea and Poseidon have several regions. A multiplayer game starts in Albirea3 and Poseidon2.

### 4.4 What is on the maps

Every machine builds the map for itself from the same script, so nothing about it is ever
sent. What looks random (Multi1, 2, 4, 6 and the sizes on Multi7) comes from the game's
random generator, started with a number in the script.

| Map | Planets, suns, asteroids, nebulae |
|-----|-----------------------------------|
| Multi1 | 54 asteroids |
| Multi2 | 20 planets |
| Multi3 | nothing |
| Multi4 | 10 suns whose glow burns: at the surface 10 a second off every shield facing, 25 off the hull |
| Multi5 | 4 nebulae that only dim the sensors |
| Multi6 | 54 asteroids in a nebula that takes 1 a second off every shield facing, and 1 off the hull |
| Multi7 | a sun of radius 700 close to the start, 9 planets, 3 asteroid fields |
| Albirea3 | a planet, and a sun 70000 units off |
| Poseidon2 | the same |

`tools/scrape_maps.py` writes them to `data/vanilla-1.1/maps/system-N.json`. The server
(`src/shared/game/world.c`) does with them what the original's host does:

- **Touching a planet or sun** (its radius plus the ship's) destroys the hull. Only the
  host decides this, for every ship. It does so with collision damage switched off too, and
  nobody gets points.
- **An atmosphere** reaches 125 units above the surface unless the map says otherwise. It
  hurts a ship whose centre is in it, in proportion to the depth, and to the speed up to
  7.5; not at all up to a speed of 0.5. Only Multi4's do any damage.
- **Atmosphere and nebula damage** comes off all six shield facings. While the shields are
  off, broken or cloaked, or a facing is at zero, the hull is hurt as well. No other system is
  hurt, and nobody gets points for a ship lost this way.
- **Torpedoes and pulses** end at a planet, at the outer edge of a sun's glow, and at an
  asteroid.
- **A phaser bank** does not fire while a planet or a sun (with its glow) is between it and the
  point aimed at, and keeps its charge. An asteroid does not keep it from firing, but
  takes the damage; so does another ship in between.
- **Ramming an asteroid** is reported by the ship's own client, like any collision.

Not proven on the running original: the places on Multi2, Multi4 and Multi6 (those of Multi1
agree with where recorded ships hit its asteroids), and that the nebula goes on hurting.
The asteroids of Multi7's fields are not in the data: the game fills the fields itself.
A map without a file simply has nothing on it.

---

