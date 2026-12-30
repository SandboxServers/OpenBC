#ifndef OPENBC_SERVER_HANDSHAKE_H
#define OPENBC_SERVER_HANDSHAKE_H

#include "openbc/types.h"
#include "openbc/net.h"
#include "openbc/transport.h"

/* Handle a new connection request from a client. key: see bc_connect_key(). */
void bc_handle_connect(const bc_addr_t *from, u32 key);
/* The same; captain: one of the server's own, known by its secret. */
void bc_handle_connect_as(const bc_addr_t *from, u32 key, bool captain);

/* Begin to ask a connected client about its files. */
void bc_start_checksums(int slot);

/* Handle a checksum response from a client during handshake. */
void bc_handle_checksum_response(int peer_slot,
                                 const bc_transport_msg_t *msg);

/* Once a tick: whoever waited for the seat's wreck to go is started once it has. */
void bc_seat_wait_tick(void);

/* Send a joining client the scores and every ship already in the game.
 * Call after MissionInit: the client has nowhere to put them before that. */
void bc_send_late_join_state(int peer_slot, bool listed);

/* A player has fired: keep with the torpedo of this number what a late joiner is told. */
void bc_torpedo_launched(int index, int shooter_slot);

/* A stock client loses two of a count it cannot refill each time its scripts ask a
 * torpedo without a name for its name, and crashes when it runs out, after some 5,200
 * shots. So once a player's game has been in --named-shots-after shots, its own ones
 * included, others' shots reach it as torpedo objects with a name instead of the fire
 * message. That uses up less, not nothing: its own shots still count, so the game can
 * still run out, much later.
 * For each fire message: bc_shot_fired() passes it on to those who get it as it is, the
 * launch tracked by bc_torpedo_launched() goes to the rest by name, and bc_shot_over()
 * sends the message to any of the rest that no launch reached. */
void bc_shot_fired(int shooter_slot, const u8 *payload, int len);
void bc_shot_over(const u8 *payload, int len);

/* A player is in the game, or has gone: the count goes with the address they come from,
 * for a game that was not restarted still has its own. */
void bc_shots_join(int slot);
void bc_shots_leave(int slot);

/* Record who a player is, from their identity message (type 0x00 without its
 * first two bytes), or from their address if body is NULL.  The first time,
 * introduce them and every other known player to each other. */
void bc_learn_identity(int slot, const u8 *body, int len);

/* Tell the others that a player has left, or was not heard from any more, and lose
 * the ship as in any death. Then give up the seat. */
void bc_handle_peer_disconnect(int slot, bool timed_out);

/* Restore preserved score/team state for reconnecting players by name. */
void bc_try_restore_reconnect_score(int slot, const char *name);

#endif /* OPENBC_SERVER_HANDSHAKE_H */
