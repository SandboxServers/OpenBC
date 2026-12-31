#ifndef OPENBC_RELIABLE_H
#define OPENBC_RELIABLE_H

#include "openbc/types.h"

/*
 * What we have sent somebody and they have not acknowledged yet.
 *
 * As in the original: a message is sent again after 1 second, then after 2, 3, 4
 * and 5 more, then after 1 again, and given up after 6 minutes. Nobody is dropped
 * for not acknowledging, only for being silent (BC_SILENCE_LIMIT_MS).
 *
 * The queue hands out the numbers. A message that finds no room gets none, or the
 * receiver would wait for it for ever and handle nothing after it.
 */

#define BC_RELIABLE_WAIT_STEP_MS  1000
#define BC_RELIABLE_WAIT_MAX_MS   5000
#define BC_RELIABLE_GIVE_UP_MS    360000
#define BC_SILENCE_LIMIT_MS       45000

/* The longest a peer may spend running its checksum rounds before it must have
 * reached the lobby. The silence limit above already drops a peer that goes quiet;
 * this catches the other case -- one that keeps sending keepalives but never finishes
 * joining, holding a seat forever. It is counted from the start of the checksum phase
 * (peer.state_time), which is reset each round, and it is deliberately generous: a real
 * join reaches the lobby in well under 15 s on a LAN and in at most a couple of minutes
 * on a slow disk or link, so three minutes never turns a real joiner away. */
#define BC_JOIN_LIMIT_MS          180000

/* How long a peer may stay in the checksum phase without its first round of files
 * validating. It is counted from join_start, which send_checksum_request stamps when
 * round 0 is sent -- after the file box, if there was one -- so a person's time at the
 * box is not in it. Sized well above a real first answer: the slowest first answer
 * measured over fifteen thousand joins was under five seconds, so thirty seconds leaves
 * a real joiner on a bad link or a slow machine ample room. A peer that keeps the seat
 * this long without answering has it taken back. */
#define BC_FIRST_ANSWER_MS        30000

/* The same where a mod is played: a game then reads all the mod's scripts as it joins
 * (5 to 7 s measured with Orion on our machines), and may send nothing while it does. */
#define BC_FIRST_ANSWER_MODDED_MS 60000

/* A longer game message is cut into parts of this size, header included. */
#define BC_RELIABLE_PART_SIZE     412

/* One silent player may cost us this much, far more than 45 seconds of battle. */
#define BC_RELIABLE_MAX_ENTRIES   4096
#define BC_RELIABLE_MAX_BYTES     (512 * 1024)

/* A transport message, or one part of a long one. */
typedef struct bc_reliable_entry {
    struct bc_reliable_entry *next;
    bool unsent;       /* queued, and no packet has left since */
    u32 first_ms;      /* first sent; until then, queued */
    u32 sent_ms;       /* last sent */
    u32 wait_ms;       /* send again this long after sent_ms */
    u16 seq;
    i16 part;          /* -1 = not in parts */
    int len;
    u8  data[];        /* ready for a packet, header included */
} bc_reliable_entry_t;

/* All zero is an empty queue. Owns its entries: clear it before forgetting it. */
typedef struct {
    bc_reliable_entry_t *first;    /* oldest */
    bc_reliable_entry_t *last;
    int  count;
    int  bytes;
    u16  next_seq;                 /* number of the next message */
} bc_reliable_queue_t;

void bc_reliable_init(bc_reliable_queue_t *q);

/* Forget every message. The numbering goes on. */
void bc_reliable_clear(bc_reliable_queue_t *q);

/* Number a message and keep it. type: 0x32 for a game message, below that one of the
 * transport's own, which have a queue and numbers of their own.
 * Returns the message, or its first part with the others after it, to be sent now;
 * NULL if there is no room, and then no number is used. */
const bc_reliable_entry_t *bc_reliable_add(bc_reliable_queue_t *q, u8 type,
                                           const u8 *payload, int payload_len,
                                           u32 now_ms);

/* A packet has left, packet being its bytes before the cipher: what it carried for the
 * first time was sent now, and the wait before it goes again begins here, however long
 * ago it was queued. What is queued but was not in it keeps waiting. */
void bc_reliable_on_wire(bc_reliable_queue_t *q, const u8 *packet, int len, u32 now_ms);

/* The receiver has it. part: -1 for a message that is not in parts.
 * Returns true if it was still waiting. */
bool bc_reliable_ack(bc_reliable_queue_t *q, u16 seq, int part);

/* The next message to send again, after `after` (NULL: from the oldest on), or NULL. */
bc_reliable_entry_t *bc_reliable_due(const bc_reliable_queue_t *q,
                                     const bc_reliable_entry_t *after, u32 now_ms);

/* It has been sent again: the next wait begins. */
void bc_reliable_resent(bc_reliable_entry_t *e, u32 now_ms);

/* Drop what has waited too long. Returns how many. */
int bc_reliable_give_up(bc_reliable_queue_t *q, u32 now_ms);

#endif /* OPENBC_RELIABLE_H */
