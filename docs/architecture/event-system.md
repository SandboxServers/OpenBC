# Event System

The server fires `player_connected`, `ship_killed` and typed protocol events. Other event families
below describe planned extractions. The server still owns gameplay rules.

## Event Handler Signature

```c
typedef void (*obc_event_handler_fn)(const obc_engine_api_t *api, obc_event_ctx_t *ctx);
```

Every handler receives:
- `api` -- The engine API table (same one passed during module load)
- `ctx` -- Event context with event-specific data

## Event Context

```c
typedef struct obc_event_ctx {
    const char *event_name;     // Event identifier (e.g. "ship_killed")
    int         sender_slot;    // Player slot that triggered this event (-1 if engine)
    const void *event_data;     // Typed event data (cast based on event_name)
    bool        cancelled;      // Set to true to cancel further processing
    bool        suppress_relay; // Set to true to prevent network relay
    // Loader and relay fields omitted. See include/openbc/event_bus.h.
} obc_event_ctx_t;
```

Handlers can:
- **Read** the event data to react (always safe)
- **Set `cancelled`** to prevent lower-priority handlers from running
- **Set `suppress_relay`** to prevent the event from being relayed to clients
- **Modify game state** through the engine API (e.g., apply damage, update scores)

## Subscribing to Events

During `obc_module_load`:

```c
api->event_subscribe("ship_killed", on_ship_killed, 50);
api->event_subscribe("game_tick_1s", check_frag_limit, 100);
```

Parameters:
- Event name (string)
- Handler function pointer
- Priority (lower = runs first; 0-255)

Multiple handlers can subscribe to the same event. They execute in priority order. If any handler sets `cancelled = true`, remaining handlers are skipped.

## Unsubscribing

```c
api->event_unsubscribe("ship_killed", on_ship_killed);
```

Typically called during module shutdown, but can be used at any time.

## Firing Events

Modules can fire custom events:

```c
my_custom_data_t data = { .bonus = 500 };
api->event_fire("my_mod_bonus", -1, &data);
```

Parameters: event name, sender slot (-1 for engine/module-initiated), event data pointer.

## Stock Event Catalog

### Protocol Events (fired by the protocol module)

The server decodes admitted game messages with the linked decoder or a DLL named
`protocol`. The bus receives a borrowed `const obc_packet_t *` from
`include/openbc/protocol_module.h`. The packet and wire slices expire after the
synchronous call. Chat identity is corrected first. The decoded data describes
input, and gameplay authorization still runs in the server. A cancelled event
skips stock handling. Suppression skips direct relay. Chat delivery runs after
all filters, including priority 255.

Handshake and NetFile traffic stay outside this path. Server-only settings, score updates, end-game messages and set changes can be decoded
without firing client events. Decoder support does not authorize client traffic. In particular, stock admission rejects 0x0B, 0x0C
and 0x29 before dispatch. The server never forwards client-generated damage
through a module. The decoder source lists the event name for each supported
opcode, including score and round messages. The table below is a selection.

| Event | Data Type | Fired When |
|-------|-----------|------------|
| `obj_create` | Object create data | Client creates a ship (opcode 0x03) |
| `state_update` | Position/health data | Client sends state update (opcode 0x1C) |
| `start_firing` | Weapon fire data | Client starts firing (opcode 0x07) |
| `stop_firing` | Weapon stop data | Client stops firing (opcode 0x08) |
| `torpedo_fire` | Torpedo launch data | Torpedo fired (opcode 0x19) |
| `pulse_fire` | Pulse launch data | Pulse weapon fired (opcode 0x1A) |
| `collision_effect` | Collision data | Collision event (opcode 0x15) |
| `explosion` | Explosion data | Decoder only (opcode 0x29) |
| `python_event` | Event type + payload | Scripted event (opcode 0x06/0x0D) |
| `start_cloak` | Player slot | Cloak engaged (opcode 0x0E) |
| `stop_cloak` | Player slot | Cloak disengaged (opcode 0x0F) |
| `start_warp` | Player slot | Warp engaged (opcode 0x10) |
| `self_destruct_request` | Player slot | Client requests self-destruct (opcode 0x13) |
| `destroy_object` | Object ID | Object destruction (opcode 0x14) |
| `subsys_status` | Subsystem toggle data | Subsystem toggled (opcode 0x0A) |
| `repair_request` | Repair assignment data | Decoder only (opcode 0x0B) |
| `set_phaser_level` | Phaser config data | Phaser power changed (opcode 0x12) |
| `torp_type_change` | Torpedo type data | Torpedo type switched (opcode 0x1B) |
| `chat` | Message text + sender | Chat message (opcode 0x2C) |
| `team_chat` | Message text + sender + team | Team chat (opcode 0x2D) |
| `enter_set` | Set data | Decoder only (opcode 0x1F) |
| `request_obj` | Object ID | Client requests object data (opcode 0x1E) |

