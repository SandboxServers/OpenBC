# Ships flown by the server

Asked for by the project owner on 2026-12-27. Work starts after the full match on both
servers (RUN-01), because the ships fight by the damage rules that are being corrected
until then.

## Goal

The server flies ships of its own, without a client or a seat for each. Players order
them about in the game's chat, so a stock client needs no mod.

## What there is

- The original can do it: a ship without a player has its own message (create object,
  not create player object) and player number 0. Its fourth mission has a starbase like
  that. No one has tried a flying one on stock clients.
- `src/bot/` flies, rams, fires phasers and torpedoes, and takes orders by chat.
- The game's single-player scripts (`scripts/AI`) show how its own ships fight.

## What the original's starbase does

From one run of Mission5 with the wire recorded (scene `starbase`, fights-life/k1, 2026-12-27)
and from the scripts. One run: the timings are not yet a measure.

- **Made by the host** when the game starts (`Mission5.CreateStarbase`): species 30
  (`FedStarbase`), 382 to 391 units from the middle in a random direction (the script takes
  the new starbase itself for in the way and walks out), a random attitude, collision damage
  off, its AI `StarbaseAttack` against the ships of team 0.
- **Told** with create object (0x02, not create player object): player number 0, the same ship
  state as a player's ship, name `Starbase`, the map's system name, object id `0x3FFFFFFF`.
  A newcomer is told it the same way, followed by its hull holes (0x29).
- **Updates** (0x1C): place and attitude (flags 0x3D) and subsystem health (0x20), as seldom as once a
  second to a ship more than 343 away, as any ship (`IsUpdateDue`).
- **Weapons**: the host forwards "start firing" (0x07) for the starbase's phaser system to the
  clients, which run the beams themselves. No torpedo was seen.
- **Restart**: destroy object (0x14), then a new one with an ordinary object id of the host's
  (`0x4000003F` in this run) at a new place.
- **Death** (its hull first lowered by script): the exploding event names the killer; then
  the score change (the killer's kill and points, victim player 0, the other players' points)
  and both team scores. It is player 0 on no team to the script, so a defender who hurts or
  kills it scores too. End game with reason 4 when it has burned out, 6 to 13 s later.
- **Fire** (scripts `StarbaseAI`, `AI/Compound/StarbaseAttack`, `AI/PlainAI/StarbaseAttack`):
  nothing for 7 s; then every 3 s each weapon system starts firing on every team 0 ship it is
  not firing on; with its sensors disabled, nothing. The host sends one start firing (0x07,
  its phaser system) per new target, one at itself before anybody is on team 0, and a stop
  firing when it dies. One phaser bank fires at a time, as the data says (single fire).
- **On our server** the phaser part is `server_gunnery` (for any ship the server flies) and
  the rules are in `server_ships`. Flown beside the original (starbasefires): the attacker
  loses shields at the same pace, the defender nothing. Ours aims at the target's middle,
  the original at its hull's damage point.
- **Not seen yet**: its repair, and whether points count damage beyond the hull left: with
  600 hull the original gave 105 for one kill where ours gave 65 and 92.

## What our server has now

One server-owned ship, Mission5's starbase, standing still.

- **A seat without a connection**: peer slot `BC_BASE_SLOT`, after the players' nine. It is
  "in game" and has a ship, so combat, damage, repair, holes and position updates find it;
  whatever goes over connections stops before it, so no newcomer is given it.
- **Its own rules apart** (`server_ships`): when it appears and where, when it fires at whom,
  what its death does to score and round. **Phaser fire** for any such ship is
  `server_gunnery`: a target list, `0x07`/`0x08`, one `bc_phaser_aim_at` per tick.
- **Closed to clients**, each with a test in `test_late_join` or `test_registry`: choosing its
  species, creating a ship under its number or a part's, moving it, reporting a collision
  as it, and sending a message that fires, switches, blows up or destroys something of it.

## What a moving, chat-ordered ship still needs

- **More than one seat**: `BC_SHIP_SLOTS` is the players' nine and one. Several ships need
  a range of slots, and `== BC_BASE_SLOT` becomes "is the server's" (names, collisions,
  restart, the world's hazards).
- **Numbers**: the starbase takes ids from the first player's range, 0x1000 apart. Many
  ships that die and return need a proper supply, with their parts' ids.
- **Movement**: nothing moves a ship here. Each tick it needs `bc_ship_turn_toward` and
  `bc_ship_move_tick`, and `ship.told` filled as a client's update fills it, or the other
  players are never told. The piloting in `src/bot/bot_ship.c` can drive it.
- **Collisions**: the server believes the hit ship's client, and these ships have none. The
  server must find their collisions itself.
- **Weapons**: phasers only. Torpedoes and pulse shots must be launched into the server's
  tracker and announced (`0x19`, `0x1A`); a target list per weapon system.
- **Damage and repair**: no new path, but power, cloak and repair orders are a client's
  doing today and would be the ship's own.
- **Orders**: `bot_parse_order` reads the chat lines already; needed are who may order which
  ship, and replies.
- **Score**: a kill by or of the starbase is handled as the script does. For other ships the
  decision below applies, and a damage ledger that holds them as attackers.
- **Stock clients**: a flying ship with player 0, sent as create object, has not been tried.
  Lab first: seen, targeted, moving smoothly, dying.

## Steps

1. One such ship before two stock clients: do both see it, target it, hurt it, and see
   it die? Everything else depends on this.
2. Ships that are not tied to one of the nine connections in the server: damage, power,
   repair, collisions, position updates.
3. Players who join late, death and return of these ships.
4. Orders by chat, for one's own ships only: attack, defend, disable, help, stop.
5. Fighting: evade torpedoes, choose a side, manage power; easy, normal and hard.
   Compared with the original's own AI in the lab.

## To decide

- Points: the original's deathmatch gives none for a ship without a player, and does not
  list it on the scoreboard. Proposed: the same, with an option to count them.
- How many ships a player may command, and who may add them.
