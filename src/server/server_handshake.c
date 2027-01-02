#include "openbc/server_state.h"
#include "server_captains.h"
#include "openbc/server_send.h"
#include "openbc/server_handshake.h"
#include "openbc/shot_record.h"
#include "openbc/track.h"
#include "openbc/server_door.h"
#include "openbc/server_dispatch.h"
#include "openbc/transport.h"
#include "openbc/opcodes.h"
#include "openbc/handshake.h"
#include "openbc/buffer.h"
#include "openbc/checksum.h"
#include "openbc/client_fix.h"
#include "openbc/reliable.h"
#include "openbc/master.h"
#include "openbc/game_events.h"
#include "openbc/game_builders.h"
#include "openbc/player_ids.h"
#include "openbc/script_order.h"
#include "openbc/ship_state.h"
#include "openbc/event_bus.h"
#include "openbc/module_loader.h"
#include "openbc/log.h"
#include "server_script_mission.h"
#include "server_updates.h"
#include "server_rotation.h"
#include "server_tel.h"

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
    for (int t = 0; t < bc_ship_slots(); t++) {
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
    saved->old_slot = slot;
}

/* The seat's score as a message to the games; 0 for a seat without a number. */
static int score_of(int slot, u8 score_buf[32])
{
    const i32 player_id = bc_player_id_of(&g_player_ids, slot);
    if (!bc_is_valid_player_id(player_id)) return 0;
    return g_team_mode
        ? bc_build_score_init(score_buf, 32, player_id, g_player_kills[slot],
                              g_player_deaths[slot], g_player_scores[slot],
                              g_player_teams[slot])
        : bc_build_score(score_buf, 32, player_id, g_player_kills[slot],
                         g_player_deaths[slot], g_player_scores[slot]);
}

static void tell_score_of(int slot)
{
    u8 score_buf[32];
    const int slen = score_of(slot, score_buf);
    if (slen > 0) bc_send_to_all(score_buf, slen, true);
}

/* Who came back before this silent seat was given up, and so under a numbered name: the
 * same name asked for, from the same address, connected after the silence began. Of
 * several, the one heard last. 0 if there is none; nobody is guessed at while both may
 * be there, as two players of one name behind one router are. */
static int heir_of(int slot)
{
    const bc_peer_t *old = &g_peers.peers[slot];
    int heir = 0;
    if (old->captain || !old->asked_name[0] || bc_script_mission_on()) return 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (i == slot || p->state == PEER_EMPTY || p->captain || !p->renamed ||
            p->addr.ip != old->addr.ip || p->said_ip != old->said_ip ||
            strcmp(p->asked_name, old->asked_name) != 0 ||
            (i32)(p->connect_time - old->last_recv_time) <= 0)
            continue;
        if (!heir || (i32)(p->last_recv_time - g_peers.peers[heir].last_recv_time) > 0)
            heir = i;
    }
    return heir;
}

/* The one who came back gets the old score on top of their own, and the old team if
 * they have none yet. No score is kept under the old name: it would count twice. */
static void hand_score_on(int from, int to)
{
    bc_peer_t *p = &g_peers.peers[to];
    g_player_scores[to] += g_player_scores[from];
    g_player_kills[to] += g_player_kills[from];
    g_player_deaths[to] += g_player_deaths[from];
    if (g_team_mode && g_player_teams[to] == BC_TEAM_NONE)
        g_player_teams[to] = g_player_teams[from];
    p->score = g_player_scores[to];
    p->kills = g_player_kills[to];
    p->deaths = g_player_deaths[to];
    const int kept = find_reconnect_score_by_name(g_peers.peers[from].name);
    if (kept >= 0) g_reconnect_scores[kept].valid = false;
    tell_score_of(to);
    LOG_INFO("handshake", "slot=%d %s gets the score of %s, gone silent "
             "(kills=%d deaths=%d score=%d)", to, p->name, g_peers.peers[from].name,
             g_player_kills[to], g_player_deaths[to], g_player_scores[to]);
}