### Lobby Events (fired by the lobby module)

| Event | Data Type | Fired When |
|-------|-----------|------------|
| `player_connected` | Peer info | New peer connects (transport level) |
| `checksums_complete` | Player slot | Player passes checksum validation |
| `new_player_in_game` | Player slot + ship | Player enters the game world |
| `player_disconnected` | Player slot + reason | Player disconnects or times out |
| `settings_sent` | Player slot | Settings packet delivered to new player |

### Game Logic Events (fired by combat, power, repair modules)

| Event | Data Type | Fired When |
|-------|-----------|------------|
| `ship_damaged` | Damage info | Ship takes damage (any source) |
| `ship_killed` | `obc_ship_killed_t` | The server or mission counts a loss |
| `ship_respawned` | Player slot | Ship respawns after death |
| `subsystem_damaged` | Subsystem damage info | Individual subsystem takes damage |
| `subsystem_destroyed` | Subsystem destroy info | Subsystem HP reaches zero |
| `subsystem_repaired` | Subsystem repair info | Subsystem repair tick |
| `score_changed` | Score delta info | Player score modified |
| `game_ended` | End reason (frag/time/manual) | Game end condition met |
| `game_restarted` | None | Game restart triggered |

### Engine Tick Events

| Event | Interval | Purpose |
|-------|----------|---------|
| `game_tick` | Every frame (~30Hz) | Main simulation tick |
| `game_tick_sim` | 10Hz | Physics/power simulation tick |
| `game_tick_1s` | 1Hz | Periodic checks (frag limit, time limit) |
| `game_tick_5s` | 5s | Slow periodic tasks (GameSpy heartbeat) |

### Lifecycle Events

| Event | Fired When |
|-------|------------|
| `server_start` | Server initialization complete, before accepting connections |
| `server_shutdown` | Server shutting down |
| `gamespy_query` | GameSpy query received |

## Priority Ordering

Standard priority ranges:

| Range | Purpose |
|-------|---------|
| 0-24 | Engine internals (rarely used by modules) |
| 25-49 | Pre-processing (validation, anti-cheat) |
| **50** | Default priority (stock module handlers) |
| 51-99 | Post-processing (logging, telemetry) |
| 100-149 | Mod overrides (run after stock logic) |
| 150-199 | Mod additions (bonus scoring, custom effects) |
| 200-255 | Final observers (analytics, replay recording) |

The chat module defers delivery until after all subscribers. Other gameplay still
runs in the host. A `ship_killed` handler observes an authoritative loss after
scoring. Cancelling the notification skips later observers only. The event carries
victim and killer slots, player numbers and a borrowed reason string. A departed
killer has slot -1 and keeps the player number. A loss without a killer has ID 0.

## Example loss observer

```c
static void on_loss(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    const obc_ship_killed_t *loss = ctx->event_data;
    api->log_info("Lost ship in slot %d (%s)", loss->victim_slot, loss->reason);
}
```

## See Also

- [Plugin System](plugin-system.md) -- Module lifecycle, DLL interface
- [Module API Reference](module-api-reference.md) -- Complete engine API
- [TOML Reference](../modding/toml-reference.md) -- Event binding in TOML
