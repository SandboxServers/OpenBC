# The projectile inventory: how each column is compared

Written on 31 December 2026, before the renewal flights. It covers the 13 projectiles a playable
ship carries (SHOT checks). Flights: `shots1`, `shots2`, `shots3`, three pairs each, on one build.

| The check asks | How it is compared | Limit |
|---|---|---|
| Launcher | The ships' hardpoint scripts name the projectile of each tube and cannon; our ship data is held against them (audit). In flight, the projectiles a viewer's game has | Every type of the scene seen on both |
| Speed | `tools/shot_types.py`: median speed of its flights | Within the original's runs, plus 0.2 units/s and 3 % |
| Guidance | the same: degrees a second it turns, 90th percentile | plus 5 degrees/s and 15 % |
| Lifespan | the same: the longest a shot was seen. A shot that hits ends early, so three runs stand against three | plus 1 s |
| Damage | the same: the damage the shot carries | exact |
| Impact | the scene's grade (`stock_controls.py --compare`): hull, shields and systems after each volley | the scene's tolerance |
| Observer creation | `shot_types.py` again, for the viewer who did not fire: how many shots that game had | plus 2 and 15 % |
| Depletion | `tools/tube_counts.py`: the pilot's "tubes" lines, as each player's game has them when each step ends: the type chosen, torpedoes left of each type, how many tubes are loaded | type: exact. Left: the original's range plus 1. Loaded tubes: the original's range plus 2. Both widths are the original against itself |

A projectile closes when `shot_types.py` says nothing differs for both viewers, and the scenes it
flew in grade as matching. A flight of another scene version does not count: shot counts depend on it.

Holding the original's own flights of 28 December against each other, damage and speed came out
equal to the decimal, and turning alike where the target moved alike.
