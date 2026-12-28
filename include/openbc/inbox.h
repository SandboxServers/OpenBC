#ifndef OPENBC_INBOX_H
#define OPENBC_INBOX_H

#include "openbc/transport.h"

/*
 * Reliable messages from one sender, handed on once each and in order.
 *
 * A sender numbers its reliable messages 0, 1, 2, ... (16 bits, then 0 again)
 * and sends each one again until it is acknowledged. The original game drops the
 * repeats and waits for a missing one before it goes on. So do we: a repeated
 * spawn would give a player a new ship in the middle of a fight. The parts of a
 * long message have one number and come in any order.
 *
 * The original holds any number behind a missing one. What is refused here is not
 * acknowledged, and the game resends one such message per packet, so a small store
 * makes its queue back up: at 64, with 3% of packets lost, new ships were up to
 * 16 s late. 313 ahead is the most seen.
 */

#define BC_INBOX_HELD      512    /* messages and parts waiting */
#define BC_INBOX_RESERVED  16     /* of those, only for the message due next */
#define BC_INBOX_MAX_PARTS 16
#define BC_INBOX_WHOLE     8192   /* longest message put together from parts */

typedef struct {
    bool used;
    u16  seq;
    i16  part;                    /* -1 = not in parts */
    u16  len;
    u8   data[BC_MAX_PACKET_SIZE];
} bc_inbox_entry_t;

/* All zero is a new inbox. */
typedef struct {
    u16              next;        /* number of the message due next */
    bc_inbox_entry_t held[BC_INBOX_HELD];
    u8               whole[BC_INBOX_WHOLE];
} bc_inbox_t;

/* Take in a message with the reliable flag. False: there is no room for it now, do
 * not acknowledge it, it will come again. */
bool bc_inbox_put(bc_inbox_t *in, const bc_transport_msg_t *msg);

/* The next message in order, or NULL. Valid until the next call. */
u8 *bc_inbox_next(bc_inbox_t *in, int *len);

#endif /* OPENBC_INBOX_H */