void bc_try_restore_reconnect_score(int slot, const char *name)
{
    if (slot <= 0 || slot >= BC_MAX_PLAYERS) return;
    int idx = find_reconnect_score_by_name(name);
    if (idx < 0 || bc_script_mission_on()) return;      /* a script keeps its own list */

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

    tell_score_of(slot);

    if (g_team_mode) {
        i32 teams[2] = { 0, 1 };
        bc_script_score_order(teams, 2);
        for (int t = 0; t < 2; t++) {
            const int team = teams[t];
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
    /* Round 0 is where the file-check rounds really begin -- after the file box, if there
     * was one. Re-stamp the join deadline here so the human think-time at the box is not
     * counted against the machine's time to finish the checks. */
    if (round == 0) g_peers.peers[peer_slot].join_start = bc_ms_now();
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

/* Our own file for the player's game (client_fix.h). Before the first check the game
 * is asked whether it has it, as we have it; if not it is sent, and the game asks its
 * player. The first check (round 0) then has the game load it, in the same join.
 *
 * Refusing never locks anyone out: a player is offered the file once while the server
 * runs, so who said Cancel (their game leaves), left the box unanswered, or cannot
 * write the file gets in the next time without it. */
enum { FIX_NONE, FIX_ASKED, FIX_OFFERED, FIX_SENT, FIX_LOOK };  /* LOOK: never offered */
static u8 g_fix[BC_MAX_PLAYERS];
/* The parts the game showed it has, as we make them: with any, it has the torpedo fix
 * and its shots are not counted */
static u8 g_parts[BC_MAX_PLAYERS];

/* Came with an older file that lacks a part this server cannot do without. A game that
 * ran that file keeps it until it is started anew, so whoever it is gets told. */
static bool g_older[BC_MAX_PLAYERS];

/* What the file offered here holds; 0: none is offered */
static u32 offered_parts(void)
{
    u32 parts = 0;
    if (g_torpedo_fix) parts |= BC_FIX_TORPEDO;
    if (g_clock_fix) parts |= BC_FIX_TORPEDO | BC_FIX_CLOCK;
    if (g_required_parts) parts |= BC_FIX_TORPEDO | g_required_parts;
    if (parts && bc_script_mission_menu_asks()) parts |= BC_FIX_MENUS;
    return parts;
}

/* Out with who has not got what this server cannot do without. The game has said no, or
 * could not write the file; it is offered again at every join. */
static void turn_away(int slot)
{
    LOG_INFO("handshake", "slot=%d has not got %s, which this server needs: disconnected",
             slot, BC_CLIENT_FIX_NAME);
    TEL("clientfix.required", slot, TEL_N("parts", g_required_parts));
    g_fix[slot] = FIX_NONE;
    bc_boot_peer(slot, BC_BOOT_GENERIC);
}

#define FIX_ANSWER_MS   120000          /* for a person to answer the box */
#define FIX_REMEMBERED  256             /* players offered it; the oldest go first */

/* By address, stated address and name: two games on one computer share the addresses. */
static struct { u32 ip, said_ip; bool used; char name[32]; } g_offered[FIX_REMEMBERED];
static int g_offered_next;

static bool fix_was_offered(int slot)
{
    const bc_peer_t *peer = &g_peers.peers[slot];
    for (int i = 0; i < FIX_REMEMBERED; i++)
        if (g_offered[i].used && g_offered[i].ip == peer->addr.ip &&
            g_offered[i].said_ip == peer->said_ip &&
            strncmp(g_offered[i].name, peer->name, sizeof(g_offered[i].name) - 1) == 0)
            return true;
    return false;
}

static void fix_ask(int slot, u8 state)
{
    u8 msg[128];
    /* The whole folder, no name: a game that finds no file of the name asked for
     * cannot list the folder, and then answers nothing at all. */
    const char *dir = BC_CLIENT_FIX_DIR;
    bc_buffer_t b;
    bc_buf_init(&b, msg, sizeof(msg));
    if (bc_buf_write_u8(&b, BC_OP_CHECKSUM_REQ) &&
        bc_buf_write_u8(&b, BC_CLIENT_FIX_ROUND) &&
        bc_buf_write_u16(&b, (u16)strlen(dir)) &&
        bc_buf_write_bytes(&b, (const u8 *)dir, strlen(dir)) &&
        bc_buf_write_u16(&b, 0) &&
        bc_buf_write_bit(&b, false)) {
        g_fix[slot] = state;
        bc_queue_reliable(slot, msg, (int)b.pos);
        bc_flush_peer(slot);
    } else {
        send_checksum_request(slot, 0);
    }
}

static void fix_done(int slot)
{
    g_fix[slot] = FIX_NONE;
    send_checksum_request(slot, 0);
}

/* The answer to fix_ask(): the folder's files, ours among them or not. */
static void fix_answer(int slot, const bc_transport_msg_t *msg)
{
    static bc_checksum_resp_t resp;     /* 266 KB */
    static u8 text[BC_CLIENT_FIX_MAX];
    if (!bc_checksum_response_parse(&resp, msg->payload, msg->payload_len)) {
        LOG_WARN("handshake", "slot=%d unreadable answer about %s", slot,
                 BC_CLIENT_FIX_NAME);
        if (g_required_parts) turn_away(slot);
        else fix_done(slot);
        return;
    }
    u32 name = string_hash(BC_CLIENT_FIX_NAME);
    u32 held = 0;
    /* Which of the files a server could have sent: every one holds the torpedo fix */
    for (u32 v = BC_FIX_TORPEDO; v <= BC_FIX_ALL && !held; v += 2) {
        int len = bc_client_fix_text(v, text, (int)sizeof(text));
        if (len < 0) continue;
        u32 content = file_hash(text, (size_t)len);
        for (int i = 0; i < resp.file_count; i++)
            if (resp.files[i].name_hash == name && resp.files[i].content_hash == content)
                held = v;
    }
    const u32 want = offered_parts();
    g_parts[slot] = (u8)held;
    if (held && (held & want) == want) {
        TEL("clientfix.present", slot, TEL_N("parts", held));
        LOG_INFO("handshake", g_fix[slot] == FIX_SENT ? "slot=%d kept %s (parts %u)"
                              : "slot=%d has %s already (parts %u)",
                 slot, BC_CLIENT_FIX_NAME, (unsigned)held);
        fix_done(slot);
        return;
    }
    if (g_fix[slot] == FIX_LOOK) {
        fix_done(slot);
        return;
    }
    const bool needed = (g_required_parts & ~held) != 0;
    u32 earlier = 0;    /* a file an earlier server sent, which this one does not take */
    for (int i = 0; !held && i < resp.file_count; i++)
        if (resp.files[i].name_hash == name && !earlier)
            earlier = bc_client_fix_earlier(resp.files[i].content_hash);
    if ((held && needed) || (earlier && (g_required_parts & ~earlier))) g_older[slot] = true;
    if (g_fix[slot] == FIX_SENT) {
        LOG_INFO("handshake", "slot=%d could not keep %s", slot, BC_CLIENT_FIX_NAME);
        if (needed) turn_away(slot);
        else fix_done(slot);
        return;
    }
    if (!needed && fix_was_offered(slot)) {
        LOG_INFO("handshake", "slot=%d lacks %s and was offered it before: going on without",
                 slot, BC_CLIENT_FIX_NAME);
        fix_done(slot);
        return;
    }

    /* With what it has already, so that it loses nothing and is not asked again by the
     * server it got that from. */
    int len = bc_client_fix_text(want | held, text, (int)sizeof(text));
    static u8 file[BC_CLIENT_FIX_MAX + 128];
    bc_buffer_t b;
    bc_buf_init(&b, file, sizeof(file));
    size_t path = strlen(BC_CLIENT_FIX_PATH);
    if (len < 0 || !bc_buf_write_u8(&b, BC_OP_FILE_TRANSFER) || !bc_buf_write_u16(&b, (u16)path) ||
        !bc_buf_write_bytes(&b, (const u8 *)BC_CLIENT_FIX_PATH, path) ||
        !bc_buf_write_bytes(&b, text, (size_t)len) ||
        !bc_queue_reliable(slot, file, (int)b.pos)) {
        if (needed) turn_away(slot);
        else fix_done(slot);
        return;
    }
    bc_flush_peer(slot);
    g_fix[slot] = FIX_OFFERED;
    g_peers.peers[slot].state_time = bc_ms_now();
    g_offered[g_offered_next].ip = g_peers.peers[slot].addr.ip;
    g_offered[g_offered_next].said_ip = g_peers.peers[slot].said_ip;
    g_offered[g_offered_next].used = true;
    snprintf(g_offered[g_offered_next].name, sizeof(g_offered[0].name), "%s",
             g_peers.peers[slot].name);
    g_offered_next = (g_offered_next + 1) % FIX_REMEMBERED;
    TEL("clientfix.offered", slot, TEL_N("parts", want | held));
    LOG_INFO("handshake", "slot=%d offered %s: their game asks them", slot, BC_CLIENT_FIX_NAME);
}

/* The game has the file, or could not write it: which, it does not say, so it is asked
 * once more. */
void bc_handle_file_received(int slot)
{
    if (g_peers.peers[slot].state != PEER_CHECKSUMMING || g_fix[slot] != FIX_OFFERED) return;
    const u8 completed = BC_OP_NO_FILES_LEFT;      /* the original's "no more files" */
    bc_queue_reliable(slot, &completed, 1);
    TEL("clientfix.received", slot, TEL_N("parts", offered_parts()));
    /* The box has been answered: from here on the game answers by itself again. */
    g_peers.peers[slot].join_start = bc_ms_now();
    fix_ask(slot, FIX_SENT);
}

static void say_warnings(u32 now_ms);

bool bc_client_has_part(int slot, u32 part)
{
    return slot > 0 && slot < BC_MAX_PLAYERS && (g_parts[slot] & part) != 0;
}

bool bc_client_has_fix(int slot)
{
    return bc_client_has_part(slot, BC_FIX_ALL);
}

/* A box nobody answers would hold the seat for good. */
void bc_client_fix_tick(u32 now_ms)
{
    say_warnings(now_ms);
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (g_fix[i] != FIX_OFFERED || g_peers.peers[i].state != PEER_CHECKSUMMING) continue;
        if ((i32)(now_ms - g_peers.peers[i].state_time) < FIX_ANSWER_MS) continue;
        LOG_INFO("handshake", "slot=%d did not answer the file box", i);
        g_fix[i] = FIX_NONE;
        bc_boot_peer(i, BC_BOOT_TIMED_OUT);
    }
}

/* See server_handshake.h. The decision is bc_peer_first_answer_overdue's; here we only pass
 * over a peer at the file box, whose wait is the player's own and has its own limit. A
 * game answers a question about its files by itself, so being asked is no rest. */
bool bc_join_first_answer_overdue(int slot, u32 now_ms)
{
    if (g_fix[slot] == FIX_OFFERED) return false;
    return bc_peer_first_answer_overdue(&g_peers.peers[slot], now_ms);
}

/* Who has passed the file checks and waits for the seat's wreck to go, a bit a seat. */
static u32 g_seat_held;

static void send_settings_and_gameinit(int peer_slot);

void bc_start_checksums(int slot)
{
    /* Stamp the start of the checksum phase on join_start (its own field, not state_time,
     * which the file-box timer reuses), so every path that reaches a checksumming state
     * has a sane deadline base. send_checksum_request re-stamps it when the rounds really
     * begin, so the up-to-two-minute file-box wait does not count against the deadline. */
    g_peers.peers[slot].join_start = bc_ms_now();
    /* Our own captains need no look at their files. */
    if (g_peers.peers[slot].captain) {
        g_peers.peers[slot].state = PEER_CHECKSUMMING_FINAL;
        if (bc_seat_wreck_seconds(slot) > 0.0f) g_seat_held |= 1u << slot;
        else send_settings_and_gameinit(slot);
        return;
    }
    g_peers.peers[slot].state = PEER_CHECKSUMMING;
    g_peers.peers[slot].checksum_round = 0;
    g_fix[slot] = FIX_NONE;
    g_parts[slot] = 0;
    g_older[slot] = false;
    if (offered_parts()) fix_ask(slot, FIX_ASKED);
    /* Where maps change, only a game with the clock part gets the round's clock: who
     * has it is shown it here too, and nobody is asked a thing. */
    else if (g_time_limit > 0 && bc_rotation_on()) fix_ask(slot, FIX_LOOK);
    else send_checksum_request(slot, 0);
}

/* Identities are kept as they came: three bytes of flags and number, then
 * [wire slot][ip:4][name utf-16, ends with a zero]. */
#define IDENTITY_HEAD 3
/* In what is told: [player][address:4], then the name */
#define IDENTITY_NAME 5

/* The address a player is told under: one of its own, made from its seat, in a range no
 * host has (240.0.0.0/8). Neither the one it says it has nor the one it comes from is
 * passed on; the games talk through the server. */
static void told_address(u8 address[4], int seat)
{
    address[0] = 240;
    address[1] = address[2] = 0;
    address[3] = (u8)seat;
}

/* What `to` has of the introduction of the player in seat `about`. */
enum { INTRO_NONE, INTRO_SENT, INTRO_KNOWN, INTRO_GIVEN_UP };
static u8 g_intro[BC_MAX_PLAYERS][BC_MAX_PLAYERS];

static bool introduction_unacknowledged(int to, int about)
{
    const u8 id = (u8)bc_player_id_of(&g_player_ids, about);
    /* [type][length and flags: 2][number: 2], then the player's own number */
    for (const bc_reliable_entry_t *e = g_peers.peers[to].system_out.first; e; e = e->next)
        if (e->data[0] == BC_TRANSPORT_KEEPALIVE && e->len > 5 && e->data[5] == id)
            return true;
    return false;
}

/* A leaver a player has yet to be told of, by number: how (LEFT, or the reason of a boot
 * and one) and from which seat.
 *
 * A player's mission is there before the panel its handler for a leaver rebuilds: that
 * comes with MissionInit, and the script error stops a game in a window for good. The
 * notice goes in the transport's own queue and could overtake MissionInit, so it waits
 * until MissionInit, and what went before it, is acknowledged. */
#define LEFT 1
static struct { u8 how, seat; } g_held[BC_MAX_PLAYERS][BC_LAST_PLAYER_ID + 1];
/* lost: MissionInit found no room or was given up unanswered, so the game never had it.
 * had: one was sent. acked: the game has said it got one, which no repeat takes back. */
static struct { bool pending, lost, had, acked; u16 seq; } g_mission_init[BC_MAX_PLAYERS];

static bool mission_init_waits(int to);

/* Whether the last MissionInit has been acknowledged by now. */
static void note_mission_init(int to)
{
    if (g_mission_init[to].pending && !g_mission_init[to].lost && !mission_init_waits(to)) {
        g_mission_init[to].pending = false;
        g_mission_init[to].acked = true;
    }
}

void bc_mission_init_queued(int to, bool queued)
{
    note_mission_init(to);
    /* A repeated "ready" that gets none, for want of room or as it was refused, takes
     * nothing from a game that has one, or has one on its way. */
    if (!queued && g_mission_init[to].had) return;
    g_mission_init[to].had = queued;
    g_mission_init[to].pending = true;
    g_mission_init[to].lost = !queued;
    g_mission_init[to].seq = (u16)(g_peers.peers[to].reliable_out.next_seq - 1);
}

bool bc_mission_init_missing(int to)
{
    return to > 0 && to < BC_MAX_PLAYERS && g_mission_init[to].pending && g_mission_init[to].lost;
}

/* Whether MissionInit or anything queued before it still waits to be acknowledged. */
static bool mission_init_waits(int to)
{
    for (const bc_reliable_entry_t *e = g_peers.peers[to].reliable_out.first; e; e = e->next)
        if ((i16)(u16)(e->seq - g_mission_init[to].seq) <= 0) return true;
    return false;
}

static bool loading(int to)
{
    if (g_peers.peers[to].state < PEER_IN_GAME) return true;
    note_mission_init(to);
    return g_mission_init[to].pending;
}

static bool send_leaver(int to, u8 id, int how, int seat)
{
    if (how == LEFT) {
        u8 goodbye[5] = { id, 0, 0, 0, 0 };
        told_address(goodbye + 1, seat);
        return bc_queue_system(to, BC_TRANSPORT_CONNECT_ACK, goodbye, (int)sizeof(goodbye));
    }
    const u8 boot[2] = { (u8)(how - 1), id };
    return bc_queue_system(to, BC_TRANSPORT_BOOT, boot, (int)sizeof(boot));
}

static void send_held_leaver(int to, u8 id)
{
    if (id > BC_LAST_PLAYER_ID || !g_held[to][id].how) return;
    if (!send_leaver(to, id, g_held[to][id].how, g_held[to][id].seat)) return;  /* later */
    g_held[to][id].how = 0;
    /* Their game takes the leaver off its list seconds from now, by the number: it rests
     * from here, not from when its holder left. */
    g_player_ids.resting[id] = true;
    g_player_ids.left_ms[id] = bc_ms_now();
}

static void tell_leaving(int to, int about, int how)
{
    const u8 id = (u8)bc_player_id_of(&g_player_ids, about);
    if (!loading(to)) {
        send_leaver(to, id, how, about);
    } else if (id <= BC_LAST_PLAYER_ID && !g_held[to][id].how &&
               (g_intro[to][about] == INTRO_SENT || g_intro[to][about] == INTRO_KNOWN)) {
        /* Somebody never introduced to them needs no notice. */
        g_held[to][id].how = (u8)how;
        g_held[to][id].seat = (u8)about;
    }
}

void bc_tell_gone(int to, int about)
{
    tell_leaving(to, about, LEFT);
}

void bc_tell_thrown_out(int to, int about, u8 reason)
{
    tell_leaving(to, about, reason + 1);
}

/* A number somebody has yet to be told has left goes to nobody else meanwhile. */
static void mark_held_numbers(void)
{
    memset(g_player_ids.held, 0, sizeof(g_player_ids.held));
    for (int to = 1; to < BC_MAX_PLAYERS; to++)
        for (int id = 1; id <= BC_LAST_PLAYER_ID; id++)
            if (g_held[to][id].how) g_player_ids.held[id] = true;
    bc_door_hold_numbers(&g_player_ids);
}

static void forget_announcements(int slot);

/* Tell one player who another is, under the name in identity. */
static void tell_identity(int to, int about, const u8 *identity, int identity_len)
{
    u8 body[sizeof(g_peers.peers[0].keepalive_data) + 2];
    int len = identity_len - IDENTITY_HEAD;

    memcpy(body, identity + IDENTITY_HEAD, (size_t)len);
    body[0] = (u8)bc_player_id_of(&g_player_ids, about);
    /* The name, two bytes a letter, goes out ended whatever came in */
    int end = IDENTITY_NAME;
    while (end + 1 < len && (body[end] != 0 || body[end + 1] != 0)) end += 2;
    body[end] = body[end + 1] = 0;
    len = end + 2;

    LOG_DEBUG("handshake", "slot=%d introducing slot %d", to, about);
    bc_queue_system(to, BC_TRANSPORT_KEEPALIVE, body, len);
    if (g_intro[to][about] != INTRO_KNOWN && introduction_unacknowledged(to, about))
        g_intro[to][about] = INTRO_SENT;
}

static void introduce(int to, int about)
{
    const bc_peer_t *who = &g_peers.peers[about];
    tell_identity(to, about, who->keepalive_data, who->keepalive_len);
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

    if (peer->state == PEER_REFUSED) return;
    if (peer->renamed && !first) return;     /* the old name does not come back */
    if (body && len >= 10) {
        /* The name is set when the player joins and kept as it was. The original's host
         * takes a later one and tells the others (read in its source); a stock client
         * sends one only after the host itself has renamed it, which the line above
         * answers. The one exception is the "P<seat>" placeholder stored when a
         * client says it is ready before its name arrives: the first real name
         * replaces that, and from then on the name stays. */
        if (first || peer->unnamed) {
            int n = len < room ? len : room;
            memcpy(peer->keepalive_data, body, (size_t)n);
            if (n < len) {                       /* very long name: cut it short */
                peer->keepalive_data[room - 2] = 0;
                peer->keepalive_data[room - 1] = 0;
            }
            peer->keepalive_len = n;
            peer->unnamed = false;
        }
    } else if (first) {
        u8 *d = peer->keepalive_data;
        d[0] = 0xC0;
        d[1] = 0x01;
        d[2] = 0x00;
        d[3] = (u8)bc_player_id_of(&g_player_ids, slot);
        d[8] = 'P';  d[9] = 0;
        d[10] = (u8)('0' + slot);  d[11] = 0;
        d[12] = 0;   d[13] = 0;
        peer->keepalive_len = 14;
        peer->unnamed = true;                    /* a placeholder until the real name */
    }
    if (peer->keepalive_len >= 8)
        told_address(peer->keepalive_data + 4, slot);
    if (!first) return;
    forget_announcements(slot);                     /* whoever sat there before */
    u8 asked[sizeof(peer->keepalive_data)];         /* the name as it came */
    int asked_len = peer->keepalive_len;
    memcpy(asked, peer->keepalive_data, (size_t)asked_len);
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

    /* In the original's order: the newcomer hears of those in the game, the highest
     * number first, then of itself; a name that was taken goes out as it came and
     * then as it is now. */
    bool there[BC_MAX_PLAYERS] = { false };
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        there[i] = i != slot && g_peers.peers[i].state >= PEER_WAITING &&
                   g_peers.peers[i].keepalive_len != 0;
    for (i32 below = INT32_MAX;;) {
        int next = -1;
        i32 id = 0;
        for (int i = 1; i < BC_MAX_PLAYERS; i++) {
            i32 its = bc_player_id_of(&g_player_ids, i);
            if (there[i] && its < below && (next < 0 || its > id)) { next = i; id = its; }
        }
        if (next < 0) break;
        introduce(slot, next);
        below = id;
    }
    there[slot] = true;
    if (peer->renamed)
        for (int i = 1; i < BC_MAX_PLAYERS; i++)
            if (there[i]) tell_identity(i, slot, asked, asked_len);
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (there[i]) introduce(i, slot);
}

/* Announcements waiting for their introduction to be acknowledged: to, about. The
 * order number is that in which they were made; 0 = none waits. */
#define ANNOUNCE_SIZE 20
static struct { u32 order; int len; u8 msg[ANNOUNCE_SIZE]; }
    g_waiting[BC_MAX_PLAYERS][BC_MAX_PLAYERS];
static u32 g_announced;

void bc_announce_player(int to, int about, const u8 *msg, int len)
{
    /* One given up never arrived: they are introduced again, and it waits for that. */
    if (g_intro[to][about] == INTRO_GIVEN_UP && g_peers.peers[about].keepalive_len)
        introduce(to, about);
    if (len <= ANNOUNCE_SIZE && introduction_unacknowledged(to, about)) {
        g_waiting[to][about].order = ++g_announced;
        g_waiting[to][about].len = len;
        memcpy(g_waiting[to][about].msg, msg, (size_t)len);
        return;
    }
    g_waiting[to][about].order = 0;
    bc_queue_reliable(to, msg, len);
}

void bc_announce_release(int to)
{
    if (to <= 0 || to >= BC_MAX_PLAYERS) return;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_intro[to][i] == INTRO_SENT && !introduction_unacknowledged(to, i))
            g_intro[to][i] = INTRO_KNOWN;
    if (!loading(to))
        for (int id = 1; id <= BC_LAST_PLAYER_ID; id++) send_held_leaver(to, (u8)id);
    for (;;) {
        int next = -1;
        for (int i = 1; i < BC_MAX_PLAYERS; i++)
            if (g_waiting[to][i].order &&
                (next < 0 || g_waiting[to][i].order < g_waiting[to][next].order) &&
                !introduction_unacknowledged(to, i))
                next = i;
        if (next < 0) return;
        g_waiting[to][next].order = 0;
        bc_queue_reliable(to, g_waiting[to][next].msg, g_waiting[to][next].len);
    }
}

/* Messages to this seat were given up unanswered. An announcement is sent as soon as its
 * introduction is acknowledged, so one that still waits and has none under way any more
 * will never have one: it isn't sent, as it could crash the game. */
void bc_announce_give_up(int to)
{
    /* Given up, not acknowledged: the next acknowledgement must not open the gate. */
    if (g_mission_init[to].pending && !mission_init_waits(to)) {
        /* A repeat only: the game has its mission from before. */
        const bool again = g_mission_init[to].acked;
        g_mission_init[to].pending = !again;
        g_mission_init[to].lost = !again;
        g_mission_init[to].had = again;
    }
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (introduction_unacknowledged(to, i)) continue;
        if (g_intro[to][i] == INTRO_SENT) g_intro[to][i] = INTRO_GIVEN_UP;
        g_waiting[to][i].order = 0;
    }
}

