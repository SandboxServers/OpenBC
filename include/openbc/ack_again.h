#ifndef OPENBC_ACK_AGAIN_H
#define OPENBC_ACK_AGAIN_H

#include "openbc/transport.h"
#include "openbc/types.h"

/*
 * Acknowledgements are said again, as in the original: nine times in all, the first at
 * once and the rest some 0.68 s apart. On a line that loses packets the sender then
 * rarely has to send its message a second time.
 */

#define BC_ACK_SENDS      9
#define BC_ACK_AGAIN_MS   680
#define BC_ACK_HELD       64    /* more at once and the oldest are said less often */

typedef struct {
    u32 due_ms;
    u16 seq;
    u8  flags;
    u8  part;       /* of a fragment */
    u8  fragment;
    u8  left;       /* sends still to come; 0 = free */
} bc_ack_held_t;

typedef struct {
    bc_ack_held_t held[BC_ACK_HELD];
    int           next;
} bc_ack_again_t;

/* An acknowledgement has just been put in a packet: keep it to say again. The same one
 * once more starts its count anew. */
void bc_ack_again_keep(bc_ack_again_t *a, u16 seq, u8 flags, bool fragment, u8 part,
                       u32 now_ms);

/* Puts those that are due into the packet. Returns how many. */
int bc_ack_again_put(bc_ack_again_t *a, bc_outbox_t *outbox, u32 now_ms);

#endif /* OPENBC_ACK_AGAIN_H */
