#include "openbc/server_state.h"
#include "openbc/server_send.h"
#include "openbc/server_handshake.h"
#include "openbc/transport.h"
#include "openbc/cipher.h"
#include "openbc/opcodes.h"
#include "openbc/handshake.h"
#include "openbc/reliable.h"
#include "openbc/master.h"
#include "openbc/game_events.h"
#include "openbc/game_builders.h"
#include "openbc/player_ids.h"
#include "openbc/ship_state.h"
#include "openbc/event_bus.h"
#include "openbc/log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
#endif

static int find_reconnect_score_by_name(const char *name)
{
    if (!name || name[0] == '\0') return -1;
    for (int i = 0; i < BC_MAX_PLAYERS; i++) {
        if (!g_reconnect_scores[i].valid) continue;
        if (strcmp(g_reconnect_scores[i].name, name) == 0) return i;
    }
    return -1;
}

static int reserve_reconnect_score_slot(const char *name)
{
    int idx = find_reconnect_score_by_name(name);
    if (idx >= 0) return idx;

    for (int i = 0; i < BC_MAX_PLAYERS; i++) {
        if (!g_reconnect_scores[i].valid) return i;
    }

    return 0; /* Overwrite oldest slot if cache is full. */
}

static void clear_slot_score_state(int slot)
{
    if (slot <= 0 || slot >= BC_MAX_PLAYERS) return;
    g_player_scores[slot] = 0;
    g_player_kills[slot] = 0;
    g_player_deaths[slot] = 0;
    g_player_teams[slot] = BC_TEAM_NONE;
    memset(g_damage_ledger[slot], 0, sizeof(g_damage_ledger[slot]));
    for (int t = 0; t < BC_MAX_PLAYERS; t++) {
        g_damage_ledger[t][slot].shield_damage = 0.0f;
        g_damage_ledger[t][slot].hull_damage = 0.0f;
    }
}

static void store_reconnect_score(int slot)
{
    if (slot <= 0 || slot >= BC_MAX_PLAYERS) return;
    const char *name = g_peers.peers[slot].name;
    if (!name || name[0] == '\0') return;

    int idx = reserve_reconnect_score_slot(name);
    bc_reconnect_score_t *saved = &g_reconnect_scores[idx];

    saved->valid = true;
    snprintf(saved->name, sizeof(saved->name), "%s", name);
    saved->score = g_player_scores[slot];
    saved->kills = g_player_kills[slot];
    saved->deaths = g_player_deaths[slot];
    saved->team_id = g_player_teams[slot];
    if (saved->team_id == BC_TEAM_NONE && g_peers.peers[slot].has_ship)
        saved->team_id = g_peers.peers[slot].ship.team_id;
    saved->old_slot = slot;
}

void bc_try_restore_reconnect_score(int slot, const char *name)
{
    if (slot <= 0 || slot >= BC_MAX_PLAYERS) return;
    int idx = find_reconnect_score_by_name(name);
    if (idx < 0) return;

    bc_reconnect_score_t *saved = &g_reconnect_scores[idx];
    int old_slot = saved->old_slot;

    g_player_scores[slot] = saved->score;
    g_player_kills[slot] = saved->kills;
    g_player_deaths[slot] = saved->deaths;
    g_player_teams[slot] = saved->team_id;

    g_peers.peers[slot].score = saved->score;
    g_peers.peers[slot].kills = saved->kills;
    g_peers.peers[slot].deaths = saved->deaths;

    if (old_slot > 0 && old_slot < BC_MAX_PLAYERS &&
        old_slot != slot &&
        g_peers.peers[old_slot].state == PEER_EMPTY) {
        clear_slot_score_state(old_slot);
    }

    saved->valid = false;

    i32 player_id = bc_player_id_from_peer_slot(slot);
    if (bc_is_valid_player_id(player_id)) {
        u8 score_buf[32];
        int slen = g_team_mode
                 ? bc_build_score_init(score_buf, sizeof(score_buf),
                                       player_id,
                                       g_player_kills[slot],
                                       g_player_deaths[slot],
                                       g_player_scores[slot],
                                       g_player_teams[slot])
                 : bc_build_score(score_buf, sizeof(score_buf),
                                  player_id,
                                  g_player_kills[slot],
                                  g_player_deaths[slot],
                                  g_player_scores[slot]);
        if (slen > 0) bc_send_to_all(score_buf, slen, true);
    }

    if (g_team_mode) {
        for (int team = 0; team < 2; team++) {
            u8 team_buf[16];
            int tlen = bc_build_team_score(team_buf, sizeof(team_buf),
                                            (u8)team,
                                            g_team_kills[team],
                                            g_team_scores[team]);
            if (tlen > 0) bc_send_to_all(team_buf, tlen, true);
        }
    }

    LOG_INFO("handshake",
             "Restored score for reconnecting player '%s' to slot %d "
             "(kills=%d deaths=%d score=%d)",
             name, slot,
             g_player_kills[slot],
             g_player_deaths[slot],
             g_player_scores[slot]);
}

