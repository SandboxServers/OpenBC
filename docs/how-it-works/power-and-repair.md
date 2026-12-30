# How power and repair work

The server keeps every ship's batteries, shield strength and repair list, and tells the players. You set the power
sliders and the order of repairs. It doesn't switch your systems off when its battery figure runs out: your game
decides what an empty battery means.

![The reactor fills the main battery, then the backup. Most systems draw through conduits, main then backup; the tractor beam and lowered shields draw straight from the batteries; the cloak from the backup only.](images/power-and-repair.drawio.svg)

## Filling the batteries

Once a second the reactor adds power, according to the ship's output and the reactor's condition. It fills the main
battery first and then the backup. A reactor that is too damaged adds nothing.

## Using the power

Each system that's switched on draws its normal power times its slider setting, up to 125%.

| Consumer | Where the power comes from |
|---|---|
| Most systems | Through the conduits, which limit how much can be drawn each second. The main battery first, then the backup. |
| Tractor beam | Straight from the batteries, main first. |
| Lowered or cloaked shields, charging | Straight from the batteries, main first. |
| Cloak | Straight from the backup battery only. |

On the server, a switched-on system that isn't too damaged counts as fully fed, whatever the battery says. The
original's host does the same for other players' ships, according to the server's code. The slider still counts: it
sets engine speed and turning, phaser and pulse charging, and shield recharge.

## Shields

The shields charge in steps of about two thirds of a second, each side on its own. Charging and stopping a shot are
separate:

- A weapon hit is judged by the shield state at the last step, not by where your switch is now.
- Lowered or cloaked shields still charge, straight from the batteries.
- If the shield generator is too damaged to work, all sides drop to zero.

[How much damage reaches the hull](../papers/shield-settlement.md) shows how much a side stops.

## Cloak

Cloaking and uncloaking take five seconds. The shields switch off as the cloak starts and come back a second after the
ship has uncloaked. A fully cloaked ship can't fire. A device that is destroyed or disabled doesn't cloak. Your
request is kept, and the ship cloaks once the device is repaired.

## Repair

![A damaged system joins the repair list, in your order. While the repair system is on and not destroyed, the first entries get one team each until repaired; a system destroyed on the list drops off and stays destroyed. While it is off or destroyed, the teams rest and the list stays.](images/repair.drawio.svg)

A system that's damaged but not destroyed goes on the repair list by itself. The repair teams work on the first
systems in the list, one team each. A click in the list moves a system back or to the front.

The teams share the ship's repair rate equally. The rate falls as the repair system takes damage, and a system that is
harder to repair gains more slowly. A destroyed system comes off the list and stays destroyed. Nothing is repaired
while the repair system is off or destroyed.

## How sure we are

| What | State |
|---|---|
| Draining and refilling the batteries, one ship type | Matched ([POWER-02](../validation/pages/checks/POWER-02.md)) |
| Shield power after uncloaking | Matched ([CLOAK-08](../validation/pages/checks/CLOAK-08.md)) |
| Repair order and speed with more damage than teams | In progress ([REPAIR-02](../validation/pages/checks/REPAIR-02.md)) |
| Switching the repair system off | In progress ([REPAIR-04](../validation/pages/checks/REPAIR-04.md)) |

Most other power, shield, cloak and repair checks are partly done or not started. The
[checklist](../validation/CHECKLIST.md) shows which.

## Next steps

- [Reactor, reserves and allocation](../papers/engineering/power.md)
- [Cloaking as a state machine](../papers/engineering/cloak.md)
- [Repair scheduling](../papers/engineering/repair.md)

*Applies to the main branch. There are no releases yet.*
