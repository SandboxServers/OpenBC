#include "openbc/inbox.h"

#include <string.h>

bool bc_inbox_put(bc_inbox_t *in, const bc_transport_msg_t *msg)
{
    bool in_parts = (msg->flags & BC_RELIABLE_FLAG_FRAGMENT) && msg->payload_len >= 1;
    i16 part = in_parts ? (i16)msg->payload[0] : -1;
    int ahead = (u16)(msg->seq - in->next);

    if (ahead >= 0x8000) return true;               /* had it already */
    if (ahead >= BC_INBOX_HELD) return false;
    if (msg->payload_len < 0 || msg->payload_len > BC_MAX_PACKET_SIZE) return false;

    bc_inbox_entry_t *spot = NULL;
    int room = 0;
    for (int i = 0; i < BC_INBOX_HELD; i++) {
        bc_inbox_entry_t *e = &in->held[i];
        if (!e->used) {
            spot = e;
            room++;
        } else if (e->seq == msg->seq && e->part == part) {
            return true;
        }
    }
    if (room <= (ahead > 0 ? BC_INBOX_RESERVED : 0)) return false;

    spot->used = true;
    spot->seq = msg->seq;
    spot->part = part;
    spot->len = (u16)msg->payload_len;
    if (msg->payload_len > 0)
        memcpy(spot->data, msg->payload, (size_t)msg->payload_len);
    return true;
}

static bc_inbox_entry_t *find(bc_inbox_t *in, int part)
{
    for (int i = 0; i < BC_INBOX_HELD; i++) {
        bc_inbox_entry_t *e = &in->held[i];
        if (e->used && e->seq == in->next && e->part == part) return e;
    }
    return NULL;
}

/* Put the message due next together. Its length, 0 if it makes no sense and has to
 * be passed over, or -1 if some of it is still missing. */
static int assemble(bc_inbox_t *in)
{
    const bc_inbox_entry_t *e = find(in, -1);
    if (e) {
        memcpy(in->whole, e->data, e->len);
        return e->len;
    }

    /* The first part starts with [0][number of parts], the others with [part]. */
    e = find(in, 0);
    if (!e) return -1;
    int parts = e->len >= 2 ? e->data[1] : 0;
    if (parts < 1 || parts > BC_INBOX_MAX_PARTS) return 0;

    int len = 0;
    for (int part = 0; part < parts; part++) {
        int skip = part == 0 ? 2 : 1;
        e = find(in, part);
        if (!e) return -1;
        if (len + e->len - skip > BC_INBOX_WHOLE) return 0;
        memcpy(in->whole + len, e->data + skip, (size_t)(e->len - skip));
        len += e->len - skip;
    }
    return len;
}

u8 *bc_inbox_next(bc_inbox_t *in, int *len)
{
    int n;
    while ((n = assemble(in)) >= 0) {
        for (int i = 0; i < BC_INBOX_HELD; i++)
            if (in->held[i].seq == in->next) in->held[i].used = false;
        in->next++;
        if (n > 0) {
            *len = n;
            return in->whole;
        }
    }
    return NULL;
}