static void send_checksum_request(int peer_slot, int round)
{
    u8 payload[256];
    int payload_len = bc_checksum_request_build(payload, sizeof(payload), round);
    if (payload_len > 0) {
        LOG_DEBUG("handshake", "slot=%d sending checksum request round %d",
                  peer_slot, round);
        bc_queue_reliable(peer_slot, payload, payload_len);
        /* Flush immediately -- stock dedi sends ACK + next ChecksumReq in
         * one packet within 1ms of receiving the response.  Waiting for the
         * 100ms tick would add unnecessary latency during handshake. */
        bc_flush_peer(peer_slot);
    }
}

/* Bring a joining client up to date: current scores, then every ship already
 * in the game.  Must follow MissionInit (docs/network-flows/join-flow.md). */
/* Identity messages share a sequence with the connect answer, which is 0, and
 * the echo of the player's own identity, which is 1. */
#define FIRST_IDENTITY_SEQ 2

static void queue_identity(int to, const u8 *body, int len)
{
    bc_outbox_t *outbox = &g_peers.peers[to].outbox;
    if (bc_outbox_add_keepalive_data(outbox, body, len)) return;
    bc_flush_peer(to);
    bc_outbox_add_keepalive_data(outbox, body, len);
}

static void introduce(int to, int about)
{
    bc_peer_t *peer = &g_peers.peers[to];
    const bc_peer_t *who = &g_peers.peers[about];
    u8 body[sizeof(who->keepalive_data) + 2];
    int len = who->keepalive_len;
    u16 seq = (u16)(FIRST_IDENTITY_SEQ + peer->identities_sent++);

    /* [flags][seq:u16][wire slot][ip:4][name utf-16, ends with a zero] */
    memcpy(body, who->keepalive_data, (size_t)len);
    body[0] = 0xC0;
    body[1] = (u8)seq;
    body[2] = (u8)(seq >> 8);
    body[3] = (u8)(about + 1);
    if (body[len - 2] != 0 || body[len - 1] != 0) {
        body[len++] = 0;
        body[len++] = 0;
    }

    LOG_DEBUG("handshake", "slot=%d introducing slot %d", to, about);
    if (!bc_reliable_add(&peer->identity_out, body, len, seq,
                         bc_ms_now()))
        LOG_WARN("handshake", "slot=%d introduction of slot %d sent only once",
                 to, about);
    queue_identity(to, body, len);
}

/* A stock client knows only the players it has been introduced to.  Our server
 * used to echo each player's own identity and nobody else's, then announce the
 * others by slot number (0x17); real clients stopped at that point.
 * Everyone is introduced while the newcomer is still connecting, so this is
 * done long before the first 0x17 or ship that mentions them. */
