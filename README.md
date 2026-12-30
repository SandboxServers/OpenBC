# OpenBC -- Open Bridge Commander

An open-source reimplementation of Star Trek: Bridge Commander (2002).

Phase 1 server complete. Stock BC 1.1 clients connect and play.

## What Is OpenBC?

OpenBC is a from-scratch reimplementation of Star Trek: Bridge Commander in portable C. The goal is a fully playable game -- server, client, and mod support -- written from scratch. No original source code is used.

This is not a wrapper, proxy, or compatibility layer around the original engine. OpenBC is a new implementation that speaks the same wire protocol. Stock BC 1.1 clients connect to an OpenBC server today, with no modifications needed. The future game client will load textures, sounds, and models from a legitimate BC install but run on a modern engine.

The original Bridge Commander embedded Python 1.5.2 with over 5,700 SWIG-generated API functions that controlled everything from menus to physics. OpenBC takes a different approach: all game functionality is reimplemented natively in C. There is no Python runtime and no script compatibility layer. Ship stats, weapons, maps, and game rules live in JSON data files, moddable by default. Menus, UI, and game logic are reimplemented from scratch to match the original experience.

Zero copyrighted content is shipped. The game client will require a legitimate BC 1.1 installation for textures, sounds, and models. The dedicated server needs no game files at all -- it validates clients using precomputed hash manifests.

## Project Status

| Phase | Description | Status |
|-------|-------------|--------|
| **1. Dedicated Server** | | |
| A. Hash Manifest | Hash algorithms, manifest generator | Complete |
| B. Protocol Library | Wire cipher, codec, compressed types | Complete |
| C. Lobby Server | UDP transport, handshake, checksum, chat, GameSpy | Complete |
| D. Relay Server | Game events, combat relay, object lifecycle | Complete |
| E. Simulation Server | Ship data registry, movement, combat simulation | Complete |
| **2. Plugin Architecture + Game Client** | | |
| A. Plugin System | Event bus, module loader, engine API, TOML config | Planning |
| B. Module Extraction | Extract 9 stock modules as DLLs | Planning |
| C. Lua Runtime | Embedded Lua 5.4, sandbox, mod scripting | Planning |
| D. Game Client | Rendering, audio, UI, input (Quick Battle) | Planning |

### Validated in stock BC 1.1 client sessions

Validation in progress -- features get promoted here as they're confirmed working in real multiplayer sessions.

### Implemented and tested in server harness

All of these features work in our test harness and generate correct wire-format packets. End-to-end validation with stock clients is ongoing.

- Full handshake: GameSpy discovery, 4-round checksum validation, settings delivery
- Ship creation, weapons fire, damage, repairs, cloaking, warp -- all relayed
- Server-authoritative damage: collision, beam, torpedo, and explosion pipelines
- Collision damage with dual scaling paths, dead zone, ownership validation, and deduplication
- Power system: reactor/battery/conduit simulation, 10Hz subsystem health broadcast, sign-bit encoding
- PythonEvent generation: subsystem damage/repair events, ship explosion events, score tracking
- Respawn system with configurable timer and frag/time limit win conditions
- Self-destruct system with countdown, abort, and explosion damage
- Ship death lifecycle: destruction sequence, delete-player animation, respawn coordination
- Chat (global and team), lobby and in-game
- GameSpy LAN browser and internet master server registration
- Reliable delivery with retransmit, sequencing, and fragment reassembly
- Dynamic AI battles with seeded RNG
- Manifest auto-detection, session summary at shutdown, graceful shutdown handling
- Subsystem integrity validation and anticheat checks
- Player slot identity tracking and security validation
- Restart authorization flow

### Project facts

- Ship data registry: 16 ships, 15 projectile types loaded from JSON
- Cross-platform: builds natively on Linux and macOS, cross-compiles to Win32 via MinGW
- 19 test suites, 290 tests, 1,369 assertions

## Quick Start

**Linux / macOS (native):**

