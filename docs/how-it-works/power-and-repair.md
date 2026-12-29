# How power and repair work

The server keeps every ship's batteries, shield strength and repair list, and tells the players. A player sets the
power sliders and the order of repairs.

![The reactor fills the batteries, which feed the systems; damaged systems are repaired in list order.](images/power-and-repair.drawio.svg)

## Power

- Each second, the reactor adds power according to the ship's output and the reactor's condition. It fills the main
  battery first and then the backup.
- Each system that's switched on draws its normal power times its slider setting, up to 125%. Conduits limit how
  much can be drawn at a time. The tractor beam and cloak draw on the batteries directly.
- A system that's too damaged stops working.

The server doesn't cut off a player's system when its own battery figure runs low. The player's game decides what an
empty battery means, as with the original server.

## What power changes

- Engines: top speed, acceleration and turning.
- Phasers and pulse weapons: how fast they charge.
- Shields: how fast they recharge.

## Shields

Shields charge in steps, each side on its own. Lowered or cloaked shields stop nothing but still charge, from the
batteries. If the shield generator is too damaged to work, all sides drop to zero.

## Cloak

Cloaking and uncloaking take five seconds. Shields go off as the cloak starts and come back a second after the ship
has uncloaked. A fully cloaked ship can't fire. A destroyed or disabled cloaking device can't cloak.

## Repair

A system that's damaged but not destroyed goes on the repair list by itself. The repair teams work on the first
systems in the list, one team each. A click in the list moves a system back or to the front.

The points repaired over a time are:

`ship's repair rate x condition of the repair system x seconds`

The busy teams share those points equally, and each system gains its share divided by how hard it is to repair. A
destroyed system comes off the list and stays destroyed. Nothing is repaired while the repair system is off or
destroyed.

## How sure we are

Draining and refilling the batteries has been matched against the original, so far with one ship type. Most other
power and repair checks are partly done or not started. The [checklist](../validation/CHECKLIST.md) shows which.

## Next steps

- [How ships fly, shoot and take damage](flight-weapons-and-damage.md)

*Applies to the main branch. There are no releases yet.*