/* A seat is given up: nothing waits for it or about it any more. */
static void forget_announcements(int slot)
{
    for (int i = 0; i < BC_MAX_PLAYERS; i++) {
        g_waiting[slot][i].order = g_waiting[i][slot].order = 0;
        g_intro[slot][i] = g_intro[i][slot] = INTRO_NONE;
    }
    memset(g_held[slot], 0, sizeof(g_held[slot]));
    memset(&g_mission_init[slot], 0, sizeof(g_mission_init[slot]));
}

static bool send_torpedo(int peer_slot, const bc_torpedo_t *t, i32 id, const char *name)
{
    bc_torpedo_object_t object = {
        .id = id, .kind = t->net_type,
        .pos = t->pos, .velocity = bc_vec3_scale(t->dir, t->speed),
        .system = t->system, .system_len = t->system_len,
        .shooter_ship = t->shooter_ship, .target = t->target_id,
        .shooter_number = t->shooter_number, .aim = t->aim, .name = name,
        .pulse = t->pulse };
    for (int s = 1; s < bc_ship_slots(); s++) {
        const bc_peer_t *p = &g_peers.peers[s];
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
        if (cls && p->has_ship && p->ship.object_id == t->target_id)
            object.aim_bound = cls->radius;
    }
    u8 msg[128];
    int len = bc_build_torpedo_object(msg, sizeof(msg), &object);
    return len > 0 && bc_queue_reliable(peer_slot, msg, len);
}