```
make all     # builds openbc-hash and openbc-server
make test    # runs all 19 test suites
./build/openbc-server [options]
```

**Windows (cross-compile from WSL2 or Linux):**

```
make all PLATFORM=Windows   # builds openbc-hash.exe and openbc-server.exe
make test PLATFORM=Windows  # runs all 19 test suites (WSL2 runs .exe natively)
```

Prerequisites: a C11 compiler (`cc` on Linux/macOS, `i686-w64-mingw32-gcc` for Windows cross-compile), and Make.

Run the server:

```
./build/openbc-server [options]

Options:
  -p <port>          Listen port (default: 22101)
  --bind <address>   Listen on this address of the PC only (default: all of them)
  -n <name>          Server name (default: "OpenBC Server")
  -m <mode>          Game mode
  --password <text>  Ask players for this password (default: none)
  --banlist <path>   Who may not join (default: banlist.txt), see below
  --console          Take commands typed into the server: players, kick NAME
  --system <n>       Star system index 1-9, or as a mod counts them (default: 1)
  --max <n>          Seats, one of them the server's own (default: 9)
  --captains <n>     Computer captains the server runs itself (default: 0), beside
                     the players: they take no player's seat, the server list counts
                     players only, and together they are at most 16
  --time-limit <n>   Time limit in minutes
  --restart-after <sec>  Time from a round to the next (default: 30, 0 = never)
  --frag-limit <n>   Points that end the round, in ten thousands (as stock)
  --kill-limit       Count kills for --frag-limit instead
  --collision        Enable collision damage (default)
  --no-collision     Disable collision damage
  --no-fresh-music   Do not have stock clients start their combat music afresh at each new
                     ship. As the original, and players freeze in a busy game
  --keep-wrecks      Never remove a wreck early or delay a newcomer, as the original
  --friendly-fire    No effect: in the original teammates can always be hurt
  --no-friendly-fire No effect
  --named-shots-after <n>  See below (default: never)
  --no-checksum      Take clients whatever their files
  --manifest <path>  Hash manifest JSON (e.g. manifests/vanilla-1.1.json)
  --master <h:p>     Master server address (repeatable; replaces defaults)
  --no-master        Disable all master server heartbeating
  --no-lan           Leave the LAN query port 6500 alone (the game port still answers)
  --log-level <lvl>  quiet|error|warn|info|debug|trace (default: info)
  --log-file <path>  Also write log to file
  -q / -v / -vv      Shorthand for quiet / debug / trace
```

A stock client crashes after it has been in some 5,200 torpedo and pulse shots without being restarted: each one uses up a little of a count the game never refills. With `--named-shots-after <n>`, other ships' torpedoes and bolts are sent in a form that uses up nothing and makes no launch sound. Flight and damage are the same. From the start this is done where the game is silent anyway (torpedoes not fired as a group) and for all but one bolt of each salvo, so a salvo of pulse cannons is heard as one, quieter. After the game has had `n` shots of the usual kind (`0`: at once), only those aimed at the player or fired from within 60 units are still heard. These and the player's own shots still count, so this puts the crash off and does not rule it out: in test games with 16 players, a Bird of Prey that fired all the time lasted about 75 minutes instead of 30. The server counts from a player's first join, by address, and does not know what a game used up at another address or before the server was started.

The ban list holds an address or a host name to a line, a 255 standing for any value of its part (`203.0.113.255`). Lines starting with `#` are comments. Addresses are read at every connect, so they can be changed while the server runs; host names are looked up at the start and after the list has changed while nobody is in, since a slow lookup would stop the game for everyone. The original bans by the address a client states of itself, which behind a router is its address on its own network; OpenBC bans by that one and by the address its packets come from, so a player behind a router can be banned by either. A ban list that cannot be read, or has been deleted, stays as it last was (the original then bans nobody); empty the file to let everybody in.

Connect a stock BC 1.1 client by pointing it to the server IP via the LAN browser, or register with a master server using the `--master` flag (repeatable to specify multiple masters; `--no-master` disables heartbeating entirely).

