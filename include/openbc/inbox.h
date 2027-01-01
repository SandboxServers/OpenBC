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
#define BC_INBOX_MAX_PARTS 32     /* a large mod's list of files takes many */
#define BC_INBOX_RESERVED  32     /* of those, only for the message due next */
#define BC_INBOX_WHOLE     16384  /* longest message put together from parts */
/* For who takes files from the server, a player's own file for players being longer.
 * The original counts parts in one byte and sizes its buffer to fit. */
#define BC_INBOX_FILE_PARTS 80
#define BC_INBOX_FILE_WHOLE 32768

/* Or a long message due next never fits beside what waits behind it, for good. */
_Static_assert(BC_INBOX_RESERVED >= BC_INBOX_MAX_PARTS, "all parts of one message fit");

typedef struct {
    u16  seq;
    i16  part;                    /* -1 = not in parts */
    u16  len;
    u16  link;                    /* next of the same number, or next unused; +1 */
    u8   data[BC_MAX_PACKET_SIZE];
} bc_inbox_entry_t;

/* What a reliable message did other than come in its turn, for the telemetry. */
typedef enum {
    BC_INBOX_HAD, BC_INBOX_HELD_ALREADY, BC_INBOX_EARLY, BC_INBOX_NO_ROOM, BC_INBOX_TOO_FAR,
    BC_INBOX_BAD_LENGTH, BC_INBOX_PAST_PARTS, BC_INBOX_PASSED_OVER, BC_INBOX_ODD_KINDS
} bc_inbox_odd_t;

/* All zero is a new inbox. Every number held is in [next, next + BC_INBOX_HELD), so
 * seq % BC_INBOX_HELD finds the parts of one number without a search: a sender of
 * nonsense costs no more per message with a full store than with an empty one. */
typedef struct {
    u16              next;        /* number of the message due next */
    u16              used;        /* entries holding something */
    u16              touched;     /* entries ever used; the rest are still zero */
    u16              unused;      /* first of those given back; +1, 0 = none */
    u16              first[BC_INBOX_HELD];    /* by seq: the entries; +1, 0 = none */
    bc_inbox_entry_t held[BC_INBOX_HELD];
    bool             takes_files; /* the longer limits; a server's inbox never */
    u32              odd[BC_INBOX_ODD_KINDS];  /* not yet told */
    u16              odd_seq;     /* the number of the last of them */
    u8               whole[BC_INBOX_FILE_WHOLE];
} bc_inbox_t;

/* Take in a message with the reliable flag. False: there is no room for it now, do
 * not acknowledge it, it will come again. */
bool bc_inbox_put(bc_inbox_t *in, const bc_transport_msg_t *msg);

/* The next message in order, or NULL. Valid until the next call. */
u8 *bc_inbox_next(bc_inbox_t *in, int *len);

/* Tells what has been counted since the last call, if anything: one row, however many
 * datagrams it was, so that a sender cannot fill the telemetry. Call about once a
 * second, and before the inbox is emptied. */
void bc_inbox_tell(bc_inbox_t *in, int slot);

#endif /* OPENBC_INBOX_H */