void bc_learn_identity(int slot, const u8 *body, int len)
{
    bc_peer_t *peer = &g_peers.peers[slot];
    const int room = (int)sizeof(peer->keepalive_data);
    bool first = peer->keepalive_len == 0;

    if (peer->renamed && !first) return;     /* the old name does not come back */
    if (body && len >= 10) {
        int n = len < room ? len : room;
        memcpy(peer->keepalive_data, body, (size_t)n);
        if (n < len) {                       /* very long name: cut it short */
            peer->keepalive_data[room - 2] = 0;
            peer->keepalive_data[room - 1] = 0;
        }
        peer->keepalive_len = n;
    } else if (first) {
        u8 *d = peer->keepalive_data;
        d[0] = 0xC0;
        d[1] = 0x01;
        d[2] = 0x00;
        d[3] = (u8)(slot + 1);
        memcpy(d + 4, &peer->addr.ip, 4);
        d[8] = 'P';  d[9] = 0;
        d[10] = (u8)('0' + slot);  d[11] = 0;
        d[12] = 0;   d[13] = 0;
        peer->keepalive_len = 14;
    }
    if (!first) return;
    if (peer->renamed) {
        u8 *d = peer->keepalive_data + 8;
        int n = 0;
        for (const char *c = peer->name; *c && 8 + 2 * n + 4 <= room; c++, n++) {
            d[2 * n] = (u8)*c;
            d[2 * n + 1] = 0;
        }
        d[2 * n] = d[2 * n + 1] = 0;
        peer->keepalive_len = 8 + 2 * n + 2;
    }

    queue_identity(slot, peer->keepalive_data, peer->keepalive_len);
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (i == slot || g_peers.peers[i].state < PEER_CHECKSUMMING ||
            g_peers.peers[i].keepalive_len == 0)
            continue;
        introduce(slot, i);
        introduce(i, slot);
    }
}

void bc_resend_identities(int slot, u32 now_ms)
{
    bc_reliable_queue_t *q = &g_peers.peers[slot].identity_out;
    int idx;
    while ((idx = bc_reliable_check_retransmit(q, now_ms)) >= 0) {
        const bc_reliable_entry_t *e = &q->entries[idx];
        if (e->retries >= BC_RELIABLE_MAX_RETRIES) {
            LOG_WARN("handshake", "slot=%d never acknowledged who slot %d is",
                     slot, e->payload[3] - 1);
            bc_reliable_ack(q, e->seq);
            continue;
        }
        g_stats.reliable_retransmits++;
        queue_identity(slot, e->payload, e->payload_len);
    }
}

void bc_send_late_join_state(int peer_slot)
{
    /* Send join score sync.
     * FFA: one SCORE (0x37) per active player.
     * Team modes: one SCORE_INIT (0x3F) per active player + TEAM_SCORE (0x40) per team. */
    {
        int sent = 0;
        for (int i = 1; i < BC_MAX_PLAYERS; i++) {
            /* A new player is not on the list yet, so gets no score of their own.
             * One who came back does. */
            if (i == peer_slot && g_player_kills[i] == 0 &&
                g_player_deaths[i] == 0 && g_player_scores[i] == 0) continue;
            if (g_peers.peers[i].state >= PEER_IN_GAME) {
                i32 player_id = bc_player_id_from_peer_slot(i);
                if (!bc_is_valid_player_id(player_id)) {
                    LOG_WARN("handshake", "slot=%d skipping Score for invalid peer slot %d",
                             peer_slot, i);
                    continue;
                }
                u8 score_buf[32];
                int slen;
                if (g_team_mode) {
                    slen = bc_build_score_init(score_buf, sizeof(score_buf),
                                                player_id,
                                                g_player_kills[i],
                                                g_player_deaths[i],
                                                g_player_scores[i],
                                                g_player_teams[i]);
                } else {
                    slen = bc_build_score(score_buf, sizeof(score_buf),
                                           player_id,
                                           g_player_kills[i],
                                           g_player_deaths[i],
                                           g_player_scores[i]);
                }
                if (slen > 0) {
                    bc_queue_reliable(peer_slot, score_buf, slen);
                    sent++;
                }
            }
        }
        if (sent > 0 || g_team_mode) {
            LOG_DEBUG("handshake", "slot=%d sending %s sync for %d players",
                      peer_slot, g_team_mode ? "team score" : "score", sent);
        }

        if (g_team_mode) {
            for (int team = 0; team < 2; team++) {
                u8 team_buf[16];
                int tlen = bc_build_team_score(team_buf, sizeof(team_buf),
                                                (u8)team,
                                                g_team_kills[team],
                                                g_team_scores[team]);
                if (tlen > 0) bc_queue_reliable(peer_slot, team_buf, tlen);
            }
        }
    }

    /* Forward cached ObjCreateTeam for every already-spawned ship */
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (i == peer_slot) continue;
        bc_peer_t *other = &g_peers.peers[i];
        if (other->state >= PEER_IN_GAME && other->has_ship && other->spawn_len > 0) {
            bc_send_ship_as_it_is(peer_slot, i);
            LOG_DEBUG("handshake", "slot=%d forwarding spawn from slot %d (%d bytes)",
                      peer_slot, i, other->spawn_len);
        }
    }
}

