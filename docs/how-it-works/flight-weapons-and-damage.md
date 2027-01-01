# How ships fly, shoot and take damage

The server keeps its own copy of every ship and works out hits on that copy. A shot meets a shield first, and what
gets through hurts the hull and the systems near the point it struck. A lost ship burns, explodes and is scored.

![A shot meets a shield side. If the side stops shots, it takes its part and the rest goes through; if not, all goes through. Hull and systems lose what got through; the ship survives, or burns, explodes and is scored.](images/damage.drawio.svg)

In words: a shot meets one side of the shields. What the side doesn't stop hurts the hull and systems. If the hull or a
critical system reaches zero the ship is lost and scored; if not, it survives. Collisions go another way, described
[below](#collisions).

To follow one shot all the way through, read [Follow one torpedo](a-shot.md).

## Flight

Your game flies your ship and reports it. The server's copy follows those reports with the ship's own top speed,
acceleration and turning, so it trails a little in a hard turn, as the original server's copy does. Damaged or
unpowered engines lower those limits. Planets and suns destroy a ship that touches them. Atmospheres and damaging
nebulae wear down the shields, and the hull once a shield side is down.

A warp takes a ship to another part of the map. Ships in different parts, or on the way in warp, can't hit or ram each
other.

More in [Owner reports and server motion](../papers/flight/movement.md) and
[World placement and hazards](../papers/flight/world.md).

## Phasers

While you hold fire, the server checks each bank: charged enough, working, the target inside its arc and in range. A
beam hits whatever is first in its way, which may be another ship or an asteroid. Damage depends on the bank, its
condition, the distance and your phaser level.

More in [Phaser bank selection and damage](../papers/combat/phasers.md).

## Torpedoes and pulse weapons

The server flies each shot itself. A guided torpedo steers toward its target, less sharply as its guidance runs out.
An unguided shot is aimed where the target will be. Planets, suns and asteroids stop shots.

More in [Torpedoes and pulse weapons](../papers/combat/ordnance.md).

## Shields

A ship has six shield sides. A shield switch and a weapon impact can be very close together. The server uses the
protection state it sampled at the last charge update. A newly lowered shield can still stop a shot briefly, and a
newly raised one may take a moment to protect you. A disabled generator has its own rule. A strong shield can still
run out during a large hit.

A weak side lets part of each hit through, and a very weak one lets everything through.

![Chart of the share of a hit that leaks through a side against its strength: all below 10 percent, 60 percent at 10, falling to none at 60 percent and above. A 100 hit on a side at 70 of 100 has 70 stopped and 30 through.](images/shield-bleed.drawio.svg)

| Side strength | Share of the hit that leaks |
|---|---|
| Below 10% | All of it |
| 10% | 60% |
| 35% | 30% |
| 60% and more | None |

Between 10% and 60% the share falls evenly. Running out is separate: a side can't stop more than it has left. On a side
with 70 of 100 left, a 100-point hit has nothing leak, 70 points stopped and 30 through. These figures are worked from
the [code](../../src/shared/game/combat.c), `shield_weapon`, not measured on the original. The strength used is the one
before the hits since the last charging step. More, with its limits, is in
[How much damage reaches the hull](../papers/shield-settlement.md).

## Damage

What gets through hurts the hull and every system within reach of the hit, each by the full amount. A ship is lost
when its hull or a critical system reaches zero. For the first two seconds after it comes out of a warp, a ship can be
hurt but not destroyed, as in the original. A lost ship burns for a while and explodes; the player's game then sends the
next ship.

More in [Damage propagation and ship loss](../papers/combat/systems-hit.md).

## Collisions

Collisions skip the shields. The force and the ship's weight set the damage, shared over the points of contact. The
server also pushes the two copies apart. More in [Ramming and contacts](../papers/combat/collisions.md).

## Score

When a ship is lost, everyone who damaged it gets one point for each 10 points of damage their hits counted. A hit
that gets through a shield counts once at the shield and again at the hull, so the count can be more than the health
the ship lost. Damage to a teammate counts against you. The kill goes to whoever destroyed the ship. More in
[Who gets the kill and the points](../papers/matches/score.md).

## How sure we are

These rules are in the server's [combat code](../../src/shared/game/combat.c) and its tests. Many come from reading
the source of the original, and each is being compared in paired games. Not all match yet: for example, after one
kind of ramming, the first kill comes later more often on openbc-server than on the original
([DAMAGE-01](../validation/pages/checks/DAMAGE-01.md)). The [checklist](../validation/CHECKLIST.md) has the current
state.

## Next steps

- [How power and repair work](power-and-repair.md)

*Applies to the main branch. There are no releases yet.*