/* Shots a player's game has been in; see bc_shot_fired() in the header. */
static u32 g_shots[BC_MAX_PLAYERS];
static bool g_shot_named[BC_MAX_PLAYERS];  /* told of: it began */
static bool g_shot_owed[BC_MAX_PLAYERS];   /* the shot in hand, not yet sent */
static u8 g_warned[BC_MAX_PLAYERS];        /* see warn_of_the_crash() */
static bool g_told[BC_MAX_PLAYERS];       /* told that distant shots are silent */
static void forget_warning(int slot);

/* What each game brought with it is kept in the shot record (shot_record.h). */
static u64 g_joined_at[BC_MAX_PLAYERS];    /* the wall clock at its connect */

void bc_shots_join(int slot)
{
    if (slot <= 0 || slot >= BC_MAX_PLAYERS) return;
    const bc_peer_t *peer = &g_peers.peers[slot];
    g_shot_named[slot] = false;
    g_warned[slot] = 0;
    forget_warning(slot);
    g_joined_at[slot] = bc_wall_ms() - (bc_ms_now() - peer->connect_time);
    bc_shot_record_find(peer->addr.ip, peer->connect_key, g_joined_at[slot],
                        &g_shots[slot], &g_told[slot]);
    if (g_shots[slot])
        LOG_INFO("game", "slot=%d this game comes with %u shots", slot,
                 (unsigned)g_shots[slot]);
}

static void note_shots(int slot)
{
    const bc_peer_t *peer = &g_peers.peers[slot];
    bc_shot_record_note(peer->addr.ip, peer->connect_key, g_joined_at[slot],
                        g_shots[slot], g_told[slot]);
}

void bc_shots_leave(int slot)
{
    if (slot <= 0 || slot >= BC_MAX_PLAYERS || (!g_shots[slot] && !g_told[slot])) return;
    note_shots(slot);
    bc_shot_record_write();
    g_shots[slot] = 0;
    g_told[slot] = false;
}

void bc_shots_save(void)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state >= PEER_IN_GAME) note_shots(i);
    bc_shot_record_write();
}

/* Whether a game counts: it has a shot to sound or be silent. The captains and our
 * bots are no game and get shots as they are, for ever. */
static bool counts_shots(int slot)
{
    return (offered_parts() || g_named_shots_after >= 0) && !g_parts[slot] &&
           !g_peers.peers[slot].captain && !g_peers.peers[slot].not_the_game;
}

/* The count after which others' shots come without their sound: what the owner gave,
 * or with the torpedo fix offered and nothing given, NAMED_WITH_FIX. -1: never. */
#define NAMED_WITH_FIX 2000
static int named_mark(void)
{
    if (g_named_shots_after == -1 && offered_parts()) return NAMED_WITH_FIX;
    return g_named_shots_after >= 0 ? g_named_shots_after : -1;
}

/* A player without the fix is told on screen, twice at most, before their game is
 * likely to close. Stock games were measured closing after 3,800 to 5,100 shots; the
 * count here falls short of the game's by up to a seventh. Whether a game was restarted
 * since its count began cannot always be told, so the words hold either way. */

/* A warning is a chat line, the only free text a stock game shows from a server, as a
 * subtitle of 5 seconds: said WARN_TIMES over, so that it stands long enough to be seen,
 * and not while a kill's line is likely up. */
#define WARN_TIMES      3
#define WARN_APART_MS   5000
#define WARN_HELD_MS   15000    /* the longest a due line waits for the kills to pause */
static struct { u8 left; u32 at_ms; } g_warning[BC_MAX_PLAYERS];
/* Said once, to a player whose distant shots begin to come without their sound. It is
 * not said again to somebody who rejoins: the count is kept, and so is the silence. */
static struct { bool due; u32 at_ms; } g_quiet_line[BC_MAX_PLAYERS];
static u32 g_killed_at;
static bool g_anyone_killed;

/* The line is owed from the first shot that comes silent for being far off. */
static void owe_quiet_line(int slot)
{
    if (g_told[slot] || g_quiet_line[slot].due) return;
    g_quiet_line[slot].due = true;
    g_quiet_line[slot].at_ms = bc_ms_now();
}

static void forget_warning(int slot)
{
    g_warning[slot].left = 0;
    g_quiet_line[slot].due = false;
}

void bc_note_kill(u32 now_ms)
{
    g_killed_at = now_ms;
    g_anyone_killed = true;
}

static void warn_of_the_crash(int slot)
{
    const u8 due = g_shots[slot] >= g_warn_at[1] ? 2 : g_shots[slot] >= g_warn_at[0] ? 1 : 0;
    if (due <= g_warned[slot] || g_game_ended) return;
    g_warned[slot] = due;
    g_warning[slot].left = WARN_TIMES;
    g_warning[slot].at_ms = bc_ms_now();
    LOG_INFO("game", "slot=%d warned (%d): %u shots", slot, due, (unsigned)g_shots[slot]);
    if (bc_tel_on) TEL("shots.warned", slot, TEL_N("shots", g_shots[slot]));
}

/* A chat line from the server to one player; false: there was no room for it. */
static bool tell(int slot, const char *text)
{
    u8 chat[160];
    const int len = bc_build_chat(chat, sizeof(chat), bc_player_id_of(&g_player_ids, 0),
                                  false, text);
    return len > 0 && bc_queue_reliable(slot, chat, len);
}

