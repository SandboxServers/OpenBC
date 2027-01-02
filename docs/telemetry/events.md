# The events

Every row of `openbc.events` is one of these. All have: `ts` (UTC), `run`, `machine`,
`server`, `scene`, `build`, `source` (`server` or `bot`), `seq` (a hole is a lost row),
`tick`, `game_time`, `slot` (the player it is about, -1 for none), `other`, `conn` (one
connection) and `trace` (the cause: what one packet or one shot led to). Numbers are in
`n`, texts in `s`: `n['damage']`, `s['name']`. `took_us` is how long the thing took; it
ends at `ts`. tests/test_telemetry_coverage.py holds this list to the code.

## Identities

Ask for these names; don't invent others.

| Name | Column | Is |
|---|---|---|
| flight | `run` | one run: its recording folder or job |
| process instance | `proc` | one server or bot process; `openbc.producers` has what is the same for all its rows |
| event id | (`proc`, `seq`) | one event; `seq` counts up from 1 in a process, 0 for the sender's own rows |
| parent event | `parent` | `seq` (same `proc`) of the event this one's `trace` began with; 0 = it is the first, or none |
| cause | `trace` | what one packet or one shot led to |
| connection | `conn` | one connection, first packet to last |
| player | `slot`, `other` | the seat; who sits there: `s['name']` of `player.leave` with the same `conn` (told when they go) |
| ship instance | `ship`, `ship_other` | a ship's own number, never used again in a `proc` (object numbers are) |
| shot | `shot` | a torpedo's or pulse's own number, on all its launch, flight, hit and damage |
| tick, game time, wall time | `tick`, `game_time`, `ts` | `ts` is the machine's own clock, UTC |
| machine, build | `machine`, `build` | as the operator named them |
| binary | `producers.binary` | a hash of the program's file |
| scene revision, campaign, pair | `producers.tags[...]` | `scene_revision`, `campaign`, `pair`: given with `--telemetry-tag` |
| clock uncertainty | (not yet) | comes with the joined timeline; until then clocks of two machines are not to be compared |

A beam's shots have no number yet, and a bot's view names ships by object number.

