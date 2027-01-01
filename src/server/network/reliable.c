#include "openbc/reliable.h"
#include "openbc/opcodes.h"
#include "openbc/transport.h"
#include "openbc/telemetry.h"
#include <stdlib.h>
#include <string.h>

#define FLAG_RELIABLE  0x8000
#define FLAG_PRIORITY  0x4000   /* on all the transport's own messages */
#define FLAG_PART      0x2000

#define HEADER_SIZE    5        /* type, flags and length, number */
#define MAX_PARTS      255

void bc_reliable_init(bc_reliable_queue_t *q)
{
    memset(q, 0, sizeof(*q));
}

static void free_chain(bc_reliable_entry_t *e)
{
    while (e) {
        bc_reliable_entry_t *next = e->next;
        free(e);
        e = next;
    }
}

void bc_reliable_clear(bc_reliable_queue_t *q)
{
    free_chain(q->first);
    q->first = q->last = NULL;
    q->count = 0;
    q->bytes = 0;
}

/* part: -1 for a whole message. Only part 0 says how many there are. */
static bc_reliable_entry_t *make_entry(u8 type, u16 seq, int part, int parts,
                                       const u8 *payload, int payload_len, u32 now_ms)
{
    int len = HEADER_SIZE + (part >= 0 ? 1 : 0) + (part == 0 ? 1 : 0) + payload_len;
    bc_reliable_entry_t *e = malloc(sizeof(*e) + (size_t)len);
    if (!e) return NULL;

    u16 flags_len = (u16)(FLAG_RELIABLE | len);
    if (type < BC_TRANSPORT_RELIABLE) flags_len |= FLAG_PRIORITY;
    if (part >= 0) flags_len |= FLAG_PART;

    e->next = NULL;
    e->unsent = true;
    e->first_ms = e->sent_ms = now_ms;
    e->wait_ms = BC_RELIABLE_WAIT_STEP_MS;
    e->seq = seq;
    e->part = (i16)part;
    e->len = len;

    u8 *p = e->data;
    *p++ = type;
    *p++ = (u8)(flags_len & 0xFF);
    *p++ = (u8)(flags_len >> 8);
    *p++ = (u8)(seq & 0xFF);
    *p++ = (u8)(seq >> 8);
    if (part >= 0) *p++ = (u8)part;
    if (part == 0) *p++ = (u8)parts;
    if (payload_len > 0) memcpy(p, payload, (size_t)payload_len);
    return e;
}

/* Why a message was not queued. Always NULL, for its caller to return. */
static const bc_reliable_entry_t *refused(const bc_reliable_queue_t *q, const char *why,
                                          int len)
{
    TEL("msg.refused", -1, TEL_S("why", why), TEL_N("len", len),
        TEL_N("waiting", q->count), TEL_N("waiting_bytes", q->bytes));
    return NULL;
}

const bc_reliable_entry_t *bc_reliable_add(bc_reliable_queue_t *q, u8 type,
                                           const u8 *payload, int payload_len,
                                           u32 now_ms)
{
    if (payload_len < 0) return NULL;

    int parts = 1;
    bool split = HEADER_SIZE + payload_len > BC_RELIABLE_PART_SIZE;
    if (split) {
        /* The first part has one byte less, for the number of parts. */
        const int room = BC_RELIABLE_PART_SIZE - HEADER_SIZE - 1;
        if (type < BC_TRANSPORT_RELIABLE || payload_len > MAX_PARTS * room - 1)
            return refused(q, "too long", payload_len);
        parts = (payload_len + 1 + room - 1) / room;
    }

    /* All of it or nothing */
    bc_reliable_entry_t *chain = NULL, *tail = NULL;
    int bytes = 0;
    for (int part = 0, from = 0; part < parts; part++) {
        int n = payload_len - from;
        if (split) {
            int room = BC_RELIABLE_PART_SIZE - HEADER_SIZE - (part == 0 ? 2 : 1);
            if (n > room) n = room;
        }
        bc_reliable_entry_t *e = make_entry(type, q->next_seq, split ? part : -1, parts,
                                            payload_len > 0 ? payload + from : NULL,
                                            n, now_ms);
        if (!e) {
            free_chain(chain);
            return refused(q, "no memory", payload_len);
        }
        if (tail) tail->next = e;
        else chain = e;
        tail = e;
        from += n;
        bytes += e->len;
    }
    if (q->count + parts > BC_RELIABLE_MAX_ENTRIES ||
        q->bytes + bytes > BC_RELIABLE_MAX_BYTES) {
        free_chain(chain);
        return refused(q, "queue full", payload_len);
    }

    if (q->last) q->last->next = chain;
    else q->first = chain;
    q->last = tail;
    q->count += parts;
    q->bytes += bytes;
    q->next_seq++;
    return chain;
}

