# Reactor, reserves and allocation

Your reactor fills two batteries, and the server takes power out of them on its own copy of your ship, but it never makes another player's systems go without.

*Player summary.* Turning your sliders up drains your batteries faster. What happens when they run dry is decided by your own game.

*Scope.* Stock data, dedicated server with the registry loaded, standard flyable ships. Code read at `b1a00877`; what has changed since was read at `c64fb007`. Tests were read, not run. Numbers and order checked against ed287389.

## Vocabulary and state

| State | Unit | Meaning |
|---|---|---|
| power output | points per second | What an undamaged reactor makes. |
| main and backup battery | points | Stored power, each with a limit. |
| main and backup conduit | points per second | What the batteries can deliver to ordinary systems in one second. |
| normal power | points per second | A system's draw at 100%. |
| slider | percent, 0 to 125 | The player's setting (`power_pct[]`). |
| efficiency | 0 to 1 | The share of the request a system got (`efficiency[]`). |

## Who decides

| Step | Who |
|---|---|
| Set a slider or switch | The player's game. It sends slider values inside its position update, and switches as their own message. |
| Accept it | The server ([`server_dispatch.c`](../../../src/server/server_dispatch.c), `handle_state_update_input`; `bc_ship_switch_system` in [`ship_power.c`](../../../src/shared/game/ship_power.c)). |
| Draw power and refill | The server, on its copy (`bc_ship_power_tick`). The player's game does the same for its own ship. |
| See the result | Everyone gets battery and health bytes in the updates. The other players also get the slider; the owner does not get its own back. |

## Order

1. Once a second, the reactor's output (times its health, and nothing once it is disabled) goes into the main battery, the overflow into the backup, and each conduit is refilled, never above what its battery holds. The main conduit scales with reactor health; the backup conduit does not.
2. Each update, every powered system asks for `normal power × slider × time`. Ordinary systems draw from the main conduit, then the backup conduit. Tractors draw from the batteries directly, main first. Cloaks draw from the backup battery only.
3. A system that is off or disabled asks for nothing. A tractor asks only while it holds, a cloak only while it is engaged, and shields while raised. On the server the generator also goes on drawing for shields a player lowered, though not for those a cloak holds off: see [shields](shields.md).

On the server, a system that is on and working counts as fed whatever the batteries hold. Only ships with no player's game behind them run the "go without" rule (`bc_ship_power_own_tick`), namely the bot's and those the server flies for a mod's mission script: it asks three times a second, in list order, and uses what it got. That rule also asks only one frame's worth for phasers, so the server's copy drains differently from the owner's screen.

## Numbers

For one second at 100%:

`net change = output − Σ (normal power × slider / 100)`

*Derived example, Galaxy.* Output 1000. Shields 400, sensors 100, torpedoes 100, phasers 300, impulse 150, warp engines 0, engineering 1: 1051 in total (tractor idle). The server's copy loses 51 points a second. A full 250000-point main battery would last about 4900 seconds (over 80 minutes) at that rate. At 125% the draw is about 1314 and the loss about 314 a second. Neither figure has been measured in a game.

## Why

That a host does not starve a remote player is noted in the code as following the original: the player's own game decides what an empty battery means. The bot's separate rule exists because the bot is the owner of its ship (decision).

## Evidence

- Tests: [`test_power_replication.c`](../../../tests/test_power_replication.c) (`remote_power_state_updates_percentage`, `power_sliders_of_a_stock_client`, `a_cloaked_ship_does_not_pay_for_its_shields`); [`test_engineering.c`](../../../tests/test_engineering.c) (lowered shields and batteries); [`test_power_rates.py`](../../../tests/test_power_rates.py) tests the measuring tool.
- Checks: [POWER-02](../../validation/pages/checks/POWER-02.md) (drain and refill, one ship type) matched in paired games and is to be renewed, as code has changed since. [POWER-01](../../validation/pages/checks/POWER-01.md), [POWER-04](../../validation/pages/checks/POWER-04.md), [POWER-05](../../validation/pages/checks/POWER-05.md) are In progress. [POWER-03](../../validation/pages/checks/POWER-03.md), [POWER-06](../../validation/pages/checks/POWER-06.md), [POWER-07](../../validation/pages/checks/POWER-07.md) are open.

## Interactions

Slider and efficiency also scale phaser charge, torpedo reload and shield charge (`bc_ship_power_to`). A damaged reactor lowers output; a reactor all but gone stops beams ([phasers](../combat/phasers.md)). A newcomer is told batteries as full when a ship is introduced, and the real values come with the updates (`bc_ship_build_spawn_health`).

## Reproduction, limits and maintenance

Run `python tools/power_rates.py` on recordings if you have the lab (see its help); without it, check the arithmetic above against `data/vanilla-1.1/ships/galaxy/`. Not covered: emergency presets, modified ships, and the client's own auto-balancing.

Reopen when `ship_power.c` changes. Affected: [power and repair](../../how-it-works/power-and-repair.md), [power system reference](../../game-systems/power-system/README.md).
