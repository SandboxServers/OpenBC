# The events

Every row of `openbc.events` is one of these. All have: `ts` (UTC), `run`, `machine`,
`server`, `scene`, `build`, `source` (`server` or `bot`), `seq` (a hole is a lost row),
`tick`, `game_time`, `slot` (the player it is about, -1 for none), `other`, `conn` (one
connection) and `trace` (the cause: what one packet or one shot led to). Numbers are in
`n`, texts in `s`: `n['damage']`, `s['name']`. `took_us` is how long the thing took; it
ends at `ts`. tests/test_telemetry_coverage.py holds this list to the code.

| Event | From | Told when | Carries |
|---|---|---|---|
| `bot.move` | bot | a bot's captain begins a manoeuvre | move, seconds |
| `bot.ship` | bot | each tick a bot flies | where its ship is, heading, speed, what it is doing |
| `bot.view` | bot | each tick, for each ship a bot knows of | what that bot believes of the ship |
| `checksum.refused` | server | a player's files were refused | what |
| `checksum.response` | server | a checksum answer came | round |
| `cloak.shields` | server | shields come back after a cloak | active |
| `cloak.state` | server | a cloak starts, stops or changes | state, why |
| `collision.damage` | server | a collision hurt a ship | force, contacts, damage |
| `collision.report` | server | a client reported a collision | force, contacts, objects |
| `damage.system` | server | a hit changed a system's health | system, before, after |
| `game.handled` | server | a game message has been dealt with | opcode, took_us |
| `game.in` | server, bot | a whole game message arrived | opcode, name, len, bytes |
| `hit` | server | weapon damage was done | who, whom, where, shields and hull before and after |
| `kill` | server | a ship was lost and scored | scores, deaths, teams |
| `log` | server | any log line down to debug | level, tag, format, text |
| `log.slow` | server, bot | writing a log line took over 5 ms | tag, took_us |
| `master.heartbeat` | server | a heartbeat left for a master | master |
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
| `player.connect` | server | somebody got a seat | from |
| `player.leave` | server | a player went | timed_out, score, kills, deaths |
| `player.refused` | server | somebody was not let in | why |
| `process` | server | once a second | memory, processor time, counters |
| `repair.event` | server | a repair ended or became impossible | system, completed |
| `round.end` | server | a round ended | reason |
| `round.start` | server | the next round began | |
| `score.part` | server | a player's share of a kill | damage done, score |
| `server.start` | server | the server began | its settings |
| `server.stop` | server | the server ends | |
| `shield.absorb` | server | a shield facing took damage | facing, absorbed, left |
| `ship.lost` | server | a ship was destroyed | class, where, how long it burns |
| `ship.state` | server | each tick, for each ship | motion, hull, shields, batteries, cloak, weapons |
| `ship.systems` | server | each tick, for each ship | the health of every system, by name |
| `shot.end` | server | a torpedo or pulse hit or ran out | hit, ship, where |
| `shot.launch` | server | a torpedo or pulse was fired | kind, from, direction, damage |
| `shot.state` | server | each tick, for each shot in flight | where it is |
| `telemetry.end` | server, bot | the telemetry stops | rows told and lost |
| `telemetry.lost` | server, bot | rows did not fit or could not be sent | how many |
| `tick` | server | every tick | took_us, its parts (`us.*`), players, ships, queues |
| `tractor.hold` | server | each tick a beam holds | beam, target |