static void unlink_entry(bc_reliable_queue_t *q, bc_reliable_entry_t *before,
                         bc_reliable_entry_t *e)
{
    if (before) before->next = e->next;
    else q->first = e->next;
    if (q->last == e) q->last = before;
    q->count--;
    q->bytes -= e->len;
    free(e);
}

bool bc_reliable_ack(bc_reliable_queue_t *q, u16 seq, int part)
{
    bc_reliable_entry_t *before = NULL;
    for (bc_reliable_entry_t *e = q->first; e; before = e, e = e->next) {
        if (e->seq == seq && e->part == part) {
            unlink_entry(q, before, e);
            return true;
        }
    }
    return false;
}

/* One of the packet's messages is this one, header with its number and part included.
 * Only where a message begins: what another one holds is its own affair. */
static bool carries(const bc_packet_t *pkt, const u8 *end, const bc_reliable_entry_t *e)
{
    for (int i = 0; i < pkt->msg_count; i++) {
        const bc_transport_msg_t *m = &pkt->msgs[i];
        if (m->type != e->data[0] || !m->payload) continue;
        const int header = m->type != BC_TRANSPORT_RELIABLE ? 2
                         : m->flags & 0x80 ? HEADER_SIZE : 3;
        const u8 *start = m->payload - header;
        if (end - start >= e->len && memcmp(start, e->data, (size_t)e->len) == 0)
            return true;
    }
    return false;
}

void bc_reliable_on_wire(bc_reliable_queue_t *q, const u8 *packet, int len, u32 now_ms)
{
    static bc_packet_t pkt;               /* too large for the stack; one thread */
    bool read = false;
    for (bc_reliable_entry_t *e = q->first; e; e = e->next) {
        if (!e->unsent) continue;
        if (!read && !bc_transport_parse(packet, len, &pkt)) return;
        read = true;
        if (!carries(&pkt, packet + len, e)) continue;
        e->unsent = false;
        e->first_ms = e->sent_ms = now_ms;
    }
}

bc_reliable_entry_t *bc_reliable_due(const bc_reliable_queue_t *q,
                                     const bc_reliable_entry_t *after, u32 now_ms)
{
    bc_reliable_entry_t *e = after ? after->next : q->first;
    /* Signed: a message queued just now may be younger than the caller's clock. */
    while (e && (i32)(now_ms - e->sent_ms) < (i32)e->wait_ms) e = e->next;
    return e;
}

void bc_reliable_resent(bc_reliable_entry_t *e, u32 now_ms)
{
    e->sent_ms = now_ms;
    e->wait_ms += BC_RELIABLE_WAIT_STEP_MS;
    if (e->wait_ms > BC_RELIABLE_WAIT_MAX_MS) e->wait_ms = BC_RELIABLE_WAIT_STEP_MS;
    TEL("msg.wait", -1, TEL_N("type", e->data[0]), TEL_N("seq", e->seq),
        TEL_N("part", e->part), TEL_N("wait_ms", e->wait_ms),
        TEL_N("age_ms", now_ms - e->first_ms));
}

int bc_reliable_give_up(bc_reliable_queue_t *q, u32 now_ms)
{
    int dropped = 0;
    /* Oldest first, so the first young one ends it. */
    while (q->first &&
           (i32)(now_ms - q->first->first_ms) > BC_RELIABLE_GIVE_UP_MS) {
        TEL("msg.given_up", -1, TEL_N("type", q->first->data[0]), TEL_N("seq", q->first->seq),
            TEL_N("part", q->first->part), TEL_N("age_ms", now_ms - q->first->first_ms));
        unlink_entry(q, NULL, q->first);
        dropped++;
    }
    return dropped;
}