## Architecture

```
┌──────────────────────────────────────────────────────────┐
│                    OpenBC Server                         │
│                                                          │
│  ┌─────────┐  ┌──────────┐  ┌─────────┐  ┌───────────┐  │
│  │ Network  │  │ Checksum │  │  Game   │  │   Mod     │  │
│  │  Layer   │──│ Validator│──│  State  │──│  Loader   │  │
│  │ (UDP)    │  │(Manifest)│  │ Engine  │  │           │  │
│  └────┬─────┘  └──────────┘  └────┬────┘  └─────┬─────┘  │
│       │                          │              │         │
│  ┌────┴─────┐  ┌──────────┐  ┌───┴────┐  ┌─────┴─────┐  │
│  │ Protocol │  │  Opcode  │  │Physics │  │   Data    │  │
│  │  Codec   │  │ Handlers │  │  Sim   │  │ Registry  │  │
│  │(wire fmt)│  │(28 actv) │  │        │  │(ships,etc)│  │
│  └──────────┘  └──────────┘  └────────┘  └───────────┘  │
└──────────────────────────────────────────────────────────┘
        ▲                                        ▲
        │ UDP packets                            │ JSON
        ▼                                        │
  ┌───────────┐                          ┌───────────────┐
  │ Stock BC  │                          │  Mod Packs    │
  │  Client   │                          │ (data + hash  │
  │  (1.1)    │                          │  manifests)   │
  └───────────┘                          └───────────────┘
```

UDP packets arrive, get deciphered (AlbyRules stream cipher), decoded (TGBufferStream wire format), and dispatched to the appropriate opcode handler. Game state is relayed to all connected peers. Hash manifests validate client file integrity without the server needing any game files.

```
src/
  checksum/    Hash algorithms, manifest validation
  game/        Ship data registry, ship state, movement, combat simulation
  json/        Lightweight JSON parser
  network/     UDP transport, peer management, reliability, GameSpy
  protocol/    Wire codec, opcodes, handshake, game events
  server/      Entry point, configuration, logging
tests/         19 test suites (unit + integration)
tools/         CLI tools (hash manifest generator, data scraper, diagnostics)
data/          Ship and projectile data (vanilla-1.1/)
manifests/     Precomputed hash manifests (vanilla-1.1.json)
docs/          Design documents and protocol reference
```

## Design Principles

- **Protocol-first** -- Compatibility means speaking the wire protocol correctly. The stock client is the reference implementation; OpenBC matches its behavior exactly.
- **Zero original content** -- No copyrighted STBC material is shipped. The server validates clients using precomputed hash manifests, never needing the game files themselves.
- **Data-driven** -- Ship stats, weapons, maps, and game rules live in JSON data files, not code. Change a ship's hull strength by editing a data file, not recompiling.
- **Mod-native** -- Every data layer is designed for extension. Mods are first-class data packs that overlay or replace base configuration.

## Tech Stack

**Server (current):**

| Component | Choice | Rationale |
|-----------|--------|-----------|
| Language | C11 | Performance, portability, no runtime dependencies |
| Build | Make | Simple, proven; native on Linux/macOS, cross-compiles to Win32 via MinGW |
| Networking | Raw UDP (Winsock / BSD sockets) | Wire-compatible with stock BC clients; builds natively on all platforms |
| Data | JSON (machine-generated) | Ship/projectile registry, hash manifests |
| Discovery | GameSpy protocol | LAN browser + 333networks-compatible master server |

**Client (planned):**

