#include "openbc/server_door.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_state.h"
#include "openbc/server_send.h"
#include "openbc/server_handshake.h"
#include "openbc/cipher.h"
#include "openbc/handshake.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"
#include "openbc/reliable.h"

#include <string.h>

#define MAX_GUESTS        16

typedef struct {
    bool      used;
    bool      gone;           /* has said goodbye */
    bc_addr_t addr;
    u32       key;            /* of the attempt that was refused */
    u32       heard_ms;       /* last packet, or the goodbye if gone */
    bc_reliable_queue_t out;
} guest_t;

static guest_t g_guests[MAX_GUESTS];

/* Messages below 0x32: [flags][number:u16][...]. */
static bool is_reliable_system(const bc_transport_msg_t *m)
{
    return m->type < BC_TRANSPORT_RELIABLE && m->type != BC_TRANSPORT_ACK &&
           m->payload_len >= 3 && (m->payload[0] & 0x80) != 0;
}

static bool is_goodbye(const bc_transport_msg_t *m)
{
    return m->type == BC_TRANSPORT_CONNECT_ACK || m->type == BC_TRANSPORT_DISCONNECT;
}

u32 bc_connect_key(const bc_transport_msg_t *msg)
{
    /* [flags][number:u16][ip:4][key:4][password utf-16] */
    if (msg->type != BC_TRANSPORT_CONNECT || msg->payload_len < 11) return 0;
    const u8 *p = msg->payload + 7;
    return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

/* Take in what somebody on the way out sends: strike off what they acknowledge and
 * acknowledge what they want acknowledged, but do nothing with it.
 * Returns whether they said goodbye. */
static bool take_in(const bc_packet_t *pkt, bc_reliable_queue_t *out, bc_outbox_t *reply)
{
    bool goodbye = false;
    for (int i = 0; i < pkt->msg_count; i++) {
        const bc_transport_msg_t *m = &pkt->msgs[i];
        if (m->type == BC_TRANSPORT_ACK) {
            if (m->flags & 0x02) bc_reliable_ack(out, m->seq, -1);
        } else if (is_reliable_system(m)) {
            bc_outbox_add_ack(reply, (u16)(m->payload[1] | (m->payload[2] << 8)), 0x02);
        } else if (m->type == BC_TRANSPORT_RELIABLE && (m->flags & 0x80)) {
            if ((m->flags & BC_RELIABLE_FLAG_FRAGMENT) && m->payload_len >= 1)
                bc_outbox_add_fragment_ack(reply, m->seq, m->payload[0]);
            else
                bc_outbox_add_ack(reply, m->seq, 0x00);
        }
        if (is_goodbye(m)) goodbye = true;
    }
    return goodbye;
}

/* --- Without a seat --- */

static guest_t *find_guest(const bc_addr_t *addr)
{
    for (int i = 0; i < MAX_GUESTS; i++)
        if (g_guests[i].used && bc_addr_equal(&g_guests[i].addr, addr))
            return &g_guests[i];
    return NULL;
}

static void forget_guest(guest_t *g)
{
    bc_reliable_clear(&g->out);
    memset(g, 0, sizeof(*g));
}

/* NULL if too many are being turned away already. */
static guest_t *new_guest(const bc_addr_t *addr, u32 key)
{
    guest_t *g = find_guest(addr), *leaver = NULL;
    for (int i = 0; i < MAX_GUESTS && !g; i++) {
        if (!g_guests[i].used) g = &g_guests[i];
        else if (g_guests[i].gone && !leaver) leaver = &g_guests[i];
    }
    if (!g) g = leaver;
    if (!g) return NULL;
    forget_guest(g);
    g->used = true;
    g->addr = *addr;
    g->key = key;
    g->heard_ms = bc_ms_now();
    return g;
}

void bc_refuse_at_door(const bc_addr_t *from, u32 key, u8 reason)
{
    guest_t *g = new_guest(from, key);
    if (!g) return;             /* the client asks again in a second */

    /* Who is banned or has the wrong password is not answered at all but told to go,
     * with the ID that stands for everybody, as by the original. The others have been
     * let in as far as the original's network is concerned: they get an ID first, and
     * a client believes a boot that has it in it. */
    const bool outright = reason == BC_BOOT_BANNED || reason == BC_BOOT_WRONG_PASSWORD;
    const u8 id = outright ? 0xFF : (u8)(BC_FIRST_GUEST_ID + (int)(g - g_guests));
    const u8 boot[2] = { reason, id };
    u32 now = bc_ms_now();
    const bc_reliable_entry_t *welcome =
        outright ? NULL : bc_reliable_add(&g->out, BC_TRANSPORT_CONNECT, &id, 1, now);
    const bc_reliable_entry_t *refusal =
        bc_reliable_add(&g->out, BC_TRANSPORT_BOOT, boot, (int)sizeof(boot), now);

    bc_outbox_t packet;
    bc_outbox_init(&packet);
    bc_outbox_add_ack(&packet, 0, 0x02);      /* its connect message, always the first */
    if (welcome) bc_outbox_add_message(&packet, welcome->data, welcome->len);
    if (refusal) bc_outbox_add_message(&packet, refusal->data, refusal->len);
    bc_outbox_flush(&packet, &g_socket, from);
}

void bc_remember_leaver(const bc_addr_t *addr, u32 key)
{
    guest_t *g = new_guest(addr, key);
    if (g) g->gone = true;
}

bool bc_door_packet(const bc_addr_t *from, const bc_packet_t *pkt)
{
    guest_t *g = find_guest(from);
    if (!g) return false;

    for (int i = 0; i < pkt->msg_count; i++) {
        if (pkt->msgs[i].type != BC_TRANSPORT_CONNECT) continue;
        u32 key = bc_connect_key(&pkt->msgs[i]);
        if (key != g->key || (g->gone && key == 0)) {
            forget_guest(g);    /* the same player, trying again */
            return false;
        }
    }

    bc_outbox_t reply;
    bc_outbox_init(&reply);
    bool goodbye = take_in(pkt, &g->out, &reply);
    bc_outbox_flush(&reply, &g_socket, from);
    if (goodbye && !g->gone) {
        g->gone = true;
        bc_reliable_clear(&g->out);
        g->heard_ms = bc_ms_now();
    }
    if (!g->gone) g->heard_ms = bc_ms_now();
    return true;
}

/* Unknown senders are answered no faster than this, an address at a time: a
 * client asks once a second until it is answered. */
#define GOODBYE_GAP_MS    500
#define GOODBYE_ADDRESSES 32

static struct { u32 ip, at_ms; bool used; } g_goodbyes[GOODBYE_ADDRESSES];

/* True, and remembered, if this address may be answered now. An address keeps its
 * place for the whole gap: while every place is taken, no other address is answered. */
static bool may_answer(u32 ip, u32 now_ms)
{
    int place = -1;
    for (int i = 0; i < GOODBYE_ADDRESSES; i++) {
        if (!g_goodbyes[i].used || now_ms - g_goodbyes[i].at_ms >= GOODBYE_GAP_MS)
            place = i;
        else if (g_goodbyes[i].ip == ip)
            return false;
    }
    if (place < 0) return false;
    g_goodbyes[place].ip = ip;
    g_goodbyes[place].at_ms = now_ms;
    g_goodbyes[place].used = true;
    return true;
}

bool bc_door_goodbye(const bc_addr_t *from, const bc_packet_t *pkt)
{
    for (int i = 0; i < pkt->msg_count; i++) {
        const bc_transport_msg_t *m = &pkt->msgs[i];
        if (!is_goodbye(m) || !is_reliable_system(m)) continue;
        const bool may = may_answer(from->ip, bc_ms_now());
        { void bc_diag(const char *, ...); bc_diag("%u may_answer %08x:%u -> %d", (unsigned)bc_ms_now(), (unsigned)from->ip, from->port, may); }
        if (may) {
            /* One acknowledgement, whatever else the packet holds: 6 bytes, and no
             * goodbye comes in fewer than 7. */
            bc_outbox_t reply;
            bc_outbox_init(&reply);
            bc_outbox_add_ack(&reply, (u16)(m->payload[1] | (m->payload[2] << 8)), 0x02);
            bc_outbox_flush(&reply, &g_socket, from);
        }
        return true;
    }
    return false;
}

void bc_door_tick(u32 now_ms)
{
    for (int i = 0; i < MAX_GUESTS; i++) {
        guest_t *g = &g_guests[i];
        if (!g->used) continue;
        i32 limit = g->gone ? BC_LEAVE_LIMIT_MS : BC_SILENCE_LIMIT_MS;
        if ((i32)(now_ms - g->heard_ms) > limit) {
            forget_guest(g);
            continue;
        }
        bc_outbox_t packet;
        bc_outbox_init(&packet);
        if (bc_put_overdue(&g->out, &packet, now_ms) > 0)
            bc_outbox_flush(&packet, &g_socket, &g->addr);
    }
}

/* --- With a seat --- */

void bc_boot_peer(int slot, u8 reason)
{
    if (slot < 1 || slot >= BC_MAX_PLAYERS) return;
    const u8 boot[2] = { reason, (u8)bc_player_id_of(&g_player_ids, slot) };
    bc_queue_system(slot, BC_TRANSPORT_BOOT, boot, (int)sizeof(boot));
    bc_flush_peer(slot);
    bc_let_go_beams(slot);
    g_peers.peers[slot].state = PEER_REFUSED;
    g_peers.peers[slot].state_time = bc_ms_now();
}

void bc_throw_out(int slot)
{
    if (slot < 1 || slot >= BC_MAX_PLAYERS) return;
    /* The others hear of it too, and take the player off their lists. */
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (i != slot && g_peers.peers[i].state >= PEER_WAITING)
            bc_tell_thrown_out(i, slot, BC_BOOT_BY_HOST);
    bc_boot_peer(slot, BC_BOOT_BY_HOST);
}

/* Whether that is how the name can be typed: '_' for a space, '?' for what no
 * keyboard has. */
static bool typed_as(const char *name, const char *typed)
{
    while (*name && (*name == *typed || (*name == ' ' && *typed == '_') ||
                     (*typed == '?' && ((u8)*name < 0x20 || (u8)*name > 0x7e)))) {
        name++;
        typed++;
    }
    return !*name && !*typed;
}

bool bc_boot_by_name(const char *name)
{
    int found = 0, like_it = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        const bc_peer_t *peer = &g_peers.peers[i];
        if (peer->state < PEER_WAITING || peer->state == PEER_REFUSED) continue;
        if (strcmp(peer->name, name) == 0) {        /* no two have the same */
            found = i;
            like_it = 1;
            break;
        }
        if (typed_as(peer->name, name)) {
            found = i;
            like_it++;
        }
    }
    if (like_it > 1)
        LOG_WARN("net", "\"%s\" may be any of %d players: nobody was thrown out", name,
                 like_it);
    if (like_it != 1) return false;
    LOG_INFO("net", "slot=%d %s thrown out by the owner", found, g_peers.peers[found].name);
    bc_throw_out(found);
    return true;
}

