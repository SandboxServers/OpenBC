#ifndef OPENBC_SERVER_UPDATES_H
#define OPENBC_SERVER_UPDATES_H

#include "openbc/types.h"
#include "openbc/peer.h"

/* The star system the ship is in now, NULL if its client did not say one. */
const u8 *bc_star_system_of(const bc_peer_t *p, int *len);

/* A player is ready to play: nobody knows anything about them, nor they about others. */
void bc_updates_player_ready(int slot);

/* Their game says whether it is on a modem, with every "ready". */
void bc_updates_player_modem(int slot, bool on_modem);

/* A player has a new ship. */
void bc_updates_new_ship(int slot);

/* The player of this seat is leaving while their ship burns: the others go on being
 * told of it until it has burned out. Call while the seat still holds it. */
void bc_updates_keep_wreck(int slot);
/* Kept wreck `w`, below BC_MAX_PLAYERS, for a shot to meet; NULL when that place is free. */
bc_ship_state_t *bc_updates_left_wreck(int w, int *class_index);

/* Those ships go on burning and drifting. Call each tick, before bc_updates_tick(). */
void bc_updates_wrecks_tick(f32 dt);

/* Nothing more is said of the kept ship of this object id, or, with -1, of any. */
void bc_updates_drop_wreck(i32 object_id);

/* The same for all that were flown from a seat. */
void bc_updates_drop_seat_wrecks(int slot);

/* Push ships apart that run into each other, see bc_ships_bounce(). Call each tick, after
 * they have moved. */
void bc_updates_bounce(f32 dt);

/* Send every player the updates of all ships that are due now. Call each tick. */
void bc_updates_tick(void);

#endif /* OPENBC_SERVER_UPDATES_H */