static void send_settings_and_gameinit(int peer_slot)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    u8 payload[512];
    int len;

    /* Opcode 0x28 -- sent before Settings (observed in all stock dedi traces).
     * Purpose unclear (possibly "checksum exchange complete" signal).
     * Wire format: 1 byte, just the opcode, no payload. */
    payload[0] = BC_OP_UNKNOWN_28;
    bc_queue_reliable(peer_slot, payload, 1);
    LOG_DEBUG("handshake", "slot=%d sending opcode 0x28", peer_slot);

    /* Settings (opcode 0x00) -- reliable.
     * Player slot in Settings is the game-level slot (0-based), not the
     * network peer index. Stock dedi sends slot=0 for first joiner.
     * peer_slot 1 -> game_slot 0, peer_slot 2 -> game_slot 1, etc. */
    u8 game_slot = (u8)(peer_slot > 0 ? peer_slot - 1 : 0);
    len = bc_settings_build(payload, sizeof(payload),
                            g_game_time, g_collision_dmg, false,
                            game_slot, g_map_name,
                            peer->renamed ? peer->name : NULL);
    if (len > 0) {
        LOG_DEBUG("handshake", "slot=%d sending Settings (game_slot=%d, map=%s)",
                  peer_slot, game_slot, g_map_name);
        bc_queue_reliable(peer_slot, payload, len);
    }

    /* UICollisionSetting (0x16) is NOT sent during handshake -- collision
     * is already in the Settings bit flags.  Stock dedi never sends 0x16
     * during initial connection (verified from traces). */

    /* GameInit (opcode 0x01) -- reliable */
    len = bc_gameinit_build(payload, sizeof(payload));
    if (len > 0) {
        LOG_DEBUG("handshake", "slot=%d sending GameInit", peer_slot);
        bc_queue_reliable(peer_slot, payload, len);
    }

    peer->state = PEER_LOBBY;
    LOG_INFO("handshake", "slot=%d reached LOBBY state", peer_slot);

    /* Scores, the player list and existing ships are NOT sent here.  Stock
     * sends them after MissionInit (0x35), in reply to NewPlayerInGame (0x2A);
     * until then the client has no mission to put them in.
     * See bc_send_late_join_state(). */

    /* Flush immediately so the client gets 0x28+Settings+GameInit
     * without waiting for the next 100ms tick. */
    bc_flush_peer(peer_slot);

    /* Do NOT send NewPlayerInGame (0x2A) here -- that is a CLIENT-to-SERVER
     * message.  The client sends 0x2A after receiving Settings + GameInit.
     * When we receive it, we respond with MissionInit (see handle_game_message). */
}

/* ---------------------------------------------------------------------------
 * Per-IP connection rate limiter (issue #49)
 *
 * Defends against connect/disconnect churn: a malicious actor rapidly
 * cycling through slots to exhaust the peer table or waste server CPU.
 *
 * Strategy: record an IP when its peer *disconnects*, then refuse a new
 * connection from that same IP if it arrives within BC_CONNECT_RATE_LIMIT_MS.
 * This means:
 *   - Fresh connections (no prior disconnect) are never blocked, so multiple
 *     simultaneous clients sharing one NAT IP (or localhost in integration
 *     tests) can all connect without interference.
 *   - Only the specific churn pattern -- connect, disconnect, reconnect fast
 *     -- is suppressed, which is exactly the threat described in issue #40.
 *
 * The ring buffer holds the last BC_CONNECT_RATE_SLOTS disconnected IPs.
 * With 16 slots and a 2-second window this comfortably covers every
 * realistic scenario (BC_MAX_PLAYERS is 9).
 * ---------------------------------------------------------------------------
 */
#define BC_CONNECT_RATE_LIMIT_MS  2000  /* 2-second cooldown after disconnect */
#define BC_CONNECT_RATE_SLOTS     16    /* ring-buffer size; ≥ BC_MAX_PLAYERS  */

