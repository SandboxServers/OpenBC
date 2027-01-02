#include "openbc/server_state.h"
#include "openbc/server_send.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_handshake.h"
#include "openbc/transport.h"
#include "openbc/cipher.h"
#include "openbc/reliable.h"
#include "openbc/log.h"
#include "openbc/game_builders.h"
#include "openbc/ship_power.h"
#include "openbc/movement.h"
#include "server_tel.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
#endif

static void put_message(int peer_slot, const u8 *msg, int len)
{
    bc_outbox_t *outbox = &g_peers.peers[peer_slot].outbox;
    if (bc_outbox_add_message(outbox, msg, len)) return;
    bc_flush_peer(peer_slot);
    bc_outbox_add_message(outbox, msg, len);
}

static bool queue_tracked(int peer_slot, bc_reliable_queue_t *q, u8 type,
                          const u8 *payload, int payload_len)
{
    const bc_reliable_entry_t *e = bc_reliable_add(q, type, payload, payload_len,
                                                   bc_ms_now());
    if (!e) {
        LOG_WARN("send", "slot=%d has %d messages unacknowledged, another of %d bytes "
                 "dropped", peer_slot, q->count, payload_len);
        TEL("msg.dropped", peer_slot, TEL_S("why", "queue full"),
            TEL_N("len", payload_len), TEL_N("waiting", q->count));
        return false;
    }
    bc_stel_queued(type == BC_TRANSPORT_RELIABLE ? "msg.queued" : "msg.queued.system",
                   peer_slot, payload, payload_len, e->seq);
    for (; e; e = e->next) put_message(peer_slot, e->data, e->len);
    return true;
}

/* A stock client's combat music doubles its count of handlers with every ship that is
 * created, until the game stands still. "Mission started" makes it begin again with one:
 * in a multiplayer mission nothing else listens for it. */
static void start_music_afresh(int peer_slot)
{
    u8 msg[32];
    int len = bc_build_python_subsystem_event(msg, sizeof(msg), BC_EVENT_MISSION_START, 0, 0);
    if (len > 0)
        queue_tracked(peer_slot, &g_peers.peers[peer_slot].reliable_out,
                      BC_TRANSPORT_RELIABLE, msg, len);
}

/* 0x03 is always a ship; 0x02 [seat][class:4] is a ship of no player's, or a torpedo. */
static bool creates_ship(const u8 *payload, int len)
{
    if (len < 1) return false;
    if (payload[0] == BC_OP_OBJ_CREATE_TEAM) return true;
    return payload[0] == BC_OP_OBJ_CREATE && len >= 6 && payload[2] == 0x08 &&
           payload[3] == 0x80 && !payload[4] && !payload[5];
}

/* A game that joined during a ship's warp has not been told of it: told then, the
 * original's ship stays without its name for good. Until it arrives, nothing that names
 * it goes to that game. By viewer and seat, the ship's number, or 0. */
static i32 g_unseen[BC_MAX_PLAYERS][BC_SHIP_SLOTS];

static bool names_unseen(int viewer, const u8 *payload, int len)
{
    for (int s = 1; s < bc_ship_slots(); s++) {
        const i32 id = g_unseen[viewer][s];
        for (int i = 0; id && i + 4 <= len; i++)
            if (memcmp(payload + i, &id, 4) == 0) return true;
    }
    return false;
}

void bc_forget_unseen(int viewer)
{
    memset(g_unseen[viewer], 0, sizeof(g_unseen[viewer]));
}

/* The seat is about to announce a new ship, which may have the old one's number: a
 * player who takes a seat counts from its first. */
void bc_forget_unseen_seat(int slot)
{
    for (int v = 1; v < BC_MAX_PLAYERS; v++) g_unseen[v][slot] = 0;
}

/* The ship is out of warp: whoever was not told of it is, holes and all. */
void bc_show_unseen(int slot)
{
    for (int v = 1; v < BC_MAX_PLAYERS; v++) {
        if (g_unseen[v][slot] != g_peers.peers[slot].ship.object_id) continue;
        g_unseen[v][slot] = 0;
        if (g_peers.peers[v].state < PEER_IN_GAME || !bc_send_ship_as_it_is(v, slot))
            continue;
        bc_note_ship_held(v, slot);
        bc_send_holes_of(v, slot);
    }
}