void bc_waiting_tick(u32 now_ms)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        bc_peer_t *peer = &g_peers.peers[i];
        i32 since = (i32)(now_ms - peer->state_time);

        if (peer->state == PEER_REFUSED && since > BC_SILENCE_LIMIT_MS) {
            LOG_INFO("net", "slot=%d was refused and did not leave", i);
            bc_handle_peer_disconnect(i, false);
        }
        if (peer->state != PEER_WAITING) continue;

        if (g_accept_new_players) {
            bc_start_checksums(i);
        } else if (since >= BC_ROUND_WAIT_MS) {
            LOG_INFO("net", "slot=%d waited in vain for the next round", i);
            bc_boot_peer(i, BC_BOOT_TIMED_OUT);
        } else if (since / 1000 % 5 == 0) {
            /* A client that hears nothing for 45 seconds gives up by itself. */
            bc_outbox_add_keepalive(&peer->outbox);
        }
    }
}

/* --- The server stops --- */

static bool g_answered[BC_MAX_PLAYERS];   /* said goodbye in return */
static u32  g_goodbye_ms;

/* A client answers our goodbye with its own in the same packet. One that only
 * acknowledges (no stock client) is not waited for longer than this. */
#define ANSWER_WAIT_MS  1000

void bc_goodbye_start(u32 now_ms)
{
    /* [player ID][ip:4], and clients look only at the ID: the host's ends the game */
    const u8 body[5] = { BC_HOST_PLAYER_ID, 0, 0, 0, 0 };

    memset(g_answered, 0, sizeof(g_answered));
    g_goodbye_ms = now_ms;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (g_peers.peers[i].state == PEER_EMPTY) continue;
        bc_queue_system(i, BC_TRANSPORT_CONNECT_ACK, body, (int)sizeof(body));
        bc_flush_peer(i);
        LOG_INFO("shutdown", "Told slot %d that the server stops", i);
    }
}

bool bc_goodbye_step(u32 now_ms)
{
    u8 buf[2048];
    bc_addr_t from;
    int len;

    while ((len = bc_socket_recv(&g_socket, &from, buf, sizeof(buf))) > 0) {
        bc_packet_t pkt;
        int slot = bc_peers_find(&g_peers, &from);
        if (slot < 1) continue;
        alby_cipher_decrypt(buf, (size_t)len);
        if (!bc_transport_parse(buf, len, &pkt)) continue;
        bc_log_packet_trace(&pkt, slot, "RECV");
        if (take_in(&pkt, &g_peers.peers[slot].system_out, &g_peers.peers[slot].outbox))
            g_answered[slot] = true;
        bc_flush_peer(slot);
    }

    bool done = true;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        bc_peer_t *peer = &g_peers.peers[i];
        if (peer->state == PEER_EMPTY || g_answered[i]) continue;
        bc_resend_overdue(i, now_ms);
        if (peer->system_out.count > 0 ||
            (i32)(now_ms - g_goodbye_ms) < ANSWER_WAIT_MS) done = false;
    }
    return done;
}
