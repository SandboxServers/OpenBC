#include "server_rebind.h"

#include "server_random.h"

#include "openbc/cipher.h"
#include "openbc/game_builders.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"
#include "openbc/player_ids.h"
#include "openbc/server_state.h"
#include "openbc/telemetry.h"

#include <string.h>

/*
 * The probe. The original acknowledges every reliable message it receives, with
 * the message's number, and only then looks at the number: one 0x4000 or more
 * past the next it expects is thrown away (TGNetwork::QueueReceivedMessage).
 * So four numbers picked at random far ahead come back only from somebody who
 * received them, and the game does nothing else with them. The numbers are not
 * taken from the seat's counter. The original does not wrap this comparison:
 * a number past 65535 would be kept, so none is sent.
 */

typedef struct {
    bool      asking;
    bc_addr_t addr;                  /* who asks */
    u32       since, sent_ms;
    bool      sent_again;
    u32       arrived;               /* the seat's player when the asking began */
    u16       next;                  /* the seat's counter then */
    u16       seq[BC_REBIND_PROBES];
    unsigned  answered;              /* one bit each */
    int       wrong, other;          /* answers that were no probe's */

    bc_addr_t old;                   /* where the player was before a move */
    u32       old_until;             /* 0: no move to take back */
    u32       moved_arrived;

    u32       not_before, wait;      /* after an asking that failed */
} rebind_t;

static rebind_t g_rebind[BC_MAX_PLAYERS];

void bc_rebind_reset(void) { memset(g_rebind, 0, sizeof(g_rebind)); }

static bool at_or_after(u32 now, u32 when) { return (i32)(now - when) >= 0; }

/* A player who is in, and not one of the server's own. */
static bool may_move(const bc_peer_t *p)
{
    return !p->captain && (p->state == PEER_WAITING || p->state == PEER_LOBBY ||
                           p->state == PEER_IN_GAME);
}

static void failed(rebind_t *r, int slot, u32 now, const char *why)
{
    r->asking = false;
    r->wait = r->wait ? r->wait * 2 : BC_REBIND_WAIT_MS;
    if (r->wait > BC_REBIND_WAIT_MAX) r->wait = BC_REBIND_WAIT_MAX;
    r->not_before = now + r->wait;
    char to[32];
    bc_addr_to_string(&r->addr, to, sizeof(to));
    LOG_WARN("net", "slot=%d: %s did not show it is this player (%s)", slot, to, why);
    TEL("player.move_refused", slot, TEL_WHO("from", to), TEL_S("why", why));
}

static void send_probes(const rebind_t *r)
{
    for (int i = 0; i < BC_REBIND_PROBES; i++) {
        u8 body[16], pkt[32];
        const int n = bc_build_chat(body, (int)sizeof(body), 0, false, "");
        if (n <= 0) return;
        const int len = bc_transport_build_reliable(pkt, (int)sizeof(pkt), body, n, r->seq[i]);
        if (len <= 0) return;
        alby_cipher_encrypt(pkt, (size_t)len);
        bc_socket_send(&g_socket, &r->addr, pkt, len);
    }
}

/* Four different numbers the game will acknowledge and throw away. */
static bool pick(u16 next, u16 out[BC_REBIND_PROBES])
{
    u32 low, span;
    if (next <= 0xFFFF - 0x5000) {          /* far ahead, short of 65536 */
        low = (u32)next + 0x4000;
        span = 0x10000 - low;
        if (span > 0x8000) span = 0x8000;
    } else {                                /* high up: long past is thrown away too */
        low = (u32)next - 0x4000;
        span = 0x2000;
    }
    for (int i = 0; i < BC_REBIND_PROBES;) {
        u8 b[2];
        if (!bc_random_bytes(b, 2)) return false;
        const u16 seq = (u16)(low + (u32)(b[0] | b[1] << 8) % span);
        bool twice = false;
        for (int j = 0; j < i; j++) twice |= out[j] == seq;
        if (!twice) out[i++] = seq;
    }
    return true;
}

/* The answers in a packet from the address being asked. */
static void read_answers(rebind_t *r, const bc_packet_t *pkt)
{
    for (int m = 0; m < pkt->msg_count; m++) {
        const bc_transport_msg_t *msg = &pkt->msgs[m];
        if (msg->type != BC_TRANSPORT_ACK || msg->flags != 0) continue;
        int i = 0;
        while (i < BC_REBIND_PROBES && r->seq[i] != msg->seq) i++;
        if (i < BC_REBIND_PROBES) {
            r->answered |= 1u << i;
            continue;
        }
        /* A moved game also acknowledges again what it got before it moved, all
         * below the counter. Only a number where probes are counts as a guess.
         * High up, probes are behind the counter too, so everything else is
         * counted as well: nobody may try number after number. */
        r->other++;
        const u16 ahead = (u16)(msg->seq - r->next);
        if (ahead >= 0x4000 && ahead < 0xC000) r->wrong++;
    }
}