typedef struct {
    u32 ip;              /* network-byte-order IPv4 address           */
    u32 disconnect_ms;   /* bc_ms_now() value at the time of removal  */
} bc_connect_attempt_t;

static bc_connect_attempt_t g_connect_history[BC_CONNECT_RATE_SLOTS];
static int                  g_connect_history_idx = 0;

/* Record that `ip' just disconnected so we can rate-limit its next connect. */
static void record_disconnect_ip(u32 ip, u32 now_ms)
{
    g_connect_history[g_connect_history_idx].ip           = ip;
    g_connect_history[g_connect_history_idx].disconnect_ms = now_ms;
    g_connect_history_idx = (g_connect_history_idx + 1) % BC_CONNECT_RATE_SLOTS;
}

/*
 * Returns true if `ip' disconnected within the last BC_CONNECT_RATE_LIMIT_MS
 * milliseconds and should therefore be refused a new connection slot.
 *
 * Note: u32 subtraction wraps correctly even when bc_ms_now() rolls over
 * because unsigned arithmetic is modular on all C11 platforms.
 */
static bool connect_rate_limited(u32 ip, u32 now_ms)
{
    for (int i = 0; i < BC_CONNECT_RATE_SLOTS; i++) {
        if (g_connect_history[i].ip == ip &&
            (now_ms - g_connect_history[i].disconnect_ms) < BC_CONNECT_RATE_LIMIT_MS) {
            return true;
        }
    }
    return false;
}

void bc_handle_peer_disconnect(int slot)
{
    if (g_peers.peers[slot].state == PEER_EMPTY) return;

    /* Preserve score/team entries for reconnect by player name. */
    g_player_scores[slot] = g_peers.peers[slot].score;
    g_player_kills[slot] = g_peers.peers[slot].kills;
    g_player_deaths[slot] = g_peers.peers[slot].deaths;
    if (g_peers.peers[slot].has_ship)
        g_player_teams[slot] = g_peers.peers[slot].ship.team_id;
    store_reconnect_score(slot);

    /* Clear any pending damage ledger entries tied to this slot. */
    memset(g_damage_ledger[slot], 0, sizeof(g_damage_ledger[slot]));
    for (int t = 0; t < BC_MAX_PLAYERS; t++) {
        g_damage_ledger[t][slot].shield_damage = 0.0f;
        g_damage_ledger[t][slot].hull_damage = 0.0f;
    }

    g_stats.disconnects++;

    /* Update player record with disconnect time */
    for (int i = 0; i < g_stats.player_count; i++) {
        if (g_stats.players[i].disconnect_time == 0 &&
            g_stats.players[i].connect_time == g_peers.peers[slot].connect_time) {
            g_stats.players[i].disconnect_time = bc_ms_now();
            break;
        }
    }

    char addr_str[32];
    bc_addr_to_string(&g_peers.peers[slot].addr, addr_str, sizeof(addr_str));

    /* Only send delete notifications if the peer had reached LOBBY state */
    if (g_peers.peers[slot].state >= PEER_LOBBY) {
        u8 payload[64];
        int len;

        /* 1. DestroyObject (0x14) -- remove ship from game world */
        if (g_peers.peers[slot].has_ship) {
            i32 ship_id = g_peers.peers[slot].object_id;
            if (ship_id < 0) {
                /* Fallback: compute from game_slot */
                ship_id = bc_make_ship_id(slot > 0 ? slot - 1 : 0);
            }
            len = bc_build_destroy_obj(payload, sizeof(payload), ship_id);
            if (len > 0) bc_relay_to_others(slot, payload, len, true);
        }

        /* 2. DeletePlayerUI (0x17) -- remove from scoreboard */
        {
            u8 gs = (u8)(slot > 0 ? slot - 1 : 0);
            u8 wp = (u8)(slot + 1);  /* wire_slot */
            i32 sid = g_peers.peers[slot].has_ship
                    ? g_peers.peers[slot].ship.object_id
                    : bc_make_ship_id(gs);
            len = bc_delete_player_ui_build(payload, sizeof(payload),
                                             BC_EVENT_PLAYER_REMOVED,
                                             0, sid, wp);
            if (len > 0) bc_relay_to_others(slot, payload, len, true);
        }

        /* 3. DeletePlayerAnim (0x18) -- "Player X has left" notification.
         * Cosmetic only: the client loads data/TGL/Multiplayer.tgl to
         * format the floating text.  Skipped if the player name is empty
         * (builder returns -1) since the notification is meaningless
         * without a name, and sending an empty name could trigger the
         * stock client's TGL lookup crash (see issue #92). */
        len = bc_delete_player_anim_build(payload, sizeof(payload),
                                           g_peers.peers[slot].name);
        if (len > 0) {
            bc_relay_to_others(slot, payload, len, true);
        } else {
            LOG_WARN("net", "Skipping DeletePlayerAnim for slot %d "
                     "(empty or invalid player name)", slot);
        }

        LOG_DEBUG("net", "Sent disconnect notifications for slot %d "
                  "(DestroyObj+DeletePlayerUI+DeletePlayerAnim)", slot);
    }

    g_peers.peers[slot].respawn_timer = 0.0f;
    g_peers.peers[slot].respawn_class = -1;

    /* Rate-limit guard: stamp this IP so a rapid reconnect is rejected.
     * Must be called before bc_peers_remove() while the addr is still valid. */
    record_disconnect_ip(g_peers.peers[slot].addr.ip, bc_ms_now());

    bc_peers_remove(&g_peers, slot);
    LOG_INFO("net", "Player removed: %s (slot %d), %d remaining",
             addr_str, slot, g_peers.count - 1);

    /* Notify master servers that player count changed */
    bc_master_statechanged(&g_masters, &g_socket);
}

