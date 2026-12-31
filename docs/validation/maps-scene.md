# The nine star systems: the one new scene (design, not flown)

The MAP checks ask, for each map and dedicated mission: browse, join, spawn together, visit
landmarks, die, respawn and rejoin; match label, index, set, placement, hazards, obstruction,
environment and restart. What exists: one pair per map in Mission1 (`map1` to `map9`: join,
chat, one death), on an old build.

## One tour through all nine

Start with one run on each server: one scene a map, `tour1` to `tour9`, flown once by two stock
clients, the original and ours, on the freeze commit (18 flights). Pairs are added only for a map
where something differs, or where a limit needs the original's own spread.

| Part | Steps | Read from |
|---|---|---|
| Label and index | join | the game's "map" line; the settings message on the wire |
| Placement | both spawn, then `restart` twice | ship positions at each spawn: random within 100 units on each axis, never inside a body (MissionMenusShared.FindGoodLocation), so graded as a range, not a place |
| Landmarks, set | on maps 8 and 9 warp to each place (the steps of `places8`, `placespos`); on map 7 `warp Planet 1..3` (`warpin7`) | "bodies" and "in" lines per set |
| Hazards | one ship flown into the sun or the nebula where the map has one; five looks | hull, shields, sensors |
| Obstruction | one torpedo and one phaser hold with a planet between, where the map has one | whether the target is hurt |
| Death, respawn | `selfdestruct`, then a new ship | as `map1` |
| Rejoin | `leave`, `join` | as the roster scenes |
| Environment | world_check.py over the whole run (place, speed, hull: everybody sees the same) | the world-consistency tool, unchanged |

## What needs no flight

- The bodies and nebulae of a map are data: hold `data/vanilla-1.1/maps` against the original's
  set scripts (audit; world consistency's map comparison does it for 16 modded maps already).
- Which maps a mission offers: all four missions build the same system list from
  SpeciesToSystem, so no combination is excluded by the menu.

## Missions 2, 3 and 5

A script audit first: what of placement, hazards, restart and environment each mission script
changes (Mission5 adds the starbase; 2 and 3 add teams). Where a mission changes nothing for a
map, that audit is the proof; where it does, the tour is flown once more in that mission.

## The browser line

The server list shows the map and mission: asked with tools/stock_queries.py against both
servers, one answer a map, no game needed.

## Not decided

Whether a hazard flight may be undrawn (none of the tours is proven undrawn: they would be drawn).
A map that agrees once is seen, not closed: a check closes on three pairs (Matched) or on an
audit, which evidence engineering decides row by row.
