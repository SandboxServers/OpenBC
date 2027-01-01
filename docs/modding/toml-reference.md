# TOML Configuration Reference

> The server loads native and Lua modules, mode files and mode or mission handler bindings.
> Scoring remains in the server. The stock module examples below describe future extractions
> except for chat and protocol. Mission settings beyond handlers are planned for #138.

Complete reference for all TOML configuration files used by OpenBC.

## Server Configuration: `server.toml`

The main server configuration file. The command line wins over it. A section or key
that is no setting is warned about, with the file and line, and passed over.

A number out of the range given below, something else where a number belongs, or a
file that cannot be parsed stops the server: it says the file, the key and what is
allowed. The command line's numbers are held to the same ranges. **A file that used to
work may now be refused:** such values were once skipped or pulled into range.
`port` is 1-65535, `system` 1-99, `difficulty` 0-2, `respawn_time` 0-3600 and
`heartbeat_interval` 10-3600. `0` does not mean "no limit": use `-1`.

```toml
[server]
port = 22101                # UDP listen port
max_players = 9             # Seats, one of them the server's own (1-17). Past 9 is more than the original's menu offers
captains = 0                # Computer captains beside the players; together at most 16
captain_ships = ["Galaxy", "Warbird"]  # The only ships they fly; without it, all that fly and shoot
name = "OpenBC Server"      # Server name shown in browser
password = ""               # Ask players for this password ("" = none)
log_level = "info"          # quiet|error|warn|info|debug|trace
log_file = ""               # Log file, appended to (empty = a new one named after the time)

[game]
map = "Multiplayer.Episode.Mission1.Mission1"   # Map mission string
system = 1                  # Map number: 1-9 are the stock systems, up to 99 with a mod's data
maps = [1, 4, 9]                 # a new map each round; leave it out for always the same
map_order = "listed"             # or "shuffled"
all_maps = false            # See --all-maps; not together with maps
all_systems = false         # See --all-systems; needs torpedo_fix
stations = false            # See --stations; needs all_systems
time_limit = -1             # Minutes, 1-254 (-1 = none)
restart_after = 30          # Seconds from a round to the next, 0-86400 (0 = never)
frag_limit = -1             # Points that end the round, in ten thousands, 1-254 (-1 = none)
collision_damage = true     # Enable collision damage
clear_wrecks = true         # See --keep-wrecks
mend_first_switch = false   # See --mend-first-switch
fresh_music = true          # See --no-fresh-music
torpedo_fix = false         # See --torpedo-fix
shot_record = ""            # See --shot-record
shot_record_key_file = ""   # See --shot-record-key-file
clock_fix = false           # See --clock-fix
friendly_fire = false       # No effect: teammates can always be hurt, as in the original
# What hurting teammates costs:
#   "permissive" = no tracking, no warnings (default)
#   "warning"    = track + warn at threshold, never end game (stock default)
#   "strict"     = track + warn + end game once tolerance is exceeded
friendly_fire_mode = "permissive"
friendly_fire_tolerance = 1000.0       # FF damage that ends game (strict mode)
friendly_fire_warning_points = 100.0   # FF damage that fires a one-shot warning
difficulty = 1              # 0=Easy, 1=Normal, 2=Hard
respawn_time = 10           # Seconds before respawn
mode_file = ""              # Optional game mode TOML file
mission_file = ""           # Optional additional handler bindings
team1_ships = ["Galaxy"]    # Ships nobody flies on each side, in a mission that has them
team2_ships = ["Warbird"]

[data]
registry = "data/vanilla-1.1/"    # Base ship data directory
manifest = "manifests/vanilla-1.1.json"   # Checksum manifest
scripts = ""                # Folder of a modded game: what its weapons' own scripts do
                            # to a ship when they hit counts. Only known content
                            # in its known place is run; else the server does not start
allow_unknown_scripts = false   # true: also take scripts that are not on the list of
                            # known ones, manifests/known-scripts.txt, or lie elsewhere
mod_packs = []              # Additional data pack directories

[gamespy]
enabled = true              # false: as --no-master --no-lan; --master, --lan-port switch theirs back on
lan_discovery = true        # false: as --no-lan; --lan-port switches it back on
public = true               # false: as --no-master (the home network still finds it); --master overrules
master = []                 # Master server addresses (host:port)

[rcon]                           # remote administration; off without a port and a secret
port = 22200
secret_file = "rcon.secret"
bind = "127.0.0.1"
allow_public = false

[master]
heartbeat_interval = 60     # Not used: masters get the original timing (5 minutes)

# Module definitions (see Module Config section below)
```