static void move(int slot, rebind_t *r, u32 now)
{
    bc_peer_t *p = &g_peers.peers[slot];
    char was[32], is[32];
    bc_addr_to_string(&p->addr, was, sizeof(was));
    bc_addr_to_string(&r->addr, is, sizeof(is));
    r->old = p->addr;
    r->old_until = now + BC_REBIND_GRACE_MS;
    r->moved_arrived = p->arrived;
    p->addr = r->addr;
    p->last_recv_time = now;
    r->asking = false;
    r->wait = 0;
    r->not_before = now + BC_REBIND_WAIT_MS;
    LOG_INFO("net", "slot=%d moved from %s to %s", slot, was, is);
    TEL("player.moved", slot, TEL_WHO("from", was), TEL_WHO("to", is));
}

int bc_rebind_packet(const bc_addr_t *from, const bc_packet_t *pkt, u32 now)
{
    /* The old port speaks again just after a move: it was only held up. */
    for (int s = 1; s < BC_MAX_PLAYERS; s++) {
        rebind_t *r = &g_rebind[s];
        bc_peer_t *p = &g_peers.peers[s];
        if (!r->old_until || !bc_addr_equal(from, &r->old)) continue;
        if (at_or_after(now, r->old_until) || p->state == PEER_EMPTY ||
            p->arrived != r->moved_arrived ||
            pkt->direction != (u8)bc_player_id_of(&g_player_ids, s))
            continue;
        p->addr = r->old;
        p->last_recv_time = now;
        r->old_until = 0;
        LOG_INFO("net", "slot=%d spoke from its old port again: moved back", s);
        char back[32];
        bc_addr_to_string(&p->addr, back, sizeof(back));
        TEL("player.moved_back", s, TEL_WHO("to", back));
        return s;
    }

    /* A connect asks for a seat of its own and is never a move. */
    if (pkt->direction == BC_DIR_INIT) return -1;
    for (int m = 0; m < pkt->msg_count; m++)
        if (pkt->msgs[m].type == BC_TRANSPORT_CONNECT ||
            pkt->msgs[m].type == BC_TRANSPORT_DISCONNECT)
            return -1;

    /* The seat: the same address but for the port, and that seat's number. */
    int slot = -1;
    for (int s = 1; s < BC_MAX_PLAYERS && slot < 0; s++) {
        const bc_peer_t *p = &g_peers.peers[s];
        if (p->state != PEER_EMPTY && may_move(p) && p->addr.ip == from->ip &&
            pkt->direction == (u8)bc_player_id_of(&g_player_ids, s))
            slot = s;
    }
    if (slot < 0) return -1;

    rebind_t *r = &g_rebind[slot];
    bc_peer_t *p = &g_peers.peers[slot];
    if (r->asking && (r->arrived != p->arrived)) r->asking = false;
    if (r->asking && at_or_after(now, r->since + BC_REBIND_ASK_MS))
        failed(r, slot, now, "no answer");

    if (!r->asking) {
        if (now - p->last_recv_time < BC_REBIND_QUIET_MS) return -1;
        if (r->not_before && !at_or_after(now, r->not_before)) return -1;
        if (!pick(p->reliable_out.next_seq, r->seq)) return -1;
        r->asking = true;
        r->addr = *from;
        r->since = r->sent_ms = now;
        r->sent_again = false;
        r->arrived = p->arrived;
        r->next = p->reliable_out.next_seq;
        r->answered = 0;
        r->wrong = 0;
        r->other = 0;
        char who[32];
        bc_addr_to_string(from, who, sizeof(who));
        LOG_INFO("net", "slot=%d: %s sends this player's number, asking it", slot, who);
        TEL("player.move_asked", slot, TEL_WHO("from", who));
        send_probes(r);
        return 0;
    }

    /* One asking at a time: a second address waits for this one to end. */
    if (!bc_addr_equal(from, &r->addr)) return -1;

    read_answers(r, pkt);
    if (r->wrong >= BC_REBIND_WRONG || r->other > BC_REBIND_OTHER) {
        failed(r, slot, now, "wrong answers");
        return 0;
    }
    if (r->answered == (1u << BC_REBIND_PROBES) - 1) {
        move(slot, r, now);
        return slot;
    }
    if (!r->sent_again && at_or_after(now, r->sent_ms + BC_REBIND_AGAIN_MS)) {
        r->sent_again = true;
        send_probes(r);
    }
    return 0;
}

void bc_rebind_heard(int slot)
{
    if (slot <= 0 || slot >= BC_MAX_PLAYERS || !g_rebind[slot].asking) return;
    g_rebind[slot].asking = false;
    LOG_INFO("net", "slot=%d spoke from its own port: the other address is not it", slot);
}
