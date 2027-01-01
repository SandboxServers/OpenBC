# Contact and damage messages

A client reports its collisions; the server works out the damage, and everyone sees the result in health updates,
an explosion event and the score.

Code: [`apply_collision_report`, `lose_ship`](../../src/server/server_dispatch.c),
[`bc_parse_collision_effect`](../../src/shared/protocol/game_events.c).

## Collision report

```text
[15][class:i32][event:i32][other object:i32, 0 for none][reporting ship:i32]
[contacts:u8][contacts x 4: aim point][force:f32]
```

`22 + 4 * contacts` bytes. A contact is an [aim point](weapons.md#aim-points). Stock clients send class `0x8124`,
event `0x800050`, and in every recorded packet `0` as the other object, also for ship against ship, so the distance
rule below applies only to a report that names one. In recordings the force fits twice the reduced mass times the
closing speed (an asteroid counting as mass 400), and a scraping ship reports about every 0.12 s.

The server acts on a report only when collision damage is on and:

- the reporting ship is the sender's (a burning wreck counts)
- the two ships are less than 26 units apart, surface to surface, if the other object is a ship
- the ship is in the same place of the map as the other one, and neither is at a station's dock (`--stations`)
- the force is finite. It is limited to 0 to 100000, and up to eight contacts are used.

Each report hurts only its own ship; the other ship's client reports for that one. The report isn't relayed. Nobody
gets credit for collision damage, and the server's starbase takes none.

## Damage

Weapon damage sends no message of its own. Health reaches others through the [state update](state.md#system-health).
The server also sends a [repair-list event](events.md#repair-events) for each system newly damaged enough to need
repair, or destroyed.

Damage from planets, suns and nebulae is worked out on the server and has no message of its own. Flying into a body
destroys the ship. Where a mode puts extra ships of the server's on the map, the blast of one that has burned out hurts
the ships near it, unless its loss ends the round.

## Death

A ship lost to a weapon, a collision, the environment, self-destruct (`[13]`, one byte), its player leaving, or its
player's game having lost the ship's place (which counts only if it had just been hit) gets, in this order:

1. The exploding event to everyone:

```text
[06][class:i32 = 0x8129][event:i32 = 0x4E][source:i32 = 0][dying ship:i32]
[killer's player number:i32, 0 none][seconds it burns:f32]
```

The server picks 5 to 14.9 seconds, unless a mod's data says otherwise.

2. The [score change](rounds.md#scores), if the death counts.
3. Repair-list events for the systems lost, then "cannot be repaired" for destroyed ones.

No `0x29` and no `0x14` go with it. The wreck stays, keeps moving, and others keep getting its place and health until
it has burned down. When the burn ends, the ship's power plant and shield generator are added to its repair list.

A client's own `0x06` is not passed on. If it is an exploding event for the sender's own ship and the server hasn't
scored that death yet, it counts it; a named killer gets the kill only if the server saw damage from that player on
that ship. A stock client never sends one (a comment in the code, from the original's source).

## Holes in hulls

```text
[29][ship:i32][where: cv4][radius: cf16][damage: cf16]      14 bytes
```

The server sends `0x29` to a player who joins, one for each hole in each living ship, so the newcomer draws them; also
for a ship a player is first shown when it comes out of warp. It only draws; it doesn't hurt. A client's `0x29` is
dropped. Lengths are in ship model units, a hundred times game units. For a weapon hit, on a ship whose hull shape the
server has, the radius is twice the weapon's blast and the last field half the hit's damage to the hull; a lost system's
share of the damage makes a hole of its own. A collision hole has a radius of 0.1 to 0.5 game units and 6000 in the last
field, which the older [explosion page](../wire-formats/explosion-wire-format.md) gives for the original
([`bc_holes_add` calls](../../src/server/server_dispatch.c)). The code writes radius before damage.

## Wreck removal

See [removal and recreation](objects.md#removal-and-recreation).

## Checks

[RX-CLIENT_COLLISION](../validation/pages/checks/RX-CLIENT_COLLISION.md),
[RX-SELF_DESTRUCT_REQUEST](../validation/pages/checks/RX-SELF_DESTRUCT_REQUEST.md),
[RX-DAMAGE_VOLUME](../validation/pages/checks/RX-DAMAGE_VOLUME.md), [END-02](../validation/pages/checks/END-02.md),
[NET-12](../validation/pages/checks/NET-12.md). Tests: `a_report_hurts_only_its_own_ship`,
`collision_death_is_told_like_stock` in [`test_world_convergence.c`](../../tests/test_world_convergence.c).

## Applies to

openbc-server at `b1a00877`.
