#ifndef OPENBC_SERVER_SHIPS_H
#define OPENBC_SERVER_SHIPS_H

#include "openbc/types.h"

/* Ships the server flies itself, without a client or a seat. So far one: the starbase
 * of Mission5, in slot BC_BASE_SLOT. It counts as in game, so whatever goes over the
 * ships in space finds it; whatever goes over connections stops before it. */

/* Put the mission's own ships into the game, new and whole. Nothing to do in the other
 * missions. Call at the start and after each round's reset. */
void bc_server_ships_start(void);

/* Tell everybody in game of them, as after a restart. */
void bc_server_ships_tell_all(void);

/* End the round once a destroyed starbase has burned out, as the original's script does.
 * Call each tick. */
void bc_server_ships_tick(void);

/* The slot of the server's ship with this object id, or -1. */
int bc_server_ship_slot(i32 object_id);

#endif /* OPENBC_SERVER_SHIPS_H */
