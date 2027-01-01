# Detection, identification and lock

What you see and can target is worked out by your own game; the server only checks sight for what it acts on itself.

*For a player: sensor range, identification and your target are your game's. The server holds back your phaser banks if
your sensors show nothing, and never on distance.*

## Claim and scope

Sight and targeting in OpenBC at `3d4c0b7f`; what has changed since was read at `c64fb007`. Numbers and order checked against ed287389. Three views differ: the player's game, a bot, and the server. Cloaking is
in [cloak](../engineering/cloak.md).

## Vocabulary and state

| Term | Meaning |
|---|---|
| Sees | Own sensor system switched on, power above 0, condition at or above its disabled level |
| Sensor range | Class range x power share x sensor condition |
| Identification | A stock game naming a ship after a while at close range. The server has no such state. |
| Lock | The target a game has chosen. The server learns a held beam's or torpedo's target from the fire message. |

## Control

| View | Who decides |
|---|---|
| Player's targets, HUD, names | The player's game |
| Server's phaser banks | [`bc_ship_sees`](../../../src/shared/game/tractor.c), plus a planet in the way ([`bc_world_hides`](../../../src/shared/game/world.c)) |
| Server's tractor | `bc_ship_sees` for the holder |
| The starbase's targets | [`bc_ship_sees_target`](../../../src/shared/game/tractor.c) through [`shows`](../../../src/server/server_gunnery.c) |
| Bot | Its own view, using `bc_ship_sees_target` and half range for "near" ([`bot_mind.c`](../../../src/bot/bot_mind.c)) |

## Order and mechanism

`bc_ship_sees_target` answers in this order:

1. No, if the observer's sensors don't see, or the target is fully cloaked.
2. Yes, if sensor power is above 120 percent and neither ship is in a nebula.
3. Yes, if the class has no range figure.
4. Otherwise, yes if the distance to sensors is within the sensor range. That is the true distance plus, for each
   nebula, (`sensors` - 1) times what it counts of the way (`sensors` is 0.5 on the stock nebula maps). A fault of the
   original, copied, counts one part from the far end, so a ship can seem farther or nearer, even below zero.

So a ship in a nebula may be lost at about half range, while a watcher inside can see much farther. This function
serves only the server's own decisions and the bot's view.

A player's beam isn't checked for sensor range: the server takes the target from the fire message.

## Quantitative contract

The Sovereign's class range is 2400. Derived: at 50 percent power, 2400 x 0.5 = 1200. With the sensor array also at 80
percent condition, 1200 x 0.8 = 960. Below 50 percent condition (its disabled level) it sees nothing.

The runs of [SENSE-01](../../validation/pages/checks/SENSE-01.md), flown without moving ships by the lab, found the same
distances on both servers and identification 4.0 s after a ship came near.

## Why

| Behaviour | Kind of reason |
|---|---|
| Starbase uses its own sight | Compatibility: the original's weapons list only what their ship sees |
| Nebulae bending the sensor distance | Compatibility: measured on the original ([SENSE-03](../../validation/pages/checks/SENSE-03.md)) |
| Server not checking players' range | Unknown; the original's intent isn't known |

## Evidence

| Claim | Evidence |
|---|---|
| Detection and identification distances | [SENSE-01](../../validation/pages/checks/SENSE-01.md), In progress. Alike on both, without moving ships. |
| Power and damage | [SENSE-02](../../validation/pages/checks/SENSE-02.md), In progress. Fully disabled sensors untried. |
| Nebula | [SENSE-03](../../validation/pages/checks/SENSE-03.md), In progress. Flown on the original; ours has tests with computed numbers. A server-flown ship seen flying and scans are untried. |
| Target cycling, subsystem aim | [SENSE-04](../../validation/pages/checks/SENSE-04.md), [SENSE-05](../../validation/pages/checks/SENSE-05.md), Open |
| Alert levels | [SENSE-06](../../validation/pages/checks/SENSE-06.md), In progress |
| Helm and tactical orders | [SENSE-07](../../validation/pages/checks/SENSE-07.md), Open |
| Ours | [`tests/test_tractor.c`](../../../tests/test_tractor.c), [`tests/test_late_join.c`](../../../tests/test_late_join.c). Read, not run for this paper. |

SENSE checks 1 to 3 measure what stock games show. They don't test the server's own sight function in a game.

## Interactions

- Sensor power and damage change the player's view and the starbase's alike.
- A cloaking target ends the server's tractor hold and beam.
- A planet between shooter and target silences the server's bank; an asteroid stops the hit.
- Beams, tractors and the starbase's guns don't reach a ship in another place of the map ([warp](warp.md)).

## Reproduction and limits

Next experiment: watch a server-flown ship in a nebula on our server and hold it against SENSE-03's original
runs. Unconfirmed: scans and identification on the server side.

## Maintenance

Reopen on a change to `bc_ship_sees`, `bc_ship_sees_target`, the gunnery or the bot's view. Affected pages:
[flight, weapons and damage](../../how-it-works/flight-weapons-and-damage.md).