/* Behind a warning, which matters more, and not while a kill's line is likely up. */
static void say_quiet_line(int slot, u32 now_ms, bool kill_up)
{
    if (!g_quiet_line[slot].due || (i32)(now_ms - g_quiet_line[slot].at_ms) < 0) return;
    if (g_warning[slot].left) return;
    if (kill_up && now_ms - g_quiet_line[slot].at_ms < WARN_HELD_MS) return;
    if (g_peers.peers[slot].state < PEER_IN_GAME) {
        g_quiet_line[slot].due = false;
        return;
    }
    /* Between rounds, or with no room for it, the line waits. */
    if (g_game_ended || !tell(slot,
            "Long battle: distant shots are now silent to keep your game from closing."))
        return;
    g_quiet_line[slot].due = false;
    g_told[slot] = true;
    LOG_INFO("game", "slot=%d told: distant shots are silent", slot);
}

/* The line to who came with an older file, once they have a ship to read it in. */
static void say_restart_line(int slot)
{
    if (!g_older[slot] || g_peers.peers[slot].state < PEER_IN_GAME ||
        !g_peers.peers[slot].has_ship || g_game_ended) return;
    if (!tell(slot, "If Dock or systems under Set Course are missing, quit your game "
                    "and start it again.")) return;
    g_older[slot] = false;
    LOG_INFO("handshake", "slot=%d told: an older file may still run in their game", slot);
}

static void say_warnings(u32 now_ms)
{
    const bool kill_up = g_anyone_killed && now_ms - g_killed_at < WARN_APART_MS;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        say_restart_line(i);
        say_quiet_line(i, now_ms, kill_up);
        if (!g_warning[i].left || (i32)(now_ms - g_warning[i].at_ms) < 0) continue;
        if (kill_up && now_ms - g_warning[i].at_ms < WARN_HELD_MS) continue;
        if (g_peers.peers[i].state < PEER_IN_GAME || g_game_ended) {
            g_warning[i].left = 0;
            continue;
        }
        tell(i, g_warned[i] == 1
                ? "WARNING: your game may close soon. Restart it if you haven't lately."
                : "WARNING: your game may close very soon. Restart it, unless you just did.");
        g_warning[i].left--;
        g_warning[i].at_ms = now_ms + WARN_APART_MS;
        g_quiet_line[i].at_ms = g_warning[i].at_ms;     /* a warning stands its time */
    }
}

/* One more shot without a name has reached this game. It costs nothing while the player
 * has no ship, dying ones included: the menus that ask for the name are empty then. */
static void count_shot(int slot)
{
    if (!g_peers.peers[slot].has_ship && g_peers.peers[slot].ship.dying_time <= 0.0f) return;
    g_shots[slot]++;
    if (offered_parts()) warn_of_the_crash(slot);
    if (g_shot_named[slot] || named_mark() < 0 || g_shots[slot] < (u32)named_mark()) return;
    g_shot_named[slot] = true;
    owe_quiet_line(slot);
    LOG_INFO("game", "slot=%d past the mark: %u shots without a name",
             slot, (unsigned)g_shots[slot]);
    if (bc_tel_on) TEL("shots.named", slot, TEL_N("shots", g_shots[slot]));
}

/* The bolts of a salvo leave together, each from its own cannon. One begins a new salvo
 * when its cannon is already in the last one, or the last one began a while ago: told
 * from the messages alone, so that salvos held up and arriving together stay apart. */
#define SALVO_MS 100
#define SALVO_CANNONS BC_MAX_PHASER_BANKS    /* a mod's ship may have dozens */
static struct { u32 began_ms; int count; i32 cannon[SALVO_CANNONS]; }
    g_salvo[BC_SHIP_SLOTS];

static bool begins_salvo(int shooter_slot, i32 cannon, u32 now)
{
    int n = g_salvo[shooter_slot].count;
    bool begins = !n || n == SALVO_CANNONS ||
                  now - g_salvo[shooter_slot].began_ms > SALVO_MS;
    for (int i = 0; i < n && !begins; i++)
        begins = g_salvo[shooter_slot].cannon[i] == cannon;
    if (begins) {
        g_salvo[shooter_slot].began_ms = now;
        n = 0;
    }
    g_salvo[shooter_slot].cannon[n] = cannon;
    g_salvo[shooter_slot].count = n + 1;
    return begins;
}

/* How near a shooter is heard well. The game's sounds fade from 50 units to 700. */
#define SHOT_CLOSE_BY 60.0f

/* Whether a shot concerns this player: aimed at their ship, or fired from close by. */
static bool concerns(int slot, int shooter_slot, i32 target)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    const bc_peer_t *s = &g_peers.peers[shooter_slot];
    if (!p->has_ship) return false;
    if (target && target == p->ship.object_id) return true;
    if (!s->has_ship) return false;
    const bc_vec3_t apart = bc_vec3_sub(s->ship.pos, p->ship.pos);
    return bc_vec3_dot(apart, apart) <= SHOT_CLOSE_BY * SHOT_CLOSE_BY;
}

/* A name no other torpedo has had lately. */
static const char *shot_name(void)
{
    static u32 number;
    static char name[16];
    snprintf(name, sizeof(name), "~%x", ++number);
    return name;
}

void bc_shot_fired(int shooter_slot, const bc_fired_t *shot, const u8 *payload, int len)
{
    bool sounds = shot->sounds;
    if (shot->bolt && !begins_salvo(shooter_slot, shot->weapon, shot->at_ms)) sounds = false;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        g_shot_owed[i] = false;
        if (g_peers.peers[i].state < PEER_IN_GAME || !counts_shots(i)) continue;
        if (i != shooter_slot && named_mark() >= 0)
            g_shot_owed[i] = !sounds ||
                             (g_shots[i] >= (u32)named_mark() &&
                              !concerns(i, shooter_slot, shot->target));
        /* With the mark at 0 nothing need ever be counted before shots fall silent. */
        if (sounds && g_shot_owed[i] && g_peers.peers[i].has_ship) owe_quiet_line(i);
        if (!g_shot_owed[i]) count_shot(i);
    }
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (i != shooter_slot && !g_shot_owed[i] && g_peers.peers[i].state >= PEER_IN_GAME)
            bc_queue_reliable(i, payload, len);
}

void bc_shot_over(const u8 *payload, int len)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_shot_owed[i]) {
            g_shot_owed[i] = false;
            /* Nothing went by name: this one is still paid for. */
            count_shot(i);
            if (bc_tel_on) TEL("shots.unnamed", i, TEL_N("shots", g_shots[i]));
            bc_queue_reliable(i, payload, len);
        }
}

/* The torpedo just launched, by name, to those the fire message was kept from. */
static void send_named(const bc_torpedo_t *t)
{
    if (!t->net_type) return;
    const char *name = NULL;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (!g_shot_owed[i]) continue;
        if (!name) name = shot_name();
        const i32 first = bc_late_torpedo_ids(i - 1,
                              g_info.maxplayers + bc_captains_seats() >= BC_CLIENT_SEATS);
        /* Above the numbers of a newcomer's torpedoes, round and round. */
        static u32 id;
        /* Without room for it the fire message, which is shorter, may still fit. */
        g_shot_owed[i] = !send_torpedo(i, t, first + 0x1000 + (i32)(++id % 0x8000u), name);
    }
}

void bc_torpedo_launched(int index, int shooter_slot)
{
    if (index < 0 || index >= BC_MAX_TORPEDOES) return;
    bc_torpedo_t *t = &g_torpedoes.torpedoes[index];
    const bc_peer_t *shooter = &g_peers.peers[shooter_slot];
    int len = 0;
    const u8 *system = bc_star_system_of(shooter, &len);
    t->place = bc_shot_place(&shooter->ship);
    t->shooter_ship = shooter->ship.object_id;  /* which it never meets */
    const i32 number = bc_player_id_of(&g_player_ids, shooter_slot);
    if (shooter_slot < BC_BASE_SLOT && !bc_is_valid_player_id(number)) return;
    t->shooter_number = (u8)number;     /* whose it is, also when they have left */
    if (!system || len > (int)sizeof(t->system)) return;
    memcpy(t->system, system, (size_t)len);
    t->system_len = (u8)len;
    send_named(t);
}

/* Every torpedo and bolt that is on its way, as the original's host sends them. */
static void send_torpedoes(int peer_slot)
{
    const i32 first = bc_late_torpedo_ids(peer_slot - 1, 
                                        g_info.maxplayers + bc_captains_seats() >= BC_CLIENT_SEATS);
    for (int i = 0; i < BC_MAX_TORPEDOES; i++) {
        const bc_torpedo_t *t = &g_torpedoes.torpedoes[i];
        if (!t->active || t->system_len == 0) continue;

        /* One already flying makes no sound either way, so it may as well be named. */
        send_torpedo(peer_slot, t, first + i,
                     counts_shots(peer_slot) ? shot_name() : NULL);
    }
}

