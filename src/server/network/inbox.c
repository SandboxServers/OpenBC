#include "openbc/inbox.h"

#include "openbc/telemetry.h"

#include <string.h>

static int max_parts(const bc_inbox_t *in)
{
    return in->takes_files ? BC_INBOX_FILE_PARTS : BC_INBOX_MAX_PARTS;
}

static bc_inbox_entry_t *find(bc_inbox_t *in, u16 seq, int part)
{
    for (int i = in->first[seq % BC_INBOX_HELD]; i; i = in->held[i - 1].link) {
        bc_inbox_entry_t *e = &in->held[i - 1];
        if (e->seq == seq && e->part == part) return e;
    }
    return NULL;
}

/* A message that did not simply come in its turn: counted, told by bc_inbox_tell(). */
static bool odd(bc_inbox_t *in, bc_inbox_odd_t what, u16 seq, bool kept)
{
    in->odd[what]++;
    in->odd_seq = seq;
    return kept;
}

void bc_inbox_tell(bc_inbox_t *in, int slot)
{
    u32 any = 0;
    for (int i = 0; i < BC_INBOX_ODD_KINDS; i++) any |= in->odd[i];
    if (!any) return;
    TEL("inbox.odd", slot, TEL_N("had_already", in->odd[BC_INBOX_HAD]),
        TEL_N("held_already", in->odd[BC_INBOX_HELD_ALREADY]),
        TEL_N("early", in->odd[BC_INBOX_EARLY]), TEL_N("no_room", in->odd[BC_INBOX_NO_ROOM]),
        TEL_N("too_far", in->odd[BC_INBOX_TOO_FAR]),
        TEL_N("bad_length", in->odd[BC_INBOX_BAD_LENGTH]),
        TEL_N("part_past", in->odd[BC_INBOX_PAST_PARTS]),
        TEL_N("passed_over", in->odd[BC_INBOX_PASSED_OVER]), TEL_N("last_seq", in->odd_seq),
        TEL_N("due", in->next), TEL_N("held", in->used));
    memset(in->odd, 0, sizeof(in->odd));
}

bool bc_inbox_put(bc_inbox_t *in, const bc_transport_msg_t *msg)
{
    bool in_parts = (msg->flags & BC_RELIABLE_FLAG_FRAGMENT) && msg->payload_len >= 1;
    i16 part = in_parts ? (i16)msg->payload[0] : -1;
    int ahead = (u16)(msg->seq - in->next);

    if (ahead >= 0x8000) return odd(in, BC_INBOX_HAD, msg->seq, true);
    if (ahead >= BC_INBOX_HELD) return odd(in, BC_INBOX_TOO_FAR, msg->seq, false);
    if (msg->payload_len < 0 || msg->payload_len > BC_MAX_PACKET_SIZE)
        return odd(in, BC_INBOX_BAD_LENGTH, msg->seq, false);
    /* No message has so many parts, the whole one is passed over anyway. */
    if (part >= max_parts(in)) return odd(in, BC_INBOX_PAST_PARTS, msg->seq, true);
    if (find(in, msg->seq, part)) return odd(in, BC_INBOX_HELD_ALREADY, msg->seq, true);
    /* Or a long message due next never fits beside what waits behind it, for good. */
    int reserved = in->takes_files ? BC_INBOX_FILE_PARTS : BC_INBOX_RESERVED;
    if (BC_INBOX_HELD - in->used <= (ahead > 0 ? reserved : 0))
        return odd(in, BC_INBOX_NO_ROOM, msg->seq, false);
    if (ahead > 0) (void)odd(in, BC_INBOX_EARLY, msg->seq, true);

    int at = in->unused ? in->unused : ++in->touched;
    bc_inbox_entry_t *spot = &in->held[at - 1];
    if (in->unused) in->unused = spot->link;
    in->used++;

    spot->seq = msg->seq;
    spot->part = part;
    spot->len = (u16)msg->payload_len;
    spot->link = in->first[msg->seq % BC_INBOX_HELD];
    in->first[msg->seq % BC_INBOX_HELD] = (u16)at;
    if (msg->payload_len > 0)
        memcpy(spot->data, msg->payload, (size_t)msg->payload_len);
    return true;
}

/* Give back everything held under the number due next. */
static void release(bc_inbox_t *in)
{
    int i = in->first[in->next % BC_INBOX_HELD];
    while (i) {
        bc_inbox_entry_t *e = &in->held[i - 1];
        int after = e->link;
        e->link = in->unused;
        in->unused = (u16)i;
        in->used--;
        i = after;
    }
    in->first[in->next % BC_INBOX_HELD] = 0;
}

/* Put the message due next together. Its length, 0 if it makes no sense and has to
 * be passed over, or -1 if some of it is still missing. */
static int assemble(bc_inbox_t *in)
{
    const bc_inbox_entry_t *e = find(in, in->next, -1);
    if (e) {
        memcpy(in->whole, e->data, e->len);
        return e->len;
    }

    /* The first part starts with [0][number of parts], the others with [part]. */
    e = find(in, in->next, 0);
    if (!e) return -1;
    int parts = e->len >= 2 ? e->data[1] : 0;
    const int longest = in->takes_files ? BC_INBOX_FILE_WHOLE : BC_INBOX_WHOLE;
    if (parts < 1 || parts > max_parts(in)) return 0;

    int len = 0;
    for (int part = 0; part < parts; part++) {
        int skip = part == 0 ? 2 : 1;
        e = find(in, in->next, part);
        if (!e) return -1;
        if (len + e->len - skip > longest) return 0;
        memcpy(in->whole + len, e->data + skip, (size_t)(e->len - skip));
        len += e->len - skip;
    }
    return len;
}

u8 *bc_inbox_next(bc_inbox_t *in, int *len)
{
    int n;
    while ((n = assemble(in)) >= 0) {
        if (n == 0) (void)odd(in, BC_INBOX_PASSED_OVER, in->next, true);
        release(in);
        in->next++;
        if (n > 0) {
            *len = n;
            return in->whole;
        }
    }
    return NULL;
}
