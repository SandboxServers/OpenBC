# What tells the telemetry, and what does not yet

`tests/test_telemetry_coverage.py` holds this page to the code: every source file under
`src/` has one row; a file marked **told** tells at least one event, a file marked **todo**
or **none** tells none. **todo** is work still to do; **none** needs nothing, and says why.

A **told** file is not finished: "Still missing" names what it does not say yet.

## Files

| File | State | What is told | Still missing |
|---|---|---|---|
| src/bot/bot_client.c | told | every packet and message of a bot, both ways | resends, acks by name, join and refusal reasons |
| src/bot/bot_mind.c | told | each manoeuvre begun | choices of targets, and why |
| src/bot/bot_orders.c | told | a scene's orders as taken, and whether each was done |  |
| src/bot/bot_warp.c | told | when a captain leaves for another map, and which it chose |  |
| src/bot/bot_ship.c | told | own firing, meetings, steering round |  |
| src/bot/main.c | told | each bot's ship and its view of every ship, each tick | orders, spawns, deaths |
| src/bot/replay.c | todo | | start the telemetry; what was played when |
| src/client/client_backend_noop.c | none | does nothing | |
| src/client/client_backend_sdl3_bgfx.c | todo | | frame times, input |
| src/client/main.c | todo | | start the telemetry |
| src/server/config.c | todo | | the settings in force, warnings |
| src/server/event_bus.c | told | events with handlers, their handlers' time | events nobody listens to |
| src/server/log.c | told | (through its hook) every line to debug | |
| src/server/main.c | told | start, stop, ticks and their parts, queries | respawn, track |
| src/server/module_loader.c | told | loads, failures, unloads |  |
| src/server/network/access.c | told | the list read, names looked up, hits |  |
| src/server/network/gamespy.c | told | each datagram of an answer | which keys were asked |
| src/server/network/inbox.c | told | messages twice, early, refused, passed over |  |
| src/server/network/master.c | told | heartbeats | probes, answers, status checks |
| src/server/network/net.c | told | sockets opened, send and receive errors, datagrams passed over |  |
| src/server/network/peer.c | told | seats taken, rested, freed |  |
| src/server/network/reliable.c | told | messages refused, each longer wait, each given up |  |
| src/server/network/transport.c | told | a packet that had no more room | parse failures by reason |
| src/server/server_admin.c | told | each order: its word, whether it was done, its arguments hashed (never a password) | the announced shutdown's countdown |
| src/server/server_captains.c | told | the captains' program started, ended, started again | |
| src/server/server_dispatch.c | told | every game message handled and its time, hits, damage, kills, score, phasers, tractor, collisions, rounds, repairs | wrecks, object numbers, cloak orders, system switches, chat, friendly fire, firing orders |
| src/server/server_dock.c | todo | | a ship repaired at the dock, or refused (its repair events are told by server_dispatch) |
| src/server/server_door.c | told | refusal of a caller asked their name | other refusals, goodbyes, waiting |
| src/server/server_gunnery.c | told | whom the server's own ships take on and let go; their shots are told as everybody's are |  |
| src/server/server_handshake.c | told | connect, leave, refusal, checksum | each checksum round's result, settings, late join state |
| src/server/server_console.c | told | each line typed, and whether it was done | lines dropped by a full queue |
| src/server/server_lab.c | told | the lab's orders, and whether each was done |  |
| src/server/server_mode.c | none | what the mission is; the round's own events name it | |
| src/server/server_random.c | none | random bytes for secrets, which are never told | |
| src/server/server_rebind.c | told | a port asked about, refused, a seat moved to it and back | each answer counted |
| src/server/shot_record.c | none | what a game has counted, kept by a hash of the address, which is never told; its folder's troubles go to the log | |
| src/server/server_rcon.c | told | each order from afar, each refusal and its wait | connections that never say anything |
| src/server/server_rotation.c | told | each map taken into play, and those left out | the draw and what was queued |
| src/server/server_scripts.c | told | which scripts were checked | |
| src/server/server_script_game.c | told | each call of one, and what it changed on a ship | |
| src/server/server_script_mission.c | told | each call of a mission's script | which ships it called for |
| src/server/server_script_later.c | none | what a hit's script has put off; server_script_game.c calls it and tells each call | |
| src/server/server_script_math.c | none | a script's points and matrices | |
| src/server/server_script_events.c | none | who hears of what in a mission's script | |
| src/server/server_script_parts.c | none | the ships' systems as a script asks about them | |
| src/server/server_script_helm.c | none | how a mission's script flies its ships | |
| src/server/server_script_native.c | none | whom such a ship attacks and how it keeps clear | |
| src/server/server_script_guns.c | none | when the weapons of such a ship fire; each shot is told as a player's is | |
| src/server/server_script_orders.c | none | the orders a mission's script gives them | |
| src/server/server_script_story.c | none | a story mission's sequences, what the players are told, the lead captain | |
| src/server/server_script_ship.c | none | the ships and groups a mission's script asks about | |
| src/server/script/orders.c | none | whose turn it is among a computer ship's orders; who calls it tells | |
| src/server/script/pyeval.c | none | runs a script; who calls it tells | |
| src/server/script/pylib.c | none | runs a script; who calls it tells | |
| src/server/script/pyobj.c | none | runs a script; who calls it tells | |
| src/server/script/pyread.c | none | runs a script; who calls it tells | |
| src/server/script/pyvm.c | none | runs a script; who calls it tells | |
| src/server/script/script_files.c | none | says which files may run; who calls it tells | |
| src/server/script/sha256.c | none | a hash | |
| src/server/server_send.c | told | queued, sent, resent, given up, dropped | |
| src/server/server_ships.c | told | made, destroyed, taken away, built twice by a game | their repairs and fire |
| src/server/server_state.c | none | holds the values; who changes them tells | |
| src/server/server_stats.c | told | the session's summary |  |
| src/server/server_tel.c | told | packets, acks, ticks, ships and every system, the process | |
| src/server/server_track.c | none | writes the track file from what ship.state tells | |
| src/server/server_updates.c | told | every update a viewer is sent, about which ship; a ship passing out of a viewer's place | the ships not yet due |
| src/shared/checksum/file_hash.c | none | pure arithmetic; the join tells the result | |
| src/shared/checksum/hash_tables.c | none | constants | |
| src/shared/checksum/manifest.c | told | which manifest, and whether it was read | which file of a player failed |
| src/shared/checksum/string_hash.c | none | pure arithmetic | |
| src/shared/game/collision.c | todo | | contacts found and passed over |
| src/shared/game/combat.c | told | cloak states, shield absorption | charges, cooldowns, systems reached by a hit |
| src/shared/game/hull.c | todo | | where a shot met the hull, or missed it |
| src/shared/game/hull_model.c | none | geometry; its caller tells the hit | |
| src/shared/game/movement.c | todo | | the follow copy's turns |
| src/shared/game/helm.c | todo | | a computer ship's turns and speed; nothing calls it yet |
| src/shared/game/script_order.c | none | the order the scores are sent in; the messages are told where they are sent | |
| src/shared/game/ship_data.c | todo | | each class loaded, with its full health values |
| src/shared/game/ship_power.c | todo | | each entry's draw and efficiency (engineering's change first) |
| src/shared/game/ship_state.c | todo | | spawn, dying steps |
| src/shared/game/torpedo_tracker.c | told | each shot's launch, path and end | |
| src/shared/game/track.c | none | writes the track file | |
| src/shared/log/flood.c | none | which log lines are left out when `--log-flood-cap` is on | |
| src/shared/net/token_bucket.c | none | a plain token bucket the fire-relay limiter holds per player; tells nothing itself | |
| src/shared/log/writer.c | none | writes on a thread of its own what the log, the track and the recording hand it; what it drops is told by the log | |
| src/shared/game/tractor.c | todo | | what the beam did to speed, shields and power |
| src/shared/game/viewer_update.c | todo | | what was chosen to send and what was held back |
| src/shared/game/world.c | todo | | planets and nebulae acting on ships |
| src/shared/json/json_parse.c | none | parsing; its callers tell of failures | |
| src/shared/text/nearest.c | none | pure arithmetic on a mistyped option | |
| src/shared/protocol/buffer.c | todo | | reads past the end |
| src/shared/protocol/cipher.c | none | pure arithmetic | |
| src/shared/protocol/client_fix.c | none | | our own script for stock clients, as text; the server tells when it is offered |
| src/shared/protocol/client_transport.c | todo | | the test clients' side |
| src/shared/protocol/game_builders.c | none | the message built is told when queued | |
| src/shared/protocol/game_events.c | todo | | messages that do not parse |
| src/shared/protocol/handshake.c | todo | | messages that do not parse |
| src/shared/protocol/opcodes.c | none | names | |
| src/shared/telemetry/telemetry.c | told | what it lost and how much it told | |
| src/shared/telemetry/zstd/zstdenc.c | none | | the sender's compressor, unchanged from zstd |
| src/shared/telemetry/wire.c | told | one transport message | |

## Outside the program

| Side | State |
|---|---|
| Stock server and stock clients: their sockets (openbc-clock.dll), ship states (pilot, watcher) | todo |
| Old recordings (packets, watcher, server.log) loaded as events | todo |
| Farm: jobs, flights, halts, machine load | todo |
| Judge verdicts, builds and test runs | todo |
| Scripted flights' runners: start the telemetry, one run id for all sides | todo |
| One timeline per flight across machines, with the clocks' error stated | todo |
