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
| Depletion | `tools/tube_counts.py`: the pilot's "tubes" lines, as each player's game has them when each step ends: the type chosen, torpedoes left of each type, how many tubes are loaded | type exact; counts within the original's range, widened only by what one original run lies outside the other two (below) |

Where the torpedo-count widths come from (the original's 3 runs of each scene, 31 December 2026,
`fights-sweeps/inv`, before any run of ours): `shots2` none. `shots1` and `shots3`: 1 torpedo and 1
loaded tube. `roster1`: 2 loaded tubes. A run's row says so in its tolerance. Where "left" has a
width, a single missed or extra torpedo is not seen, and a check that asks for the exact count does
not close on it: by these runs that is the projectiles of `shots1` and `shots3`, except those
`shots2` also fires (photon).

A projectile closes when `shot_types.py` says nothing differs for both viewers, and the scenes it
flew in grade as matching. A flight of another scene version does not count: shot counts depend on it.

Holding the original's own flights of 28 December against each other, damage and speed came out
equal to the decimal, and turning alike where the target moved alike.

## Single shots, for the exact count (`single1`)

Written on 1 January 2027, before it flew; it judges no earlier flight. The scene holds the
torpedo trigger for 6 seconds (version 2; a tenth of a second, version 1, let one or two go on the
original itself), lets the tubes reload for 50 seconds, twice for each torpedo slot of the Galaxy, Sovereign,
Keldon, Cardassian Hybrid and Kessok light cruiser. Bolts of pulse weapons are not counted down by
the game, so they have no depletion to compare.

The depletion column of a torpedo closes when, in three pairs, `tube_counts.py` says nothing differs
**and prints a width of 0 for `left`**: the original's three runs agree to the torpedo, and ours
equal them after every shot. Where the original's own runs do not agree, nothing closes. A shot that
did not leave on the original (the count unchanged after its press) proves nothing for that shot.
Runs flown undrawn close a check only once the scene is in `proven-undrawn.txt`.
