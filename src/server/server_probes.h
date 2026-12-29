#ifndef OPENBC_SERVER_PROBES_H
#define OPENBC_SERVER_PROBES_H

#include "openbc/types.h"
#include <stdbool.h>

/*
 * Sensor probes: the one object a player's game creates besides its ship. The server
 * passes a probe's create on and keeps it for whoever joins later. It does not fly one:
 * nothing moves or hurts a probe here. The original's host drifts it forward at about
 * 0.09 units/s, and weapons destroy it.
 */

/* True when the message is a real probe's create from its launcher's game: it has then
 * been dealt with. Anything else is left to the caller. */
bool bc_probe_takes(int peer_slot, const u8 *payload, int len);

/* The player has a new ship, with all its probes to launch. */
void bc_probes_new_ship(int peer_slot);

/* What a player who joins is told. */
void bc_probes_tell(int peer_slot);

/* Answers a request for the object of this number; false when no probe has it. */
bool bc_probes_send(int peer_slot, i32 object_id);

/* For the tests. A running server never forgets its probes: the original keeps them
 * through its owner's leaving and a round's restart, and tells them to who joins after
 * (seen in three games each of the original). */
void bc_probes_forget(void);

#endif
