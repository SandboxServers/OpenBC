# Follow one torpedo

When you fire a torpedo, your game draws it at once, but the server flies its own copy and that copy decides the
damage. So what you see and what counts can differ for a moment.

## 1. You pull the trigger

Your game decides that a tube can fire, starts its own torpedo and tells the server which tube, which target and
where on the target you aimed. The server doesn't count your torpedoes or wait for the tube to reload.

## 2. The server checks and passes it on

It drops the message if the weapon isn't yours. Otherwise it passes the shot to the other players straight away, so
their games draw it. Damage comes only from the server's own copy, and only if the shots aren't coming too fast: one
every 0.3 seconds on average, with up to eight at once allowed for messages that arrive in a bunch (a mod's ship that
loads faster is allowed its own rate). An over-fast shot
is still shown to the others but does no damage. A flood far beyond what any ship can fire isn't passed on at all, and a
player who keeps it up is put out.

## 3. The server flies it

The server makes a torpedo of the type you have loaded, with the speed and damage from its data, starting at your
tube. About 30 times a second it moves the torpedo. A guided one steers toward the aim point, less sharply as its
guidance runs out. A planet, sun or asteroid in the way uses it up.

## 4. It reaches a ship

It meets a shield side first, or the hull if that side is down. How much the shield stops depends on how full the
side was at the last charge step. For example, take a side that holds 100 when full, now holds 70, and a 100-point
hit (made-up figures, worked out from the code): the shield stops 70, and 30 goes on. A torpedo that gets through
a shield carries on to the hull with what is left, and hurts a smaller area.

With a mod whose weapon has a script of its own, and `--scripts`, that script can change the shields and systems too.

The hull and every system within reach take that amount. If the ship is now lost, everyone is told of the explosion
and the score.

## 5. The other screen

The target's player sees your torpedo as their own game flies it. The health and shield figures arrive in the
server's ship updates, more often for ships that are near. The server sends no extra explosion for a torpedo hit,
because the players' games show their own.

## 6. The score

Damage is written down per attacker and paid out when the ship is lost: one point for each 10 points of damage. In the
example, the hit counts 100 at the shield and 30 again at the hull, so 130, though the ship lost less than that. If
you leave before your torpedo lands, it still flies and still counts for you.

## Where this is in the code

| Step | Code |
|---|---|
| Checks and launch | [server_dispatch.c](../../src/server/server_dispatch.c), case `BC_OP_TORPEDO_FIRE` |
| Flight | [`bc_torpedo_tick`](../../src/shared/game/torpedo_tracker.c) |
| Shields and damage | [`bc_combat_apply_shot`](../../src/shared/game/combat.c) |
| Ledger and score | [server_dispatch.c](../../src/server/server_dispatch.c), `record_damage_ledger` and `process_ship_kill` |

## How sure we are

This is what the server's code does. Comparisons with the original are partly open: for example, leading a fast target
is checked by our own test only ([ORD-05](../validation/pages/checks/ORD-05.md)). The
[checklist](../validation/CHECKLIST.md) has the state.

## Next steps

- [Torpedoes and pulse weapons](../papers/combat/ordnance.md)
- [How much damage reaches the hull](../papers/shield-settlement.md)
- [Who sees which update](../papers/flight/replication.md)

*Applies to the main branch. There are no releases yet.*