bool bc_queue_reliable(int peer_slot, const u8 *payload, int payload_len)
{
    if (names_unseen(peer_slot, payload, payload_len)) return true;
    /* No ship to a player still loading: the mission's handler for a new ship is
     * already there, the panel it rebuilds is not (it comes with MissionInit), and the
     * script error stops a game in a window for good. Every ship there is goes to them
     * after MissionInit: bc_send_late_join_state(). */
    if ((g_peers.peers[peer_slot].state < PEER_IN_GAME || bc_mission_init_missing(peer_slot)) &&
        creates_ship(payload, payload_len))
        return false;
    bool queued = queue_tracked(peer_slot, &g_peers.peers[peer_slot].reliable_out,
                                BC_TRANSPORT_RELIABLE, payload, payload_len);
    if (queued && g_fresh_music && creates_ship(payload, payload_len))
        start_music_afresh(peer_slot);
    return queued;
}

bool bc_queue_system(int peer_slot, u8 type, const u8 *body, int len)
{
    return queue_tracked(peer_slot, &g_peers.peers[peer_slot].system_out, type, body, len);
}

int bc_put_overdue(bc_reliable_queue_t *q, bc_outbox_t *outbox, u32 now_ms)
{
    int n = 0;
    for (bc_reliable_entry_t *e = bc_reliable_due(q, NULL, now_ms); e;
         e = bc_reliable_due(q, e, now_ms)) {
        if (!bc_outbox_add_message(outbox, e->data, e->len)) break;
        bc_reliable_resent(e, now_ms);
        g_stats.reliable_retransmits++;
        n++;
    }
    return n;
}

/* One packet at a time, oldest first: a player who answers nothing for a while must
 * not cost the others their share of the line. */
void bc_resend_overdue(int peer_slot, u32 now_ms)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    int lost = bc_reliable_give_up(&peer->system_out, now_ms) +
               bc_reliable_give_up(&peer->reliable_out, now_ms);
    if (lost > 0)
        LOG_WARN("send", "slot=%d never acknowledged %d messages, given up",
                 peer_slot, lost);
    if (lost > 0) TEL("msg.giveup", peer_slot, TEL_N("count", lost));
    if (lost > 0) bc_announce_give_up(peer_slot);
    if (!bc_reliable_due(&peer->system_out, NULL, now_ms) &&
        !bc_reliable_due(&peer->reliable_out, NULL, now_ms)) return;

    bc_flush_peer(peer_slot);
    int n = bc_put_overdue(&peer->system_out, &peer->outbox, now_ms) +
            bc_put_overdue(&peer->reliable_out, &peer->outbox, now_ms);
    TEL("msg.resend", peer_slot, TEL_N("count", n),
        TEL_N("waiting", peer->system_out.count + peer->reliable_out.count));
    LOG_TRACE("send", "slot=%d %d messages sent again", peer_slot, n);
    bc_flush_peer(peer_slot);
}

void bc_queue_unreliable(int peer_slot, const u8 *payload, int payload_len)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    if (names_unseen(peer_slot, payload, payload_len)) return;
    if (3 + payload_len > BC_RELIABLE_PART_SIZE) {
        /* Has to go in parts, and those are always reliable, as in the original. */
        bc_queue_reliable(peer_slot, payload, payload_len);
        return;
    }
    bc_stel_queued("msg.queued.unreliable", peer_slot, payload, payload_len, -1);
    if (!bc_outbox_add_unreliable(&peer->outbox, payload, payload_len)) {
        bc_flush_peer(peer_slot);
        if (!bc_outbox_add_unreliable(&peer->outbox, payload, payload_len)) {
            LOG_WARN("send", "outbox still full after flush, unreliable msg dropped "
                     "(slot=%d len=%d)",
                     peer_slot, payload_len);
        }
    }
}

static u32 g_sent_at[BC_MAX_PLAYERS];      /* when each was last sent anything */

void bc_keep_line_alive(int slot, u32 now)
{
    if (now - g_sent_at[slot] < BC_QUIET_LINE_MS) return;
    bc_outbox_add_keepalive(&g_peers.peers[slot].outbox);
    g_sent_at[slot] = now;
}

