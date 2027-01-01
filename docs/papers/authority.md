# Where each decision is made

A player's game says where its ship is and what it wants to do; openbc-server decides what happens to the ship.

For a player: your screen may show your shot, or your ship, before the server has judged it, and the server's
judgement is the one the others get.

Read at commit `b1a00877`; the part on the server's own captains at `e283e1d1`; what has changed since was read at `9abd876d`. The code and tests named here were read,
not run, for this page.
Numbers and order checked against ed287389.

Captains the server runs (`--captains`) are separate `openbc-bot` programs that connect like players, so the matrix
below holds for them. The server knows them by a secret it makes at each start, accepted only from its own PC
([server_captains.c](../../src/server/server_captains.c)), and doesn't check their files.

## Scope

This covers openbc-server with ship data loaded; it does not start without it. How the original divides these decisions is a separate matter: see
[server authority](../architecture/server-authority.md), which this page does not check. The plain account is
[who decides what](../how-it-works/who-decides-what.md).

## The runtime matrix

"Input" is who states the wish or fact. "Writes" is the code that changes the server's state. "Used by" acts on the
result. "Seen by" gets it on a screen.

| Decision | Input | Writes | Used by | Seen by |
|---|---|---|---|---|
| Who may join | Address, password, files | [server_dispatch.c](../../src/server/server_dispatch.c) `may_join`; [server_handshake.c](../../src/server/server_handshake.c) | Every later step | The joiner |
| Seat, player number, name | The server; the name from the game | [peer.c](../../src/server/network/peer.c), [server_handshake.c](../../src/server/server_handshake.c) `bc_learn_identity` | Scores, ownership | Everybody |
| Whether a ship is admitted | The game's ship message | [server_dispatch.c](../../src/server/server_dispatch.c) | Simulation | The others, only if admitted |
| Where a player's ship is | The owner's position reports | `handle_state_update_input`, [movement.c](../../src/shared/game/movement.c) `bc_ship_follow_tick` | Hit tests | The others |
| Power settings | The owner | [ship_power.c](../../src/shared/game/ship_power.c) | Weapons, shields, engines | Health in updates |
| Charging, batteries, repair, cloak | The owner asks | [ship_power.c](../../src/shared/game/ship_power.c), [combat.c](../../src/shared/game/combat.c) | Combat | Updates and events |
| Start and stop of held fire | The owner | `server_dispatch.c` | Beams | Relayed to the others |
| What a beam hits | None: the server works it out | `bc_combat_phaser_hold_tick`, `apply_weapon_damage` | Damage, score | Updates |
| What a torpedo hits | Launch from the shooter | [torpedo_tracker.c](../../src/shared/game/torpedo_tracker.c) | Damage, score | Launch relayed; result in updates |
| Shield and hull damage | None | [combat.c](../../src/shared/game/combat.c) `bc_combat_apply_shot` | Death, score | Updates and damage events |
| Collision damage | The owner reports contact | [collision.c](../../src/shared/game/collision.c), `server_dispatch.c` | Damage | Updates |
| Death | The server's damage; or the victim's own report | `lose_ship`; `process_ship_kill` | Score, wreck | Everybody |
| Points and kills | None | `process_ship_kill`; a mod mission's own script where one runs | Round limit | Scoreboard |
| Next round | The earliest player still here (`host_slot`), or the server's own wait | `bc_next_round_tick`, `server_dispatch.c` | Everything | Everybody |
| What each player is told | None | [server_updates.c](../../src/server/server_updates.c) | | That one player |
| The starbase | None: it is the server's | [server_ships.c](../../src/server/server_ships.c) | Hit tests, score | Everybody |
| Removing a player | The operator; the server itself for such things as a flood of shots | [server_console.c](../../src/server/server_console.c), [server_door.c](../../src/server/server_door.c) | | The player and the others |

Three places where the decision is shared, and why that matters:

- **Motion.** The server follows the owner. It does not prove the move was possible.
- **Torpedo and pulse launches.** The launch is passed to the others before the server's rate check. A launch over the
  limit is therefore still seen by others while the server skips its damage. A flood far past it is not passed on
  (`fire_flood_drops`).
- **A reported death.** The server accepts it only for the sender's own ship, and gives a killer the kill only if
  its own ledger shows that player damaged the ship
  ([test_late_join.c](../../tests/test_late_join.c) `a_reported_death_gives_a_kill_only_for_a_hit_we_saw`).

## Two traces

A join and a hit are followed step by step in [joining an active battle](join.md) and
[shield settlement](shield-settlement.md).

## Evidence

A test named here expects something of openbc-server; it does not show that the original does the same.

| Area | Test | Checks in the register |
|---|---|---|
| Admission | [test_server_door.c](../../tests/test_server_door.c) | [JOIN-01](../validation/pages/checks/JOIN-01.md) onwards |
| Ownership | [test_late_join.c](../../tests/test_late_join.c), [test_state_authority.c](../../tests/test_state_authority.c) | [SPAWN-01](../validation/pages/checks/SPAWN-01.md) |
| Shields and damage | [test_combat_damage.c](../../tests/test_combat_damage.c), [test_hit_places.c](../../tests/test_hit_places.c) | [SHIELD-01](../validation/pages/checks/SHIELD-01.md), [DAMAGE-01](../validation/pages/checks/DAMAGE-01.md) |
| Held weapons | [test_held_weapons.c](../../tests/test_held_weapons.c) | [BEAM-02](../validation/pages/checks/BEAM-02.md) |

The status of each check is on its page.

## Who is responsible for the work

> [!NOTE]
> The roles below are a proposal. The owner has not ratified them, and no person is assigned.

The first matrix is about program parts. This one is about people's duties.

| Work | Proposed to do it | Proposed to answer for it | Done when |
|---|---|---|---|
| Keep a runtime rule | Subsystem maintainer | Runtime lead | Source, scope, a boundary test and open exceptions are written down |
| Compare with the original | Experiment operator | Validation lead | Controls, build, observations and first difference are recorded |
| Accept a deliberate difference | Subsystem maintainer | Project owner | Reason, test and affected checks are recorded |
| Decide which proof survives a change | Evidence maintainer | Validation lead | Affected claims are renewed or their limits stated |
| Confirm a release | Release maintainer | Project owner | Inputs frozen, earlier claims compared, drops named |

Nobody becomes responsible by having written a change.

## Keeping this right

Reopened when a message handler changes who may state what, or a decision moves between client and server.
