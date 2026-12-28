#ifndef OPENBC_SERVER_UPDATES_H
#define OPENBC_SERVER_UPDATES_H

#include "openbc/types.h"
#include "openbc/peer.h"

/* The star system the player's client put its ship in, NULL if it did not say. */
const u8 *bc_star_system_of(const bc_peer_t *p, int *len);

/* A player is ready to play: nobody knows anything about them, nor they about others. */
void bc_updates_player_ready(int slot, bool on_modem);

/* A player has a new ship. */
void bc_updates_new_ship(int slot);

/* Push ships apart that run into each other, see bc_ships_bounce(). Call each tick, after
 * they have moved. */
void bc_updates_bounce(f32 dt);

/* Send every player the updates of all ships that are due now. Call each tick. */
void bc_updates_tick(void);

#endif /* OPENBC_SERVER_UPDATES_H */
