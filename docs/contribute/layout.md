# Find the implementing component

The server is in `src/server`, what it shares with the other programs is in `src/shared`, and public headers are in
`include/openbc`. The [Makefile](../../Makefile) says which files make which program.

## Programs

| Target | Made from | What it is |
|---|---|---|
| `openbc-server` | `src/server`, `src/shared`, `src/toml` | the dedicated server |
| `openbc-bot` | `src/bot`, `src/shared`, `src/server/network` | a player without a game |
| `openbc-replay` | `src/bot/replay.c` and the same libraries | plays a recorded game to a host |
| `openbc-hash` | `tools/manifest.c`, `src/shared` | makes and checks manifests |
| `openbc-client` | `src/client`, `src/shared` | not usable yet |
| `openbc-play` | `tools/steady_clock` | starts the stock game (Windows builds only) |

## Where a behaviour lives

| You're changing | Start at |
|---|---|
| Start-up, options, the main loop | `main` in [main.c](../../src/server/main.c) |
| Settings file | [config.c](../../src/server/config.c) |
| Who may connect: password, ban list | `bc_password_matches` in [access.c](../../src/server/network/access.c), [server_door.c](../../src/server/server_door.c) |
| Joining and file checks | `bc_handle_connect` in [server_handshake.c](../../src/server/server_handshake.c), [manifest.c](../../src/shared/checksum/manifest.c) |
| What a message from a player does | `bc_handle_packet` and `bc_handle_payload` in [server_dispatch.c](../../src/server/server_dispatch.c) |
| Sending and the reliable queue | `bc_queue_reliable` in [server_send.c](../../src/server/server_send.c), [transport.c](../../src/server/network/transport.c) |
| What each player is told about each ship | `bc_viewer_build_update` in [viewer_update.c](../../src/shared/game/viewer_update.c), [server_updates.c](../../src/server/server_updates.c) |
| Damage, shields, repair | `bc_combat_apply_damage`, `bc_repair_tick` in [combat.c](../../src/shared/game/combat.c) |
| Where a shot meets a hull | `bc_hull_trace` in [hull.c](../../src/shared/game/hull.c) |
| Power | `bc_ship_power_tick` in [ship_power.c](../../src/shared/game/ship_power.c) |
| Movement | `bc_ship_move_tick` in [movement.c](../../src/shared/game/movement.c) |
| Maps: planets, suns, nebulae | [world.c](../../src/shared/game/world.c) |
| Ship data loading | `bc_registry_load_dir` and `bc_registry_load` in [ship_data.c](../../src/shared/game/ship_data.c) |
| Server list and LAN search | [gamespy.c](../../src/server/network/gamespy.c), [master.c](../../src/server/network/master.c) |
| Cipher and wire formats | [src/shared/protocol](../../src/shared/protocol) |
| Ships and stations the server flies itself | [server_ships.c](../../src/server/server_ships.c) |
| Computer captains | [server_captains.c](../../src/server/server_captains.c), [src/bot](../../src/bot) |
| Commands typed at the server or sent to it | [server_console.c](../../src/server/server_console.c), [server_rcon.c](../../src/server/server_rcon.c), [server_admin.c](../../src/server/server_admin.c) |
| The file offered to players | [client_fix.c](../../src/shared/protocol/client_fix.c) |
| A mod's scripts on the server | [src/server/script](../../src/server/script), `server_script_*.c` |
| Modules and events | [module_loader.c](../../src/server/module_loader.c), [event_bus.c](../../src/server/event_bus.c) |
| Logs and telemetry | [log.c](../../src/server/log.c), [writer.c](../../src/shared/log/writer.c), [src/shared/telemetry](../../src/shared/telemetry) |

## Other folders

| Folder | Holds |
|---|---|
| `data/`, `manifests/` | ship, map and mode figures; file fingerprints |
| `tests/` | C and Python tests |
| `tools/` | the lab, the graders, the validation records' scripts, Mission Control |
| `docs/` | this documentation |
| `src/toml`, `src/shared/telemetry/zstd` | code from other projects, under their own licenses |

There's no list of who owns which component. [Review](review.md) says who merges.

[Shared code architecture](../architecture/shared-code.md) is a design for the server and a future client, and names
parts that don't exist.

*Applies to the main branch.*