| Component | Choice | Rationale |
|-----------|--------|-----------|
| Windowing/Input | SDL3 | Cross-platform, zlib license |
| Rendering | bgfx | Multi-backend (D3D11, Vulkan, Metal, GL), BSD-2 |
| Math | cglm | MIT, C-native, SIMD |
| Audio | miniaudio | Single-file, public domain |
| Config | TOML (human-authored), JSON (machine data) | Clean data format split |
| Scene graph | Custom (simple tree, Eberly-style) | BC has no ECS needs |
| NIF parser | Custom (V3.1 only) | ~2-3K LOC minimal parser |
| UI | Custom LCARS (on bgfx) | Purpose-built Star Trek UI |
| Physics | Custom (~500 LOC) | BC has no gravity/terrain/ragdoll |
| Scripting (planned) | Lua 5.4 (sandboxed) | Modding tier between TOML config and C DLLs |
| Dev tools | Dear ImGui (cimgui) | Debug overlays, NIF inspector |

## Protocol Analysis

All critical protocol analysis is complete, verified against the stock dedicated server with 30,000+ captured packets:

- Wire protocol fully documented: AlbyRules stream cipher, TGBufferStream codec, three-tier reliability
- 28 game opcodes identified and documented
- Hash algorithms reimplemented: StringHash (4-lane Pearson) and FileHash (rotate-XOR)
- Full handshake sequence traced and reimplemented (GameSpy peek, checksum exchange, settings delivery)
- Damage pipeline documented: collision, weapon, and explosion paths through subsystem distribution
- All findings from packet captures, behavioral observation, and readable game scripts; no original source code was used

