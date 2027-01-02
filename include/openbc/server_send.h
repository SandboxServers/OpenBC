#ifndef OPENBC_SERVER_SEND_H
#define OPENBC_SERVER_SEND_H

#include "openbc/types.h"
#include "openbc/net.h"
#include "openbc/reliable.h"
#include "openbc/transport.h"

/* Queue a reliable message into a peer's outbox + track for retransmit. A long one
 * goes in parts, which a client puts together again. */
/* False when the message was dropped: the player has too many unacknowledged. */
bool bc_queue_reliable(int peer_slot, const u8 *payload, int payload_len);

/* The same for a message of the transport's own (type below 0x32), such as a boot. */
/* False if there was no room for it. */
bool bc_queue_system(int peer_slot, u8 type, const u8 *body, int len);

/* Send a player what is overdue for an acknowledgement, one packet at most. */
void bc_resend_overdue(int peer_slot, u32 now_ms);

/* Put what is overdue into an outbox, as much as fits. Returns how many. */
int bc_put_overdue(bc_reliable_queue_t *q, bc_outbox_t *outbox, u32 now_ms);

/* Queue an unreliable message into a peer's outbox. */
void bc_queue_unreliable(int peer_slot, const u8 *payload, int payload_len);

/* How long the original leaves a line quiet before it sends its one-byte "nothing". */
#define BC_QUIET_LINE_MS 5000

/* Send that to a player who has been sent nothing for so long. */
void bc_keep_line_alive(int slot, u32 now);

/* Flush a peer's outbox with optional SEND trace logging. */
void bc_flush_peer(int slot);

/* Relay a message to all connected peers except the sender.
 * Uses reliable delivery for guaranteed opcodes, unreliable otherwise. */
void bc_relay_to_others(int sender_slot, const u8 *payload, int payload_len,
                        bool reliable);

/* Send a message to ALL peers (including the sender) reliably. */
void bc_send_to_all(const u8 *payload, int payload_len, bool reliable);
/* To everybody connected, those still joining too, but not who waits for the next round:
 * as the original's scripts send the end of a game and the restart. */
void bc_send_to_connected(const u8 *payload, int payload_len);

/* Send a player the ship of another as it is now: where, how fast, how damaged. */
bool bc_send_ship_as_it_is(int to_slot, int owner_slot);   /* false: not told */
void bc_forget_unseen(int viewer);
void bc_show_unseen(int slot);
void bc_forget_unseen_seat(int slot);                      /* before a new ship of its */
void bc_send_holes_of(int peer_slot, int owner_slot);       /* in server_handshake.c */

#endif /* OPENBC_SERVER_SEND_H */