void bc_handle_connect(const bc_addr_t *from, int len)
{
    char addr_str[32];
    bc_addr_to_string(from, addr_str, sizeof(addr_str));
    LOG_DEBUG("net", "handle_connect: from=%s", addr_str);

    int slot = bc_peers_find(&g_peers, from);
    if (slot >= 0) {
        LOG_WARN("net", "Duplicate connect from %s (slot %d)", addr_str, slot);
        return;
    }

    /* Rate limit: reject rapid reconnects from IPs that recently disconnected.
     * Silently drop -- no BootPlayer reply -- to avoid giving the attacker
     * timing feedback they could use to tune the churn interval. */
    if (connect_rate_limited(from->ip, bc_ms_now())) {
        LOG_DEBUG("net", "Rate limited connect from %s (reconnected too soon)",
                  addr_str);
        return;
    }

    if (!g_accept_new_players) {
        LOG_INFO("net", "Rejecting connect from %s (game ended)", addr_str);
        u8 boot_payload[4];
        int boot_len = bc_bootplayer_build(boot_payload, sizeof(boot_payload),
                                            BC_BOOT_GENERIC);
        if (boot_len > 0) bc_send_unreliable_direct(from, boot_payload, boot_len);
        return;
    }

    /* The seats the server list shows are the seats there are. */
    slot = g_peers.count - 1 >= g_info.maxplayers ? -1 : bc_peers_add(&g_peers, from);
    if (slot < 0) {
        LOG_WARN("net", "Server full, sending BootPlayer to %s", addr_str);
        g_stats.boots_full++;
        u8 boot_payload[4];
        int boot_len = bc_bootplayer_build(boot_payload, sizeof(boot_payload),
                                            BC_BOOT_SERVER_FULL);
        if (boot_len > 0) {
            bc_send_unreliable_direct(from, boot_payload, boot_len);
        }
        return;
    }

    /* Verify address was stored correctly (GCC -O2 dead-store workaround).
     * i686-w64-mingw32-gcc -O2 can eliminate stores after memset even with
     * volatile, especially when the struct is very large (bc_peer_t >4KB).
     * Re-write the address here to be safe. */
    {
        volatile u8 *dst = (volatile u8 *)&g_peers.peers[slot].addr;
        const u8 *src = (const u8 *)from;
        for (size_t b = 0; b < sizeof(bc_addr_t); b++)
            dst[b] = src[b];
    }

    clear_slot_score_state(slot);
    g_peers.peers[slot].last_recv_time = bc_ms_now();
    g_peers.peers[slot].connect_time = bc_ms_now();
    g_peers.peers[slot].score = 0;
    g_peers.peers[slot].kills = 0;
    g_peers.peers[slot].deaths = 0;

    LOG_INFO("net", "Player connected from %s -> slot %d (%d/%d)",
             addr_str, slot, g_peers.count - 1, g_info.maxplayers);

    /* Session stats: connection */
    g_stats.total_connections++;
    {
        u32 active = g_peers.count > 1 ? (u32)(g_peers.count - 1) : 0;
        if (active > g_stats.peak_players) g_stats.peak_players = active;
    }
    if (g_stats.player_count < 32) {
        player_record_t *rec = &g_stats.players[g_stats.player_count++];
        memset(rec, 0, sizeof(*rec));
        snprintf(rec->name, sizeof(rec->name), "slot %d", slot);
        rec->connect_time = bc_ms_now();
    }

    /* Tell the modules before the checksum exchange starts.  Players hear
     * about the newcomer from bc_learn_identity(), once there is a name. */
    {
        obc_peer_info_t pi;
        pi.slot      = slot;
        pi.wire_id   = slot + 1;
        pi.addr_ip   = from->ip;
        pi.addr_port = from->port;
        obc_event_fire(NULL, OBC_EVENT_PLAYER_CONNECTED, slot, &pi);
    }

    /* Send Connect response + first ChecksumReq batched in one packet.
     * Stock dedi always batches these (msgs=2).  This reduces round-trip
     * latency and matches trace behavior exactly.
     *
     * Connect response (type 0x03):
     *   [0x03][0x06][0xC0][0x00][0x00][slot]
     *   flags/len = 0xC006 = reliable+priority, totalLen=6.
     *   Payload = 1 byte peer slot number (wire_slot = array index + 1).
     *
     * ChecksumReq round 0: wrapped in Reliable (0x32). */
    g_peers.peers[slot].state = PEER_CHECKSUMMING;
    g_peers.peers[slot].checksum_round = 0;
    {
        u8 pkt[BC_MAX_PACKET_SIZE];
        int pos = 0;

        /* Packet header */
        pkt[pos++] = BC_DIR_SERVER;        /* direction */
        pkt[pos++] = 2;                    /* msg_count = 2 */

        /* Message 0: Connect response */
        pkt[pos++] = BC_TRANSPORT_CONNECT; /* 0x03 */
        pkt[pos++] = 0x06;                /* totalLen = 6 */
        pkt[pos++] = 0xC0;                /* flags = reliable + priority */
        pkt[pos++] = 0x00;                /* seq hi */
        pkt[pos++] = 0x00;                /* seq lo */
        pkt[pos++] = (u8)(slot + 1);      /* wire slot */

        /* Message 1: Reliable-wrapped ChecksumReq round 0 */
        u8 cs_payload[256];
        int cs_len = bc_checksum_request_build(cs_payload, sizeof(cs_payload), 0);
        if (cs_len > 0) {
            u16 seq = g_peers.peers[slot].reliable_seq_out++;
            bc_reliable_add(&g_peers.peers[slot].reliable_out,
                            cs_payload, cs_len, seq, bc_ms_now());
            int msg_total = 5 + cs_len;
            pkt[pos++] = BC_TRANSPORT_RELIABLE;
            pkt[pos++] = (u8)msg_total;
            pkt[pos++] = 0x80;                    /* reliable flags */
            pkt[pos++] = (u8)(seq & 0xFF);
            pkt[pos++] = (u8)(seq >> 8);
            memcpy(pkt + pos, cs_payload, (size_t)cs_len);
            pos += cs_len;
            LOG_DEBUG("handshake", "slot=%d sending checksum request round 0",
                      slot);
        }

        /* Trace-log before encryption */
        {
            bc_packet_t trace;
            if (bc_transport_parse(pkt, pos, &trace))
                bc_log_packet_trace(&trace, slot, "SEND");
        }
        alby_cipher_encrypt(pkt, (size_t)pos);
        bc_socket_send(&g_socket, from, pkt, pos);
    }

    /* Notify master servers that player count changed */
    bc_master_statechanged(&g_masters, &g_socket);

    (void)len;
}