## Module Configuration

Modules are defined as `[[modules]]` array entries in `server.toml`:

### C DLL Module

```toml
[[modules]]
name = "combat"                 # Module name (unique identifier)
dll = "modules/combat.dll"      # Path to DLL (relative to server dir)
[modules.config]                # Module-specific config (read via config_* API)
collision_damage = true
friendly_fire = false
collision_cooldown = 0.5
```

### Lua Script Module

```toml
[[modules]]
name = "bonus_scoring"
lua = "mods/my-mod/scoring.lua"   # Lua scripts use "lua" key instead of "dll"
[modules.config]
bonus_points = 500
```

### Required Fields

| Field | Type | Required | Description |
|-------|------|----------|-------------|
| `name` | string | Yes | Unique module identifier |
| `dll` | string | One of dll/lua | Path to C DLL |
| `lua` | string | One of dll/lua | Path to Lua script |

### Optional Fields

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `[modules.config]` | table | empty | Key-value config passed to the module |

## Game Mode Definitions

Select a file with `game.mode_file`. An explicit `-m` wins. With vanilla data the three
standard deathmatch missions load their corresponding files when present. A custom data
registry keeps its JSON definitions unless an explicit mode file is selected. Mission5
continues to use the existing registry. Paths are relative to the working directory.

Explicit server and CLI limits override mode defaults, including an explicit `-1` for
unlimited play. Positive limits must fit the range 1–254. A mode can override
`collision_damage` and `friendly_fire` before CLI switches take precedence. The latter
has no gameplay effect. The stock files use empty handler lists because scoring is still
built in. The example below assumes a separate scoring module has been loaded.

### File Location

```
modes/deathmatch.toml
modes/team-deathmatch.toml
modes/faction-deathmatch.toml
mods/my-mod/modes/instagib.toml
```

### Format

```toml
[mode]
name = "Deathmatch"                 # Display name
description = "Free-for-all combat" # Description
teams = false                       # Enable team system
team_count = 0                      # Number of teams (0 = FFA)
default_frag_limit = 10             # Default frag limit
default_time_limit = 15             # Default time limit (minutes)
respawn_time = 10                   # Default respawn time (seconds)

# Override server config values for this mode
[mode.overrides]
collision_damage = true
friendly_fire = false

# Event handler bindings for this mode
[[handlers]]
event = "ship_killed"               # Event name
module = "scoring"                  # Which module handles it
handler = "on_ffa_kill"             # Handler function name
priority = 50                       # Execution priority

[[handlers]]
event = "game_tick_1s"
module = "scoring"
handler = "check_frag_limit"
priority = 100
```

### Mode Fields

| Field | Type | Required | Description |
|-------|------|----------|-------------|
| `name` | string | Yes | Display name |
| `description` | string | No | Mode description |
| `script` | string | No | Mission script name up to 63 bytes. Uses the configured map if omitted. |
| `short_name` | string | No | Server list abbreviation |
| `side0_faction` | string | No | Team zero faction for computer captains |
| `starbase` | int | No | Registry species defended by the first team |
| `spectators`, `by_script` | bool | No | Spectator byte and mod script rules, as in JSON modes |
| `teams` | bool | No | Enable teams (default: false) |
| `team_count` | int | No | Number of teams (0 = FFA) |
| `default_frag_limit` | int | No | Default frag limit |
| `default_time_limit` | int | No | Default time limit (minutes) |
| `respawn_time` | int | No | Reserved. No gameplay effect yet. |

### Handler Binding Fields

| Field | Type | Required | Description |
|-------|------|----------|-------------|
| `event` | string | Yes | Event name to handle |
| `module` | string | Yes | Module name |
| `handler` | string | Yes | Handler function name within the module |
| `priority` | int | No | Priority (default: 50; lower = runs first) |
| `optional` | bool | No | Skip an absent module. A missing function in a loaded module remains an error. |

## Mission Definitions

Only the `[[handlers]]` entries in `game.mission_file` are active. Other mission fields below describe the planned format.

### File Location

```
missions/asteroid-field.toml
missions/deep-space.toml
mods/my-mod/missions/arena.toml
```

### Format