/* The holes in the hulls of the ships there are, as the original's host sends them:
 * 0x29, which a client only draws. Its lengths are in the units of the ship's model. */
#define MODEL_UNITS 100.0f      /* to a game unit */

void bc_send_holes_of(int peer_slot, int i)
{
    const bc_peer_t *p = &g_peers.peers[i];
    if (i == peer_slot || p->state < PEER_IN_GAME || !p->has_ship || !p->ship.alive)
        return;
    const bc_holes_t *h = &g_holes[i];
    for (int n = 0; n < h->count; n++) {
        const bc_hole_t *hole =
            &h->holes[(h->next - h->count + n + BC_MAX_HOLES) % BC_MAX_HOLES];
        u8 msg[32];
        int len = bc_build_explosion(msg, sizeof(msg), p->ship.object_id,
                                     hole->at.x * MODEL_UNITS,
                                     hole->at.y * MODEL_UNITS,
                                     hole->at.z * MODEL_UNITS,
                                     hole->strength,
                                     hole->radius * MODEL_UNITS);
        if (len > 0) bc_queue_reliable(peer_slot, msg, len);
    }
}

/* Bring a joining client up to date: current scores, then every ship already
 * in the game.  Must follow MissionInit (docs/network-flows/join-flow.md). */
void bc_send_late_join_state(int peer_slot, bool listed)
{
    /* Send join score sync.
     * FFA: one SCORE (0x37) per active player.
     * Team modes: one SCORE_INIT (0x3F) per active player + TEAM_SCORE (0x40) per team.
     * A mission's script has told its own with the MissionInit. */
    if (!bc_script_mission_on()) {
        int sent = 0;
        /* Everybody on the list, those playing and those who have left, by number. */
        i32 order[BC_LAST_PLAYER_ID + 1];
        int seat[BC_LAST_PLAYER_ID + 1];
        int n = 0;
        for (i32 id = BC_FIRST_PLAYER_ID; id <= BC_LAST_PLAYER_ID; id++) {
            const int i = bc_player_slot_of(&g_player_ids, id);
            if (i < 0 ? !g_gone_scores[id].listed : g_peers.peers[i].state < PEER_IN_GAME) continue;
            /* A new player is not on the list yet, so gets no score of their own.
             * One who came back does, and so does one who says "ready" again. */
            if (i == peer_slot && !listed && g_player_kills[i] == 0 &&
                g_player_deaths[i] == 0 && g_player_scores[i] == 0) continue;
            seat[id] = i;
            order[n++] = id;
        }
        bc_script_score_order(order, n);
        for (int k = 0; k < n; k++) {
            const i32 id = order[k];
            const int i = seat[id];
            bc_gone_score_t s = g_gone_scores[id];
            if (i >= 0) {
                s.kills = g_player_kills[i];
                s.deaths = g_player_deaths[i];
                s.score = g_player_scores[i];
                s.team_id = g_player_teams[i];
            }
            u8 score_buf[32];
            int slen = g_team_mode
                ? bc_build_score_init(score_buf, sizeof(score_buf), id, s.kills,
                                      s.deaths, s.score, s.team_id)
                : bc_build_score(score_buf, sizeof(score_buf), id, s.kills,
                                 s.deaths, s.score);
            if (slen > 0) {
                bc_queue_reliable(peer_slot, score_buf, slen);
                sent++;
            }
        }
        if (sent > 0 || g_team_mode) {
            LOG_DEBUG("handshake", "slot=%d sending %s sync for %d players",
                      peer_slot, g_team_mode ? "team score" : "score", sent);
        }

        if (g_team_mode) {
            i32 teams[2] = { 0, 1 };
            bc_script_score_order(teams, 2);
            for (int t = 0; t < 2; t++) {
                const int team = teams[t];
                u8 team_buf[16];
                int tlen = bc_build_team_score(team_buf, sizeof(team_buf),
                                                (u8)team,
                                                g_team_kills[team],
                                                g_team_scores[team]);
                if (tlen > 0) bc_queue_reliable(peer_slot, team_buf, tlen);
            }
        }
    }

    /* One who came back with a score: it was told when their name was heard, to those
     * playing then. Who got in since, as another coming back beside them, heard it
     * neither then nor with their own sync, which leaves out who is not in yet. */
    if (!listed && !bc_script_mission_on() &&
        (g_player_kills[peer_slot] || g_player_deaths[peer_slot] ||
         g_player_scores[peer_slot])) {
        u8 score_buf[32];
        const int slen = score_of(peer_slot, score_buf);
        for (int i = 1; i < BC_MAX_PLAYERS && slen > 0; i++)
            if (i != peer_slot && g_peers.peers[i].state >= PEER_IN_GAME)
                bc_queue_reliable(i, score_buf, slen);
    }

    bc_forget_unseen(peer_slot);
    /* Forward cached ObjCreateTeam for every already-spawned ship */
    for (int i = 1; i < bc_ship_slots(); i++) {
        if (i == peer_slot) continue;
        bc_peer_t *other = &g_peers.peers[i];
        if (other->state >= PEER_IN_GAME && other->has_ship && other->spawn_len > 0) {
            bc_stel_why("joined: ship as it is");
            const bool told = bc_send_ship_as_it_is(peer_slot, i);
            bc_stel_why(NULL);
            if (!told) continue;                /* in warp: told when it arrives */
            bc_note_ship_held(peer_slot, i);
            LOG_DEBUG("handshake", "slot=%d forwarding spawn from slot %d (%d bytes)",
                      peer_slot, i, other->spawn_len);
        }
    }

    send_torpedoes(peer_slot);
    for (int i = 1; i < bc_ship_slots(); i++) bc_send_holes_of(peer_slot, i);
}


static void send_settings_and_gameinit(int peer_slot)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    u8 payload[512];
    int len;

    if (!peer->captain) bc_round_for_accepted_person();

    /* Opcode 0x28 -- sent before Settings (observed in all stock dedi traces).
     * Purpose unclear (possibly "checksum exchange complete" signal).
     * Wire format: 1 byte, just the opcode, no payload. */
    payload[0] = BC_OP_NO_FILES_LEFT;
    bc_queue_reliable(peer_slot, payload, 1);
    LOG_DEBUG("handshake", "slot=%d sending opcode 0x28", peer_slot);

    /* Settings (opcode 0x00) -- reliable.
     * Player slot in Settings is the game-level slot (0-based), not the
     * network peer index. Stock dedi sends slot=0 for first joiner.
     * peer_slot 1 -> game_slot 0, peer_slot 2 -> game_slot 1, etc. */
    u8 game_slot = (u8)(peer_slot > 0 ? peer_slot - 1 : 0);
    if (peer->captain) {
        u8 numbers[5] = { BC_MSG_CAPTAIN_NUMBERS };
        const i32 first = bc_next_ship_number(game_slot);
        memcpy(numbers + 1, &first, 4);
        bc_queue_reliable(peer_slot, numbers, (int)sizeof(numbers));
    }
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
    bc_clear_seat_wreck(peer_slot);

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
 * With 32 slots and a 2-second window this comfortably covers every
 * realistic scenario, a full house of 16 leaving at once included.
 * ---------------------------------------------------------------------------
 */
#define BC_CONNECT_RATE_LIMIT_MS  2000  /* 2-second cooldown after disconnect */
#define BC_CONNECT_RATE_SLOTS     32    /* ring-buffer size; ≥ BC_MAX_PLAYERS  */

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

/* The clients take a player off their list when they hear of the goodbye, or that the
 * host threw them out. Only their own number or the host's ends the game for them. */
static void tell_of_leaver(int slot, bool timed_out)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (i == slot || g_peers.peers[i].state < PEER_WAITING) continue;
        tell_leaving(i, slot, timed_out ? BC_BOOT_TIMED_OUT + 1 : LEFT);
    }
}