/* Tell the player their scripts were refused, then drop them. The message has
 * to leave before the slot is cleared, or the client waits forever. */
static void reject_checksum(int peer_slot)
{
    g_stats.boots_checksum++;
    u8 boot[4];
    int len = bc_bootplayer_build(boot, sizeof(boot), BC_BOOT_CHECKSUM);
    if (len > 0) {
        bc_queue_reliable(peer_slot, boot, len);
        bc_flush_peer(peer_slot);
    }
    bc_handle_peer_disconnect(peer_slot);
}

void bc_handle_checksum_response(int peer_slot,
                                 const bc_transport_msg_t *msg)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    /* Handle 0xFF final round response */
    if (peer->state == PEER_CHECKSUMMING_FINAL) {
        /* Parse the response to verify it's well-formed */
        bc_checksum_resp_t resp;
        if (!bc_checksum_response_parse(&resp, msg->payload, msg->payload_len)) {
            /* Full hex dump for debugging */
            int dump_len = msg->payload_len < 128 ? msg->payload_len : 128;
            char hex[128 * 3 + 1];
            int hpos = 0;
            for (int i = 0; i < dump_len; i++) {
                int wrote = snprintf(hex + hpos, sizeof(hex) - (size_t)hpos,
                                     "%02X ", msg->payload[i]);
                if (wrote < 0 || hpos + wrote >= (int)sizeof(hex)) break;
                hpos += wrote;
            }
            hex[hpos] = '\0';
            LOG_WARN("handshake", "slot=%d round 0xFF parse error (len=%d)",
                     peer_slot, msg->payload_len);
            LOG_WARN("handshake", "  hex=[%s]", hex);
            reject_checksum(peer_slot);
            return;
        }
        LOG_DEBUG("handshake", "slot=%d checksum round 0xFF validated "
                  "(%d files, %d subdirs, dir=0x%08X)",
                  peer_slot, resp.file_count, resp.subdir_count, resp.dir_hash);
        send_settings_and_gameinit(peer_slot);
        return;
    }

    if (peer->state != PEER_CHECKSUMMING) {
        /* Client retransmits checksum responses until it gets the next
         * server message.  This is normal -- just silently re-ACK. */
        LOG_TRACE("handshake", "slot=%d ignoring checksum retransmit (state=%d)",
                  peer_slot, peer->state);
        return;
    }

    int round = peer->checksum_round;

    if (g_no_checksum || !g_manifest_loaded) {
        /* Permissive mode: accept without validation */
        LOG_DEBUG("handshake", "slot=%d checksum round %d accepted (permissive, len=%d)",
                  peer_slot, round, msg->payload_len);
    } else {
        /* Parse and validate against manifest */
        bc_checksum_resp_t resp;
        if (!bc_checksum_response_parse(&resp, msg->payload, msg->payload_len)) {
            LOG_WARN("handshake", "slot=%d round %d parse error (len=%d)",
                     peer_slot, round, msg->payload_len);
            reject_checksum(peer_slot);
            return;
        }

        bc_checksum_result_t result =
            bc_checksum_response_validate(&resp, &g_manifest.dirs[round]);

        if (result != CHECKSUM_OK) {
            LOG_WARN("handshake", "slot=%d round %d FAILED: %s "
                     "(dir=0x%08X, %d files)",
                     peer_slot, round, bc_checksum_result_name(result),
                     resp.dir_hash, resp.file_count);
            reject_checksum(peer_slot);
            return;
        }

        LOG_DEBUG("handshake", "slot=%d checksum round %d validated "
                  "(%d files, dir=0x%08X)",
                  peer_slot, round, resp.file_count, resp.dir_hash);
    }

    peer->checksum_round++;

    if (peer->checksum_round < BC_CHECKSUM_ROUNDS) {
        send_checksum_request(peer_slot, peer->checksum_round);
    } else {
        /* All 4 regular rounds passed. Send the final 0xFF round.
         * The server sends
         * [0x20][0xFF] after rounds 0-3 complete. */
        LOG_DEBUG("handshake", "slot=%d rounds 0-3 passed, sending final round 0xFF",
                  peer_slot);
        u8 payload[256];
        int plen = bc_checksum_request_final_build(payload, sizeof(payload));
        if (plen > 0) {
            bc_queue_reliable(peer_slot, payload, plen);
            bc_flush_peer(peer_slot);
        }
        peer->state = PEER_CHECKSUMMING_FINAL;
    }
}
