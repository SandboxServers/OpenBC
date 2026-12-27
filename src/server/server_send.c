#include "openbc/server_state.h"
#include "openbc/server_send.h"
#include "openbc/transport.h"
#include "openbc/cipher.h"
#include "openbc/reliable.h"
#include "openbc/log.h"
#include "openbc/ship_power.h"
#include "openbc/movement.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
#endif

void bc_queue_reliable(int peer_slot, const u8 *payload, int payload_len)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    u16 seq = peer->reliable_seq_out++;

    /* Track for retransmission -- log if queue is full or payload exceeds limit */
    if (!bc_reliable_add(&peer->reliable_out, payload, payload_len,
                         seq, bc_ms_now())) {
        LOG_WARN("send", "reliable retransmit queue full or oversized payload "
                 "(slot=%d len=%d) -- message sent once, no retransmit",
                 peer_slot, payload_len);
    }

    if (!bc_outbox_add_reliable(&peer->outbox, payload, payload_len, seq)) {
        bc_flush_peer(peer_slot);
        if (!bc_outbox_add_reliable(&peer->outbox, payload, payload_len, seq)) {
            LOG_WARN("send", "outbox still full after flush, reliable msg dropped "
                     "(slot=%d seq=%u len=%d)",
                     peer_slot, (unsigned)seq, payload_len);
        }
    }
}

void bc_queue_unreliable(int peer_slot, const u8 *payload, int payload_len)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    if (!bc_outbox_add_unreliable(&peer->outbox, payload, payload_len)) {
        bc_flush_peer(peer_slot);
        if (!bc_outbox_add_unreliable(&peer->outbox, payload, payload_len)) {
            LOG_WARN("send", "outbox still full after flush, unreliable msg dropped "
                     "(slot=%d len=%d)",
                     peer_slot, payload_len);
        }
    }
}

void bc_send_unreliable_direct(const bc_addr_t *to,
                               const u8 *payload, int payload_len)
{
    u8 pkt[BC_MAX_PACKET_SIZE];
    int len = bc_transport_build_unreliable(pkt, sizeof(pkt),
                                            payload, payload_len);
    if (len > 0) {
        bc_packet_t trace;
        if (bc_transport_parse(pkt, len, &trace))
            bc_log_packet_trace(&trace, -1, "SEND");
        alby_cipher_encrypt(pkt, (size_t)len);
        bc_socket_send(&g_socket, to, pkt, len);
    }
}

void bc_flush_peer(int slot)
{
    bc_peer_t *peer = &g_peers.peers[slot];
    if (!bc_outbox_pending(&peer->outbox)) {
        LOG_TRACE("flush", "slot=%d outbox empty (msg_count=%d pos=%d)",
                  slot, peer->outbox.msg_count, peer->outbox.pos);
        return;
    }

    LOG_TRACE("flush", "slot=%d flushing outbox (msg_count=%d pos=%d)",
              slot, peer->outbox.msg_count, peer->outbox.pos);

    u8 pkt[BC_MAX_PACKET_SIZE];
    int len = bc_outbox_flush_to_buf(&peer->outbox, pkt, sizeof(pkt));
    LOG_TRACE("flush", "slot=%d flush_to_buf returned len=%d", slot, len);
    if (len > 0) {
        /* Hex dump raw outbox before encryption */
        {
            char hex[256];
            int hpos = 0;
            int show = len < 80 ? len : 80;
            for (int j = 0; j < show; j++)
                hpos += snprintf(hex + hpos, (size_t)(sizeof(hex) - hpos),
                                  "%02X ", pkt[j]);
            LOG_TRACE("flush", "slot=%d raw: [%s]", slot, hex);
        }
        /* Trace-log outgoing packet before encryption */
        bc_packet_t trace;
        if (bc_transport_parse(pkt, len, &trace))
            bc_log_packet_trace(&trace, slot, "SEND");
        alby_cipher_encrypt(pkt, (size_t)len);
        int sent = bc_socket_send(&g_socket, &peer->addr, pkt, len);
        LOG_TRACE("flush", "slot=%d sent %d/%d bytes", slot, sent, len);
    }
}

/* Both broadcasts skip clients that have not sent NewPlayerInGame yet: they
 * have no mission loaded, and get the current state when they do send it. */
void bc_relay_to_others(int sender_slot, const u8 *payload, int payload_len,
                        bool reliable)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {  /* skip slot 0 = dedi */
        if (i == sender_slot) continue;
        if (g_peers.peers[i].state < PEER_IN_GAME) continue;

        if (reliable) {
            bc_queue_reliable(i, payload, payload_len);
        } else {
            bc_queue_unreliable(i, payload, payload_len);
        }
    }
}

void bc_send_to_all(const u8 *payload, int payload_len, bool reliable)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (g_peers.peers[i].state < PEER_IN_GAME) continue;
        if (reliable)
            bc_queue_reliable(i, payload, payload_len);
        else
            bc_queue_unreliable(i, payload, payload_len);
    }
}

void bc_send_ship_as_it_is(int to_slot, int owner_slot)
{
    /* [03][slot][team][class:4][id:4][species][pos:3f][turn:4f][heading:3 bytes]
     * [speed:f][name][star system][systems...], each text with its length first */
    enum { POS = 12, TURN = 24, HEADING = 40, SPEED = 43, NAME = 47 };
    const bc_peer_t *owner = &g_peers.peers[owner_slot];
    const bc_ship_class_t *cls = g_registry_loaded
        ? bc_registry_get_ship(&g_registry, owner->class_index) : NULL;
    u8 msg[sizeof(owner->spawn_payload)];
    int len = owner->spawn_len, name_len, systems;

    if (len <= 0 || len > (int)sizeof(msg)) return;
    memcpy(msg, owner->spawn_payload, (size_t)len);

    if (cls && owner->has_ship && len > NAME) {
        const bc_ship_state_t *ship = &owner->ship;
        f32 turn[4];
        name_len = msg[NAME];
        systems = NAME + 1 + name_len;
        if (systems < len) systems += 1 + msg[systems];
        if (systems < len) {
            bc_axes_to_quat(ship->fwd, ship->up, turn);
            memcpy(msg + POS, &ship->pos.x, 4);
            memcpy(msg + POS + 4, &ship->pos.y, 4);
            memcpy(msg + POS + 8, &ship->pos.z, 4);
            memcpy(msg + TURN, turn, sizeof(turn));
            if (ship->speed > 0.0f) {
                msg[HEADING] = (u8)(i8)(ship->fwd.x * 127.0f);
                msg[HEADING + 1] = (u8)(i8)(ship->fwd.y * 127.0f);
                msg[HEADING + 2] = (u8)(i8)(ship->fwd.z * 127.0f);
                memcpy(msg + SPEED, &ship->speed, 4);
            }
            int n = bc_ship_build_spawn_health(ship, cls, msg + systems,
                                               (int)sizeof(msg) - systems);
            if (n > 0) len = systems + n;
            else memcpy(msg, owner->spawn_payload, (size_t)len);
        }
    }
    bc_queue_reliable(to_slot, msg, len);
}