void bc_flush_with_acks(int slot, u32 now_ms)
{
    bc_peer_t *peer = &g_peers.peers[slot];
    bool other = bc_outbox_pending(&peer->outbox);
    u32 spoke = g_sent_at[slot];
    int again = bc_ack_again_put(&peer->ack_again, &peer->outbox, now_ms);
    bc_flush_peer(slot);
    if (again > 0 && !other) g_sent_at[slot] = spoke;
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
        static u8 plain[BC_MAX_PACKET_SIZE];
        memcpy(plain, pkt, (size_t)len);
        alby_cipher_encrypt(pkt, (size_t)len);
        u64 send_began = bc_tel_on ? bc_us_now() : 0;
        int sent = bc_socket_send(&g_socket, &peer->addr, pkt, len);
        u32 send_us = bc_tel_on ? (u32)(bc_us_now() - send_began) : 0;
        g_sent_at[slot] = bc_ms_now();
        if (sent == len) {          /* not after an error or a full send buffer */
            bc_reliable_on_wire(&peer->system_out, plain, len, g_sent_at[slot]);
            bc_reliable_on_wire(&peer->reliable_out, plain, len, g_sent_at[slot]);
        }
        LOG_TRACE("flush", "slot=%d sent %d/%d bytes", slot, sent, len);
        bc_stel_packet_out(slot, plain, len, sent, send_us);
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

bool bc_send_ship_as_it_is(int to_slot, int owner_slot)
{
    /* [03][slot][team][class:4][id:4][species][pos:3f][turn:4f][heading:3 bytes]
     * [speed:f][name][star system][systems...], each text with its length first */
    /* Create object (0x02), for a ship of the server's, has no team byte. */
    const bc_peer_t *owner = &g_peers.peers[owner_slot];
    const int less = owner->spawn_payload[0] == BC_OP_OBJ_CREATE;
    const int POS = 12 - less, TURN = 24 - less, HEADING = 40 - less,
              SPEED = 43 - less, NAME = 47 - less;
    const bc_ship_class_t *cls = g_registry_loaded
        ? bc_registry_get_ship(&g_registry, owner->class_index) : NULL;
    u8 msg[sizeof(owner->spawn_payload)];
    int len = owner->spawn_len, name_len, systems;

    if (len <= 0 || len > (int)sizeof(msg)) return false;
    if (owner->has_ship && owner->ship.place == BC_PLACE_WARPING) {
        g_unseen[to_slot][owner_slot] = owner->ship.object_id;
        return false;
    }
    /* A ship on the map of an earlier round, or on the way there: a game that joined since
     * has no such map. It hears of the ship when that comes back, and asks for it then. */
    if (owner->has_ship && owner->ship.place >= BC_MAX_PLACES) return false;
    memcpy(msg, owner->spawn_payload, (size_t)len);

    if (cls && owner->has_ship && len > NAME) {
        const bc_ship_state_t *ship = &owner->ship;
        f32 turn[4];
        name_len = msg[NAME];
        systems = NAME + 1 + name_len;
        if (systems < len) {
            /* The region it is in now: the message it was made with names the one it
             * started in. */
            const u8 place = ship->place;
            const int old = msg[systems];
            const int now = place < g_world.place_count
                ? (int)strlen(g_world.places[place]) : 0;
            const int after = systems + 1 + old;
            const bool moved = place != 0 ||        /* or back in the first */
                (after <= len && bc_world_place(&g_world, (const char *)msg + systems + 1, old) > 0);
            if (moved && now > 0 && after <= len &&
                len - old + now <= (int)sizeof(msg)) {
                memmove(msg + systems + 1 + now, msg + after, (size_t)(len - after));
                memcpy(msg + systems + 1, g_world.places[place], (size_t)now);
                msg[systems] = (u8)now;
                len += now - old;
            }
            systems += 1 + msg[systems];
        }
        if (systems < len) {
            bc_axes_to_quat(ship->fwd, ship->up, turn);
            memcpy(msg + POS, &ship->pos.x, 4);
            memcpy(msg + POS + 4, &ship->pos.y, 4);
            memcpy(msg + POS + 8, &ship->pos.z, 4);
            memcpy(msg + TURN, turn, sizeof(turn));
            if (ship->fly_left > 0.0f) {
                /* Said to be moving, a new ship is run on from the game's time zero:
                 * thousands of units out. The updates that follow fly it in. */
                memset(msg + SPEED, 0, 4);
            } else if (ship->speed > 0.0f) {
                msg[HEADING] = (u8)(i8)(ship->fwd.x * 127.0f);
                msg[HEADING + 1] = (u8)(i8)(ship->fwd.y * 127.0f);
                msg[HEADING + 2] = (u8)(i8)(ship->fwd.z * 127.0f);
                memcpy(msg + SPEED, &ship->speed, 4);
            }
            int n = bc_ship_build_spawn_health(ship, cls, msg + systems,
                                               (int)sizeof(msg) - systems);
            if (n > 0) len = systems + n;
            else {
                len = owner->spawn_len;
                memcpy(msg, owner->spawn_payload, (size_t)len);
            }
        }
    }
    /* A map's ship names a seat that is not the reader's, see server_ships.c. */
    if (owner_slot > BC_BASE_SLOT && msg[1] == to_slot - 1) msg[1]--;
    bc_queue_reliable(to_slot, msg, len);
    return true;
}