See the [verified protocol reference](docs/protocol/protocol-reference.md) for the complete wire format specification. The [STBC-Dedicated-Server](https://github.com/cadacious/STBC-Dedicated-Server) repository contains a functional DDraw proxy server used for protocol verification and packet capture.

## Game Data and Mods

The original Bridge Commander had a thriving mod community that pushed the game far beyond its original scope -- new ships, new UI panels, entirely new game modes. Those mods succeeded despite the engine, not because of it, fighting their way in through undocumented Python hooks and fragile monkey-patching. OpenBC is designed so that none of that is necessary. Every layer exposes clean extensibility points:

- **Data packs** -- Ship stats, weapons, projectiles, maps, and game rules are JSON. Add a ship by adding a file, not by hacking a script.
- **Custom opcodes** -- The network layer supports registering new message types. Mods that need custom client-server communication get a proper channel for it.
- **UI and menus** *(Phase 2)* -- The planned client UI will be built on a modular document system. Mods will be able to add new panels, replace existing screens, or reskin the entire interface.
- **Game logic hooks** *(Phase 2)* -- Planned extensibility points for game rules, damage formulas, victory conditions, and event handling.
- **Hash manifests** -- The manifest system validates any mod combination without the server needing the actual files. `openbc-hash` generates manifests from a BC install or mod pack directory.

The base game data -- 16 ships and 15 projectile types -- ships in `data/vanilla-1.1/`, extracted from BC's readable scripts by `tools/scrape_bc.py`. The goal is that any mod that existed for Bridge Commander can reimplement itself in OpenBC through supported extension points, without having to pick up a crowbar.

## Documentation

**Design & Architecture:**
- [Server Architecture RFC](docs/architecture/server-architecture.md) -- Standalone server design: network, checksum, game state, physics, data registry, mod system
- [Plugin System Architecture](docs/architecture/plugin-system.md) -- DLL module system, lifecycle, stock module split
- [Event System](docs/architecture/event-system.md) -- Event names, handler signatures, priority ordering, cancellation
- [Module API Reference](docs/architecture/module-api-reference.md) -- Complete engine API table for module development
- [Data Format Guide](docs/architecture/data-format-guide.md) -- JSON (machine data) vs TOML (human config) design split
- [Shared Code Architecture](docs/architecture/shared-code.md) -- src/shared/ structure, server/client code split
- [Engine Architecture](docs/architecture/engine-reference.md) -- Original BC engine architecture (behavioral reference)
- [Data Registry](docs/game-systems/data-registry/) -- Ship, map, rules, and manifest data schemas
- [Server Authority](docs/architecture/server-authority.md) -- Authority model: what the server computes vs. relays

**Protocol & Wire Format:**
- [Verified Protocol](docs/protocol/protocol-reference.md) -- Complete wire protocol: opcodes, packet formats, handshake, reliable delivery, compressed types
- [Transport Layer](docs/protocol/transport-layer.md) -- UDP transport: packet framing, message types, reliability, cipher integration
- [Transport Cipher](docs/protocol/transport-cipher.md) -- AlbyRules PRNG cipher: key schedule, cross-multiplication, plaintext feedback
- [GameSpy Protocol](docs/protocol/gamespy-protocol.md) -- LAN discovery, master server heartbeat, challenge-response
- [Join Flow](docs/network-flows/join-flow.md) -- Connection lifecycle: connect, checksums, lobby, gameplay
- [Checksum Handshake](docs/wire-formats/checksum-handshake-protocol/) -- Hash algorithms, 5-round checksum exchange
- [Disconnect Flow](docs/network-flows/disconnect-flow.md) -- Player disconnect detection and cleanup
- [Wire Format Audit](docs/network-flows/wire-format-audit/) -- Audit of wire format implementation vs spec
- Wire format specs: [ObjCreate](docs/wire-formats/objcreate-wire-format/), [StateUpdate](docs/wire-formats/stateupdate-wire-format/), [CollisionEffect](docs/wire-formats/collision-effect-wire-format.md), [Explosion](docs/wire-formats/explosion-wire-format.md), [DeletePlayerAnim](docs/wire-formats/delete-player-anim-wire-format.md), [DeletePlayerUI](docs/wire-formats/delete-player-ui-wire-format.md), [EventForward](docs/wire-formats/event-forward-wire-format.md), [SetPhaserLevel](docs/wire-formats/set-phaser-level-wire-format.md), [ScriptMessage](docs/wire-formats/script-message-wire-format/)
- [Per-Ship Subsystem Wire Format](docs/wire-formats/per-ship-subsystem-wire-format/) -- All 16 stock ships' subsystem serialization order
- [ObjCreate Unknown Species](docs/bugs/objcreate-unknown-species.md) -- Behavior when species index exceeds client ship table

**Game Systems:**
- [Combat System](docs/game-systems/combat-system.md) -- Damage pipeline, shields, cloaking, tractor beams, repair
- [Power & Reactor System](docs/game-systems/power-system/) -- Reactor, batteries, conduits, consumer draw, power wire format
- [Repair System](docs/game-systems/repair-system.md) -- Repair queue, priority toggle, PythonEvent wire format
- [Ship Subsystems](docs/game-systems/ship-subsystems/) -- Fixed subsystem index table, HP values, StateUpdate serialization
- [Collision Detection](docs/game-systems/collision-detection-system.md) -- Collision damage scaling, dual damage paths
- [Collision Shield Interaction](docs/game-systems/collision-shield-interaction.md) -- Shield absorption during collisions
- [Self-Destruct System](docs/game-systems/self-destruct-system.md) -- Countdown, abort, explosion damage, wire events
- [Ship Death Lifecycle](docs/game-systems/ship-death-lifecycle.md) -- Destruction sequence, delete-player animation, respawn
- [PythonEvent Wire Format](docs/wire-formats/pythonevent-wire-format/) -- Factory IDs, event types, subsystem and explosion events

**Modding** (mostly planned, each page says what works today):
- [Modded games](tools/README.md) -- `tools/mod_data.py` makes the server's data from an installed modded game; not there yet: what a mod's special weapons do beyond their plain damage, and missions with ships the computer flies
- [Getting Started](docs/modding/getting-started.md) -- Overview: TOML config, Lua scripting, C DLL development
- [DLL Module Guide](docs/modding/dll-module-guide.md) -- Writing C module DLLs, building, replacing stock systems
- [Lua Scripting Guide](docs/modding/lua-scripting-guide.md) -- Sandbox API reference, examples, resource limits
- [TOML Reference](docs/modding/toml-reference.md) -- All TOML config formats: server, modes, missions, modules
- [Total Conversion Guide](docs/modding/total-conversion-guide.md) -- Replacing all stock modules, data packs, manifests

**Testing & Tools:**
- [Test Suite](tests/README.md) -- 19 test suites, test frameworks, adding new tests
- [Tools](tools/README.md) -- CLI tools, data scraper, diagnostic utilities

## Contributing

Contributions are welcome, and are accepted under the license below. The most useful things right now:

- **Testing**: Connect stock BC 1.1 clients, report connection issues or protocol mismatches
- **Cross-platform testing**: Build and test on macOS, different Linux distributions
- **Protocol analysis**: Packet captures, behavioral observation, documentation
- **Data files**: Ship stats, map definitions, game rule sets
- **Code review**: Protocol correctness, edge cases, platform compatibility

**Sources:** Say where a protocol or game rule comes from: a packet capture, a measurement on the original game, a game script or the docs in `docs/`. Write your own code; do not paste original or decompiled code into the repository, issues or PRs.

**Code style:** Builds must pass with zero warnings under `-Wall -Wextra -Wpedantic`. Run `make test` before submitting.

Open an issue to discuss before starting large changes.

## Future Plans (Phase 2)

Phase 2 has two parallel tracks: **modular plugin architecture** and **game client**.

### Modular Plugin Architecture

All game functionality will be refactored into DLL modules loaded via TOML configuration. The stock game becomes the reference implementation -- stock modules use the exact same API that mod DLLs use. Three tiers of extensibility:

- **C DLLs** -- Full engine API access, custom game logic, replace any stock system
- **Lua scripts** -- Sandboxed scripting for custom rules, scoring, spawn logic
- **TOML config** -- Declarative game modes, missions, event handler bindings

Nine stock modules (protocol, lobby, combat, scoring, power, repair, movement, gamespy, chat) will be extracted from the monolithic server into standalone DLLs. A total conversion mod replaces any combination of these and the engine doesn't know the difference.

See the [Plugin System Architecture](docs/architecture/plugin-system.md), [Event System](docs/architecture/event-system.md), and [Module API Reference](docs/architecture/module-api-reference.md) for the design. The [Modding Guide](docs/modding/getting-started.md) covers all three extensibility tiers.

### Game Client

A new game client for Quick Battle mode, built on SDL3 + bgfx with a custom NIF V3.1 parser, scene graph, and LCARS UI. The client shares protocol, combat math, and ship data code with the server via `src/shared/`.

Key rendering approach: 3 shaders total (Standard lit, Additive effects, Skybox). All visual effects (phasers, torpedoes, shields, explosions, engine glow) use additive blending. Custom physics (~500 LOC) handles sphere collision, beam raycast, and torpedo projectiles -- BC has no gravity, terrain, or ragdoll.

### Phase 3 (Future): Campaign

TOML mission files with C handler DLLs per episode. Bridge interiors, NIF animation, cinematics, dialogue. Campaign uses the same plugin system as multiplayer.

## Related Projects

- [STBC-Dedicated-Server](https://github.com/cadacious/STBC-Dedicated-Server) -- Functional DDraw proxy dedicated server used for packet capture and protocol verification. Observations feed directly into OpenBC's documentation.

## Legal

OpenBC is an independent reimplementation of the Bridge Commander multiplayer protocol, created for interoperability. No copyrighted code or assets are distributed. The server ships with zero original STBC content.

Star Trek, Bridge Commander, and related marks are trademarks of CBS Studios and Paramount Global. This project is not affiliated with or endorsed by the trademark holders.

## License

Copyright (C) 2026 the OpenBC contributors.

OpenBC is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. The full text is in [LICENSE](LICENSE).

Code from other projects keeps its own license, see [LICENSE-THIRD-PARTY](LICENSE-THIRD-PARTY). The license covers OpenBC's own work only: it gives no rights to Star Trek: Bridge Commander, its files or its names, which belong to their owners.