void bc_handle_peer_disconnect(int slot, bool timed_out)
{
    if (g_peers.peers[slot].state == PEER_EMPTY) return;

    u64 trace;
    u32 conn;
    bc_tel_cause_get(&trace, &conn);        /* a timeout has no packet to say who */
    bc_tel_cause(trace, bc_stel_conn(slot));
    TEL("player.leave", slot, TEL_N("timed_out", timed_out),
        TEL_WHO("name", g_peers.peers[slot].name), TEL_N("state", g_peers.peers[slot].state),
        TEL_N("score", g_peers.peers[slot].score), TEL_N("kills", g_peers.peers[slot].kills),
        TEL_N("deaths", g_peers.peers[slot].deaths));
    bc_tel_cause(trace, conn);
    tell_of_leaver(slot, timed_out);
    bc_shots_leave(slot);
    forget_announcements(slot);
    if (!g_peers.peers[slot].captain && g_peers.peers[slot].state >= PEER_LOBBY)
        bc_note_person_left(g_peers.peers[slot].addr.ip);
    if (g_peers.peers[slot].has_ship || g_peers.peers[slot].ship.dying_time > 0.0f) {
        /* "... has left the game" */
        u8 left[64];
        int len = bc_delete_player_anim_build(left, sizeof(left), g_peers.peers[slot].name);
        if (len > 0) bc_relay_to_others(slot, left, len, true);
    }
    bc_lose_leaving_ship(slot);
    if (g_peers.peers[slot].state >= PEER_IN_GAME)
        bc_script_mission_left(bc_player_id_of(&g_player_ids, slot));
    bc_script_mission_seat_free(slot);
    bc_updates_keep_wreck(slot);

    /* Preserve score/team entries for reconnect by player name. */
    g_player_scores[slot] = g_peers.peers[slot].score;
    g_player_kills[slot] = g_peers.peers[slot].kills;
    g_player_deaths[slot] = g_peers.peers[slot].deaths;
    const int heir = timed_out ? heir_of(slot) : 0;
    if (heir) hand_score_on(slot, heir);
    else store_reconnect_score(slot);
    const i32 number = bc_player_id_of(&g_player_ids, slot);
    if (g_peers.peers[slot].state >= PEER_IN_GAME && bc_is_valid_player_id(number)) {
        g_gone_scores[number] = (bc_gone_score_t){
            true, g_player_kills[slot], g_player_deaths[slot], g_player_scores[slot],
            g_player_teams[slot], "" };
        snprintf(g_gone_scores[number].name, sizeof(g_gone_scores[number].name),
                 "%s", g_peers.peers[slot].name);
        bc_player_id_keep(&g_player_ids, number);
    }

    /* What the leaver did to others is kept under their number; the rest of what is
     * tied to this slot goes. */
    const bool numbered = g_peers.peers[slot].state >= PEER_IN_GAME &&
                          bc_is_valid_player_id(number);
    memset(g_damage_ledger[slot], 0, sizeof(g_damage_ledger[slot]));
    memset(g_gone_damage[slot], 0, sizeof(g_gone_damage[slot]));
    for (int t = 0; t < bc_ship_slots(); t++) {
        if (numbered && t != slot)
            g_gone_damage[t][number] += g_damage_ledger[t][slot].shield_damage +
                                        g_damage_ledger[t][slot].hull_damage;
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

    g_peers.peers[slot].respawn_timer = 0.0f;
    g_peers.peers[slot].respawn_class = -1;

    /* Rate-limit guard: stamp this IP so a rapid reconnect is rejected.
     * Must be called before bc_peers_remove() while the addr is still valid. */
    record_disconnect_ip(g_peers.peers[slot].addr.ip, bc_ms_now());

    bc_player_id_leave(&g_player_ids, slot, bc_ms_now());
    bc_peers_vacate(&g_peers, slot, bc_ms_now());
    bc_peers_remove(&g_peers, slot);
    LOG_INFO("net", "Player removed: %s (slot %d), %d remaining",
             addr_str, slot, g_peers.count - 1);
    if (heir) bc_check_score_limit();
}

static int seated(bool captains)
{
    int n = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        n += g_peers.peers[i].state != PEER_EMPTY && g_peers.peers[i].captain == captains;
    return n;
}

static bool connect_from(const bc_addr_t *from, u32 key, bool captain, u32 said,
                         u8 given, bc_reliable_queue_t *asked);

void bc_handle_connect(const bc_addr_t *from, u32 key)
{
    connect_from(from, key, false, 0, 0, NULL);
}

void bc_handle_connect_as(const bc_addr_t *from, u32 key, bool captain)
{
    connect_from(from, key, captain, 0, 0, NULL);
}

void bc_handle_connect_said(const bc_addr_t *from, u32 key, bool captain, u32 said)
{
    connect_from(from, key, captain, said, 0, NULL);
}

void bc_identity_name(const u8 *body, int len, char name[BC_PLAYER_NAME_SIZE])
{
    int j = 0;
    for (int k = 8; k + 1 < len && j < BC_PLAYER_NAME_SIZE - 2; k += 2) {
        const u8 lo = body[k], hi = body[k + 1];
        if (lo == 0 && hi == 0) break;
        name[j++] = (char)(hi == 0 ? lo : '?');
    }
    name[j] = '\0';
}

/* A seat that may be the asker's own from before: sent from the same address, saying the
 * same address of its own, under another key, and silent long enough. name: and called
 * exactly so, as a kept score is (other capitals may be somebody else); NULL: whatever it is called, for the name is not known yet. The longest silent. */
static int silent_seat_of(const bc_addr_t *from, u32 key, u32 said, const char *name,
                          u32 now)
{
    int found = -1;
    u32 longest = BC_REPLACE_SILENT_MS - 1;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (p->state == PEER_EMPTY || p->captain || p->connect_key == key ||
            p->addr.ip != from->ip || p->said_ip != said ||
            (name && strcmp(p->name, name) != 0))
            continue;
        if (now - p->last_recv_time > longest) {
            longest = now - p->last_recv_time;
            found = i;
        }
    }
    return found;
}

void bc_take_own_seat(int slot)
{
    const bc_peer_t *peer = &g_peers.peers[slot];
    const u32 now = bc_ms_now();
    const int old = peer->captain || !peer->name[0] ? -1
        : silent_seat_of(&peer->addr, peer->connect_key, peer->said_ip, peer->name, now);
    if (old < 0 || old == slot) return;
    LOG_INFO("net", "slot=%d is %s again, silent for %u ms", old, peer->name,
             now - g_peers.peers[old].last_recv_time);
    bc_handle_peer_disconnect(old, false);
}

bool bc_seat_caller(const bc_addr_t *from, u32 key, u32 said, u8 number,
                    const char *name, bc_reliable_queue_t *asked)
{
    const u32 now = bc_ms_now();
    const int old = silent_seat_of(from, key, said, name, now);
    if (old >= 0) {
        LOG_INFO("net", "slot=%d is %s again, silent for %u ms", old, name,
                 now - g_peers.peers[old].last_recv_time);
        bc_handle_peer_disconnect(old, false);
    }
    /* Seated if there is room, which without a silent seat of theirs there is only if
     * somebody has left since they asked. */
    return connect_from(from, key, false, said, number, asked);
}

/* The server's own machine. Its own captains and any local test clients all share this
 * one address, so the per-address limit below is not applied to it. */
static bool addr_is_loopback(u32 ip)
{
    return ((const u8 *)&ip)[0] == 127;
}

/* At most this many joins may be in progress from one address at once, so several people
 * behind one router can all still be joining together while one address cannot hold many
 * half-finished seats. Not applied to the server's own machine. */
#define BC_UNFINISHED_PER_ADDR 4

/* given: the number a caller was asked their name under, 0 for who just connects;
 * asked: what has been sent them so far. True if they now have a seat. */
