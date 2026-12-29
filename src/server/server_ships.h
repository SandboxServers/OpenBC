#ifndef OPENBC_SERVER_SHIPS_H
#define OPENBC_SERVER_SHIPS_H

#include "openbc/types.h"
#include "openbc/ship_data.h"

/* Ships the server flies itself, without a client or a seat. So far one: the starbase
 * of Mission5, in slot BC_BASE_SLOT. It counts as in game, so whatever goes over the
 * ships in space finds it; whatever goes over connections stops before it. */

/* Put the mission's own ships into the game, new and whole. Nothing to do in the other
 * missions. Call at the start and after each round's reset. */
void bc_server_ships_start(void);

/* Where the original's script would put a new starbase. */
bc_vec3_t bc_server_starbase_place(void);

/* Tell everybody in game of them, as after a restart. */
void bc_server_ships_tell_all(void);

/* The starbase's own rules: it fires on the attackers, and once destroyed and burned out
 * the round ends, as the original's script does. Call each tick. */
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