```toml
[mission]
name = "Asteroid Field FFA"         # Mission display name
mode = "deathmatch"                 # Game mode to use
system = 1                          # Star system index
map = "Multiplayer.Episode.Mission1.Mission1"   # Optional map override

# Override mode defaults for this mission
[mission.overrides]
frag_limit = 15
time_limit_minutes = 10
collision_damage = true
respawn_time = 5

# Mission-specific event handlers (in addition to mode handlers)
[[handlers]]
event = "server_start"
module = "my_mission"
handler = "setup_asteroids"
priority = 50
```

### Mission Fields

| Field | Type | Required | Description |
|-------|------|----------|-------------|
| `name` | string | Yes | Mission display name |
| `mode` | string | Yes | Game mode filename (without .toml) |
| `system` | int | No | Star system index (1-99; the stock game has 1-9) |
| `map` | string | No | Override map string |

## Mod Manifest

Every mod has a `manifest.toml` in its root directory.

### Format

```toml
[mod]
name = "Instagib Mode"             # Mod display name
version = "1.0.0"                  # Semantic version
author = "ModderName"              # Author name
description = "One-hit kill combat mode"
url = ""                           # Optional homepage URL
compatible_api = 1                 # Minimum API version required

# Optional: additional data packs this mod provides
[mod.data]
packs = ["data/"]                  # Relative paths within the mod

# Optional: hash manifest for this mod's assets
[mod.manifest]
file = "manifests/mod-manifest.json"
```

### Manifest Fields

| Field | Type | Required | Description |
|-------|------|----------|-------------|
| `name` | string | Yes | Mod display name |
| `version` | string | Yes | Version string |
| `author` | string | No | Author name |
| `description` | string | No | Description |
| `compatible_api` | int | Yes | Minimum engine API version |

## Event Handler TOML Binding

Both game modes and missions can bind event handlers in TOML:

```toml
[[handlers]]
event = "ship_killed"       # Event name (from event catalog)
module = "scoring"           # Module that owns the handler
handler = "on_ffa_kill"      # Function name in the module
priority = 50                # Execution priority (0-255)
```

The loader registers up to 64 bindings per file in mode then mission order. Equal priorities
preserve that order. Duplicate event, module and handler triples are errors. Native modules
export `OBC_MODULE_EXPORT obc_event_handler_fn obc_find_handler(const char *name)`.
Return a typed callback for known names and NULL for everything else. Lua modules define
a global function with the configured name. See the [Lua guide](lua-scripting-guide.md).

A local macOS build can load both DLLs using the following settings. Use `.so` on Linux,
`.dll` on Windows and omit `build/` in a release archive.

```toml
[[modules]]
name = "protocol"
dll = "build/modules/protocol.dylib"

[[modules]]
name = "chat"
dll = "build/modules/chat.dylib"
[modules.config]
team_chat_enabled = true
max_message_length = 256
```

The chat module limits text in bytes and sends team messages only to ships on the
sender’s assigned team, even when the sender has no ship. In a team game a sender
without a team cannot send team messages through this module. Without the chat
module the server keeps its [stock relay rules](../protocol/rounds.md).

## Stock Module Configuration

### Combat Module

```toml
[[modules]]
name = "combat"
dll = "modules/combat.dll"
[modules.config]
collision_damage = true      # Enable collision damage
friendly_fire = false        # Enable team damage
collision_cooldown = 0.5     # Seconds between collision events for same pair
shield_absorption = true     # Shields absorb directional damage
```

### Scoring Module

```toml
[[modules]]
name = "scoring"
dll = "modules/scoring.dll"
[modules.config]
kill_points = 100            # Points per kill
death_penalty = 0            # Points deducted on death
team_kill_penalty = -50      # Points for team kills
```

### Power Module

```toml
[[modules]]
name = "power"
dll = "modules/power.dll"
[modules.config]
simulation_rate = 10         # Hz (ticks per second)
battery_recharge = true      # Enable battery recharge
```

### Repair Module

```toml
[[modules]]
name = "repair"
dll = "modules/repair.dll"
[modules.config]
auto_queue = true            # Auto-queue damaged subsystems
repair_rate_base = 1.0       # Base repair rate multiplier
```

### Chat Module

```toml
[[modules]]
name = "chat"
dll = "modules/chat.dll"
[modules.config]
team_chat_enabled = true     # Allow team chat
max_message_length = 256     # Max chat message length
```

## See Also

- [Getting Started](getting-started.md) -- Modding overview
- [Data Format Guide](../architecture/data-format-guide.md) -- JSON vs TOML decision guide
- [Event System](../architecture/event-system.md) -- Event names and priorities