| Event | From | Told when | Carries |
|---|---|---|---|
| `admin.command` | server | the owner ordered something, on the console or from afar | verb, done, args (hashed unless personal; never a password) |
| `bot.move` | bot | a bot's captain begins a manoeuvre | move, seconds |
| `bot.bump` | bot | a bot's ship meets another or a station | object number, force |
| `bot.dodge` | bot | a bot's captain starts or stops steering round something | object number, on, the gap left |
| `bot.fire` | bot | a bot fires a torpedo or pulse, or its phasers start or stop | object number, weapon, target, tube, torpedoes left |
| `bot.order` | bot | a bot takes an order of a scene, or cannot | object number, the verb, done |
| `bot.warp` | bot | a bot leaves for another map | object number, the place |
| `bot.ship` | bot | each tick a bot flies | where its ship is, heading, speed, what it is doing |
| `bot.view` | bot | when what a bot knows of a ship changes; carry the last one forward | what that bot believes of the ship |
| `checksum.refused` | server | a player's files were refused | what |
| `checksum.response` | server | a checksum answer came | round |
| `cloak.shields` | server | shields come back after a cloak | active |
| `cloak.state` | server | a cloak starts, stops or changes | state, why |
| `clientfix.offered` | server | OpenBC's script is sent to a player's game, which asks them | parts |
| `clientfix.present` | server | a joining game has the script already | parts |
| `clientfix.received` | server | a game answered that the file came | parts |
| `clientfix.required` | server | a game without a part this server cannot do without is disconnected | parts |
| `collision.damage` | server | a collision hurt a ship | force, contacts, damage |
| `collision.report` | server | a client reported a collision | force, contacts, objects |
| `console.line` | server | a line typed into the console | done |
| `damage.system` | server | a hit changed a system's health | system, before, after |
| `fire.decision` | server, bot | a phaser bank's or torpedo tube's 'may I fire' changes its answer | why, target in the ship's frame, range and arc with their limits, charge, level, cloak |
| `game.handled` | server | a game message has been dealt with | opcode, took_us |
| `game.in` | server, bot | a whole game message arrived | opcode, name, len, bytes |
| `hit` | server | weapon damage was done | who, whom, where, shields and hull before and after |
| `kill` | server | a ship was lost and scored | scores, deaths, teams |
| `log` | server | any log line down to debug | level, tag, format, text |
| `log.slow` | server, bot | writing a log line took over 5 ms | tag, took_us |
| `map.left_out` | server | a map is not fit for multiplayer | system, why |
| `map.play` | server | a map was taken into play | system, ok, data, name |
| `master.heartbeat` | server | a heartbeat left for a master | master |
| `captains.end` | server | the captains' program ended, or the server ends it | exit code (-1: by a signal), stopped by the server |
| `captains.start` | server | the server started the captains' program, or tried to | how many captains, again after an end, whether it started |
| `msg.ack` | server | a player acknowledged a message | seq, rtt_ms, resent, waiting |
| `msg.dropped` | server | a message could not be queued | why |
| `msg.giveup` | server | messages were never acknowledged | count |
| `msg.in` | server, bot | one message of an arriving packet | type, flags, seq, opcode, name, bytes |
| `msg.out` | server, bot | one message of a leaving packet | as `msg.in` |
| `msg.queued` | server | a reliable game message was queued | seq, opcode, bytes |
| `msg.queued.system` | server | a transport message of its own was queued | seq, bytes |
| `msg.queued.unreliable` | server | an unreliable message was queued | opcode, bytes |
| `msg.resend` | server | messages were sent again | count, waiting |
| `net.packet.bad` | server | a packet did not parse | len |
| `net.packet.handled` | server | a packet has been dealt with | took_us |
| `net.packet.in` | server, bot | a packet arrived | len, msgs, from |
| `net.packet.out` | server, bot | a packet left | len, sent, msgs |
| `net.query.in` | server | a server browser asked | len, lan |
| `phaser.damage` | server | a bank's damage was due | bank, damage, from, aim, missed |
| `producer.start` | server, bot | once, when a process begins telling | binary, tags, ring size |
| `player.connect` | server | somebody got a seat | from |
| `player.leave` | server | a player went | timed_out, score, kills, deaths |
| `player.move_asked` | server | another port at a player's address sent their number | from |
| `player.move_refused` | server | that port did not show it is the player | from, why |
| `player.moved` | server | a player's seat went to their new port | from, to |
| `player.moved_back` | server | the old port spoke again just after a move | to |
| `player.refused` | server | somebody was not let in | why |
| `process` | server | once a second | memory, processor time, counters |
| `rcon.order` | server | an order with the right secret | done, from |
| `rcon.refused` | server | a wrong secret or line from afar | why, wait_ms, from |
| `repair.event` | server | a repair ended or became impossible | system, completed |
| `round.end` | server | a round ended | reason |
| `round.start` | server | the next round began | |
| `score.part` | server | a player's share of a kill | damage done, score |
| `script.call` | server | a mod's script was called, for a hit, for what a hit has put off (hook is then that function's name), or by a mission whose rules are its script's | hook, us, steps, memory, ok, trial (as the server starts, with no ship), why it failed: steps, memory, depth, refused (it wants what the server does not have) or error; looks: it was ended on purpose where it only goes on with pictures and sounds |
| `script.files` | server | the server began with --scripts | the mod, how many script files were checked, how many are not known |
| `script.system` | server | a mod's script set the health of the hull, the reactor, the impulse engines, a weapon system or a part of these | index, before, after; taken back like `script.shield` |
| `script.shield` | server | a mod's script changed a shield facing | facing, before, after; taken back if the call then ends with steps, memory or depth |
| `seat.taken` | server | a caller got a seat, before anything else is known of them | seats taken, which arrival, whether the seat had been left before |
| `seat.rested` | server | a seat whose player had a ship is left to rest | ms |
| `seat.freed` | server | a seat is emptied | state it was in, seats left taken, messages never acknowledged |
| `msg.refused` | server | the resend queue would not take a message | why, len, waiting |
| `msg.wait` | server | a message was sent again and waits longer | type, seq, part, wait_ms, age_ms; the seat is on `msg.out` with the same seq |
| `msg.given_up` | server | one message was never acknowledged (`msg.giveup` counts them, with the seat) | type, seq, part, age_ms |
| `inbox.odd` | server, bot | about once a second, for a player whose reliable messages did not all come in their turn | how many of each (had_already, held_already, early, no_room, too_far, bad_length, part_past, passed_over), the last one's number, the number due, held; each message itself is on `msg.in` |
| `outbox.full` | server, bot | a message found no room in the packet being gathered (it goes in the next) | len, messages and bytes in it |
| `socket.open` | server, bot | a UDP socket was opened, or could not be | port asked, ok, the system's error and what failed |
| `net.error` | server, bot | sending or receiving failed | op, the system's error, len; full: the send buffer was full and the packet is lost |
| `net.skipped` | server, bot | empty datagrams, or ones from nowhere, were passed over | how many |
| `net.query.out` | server | one datagram of an answer to a browser or master left | len, query, packet |
| `ban.list` | server | the ban list was read | entries, entries before, whether a name still waits, whether names were looked up |
| `ban.lookup` | server | a name in the ban list was looked up | name (hashed unless personal), ok, ms |
| `ban.unread` | server | the ban list cannot be read | entries that stay in force |
| `ban.hit` | server | an address matched the ban list | from (hashed unless personal), which entry |
| `manifest.load` | server | the hash manifest was read, or could not be | ok, directories, files, subdirectories, the game version and its hash |
| `session.summary` | server | as the server ends | how long, connections, most at once, disconnects, timeouts, refusals, queries, resends |
| `mapship.made` | server | the starbase, or a map's or script's ship, comes into the game | name, species, team, object number, where, hull |
| `mapship.dead` | server | one of them is destroyed | how long it burns, whether the round ends with it |
| `mapship.removed` | server | one of them is taken away | whether it was still alive |
| `mapship.built_twice` | server | a player's game built its own copy of one and is told to drop it | how many since the last such row (at most one a second for a seat), the last one's ship and name |
| `view.update` | server | a viewer is sent an update of a ship (its bytes are on `msg.out`) | which ship, what it holds (flags), len, the interval in force, distance, whether a wreck |
| `view.lost` | server | a ship a viewer was told of is in another place, and the viewer hears no more of it | which ship |
| `module.load` | server | a module was loaded, or could not be | name, ok, API version |
| `module.unload` | server | a module is shut down | name |
| `module.event` | server | an event with handlers was fired | name, who sent it, handlers run, cancelled, relay held back, time taken |
| `lab.order` | server | an order of `--lab-orders` was carried out, or not | number, done, the verb |
| `gunnery.targets` | server | a ship of the server's takes a target on or lets some go | why, the target, how many it has |
| `server.start` | server | the server began | its settings |
| `server.stop` | server | the server ends | |
| `shots.named` | server | a player's game passes the `--named-shots-after` mark | shots it has had without a name |
| `shots.unnamed` | server | a shot meant to go to a game by name went as a fire message after all: there was no launch to name, or the named object found no room in the player's queue | shots it has had without a name |
| `shots.warned` | server | a player without the torpedo fix is told on screen that their game may close | shots it has had without a name |
| `shield.absorb` | server | a shield facing took damage | facing, absorbed, left |
| `ship.lost` | server | a ship was destroyed | class and species number, where, how long it burns |
| `ship.state` | server | each tick, for each ship | class and species number, motion, hull, shields, batteries, cloak, weapons |
| `ship.systems` | server | each tick, for each ship | the health of every system, by name; a ship with more than 40 tells them in two rows |
| `ship.power` | server | once a second, for each ship | reactor, power made, batteries and conduits with their limits |
| `power.system` | server | once a second, for each powered system | on, percent, draw, efficiency, health |
| `repair.queue` | server | a ship's repair list changes | each system's place, whether a team works on it (none while repair is off or destroyed), health, rate |
| `ship.told` | server | a seat is told of a ship | which, why |
| `ship.removed` | server | a seat is told an object is gone | which, why |
| `shot.end` | server | a torpedo or pulse hit or ran out | hit, ship, where |
| `shot.launch` | server | a torpedo or pulse was fired | kind, from, direction, damage |
| `shot.state` | server | each tick, for each shot in flight, and where it meets something (the original's clients tell theirs too) | where it is |
| `telemetry.end` | server, bot | the telemetry stops | rows told and lost |
| `telemetry.heartbeat` | server, bot | every 5 s, by the sender (seq 0) | told, lost, ring use and peak, delay, rows and bytes sent, rows written to the spool in all |
| `telemetry.lost` | server, bot | rows did not fit or could not be sent | how many |
| `tick` | server | every tick | took_us, its parts (`us.*`), players, ships, queues |
| `tractor.hold` | server | each tick a beam holds | beam, target |

## The original's flights

`tools/telemetry/stock.py FOLDER` turns the stock pilot's logs of a recorded flight into rows:
`ship.state`, `ship.systems`, `shot.launch` (the first sighting of a shot) and `shot.state` in the columns above, every other line as
`pilot.<kind>` with its words in `s.text`. `source` is the log (server, alpha, beta),
a flight with `data/capture.on` also has, from each game's packet log, `net.packet.in`/`out`
and `msg.in`/`out` as ours are (every sending, repeats too; `n.peer` is the lab player's
number), its producer marked `capture` in `openbc.producers.tags`. `server` is which server the flight was against, `build` is `original`. Hull and shields are
in per cent (`hull_pct`, `shield_pct.*`), not points. A folder still being written is left
alone, and a flight loaded once is not loaded twice.
