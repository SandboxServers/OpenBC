#include "openbc/ack_again.h"

void bc_ack_again_keep(bc_ack_again_t *a, u16 seq, u8 flags, bool fragment, u8 part,
                       u32 now_ms)
{
    bc_ack_held_t *e = NULL;
    for (int i = 0; i < BC_ACK_HELD && !e; i++) {
        bc_ack_held_t *h = &a->held[i];
        if (h->left && h->seq == seq && h->flags == flags && h->fragment == (u8)fragment &&
            h->part == part)
            e = h;
    }
    if (!e) {
        e = &a->held[a->next];
        a->next = (a->next + 1) % BC_ACK_HELD;
    }
    e->seq = seq;
    e->flags = flags;
    e->part = part;
    e->fragment = (u8)fragment;
    e->left = BC_ACK_SENDS - 1;
    e->due_ms = now_ms + BC_ACK_AGAIN_MS;
}

int bc_ack_again_put(bc_ack_again_t *a, bc_outbox_t *outbox, u32 now_ms)
{
    int n = 0;
    for (int i = 0; i < BC_ACK_HELD; i++) {
        bc_ack_held_t *e = &a->held[i];
        if (!e->left || (i32)(now_ms - e->due_ms) < 0) continue;
        bool put = e->fragment ? bc_outbox_add_fragment_ack(outbox, e->seq, e->part)
                               : bc_outbox_add_ack(outbox, e->seq, e->flags);
        if (!put) break;
        e->left--;
        e->due_ms = now_ms + BC_ACK_AGAIN_MS;
        n++;
    }
    return n;
}
