#ifndef OPENBC_SERVER_SHIPS_H
#define OPENBC_SERVER_SHIPS_H

#include "openbc/types.h"
#include "openbc/ship_data.h"

/* Ships the server flies itself, without a client or a seat: the starbase of Mission5, in
 * slot BC_BASE_SLOT, and those of the map (bc_map_ship_t), in the slots after it. They count
 * as in game, so whatever goes over the ships in space finds them; whatever goes over
 * connections stops before them. */

/* Put the mission's starbase into the game, new and whole, and those of the map's ships
 * that are not there. Call at the start and after each round's reset. */
void bc_server_ships_start(void);

/* Where the original's script would put a new starbase. */
bc_vec3_t bc_server_starbase_place(void);

/* Take the starbase away for everybody, and the map's ships that are made again with each
 * round; with another map all of them. Call before the round's reset. */
void bc_server_ships_leave(bool map_changed);

/* A game whose map script builds the map's ships makes its own of each while it loads, and
 * says so (0x02). On the original each of these stays beside the host's, one more in the
 * same spot with every player. Here there is one: the player's game is told to drop its own.
 * True if the message was about such a ship; nobody else is to hear of it. */
bool bc_server_ships_built_twice(int from, const u8 *payload, int len);

/* For a mission's script (server_script_mission.h). A new ship of this kind in the middle of
 * the first map, nobody told of it yet: its slot, or -1. The first of the mission's starbase
 * is the starbase. */
int bc_server_ships_call(u16 species, const char *name);
void bc_server_ships_put(int slot, bc_vec3_t at);
/* The side it is on, as a script says: -1, -2, or 0 for none. */
void bc_server_ships_side(int slot, int side);
void bc_server_ships_drop(int slot);            /* gone for everybody, without an explosion */
void bc_server_ships_tell_new(void);            /* of those nobody has been told of */

/* Whether hurting and killing the ship in this slot, not a player's, gives points. */
bool bc_server_ship_scores(int slot);

/* Tell everybody in game of those just put there, as after a restart. */
void bc_server_ships_tell_all(void);

/* The starbase's own rules: it fires on the attackers, and once destroyed and burned out
 * the round ends, as the original's script does. The map's ships do what the map says.
 * Call each tick. */
void bc_server_ships_tick(f32 dt);

/* Whether a client's message speaks for one of the server's ships: it fires or switches
 * one of its systems, or says it blew up or was destroyed. No client may. */
bool bc_server_ships_spoken_for(const u8 *payload, int len);

/* The number of the starbase while its object is there, burning too; 0 without. */
i32 bc_server_ships_object(void);

/* The starbase is burning. The original's script counts the round as over from then on:
 * no kill is scored, and neither the clock nor a limit can end it. */
bool bc_server_ships_dying(void);

/* Whether a number is one of the server's ships' or of a part of one. */
bool bc_server_ships_owns(i32 id);

/* The slot of the server's ship with this object id, or -1. */
int bc_server_ship_slot(i32 object_id);

#endif /* OPENBC_SERVER_SHIPS_H */