static bool connect_from(const bc_addr_t *from, u32 key, bool captain, u32 said,
                         u8 given, bc_reliable_queue_t *asked)
{
    char addr_str[32];
    bc_addr_to_string(from, addr_str, sizeof(addr_str));
    LOG_DEBUG("net", "handle_connect: from=%s", addr_str);

    int slot = bc_peers_find(&g_peers, from);
    if (slot >= 0) {
        LOG_WARN("net", "Duplicate connect from %s (slot %d)", addr_str, slot);
        return false;
    }

    /* Rate limit: reject rapid reconnects from IPs that recently disconnected.
     * Silently drop -- no BootPlayer reply -- to avoid giving the attacker
     * timing feedback they could use to tune the churn interval. */
    if (!captain && !given && connect_rate_limited(from->ip, bc_ms_now())) {
        LOG_DEBUG("net", "Rate limited connect from %s (reconnected too soon)",
                  addr_str);
        return false;
    }

    /* Hold one address to a few joins in progress at once. Silent, like the reconnect
     * limit above, so no reply is sent to an address that already has its share. */
    if (!captain && !given && !addr_is_loopback(from->ip) &&
        bc_unfinished_from_addr(&g_peers, from->ip) >= BC_UNFINISHED_PER_ADDR) {
        LOG_DEBUG("net", "connect from %s: that address already has %d joins in progress",
                  addr_str, BC_UNFINISHED_PER_ADDR);
        return false;
    }

    f32 burning[BC_MAX_PLAYERS] = { 0.0f };
    for (int i = 1; i < BC_MAX_PLAYERS; i++) burning[i] = bc_seat_wreck_seconds(i);

    /* The seats the server list shows are the seats there are for people; the
     * captains have theirs beside them, and neither takes the other's. */
    const int of_captains = bc_captains_seats();
    /* (Who was asked at the door is one coming back, not the first to come.) */
    if (!captain && !given && seated(false) < g_info.maxplayers)
        bc_round_for_first_person(from->ip);
    mark_held_numbers();
    slot = seated(captain) >= (captain ? of_captains : g_info.maxplayers) ||
           (!given && !bc_player_id_any_free(&g_player_ids))
         ? -1
         : bc_peers_add_player(&g_peers, from, g_info.maxplayers + of_captains,
                               bc_ms_now(), burning);
    if (slot >= 0) g_peers.peers[slot].captain = captain;
    if (slot < 0 && given) return false;
    if (slot < 0) {
        /* Full: but it may be one of our own silent players, come back. The name says,
         * and can be asked for without a seat. */
        if (!captain && silent_seat_of(from, key, said, NULL, bc_ms_now()) >= 0 &&
            bc_door_ask_name(from, key, said))
            return false;
        TEL("player.refused", -1, TEL_S("why", "full"), TEL_WHO("from", addr_str),
            TEL_N("seats_taken", g_peers.count - 1), TEL_N("seats", g_info.maxplayers));
        /* The key tells a game asking again from one started anew. */
        LOG_WARN("net", "Server full, refusing %s, connect key %u", addr_str, key);
        g_stats.boots_full++;
        bc_refuse_at_door(from, key, BC_BOOT_SERVER_FULL);
        return false;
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

    bc_tel_ship(slot, 0);       /* whoever sat here before had a ship, this one has none */
    bc_stel_connect(slot);
    TEL("player.connect", slot, TEL_WHO("from", addr_str), TEL_N("key", key),
        TEL_N("seats_taken", g_peers.count - 1), TEL_N("seats", g_info.maxplayers));

    bc_forget_seat_wrecks(slot);
    g_seat_held &= ~(1u << slot);
    clear_slot_score_state(slot);
    if (given) bc_player_id_sit(&g_player_ids, slot, given, bc_ms_now());
    const u8 player_id = given ? given
                       : (u8)bc_player_id_take(&g_player_ids, slot, bc_ms_now());
    g_gone_scores[player_id].listed = false;    /* the number is somebody else's now */
    for (int t = 0; t < bc_ship_slots(); t++) g_gone_damage[t][player_id] = 0.0f;
    g_peers.peers[slot].last_recv_time = bc_ms_now();
    g_peers.peers[slot].connect_time = bc_ms_now();
    g_peers.peers[slot].connect_key = key;
    g_peers.peers[slot].said_ip = said;
    g_peers.peers[slot].score = 0;
    g_peers.peers[slot].kills = 0;
    g_peers.peers[slot].deaths = 0;

    LOG_INFO("net", "Player connected from %s -> slot %d (%d/%d), connect key %u",
             addr_str, slot, g_peers.count - 1, g_info.maxplayers, key);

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
        /* The seat's own: the name and the leaving find the record by it. */
        rec->connect_time = g_peers.peers[slot].connect_time;
    }

    /* Tell the modules before the checksum exchange starts.  Players hear
     * about the newcomer from bc_learn_identity(), once there is a name. */
    {
        obc_peer_info_t pi;
        pi.slot      = slot;
        pi.wire_id   = player_id;
        pi.addr_ip   = from->ip;
        pi.addr_port = from->port;
        obc_event_fire(obc_module_api_current(), OBC_EVENT_PLAYER_CONNECTED, slot, &pi);
    }

    /* Connect answer and first ChecksumReq go in one packet, as from a stock dedi.
     * Between two rounds only the answer: the player waits, see bc_waiting_tick(). */
    if (given) {
        g_peers.peers[slot].system_out = *asked;    /* they have their answer */
        memset(asked, 0, sizeof(*asked));
    } else {
        bc_queue_system(slot, BC_TRANSPORT_CONNECT, &player_id, 1);
    }
    if (g_accept_new_players) {
        bc_start_checksums(slot);
    } else {
        LOG_INFO("net", "slot=%d waits for the next round", slot);
        g_peers.peers[slot].state = PEER_WAITING;
        g_peers.peers[slot].state_time = bc_ms_now();
        bc_flush_peer(slot);
    }
    return true;
}

/* Tell the player which file is wrong, or our version. The client shows it and leaves by
 * itself, so the seat stays taken until its goodbye. */
static void reject_checksum(int peer_slot, u8 opcode, const char *text)
{
    u8 msg[256];
    int len = bc_file_refusal_build(msg, sizeof(msg), opcode, text);

    g_stats.boots_checksum++;
    TEL("checksum.refused", peer_slot, TEL_N("opcode", opcode), TEL_DATA("what", text));
    LOG_INFO("handshake", "slot=%d refused: %s %s", peer_slot,
             opcode == BC_OP_VERSION_MISMATCH ? "not version" : "wrong file", text);
    if (len > 0) bc_queue_reliable(peer_slot, msg, len);
    bc_flush_peer(peer_slot);
    g_peers.peers[peer_slot].state = PEER_REFUSED;
    g_peers.peers[peer_slot].state_time = bc_ms_now();
}

void bc_handle_checksum_response(int peer_slot,
                                 const bc_transport_msg_t *msg)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    TEL("checksum.response", peer_slot, TEL_N("round", peer->checksum_round),
        TEL_N("final", peer->state == PEER_CHECKSUMMING_FINAL), TEL_N("len", msg->payload_len));
    if (msg->payload_len >= 2 && msg->payload[1] == BC_CLIENT_FIX_ROUND &&
        (g_fix[peer_slot] != FIX_NONE || offered_parts())) {
        if (peer->state == PEER_CHECKSUMMING &&
            (g_fix[peer_slot] == FIX_ASKED || g_fix[peer_slot] == FIX_SENT ||
             g_fix[peer_slot] == FIX_LOOK))
            fix_answer(peer_slot, msg);
        return;
    }
    if (peer->state == PEER_CHECKSUMMING && g_fix[peer_slot] != FIX_NONE) return;

    /* Handle 0xFF final round response */
    if (peer->state == PEER_CHECKSUMMING_FINAL) {
        /* Parse the response to verify it's well-formed */
        static bc_checksum_resp_t resp;     /* 266 KB */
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
            reject_checksum(peer_slot, BC_OP_SYS_CHECKSUM_FAIL, "Scripts/Multiplayer");
            return;
        }
        if (!g_no_checksum && g_manifest_loaded &&
            g_manifest.dir_count > BC_MANIFEST_MULTIPLAYER) {
            /* The original sends the player its own copy of a file that differs. We
             * have no game files to send, so it is refused like any other. */
            char path[3 * BC_MANIFEST_MAX_NAME];
            bc_checksum_result_t result = bc_checksum_final_validate(
                msg->payload, msg->payload_len,
                &g_manifest.dirs[BC_MANIFEST_MULTIPLAYER], path, sizeof(path));
            if (result != CHECKSUM_OK) {
                LOG_WARN("handshake", "slot=%d round 0xFF FAILED: %s", peer_slot,
                         bc_checksum_result_name(result));
                reject_checksum(peer_slot, BC_OP_SYS_CHECKSUM_FAIL, path);
                return;
            }
        }
        LOG_DEBUG("handshake", "slot=%d checksum round 0xFF validated "
                  "(%d files, %d subdirs, dir=0x%08X)",
                  peer_slot, resp.file_count, resp.subdir_count, resp.dir_hash);
        if (bc_seat_wreck_seconds(peer_slot) > 0.0f) {
            if (!(g_seat_held >> peer_slot & 1u))
                LOG_INFO("handshake", "slot=%d waits %.1f s for the seat's wreck to go",
                         peer_slot, bc_seat_wreck_seconds(peer_slot));
            g_seat_held |= 1u << peer_slot;
            return;
        }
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
        static bc_checksum_resp_t resp;     /* 266 KB */
        if (!bc_checksum_response_parse(&resp, msg->payload, msg->payload_len)) {
            LOG_WARN("handshake", "slot=%d round %d parse error (len=%d)",
                     peer_slot, round, msg->payload_len);
            reject_checksum(peer_slot, BC_OP_SYS_CHECKSUM_FAIL,
                            g_manifest.dirs[round].path);
            return;
        }
        if (round == 0 && resp.ref_hash != g_manifest.version_hash) {
            reject_checksum(peer_slot, BC_OP_VERSION_MISMATCH, g_manifest.version);
            return;
        }

        bc_checksum_result_t result =
            bc_checksum_response_validate(&resp, &g_manifest.dirs[round]);

        if (result != CHECKSUM_OK) {
            LOG_WARN("handshake", "slot=%d round %d FAILED: %s "
                     "(dir=0x%08X, %d files)",
                     peer_slot, round, bc_checksum_result_name(result),
                     resp.dir_hash, resp.file_count);
            char path[3 * BC_MANIFEST_MAX_NAME];
            bc_checksum_wrong_path(&resp, &g_manifest.dirs[round], path, sizeof(path));
            reject_checksum(peer_slot, BC_OP_SYS_CHECKSUM_FAIL, path);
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

void bc_seat_wait_tick(void)
{
    for (int i = 1; i < BC_MAX_PLAYERS && g_seat_held; i++) {
        if (!(g_seat_held >> i & 1u)) continue;
        if (g_peers.peers[i].state == PEER_CHECKSUMMING_FINAL) {
            if (bc_seat_wreck_seconds(i) > 0.0f) continue;
            send_settings_and_gameinit(i);
        }
        g_seat_held &= ~(1u << i);      /* started, or gone meanwhile */
    }
}
