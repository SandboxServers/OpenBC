/* ports: 29640 29645 29870-29880 */
/*
 * Join Flow Test -- verifies DeletePlayerUI (0x17) is sent to the
 * joining player during the NewPlayerInGame response sequence, and
 * DeletePlayerAnim (0x18) is sent to remaining players on disconnect.
 *
 * Issue #59: stock server sends 0x17 after NewPlayerInGame (0x2A)
 * to add the joining player to the engine's internal player list.
 * Without it, the scoreboard UI cannot display any players.
 *
 * Issue #102: stock server sends 0x18 as part of the disconnect
 * cleanup sequence to display "Player X has left" floating text.
 */

#include <math.h>
#include "test_util.h"
#include "fixtures/module_path.h"
#include "test_harness.h"
#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/opcodes.h"
#include "openbc/handshake.h"
#include "stock_spawns.h"

#include <string.h>

#define JF_PORT       29870
#define JF_STRAY_PORT  29640
#define JF_REJOIN_PORT 29645     /* 29881 is test_self_destruct's */
#define MANIFEST_PATH "tests/fixtures/manifest.json"
#define GAME_DIR      "tests/fixtures/"

static i32 read_i32_le(const u8 *p)
{
    return (i32)((u32)p[0] |
                 ((u32)p[1] << 8) |
                 ((u32)p[2] << 16) |
                 ((u32)p[3] << 24));
}

/*
 * Verify that the joining player receives their own DeletePlayerUI (0x17)
 * with event_code = BC_EVENT_NEW_PLAYER (0x008000F1) after sending
 * NewPlayerInGame (0x2A).
 */
TEST(join_sends_delete_player_ui_to_self)
{
    bool net_ok = false;
    bool srv_ok = false;
    int fail = 0;

    bc_test_server_t srv;
    bc_test_client_t cli;
    memset(&srv, 0, sizeof(srv));
    memset(&cli, 0, sizeof(cli));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;

    CHECK(test_server_start(&srv, JF_PORT, MANIFEST_PATH));
    srv_ok = true;

    /* --- Manual handshake (replicates test_client_connect steps 1-5) --- */
    {
        const char *name = "JoinFlowTest";
        u8 slot = 0;
        memset(&cli, 0, sizeof(cli));
        cli.slot = slot;
        cli.seq_out = 0;
        strncpy(cli.name, name, sizeof(cli.name) - 1);
        cli.server_addr.ip = htonl(0x7F000001);
        cli.server_addr.port = htons(JF_PORT);
        CHECK(bc_socket_open(&cli.sock, 0));

        /* 1. Send Connect */
        u8 pkt[512];
        int len = bc_client_build_connect(pkt, sizeof(pkt), htonl(0x7F000001));
        CHECK(len > 0);
        tc_send_raw(&cli, pkt, len);

        /* 2. Receive ConnectAck + ChecksumReq round 0 */
        CHECK(tc_recv_raw(&cli, TC_HANDSHAKE_MS) > 0);
        bc_packet_t first_pkt, parsed;
        CHECK(bc_transport_parse(cli.recv_buf, cli.recv_len, &first_pkt));
        bc_transport_msg_t *round0_msg = tc_find_reliable_payload(&cli, &first_pkt);
        CHECK(round0_msg != NULL);

        /* 3. Send keepalive with name */
        len = bc_client_build_keepalive_name(pkt, sizeof(pkt), slot,
                                              htonl(0x7F000001), name);
        if (len > 0) tc_send_raw(&cli, pkt, len);

        /* 4. Checksum rounds 0-4 */
        for (int round = 0; round < 5; round++) {
            bc_transport_msg_t *msg;
            if (round == 0) {
                msg = round0_msg;
            } else {
                msg = NULL;
                u32 round_start = bc_ms_now();
                while ((int)(bc_ms_now() - round_start) < TC_HANDSHAKE_MS) {
                    if (tc_recv_raw(&cli, 200) <= 0) continue;
                    if (!bc_transport_parse(cli.recv_buf, cli.recv_len, &parsed))
                        continue;
                    msg = tc_find_reliable_payload(&cli, &parsed);
                    if (msg) break;
                }
                CHECK(msg != NULL);
            }

            u8 resp[4096];
            int resp_len;
            if (round < 4) {
                bc_checksum_request_t req;
                CHECK(bc_client_parse_checksum_request(msg->payload,
                                                        msg->payload_len, &req));
                static bc_client_dir_scan_t scan;
                CHECK(bc_client_scan_directory(GAME_DIR, req.directory,
                                                req.filter, req.recursive, &scan));
                resp_len = tc_build_real_checksum(resp, sizeof(resp),
                                                   (u8)round, &scan);
            } else {
                resp_len = bc_client_build_checksum_final(resp, sizeof(resp), 0);
            }
            CHECK(resp_len > 0);

            u8 out[4096];
            int out_len = bc_client_build_reliable(out, sizeof(out), slot,
                                                    resp, resp_len, cli.seq_out++);
            CHECK(out_len > 0);
            tc_send_raw(&cli, out, out_len);
        }

        /* 5. Drain Settings + GameInit */
        bool got_settings = false;
        bool got_gameinit = false;
        u32 drain_start = bc_ms_now();
        while ((int)(bc_ms_now() - drain_start) < 3000) {
            if (tc_recv_raw(&cli, 200) <= 0) {
                if (got_settings && got_gameinit) break;
                continue;
            }
            bc_packet_t parsed;
            if (!bc_transport_parse(cli.recv_buf, cli.recv_len, &parsed))
                continue;
            for (int i = 0; i < parsed.msg_count; i++) {
                bc_transport_msg_t *m = &parsed.msgs[i];
                if (m->type == BC_TRANSPORT_RELIABLE && (m->flags & 0x80)) {
                    tc_send_ack(&cli, m->seq);
                    if (m->payload_len > 0) {
                        if (m->payload[0] == BC_OP_SETTINGS) got_settings = true;
                        if (m->payload[0] == BC_OP_GAME_INIT) got_gameinit = true;
                    }
                }
            }
            if (got_settings && got_gameinit) break;
        }
        CHECK(got_settings);
        CHECK(got_gameinit);

        /* 6. Send NewPlayerInGame */
        u8 npig[2] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
        u8 npig_pkt[64];
        int npig_len = bc_client_build_reliable(npig_pkt, sizeof(npig_pkt), slot,
                                                  npig, 2, cli.seq_out++);
        CHECK(npig_len > 0);
        tc_send_raw(&cli, npig_pkt, npig_len);

        /* 7. Receive all join response messages and verify 0x17 is present */
        bool got_mission_init = false;
        bool got_delete_player_ui = false;
        u8 dpui_payload[32];
        int dpui_len = 0;

        u32 mi_start = bc_ms_now();
        while ((int)(bc_ms_now() - mi_start) < 3000) {
            if (tc_recv_raw(&cli, 200) <= 0) continue;

            bc_packet_t parsed;
            if (!bc_transport_parse(cli.recv_buf, cli.recv_len, &parsed))
                continue;

            for (int i = 0; i < parsed.msg_count; i++) {
                bc_transport_msg_t *m = &parsed.msgs[i];
                if (m->type == BC_TRANSPORT_RELIABLE && (m->flags & 0x80)) {
                    tc_send_ack(&cli, m->seq);
                    if (m->payload_len > 0) {
                        if (m->payload[0] == BC_MSG_MISSION_INIT)
                            got_mission_init = true;
                        if (m->payload[0] == BC_OP_DELETE_PLAYER_UI) {
                            got_delete_player_ui = true;
                            dpui_len = m->payload_len < (int)sizeof(dpui_payload)
                                     ? m->payload_len : (int)sizeof(dpui_payload);
                            memcpy(dpui_payload, m->payload, (size_t)dpui_len);
                        }
                    }
                }
            }
            if (got_mission_init && got_delete_player_ui) break;
        }

        cli.connected = true;

        /* Core assertions: joining player receives both MissionInit and 0x17 */
        CHECK(got_mission_init);
        CHECK(got_delete_player_ui);

        /* Verify 0x17 wire format: 18 bytes total
         * [0x17][factory=0x866:i32][event_code=0x8000F1:i32]
         * [src=0:i32][tgt=ship_id:i32][wire_peer:u8] */
        CHECK(dpui_len == 18);
        CHECK(dpui_payload[0] == BC_OP_DELETE_PLAYER_UI);

        /* Factory class ID = 0x00000866 (LE) */
        i32 factory = read_i32_le(dpui_payload + 1);
        CHECK(factory == (i32)BC_FACTORY_DELETE_PLAYER_UI);

        /* Event code = 0x008000F1 (NEW_PLAYER) */
        i32 event_code = read_i32_le(dpui_payload + 5);
        CHECK(event_code == (i32)BC_EVENT_NEW_PLAYER);

        /* Source object ID = 0 (no source) */
        i32 src_obj = read_i32_le(dpui_payload + 9);
        CHECK(src_obj == 0);

        /* Target object ID = ship ID for this player's game slot */
        i32 tgt_obj = read_i32_le(dpui_payload + 13);
        i32 expected_ship_id = bc_make_ship_id(0);  /* game_slot=0 for peer_slot=1 */
        CHECK(tgt_obj == expected_ship_id);

        /* Wire peer ID = peer_slot + 1 = 2 (first human player) */
        CHECK(dpui_payload[17] == 2);
    }

cleanup:
    if (cli.connected) test_client_disconnect(&cli);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

/*
 * Verify that when a second player joins, the first player receives
 * a DeletePlayerUI (0x17) for the new player (relay-to-others path).
 */
TEST(join_sends_delete_player_ui_to_others)
{
    bool net_ok = false;
    bool srv_ok = false;
    bool cli1_ok = false;
    bool cli2_ok = false;
    int fail = 0;

    bc_test_server_t srv;
    bc_test_client_t cli1, cli2;
    memset(&srv, 0, sizeof(srv));
    memset(&cli1, 0, sizeof(cli1));
    memset(&cli2, 0, sizeof(cli2));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup2; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;

    CHECK(test_server_start(&srv, JF_PORT + 1, MANIFEST_PATH));
    srv_ok = true;

    /* Connect first client normally */
    CHECK(test_client_connect(&cli1, JF_PORT + 1, "Player1", 0, GAME_DIR));
    cli1_ok = true;
    Sleep(100);
    test_client_drain(&cli1, 200);

    /* Connect second client */
    CHECK(test_client_connect(&cli2, JF_PORT + 1, "Player2", 0, GAME_DIR));
    cli2_ok = true;

    /* First client should receive DeletePlayerUI (0x17) for the second player,
     * and it must be the one that adds a player. */
    int msg_len = 0;
    const u8 *msg = test_client_expect_opcode(&cli1, BC_OP_DELETE_PLAYER_UI,
                                              &msg_len, 2000);
    CHECK(msg != NULL);
    CHECK(msg_len == 18);
    i32 event_code = read_i32_le(msg + 5);
    u8 wire_peer = msg[17];
    CHECK(event_code == (i32)BC_EVENT_NEW_PLAYER);

    /* Wire peer ID should be the second player's wire slot */
    CHECK(wire_peer == 3);  /* peer_slot=2 -> wire_slot=3 */

cleanup2:
    if (cli2_ok) test_client_disconnect(&cli2);
    if (cli1_ok) test_client_disconnect(&cli1);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

/* What a player who stays hears of one who leaves. */
typedef struct {
    int  left;              /* 0x18, with the right name */
    int  explosions;        /* 0x06 for the leaver's ship */
    int  deaths;            /* 0x36: the victim's deaths */
    i32  victim, killer;
    int  removed;           /* 0x14, or a 0x17 that is not a join */
    char order[8];
    const bc_test_client_t *watched;    /* whose list says who has arrived */
    int  newcomer_first;    /* number 4 was there before the leaver was said to go */
} leaving_t;

static void on_leaving(void *ctx, const u8 *p, int len)
{
    leaving_t *l = (leaving_t *)ctx;
    char what = 0;
    if (p[0] == BC_OP_DELETE_PLAYER_ANIM) {
        bc_delete_player_anim_event_t ev;
        if (bc_parse_delete_player_anim(p, len, &ev) &&
            strcmp(ev.player_name, "Leaver") == 0) l->left++;
        what = 'L';
        if (l->watched) l->newcomer_first = l->watched->introductions[4];
    } else if (p[0] == BC_OP_PYTHON_EVENT && len == 25) {
        l->explosions++;
        what = 'X';
    } else if (p[0] == BC_MSG_SCORE_CHANGE && len >= 13) {
        /* [36][killer][if there is one: kills, score][victim][deaths]... */
        l->killer = read_i32_le(p + 1);
        l->victim = read_i32_le(p + 5);
        l->deaths = read_i32_le(p + 9);
        what = 'S';
    } else if (p[0] == BC_OP_DESTROY_OBJ ||
               (p[0] == BC_OP_DELETE_PLAYER_UI && len >= 9 &&
                read_i32_le(p + 5) != (i32)BC_EVENT_NEW_PLAYER)) {
        l->removed++;
    }
    size_t n = strlen(l->order);
    if (what && n + 1 < sizeof(l->order)) l->order[n] = what;
}

/* The score entry about one player number that a joiner is given. */
typedef struct {
    i32 wanted, deaths;
    int found;
} entry_t;

static void on_entry(void *ctx, const u8 *p, int len)
{
    entry_t *e = (entry_t *)ctx;
    if (p[0] == BC_MSG_SCORE && len >= 17 && read_i32_le(p + 1) == e->wanted) {
        e->deaths = read_i32_le(p + 9);
        e->found++;
    }
}

/* As the original's host does it, seen in three recorded runs: the goodbye is passed on,
 * then "has left", the ship explodes and counts as a death with no killer. Whoever comes
 * back has a new number, for the clients still have the old one on their list. */
TEST(who_leaves_loses_the_ship_and_the_number)
{
    bool net_ok = false, srv_ok = false, stay_ok = false, leave_ok = false;
    int fail = 0;
    bc_test_server_t srv;
    static bc_test_client_t stay, leave;
    static leaving_t heard;
    entry_t entry = { 3, 0, 0 };
    u8 spawn[3 + sizeof(NOVA_SHIP_DATA)] = { BC_OP_OBJ_CREATE_TEAM, 1, 3 };
    memcpy(spawn + 3, NOVA_SHIP_DATA, sizeof(NOVA_SHIP_DATA));
    i32 id = bc_make_ship_id(1);
    for (int i = 0; i < 4; i++) spawn[7 + i] = (u8)((u32)id >> (8 * i));
    memset(&heard, 0, sizeof(heard));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup3; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, JF_PORT + 2, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect_observed(&stay, JF_PORT + 2, "Survivor", 0, GAME_DIR,
                                       on_leaving, &heard));
    stay_ok = true;
    CHECK(test_client_connect(&leave, JF_PORT + 2, "Leaver", 1, GAME_DIR));
    leave_ok = true;
    CHECK(stay.number == 2 && leave.number == 3);
    CHECK(test_client_send_reliable(&leave, spawn, (int)sizeof(spawn)));
    test_client_drain(&stay, 500);
    CHECK(heard.order[0] == 0 && stay.goodbyes[3] == 0);

    test_client_disconnect(&leave);
    leave_ok = false;
    /* The server ignores a connect for two seconds from when it takes the leaving in,
     * which on a busy machine is well after it was sent. So the wait before one may come
     * back is counted from when the goodbye is heard. */
    for (int i = 0; i < 100 && !stay.goodbyes[3]; i++) test_client_drain(&stay, 100);
    test_client_drain(&stay, 2300);
    CHECK(stay.goodbyes[3] == 1);
    CHECK(strcmp(heard.order, "LXS") == 0);
    CHECK(heard.left == 1 && heard.explosions == 1);
    CHECK(heard.killer == 0 && heard.victim == 3 && heard.deaths == 1);
    CHECK(heard.removed == 0);

    CHECK(test_client_connect_observed(&leave, JF_PORT + 2, "Leaver", 1, GAME_DIR,
                                       on_entry, &entry));
    leave_ok = true;
    test_client_drain(&leave, 300);
    test_client_drain(&stay, 300);
    for (int i = 0; i < 100 && !(entry.found && stay.introductions[4] &&
                                 leave.introductions[2]); i++) {
        test_client_drain(&leave, 50);
        test_client_drain(&stay, 50);
    }
    CHECK(leave.number == 4);
    CHECK(entry.found == 1 && entry.deaths == 1);  /* of the number that left */
    CHECK(stay.introductions[4] == 1 && strcmp(stay.known[4], "Leaver") == 0);
    CHECK(leave.introductions[2] == 1 && stay.strangers == 0 && leave.strangers == 0);

cleanup3:
    if (leave_ok) test_client_disconnect(&leave);
    if (stay_ok) test_client_disconnect(&stay);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

/* --- Joining a game that already has a ship in it --- */

typedef struct {
    int n;             /* game messages so far */
    int mission;       /* position of the first of each, -1 if none */
    int player_list;
    int score;
    int ship;
    int update;
    int early;         /* messages about the game sent before MissionInit */
    int ships;
    int scores;
    u8  spawn[256];
    int spawn_len;
} join_order_t;

static void note_first(int *where, int n)
{
    if (*where < 0) *where = n;
}

static void record_join(void *ctx, const u8 *payload, int len)
{
    join_order_t *o = ctx;
    int n = o->n++;

    switch (payload[0]) {
    case BC_OP_GAME_INIT:
        /* The real game takes a moment to answer. Anything the server sends
         * in that time reaches a client that has no mission loaded. */
        Sleep(400);
        return;
    case BC_MSG_MISSION_INIT:
        note_first(&o->mission, n);
        return;
    case BC_OP_DELETE_PLAYER_UI:
        note_first(&o->player_list, n);
        break;
    case BC_MSG_SCORE:
        note_first(&o->score, n);
        o->scores++;
        break;
    case BC_OP_OBJ_CREATE_TEAM:
        note_first(&o->ship, n);
        o->ships++;
        if (len <= (int)sizeof(o->spawn)) {
            memcpy(o->spawn, payload, (size_t)len);
            o->spawn_len = len;
        }
        break;
    case BC_OP_STATE_UPDATE:
        note_first(&o->update, n);
        break;
    default:
        return;
    }
    if (o->mission < 0) o->early++;
}

/* Stock order: MissionInit, scores, existing ships, the player list, and only then
 * updates for those ships (docs/network-flows/join-flow.md, section 5).
 * A real client crashed on joining when ships came before the mission. */
/* Ours: a game that crashed is started again and asks from the same computer while its
 * old seat still stands. After 15 seconds of silence the old player leaves as anybody
 * does: the others are told, the ship explodes, all before the newcomer is there. It
 * has a new number, so nothing later takes its ship away with the old one's. */
TEST(a_silent_player_coming_back_leaves_before_they_arrive)
{
    bool net_ok = false, srv_ok = false, stay_ok = false, back_ok = false;
    int fail = 0;
    bc_test_server_t srv;
    static bc_test_client_t stay, gone, back;
    gone.sock.fd = -1;      /* closed at the end, connected or not */
    static leaving_t heard;
    u8 spawn[3 + sizeof(NOVA_SHIP_DATA)] = { BC_OP_OBJ_CREATE_TEAM, 1, 3 };
    memcpy(spawn + 3, NOVA_SHIP_DATA, sizeof(NOVA_SHIP_DATA));
    i32 id = bc_make_ship_id(1);
    for (int i = 0; i < 4; i++) spawn[7 + i] = (u8)((u32)id >> (8 * i));
    memset(&heard, 0, sizeof(heard));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto done; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, JF_REJOIN_PORT, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect_observed(&stay, JF_REJOIN_PORT, "Survivor", 0, GAME_DIR,
                                       on_leaving, &heard));
    stay_ok = true;
    tc_connect_key = 1111;
    CHECK(test_client_connect(&gone, JF_REJOIN_PORT, "Leaver", 1, GAME_DIR));
    CHECK(stay.number == 2 && gone.number == 3);
    CHECK(test_client_send_reliable(&gone, spawn, (int)sizeof(spawn)));
    test_client_drain(&stay, 500);

    /* From here on nothing comes from the old game; the other one goes on talking. */
    for (u32 start = bc_ms_now(); bc_ms_now() - start < 15500; ) {
        test_client_drain(&stay, 500);
        tc_send_low_ack(&stay, 0);
    }
    CHECK(heard.order[0] == 0 && stay.goodbyes[3] == 0);

    /* The new game asks, from another port, and gives the same name: the old player
     * goes first, then the newcomer is there, under a number of its own and no other
     * name. */
    heard.watched = &stay;
    tc_connect_key = 2222;
    CHECK(test_client_connect(&back, JF_REJOIN_PORT, "Leaver", 1, GAME_DIR));
    back_ok = true;
    for (int i = 0; i < 100 && !stay.introductions[4]; i++) test_client_drain(&stay, 50);
    test_client_drain(&stay, 2300);
    CHECK(stay.goodbyes[3] == 1);
    CHECK(strcmp(heard.order, "LXS") == 0);
    CHECK(heard.left == 1 && heard.explosions == 1 && heard.victim == 3);
    CHECK(heard.newcomer_first == 0);
    CHECK(back.number == 4 && stay.introductions[4] == 1 && stay.goodbyes[4] == 0);

done:
    tc_connect_key = 0;
    bc_socket_close(&gone.sock);
    if (back_ok) test_client_disconnect(&back);
    if (stay_ok) test_client_disconnect(&stay);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

TEST(existing_ships_come_after_the_mission)
{
    static bc_test_client_t first, joiner;
    bc_test_server_t srv;
    join_order_t got;
    bool net_ok = false, srv_ok = false, first_ok = false, joiner_ok = false;
    int fail = 0;
    u8 spawn[3 + sizeof(NOVA_SHIP_DATA)] = { BC_OP_OBJ_CREATE_TEAM, 0, 2 };

    memset(&srv, 0, sizeof(srv));
    memset(&got, 0, sizeof(got));
    got.mission = got.player_list = got.score = got.ship = got.update = -1;
    memcpy(spawn + 3, NOVA_SHIP_DATA, sizeof(NOVA_SHIP_DATA));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup4; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, JF_PORT + 3, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&first, JF_PORT + 3, "Nova2", 0, GAME_DIR));
    first_ok = true;
    CHECK(test_client_send_reliable(&first, spawn, (int)sizeof(spawn)));
    test_client_drain(&first, 500);

    CHECK(test_client_connect_observed(&joiner, JF_PORT + 3, "Late", 1,
                                       GAME_DIR, record_join, &got));
    joiner_ok = true;
    test_client_drain(&joiner, 800);
    CHECK(got.update < 0);      /* nothing for somebody without a ship */
    {
        u8 own[sizeof(spawn)];
        i32 id = bc_make_ship_id(1);
        memcpy(own, spawn, sizeof(own));
        own[1] = 1;
        memcpy(own + 7, &id, 4);
        CHECK(test_client_send_reliable(&joiner, own, (int)sizeof(own)));
        test_client_drain(&joiner, 500);
    }

    printf("[mission %d, list %d, score %d, ship %d, update %d, early %d] ",
           got.mission, got.player_list, got.score, got.ship, got.update,
           got.early);
    CHECK(got.mission >= 0);
    CHECK(got.early == 0);
    CHECK(got.score > got.mission);
    CHECK(got.ship > got.score);
    CHECK(got.player_list > got.ship);  /* the original queues its 0x17 */
    CHECK(got.update > got.ship);
    CHECK(got.scores == 1); /* the player who was there, not the new one */
    CHECK(got.ships == 1);
    CHECK(got.spawn_len == (int)sizeof(spawn));
    /* As it is now: its health is what the server says, so only up to the place
     * and from the name to the star system is it what the owner sent. */
    CHECK(memcmp(got.spawn, spawn, 12) == 0);
    {
        f32 was[3], is[3];
        memcpy(was, spawn + 12, sizeof(was));
        memcpy(is, got.spawn + 12, sizeof(is));
        for (int i = 0; i < 3; i++) CHECK(fabsf(was[i] - is[i]) < 0.01f);
        int systems = 48 + spawn[47];
        systems += 1 + spawn[systems];
        CHECK(memcmp(got.spawn + 47, spawn + 47, (size_t)(systems - 47)) == 0);
        for (int i = 40; i < (int)sizeof(spawn); i++)
            if (got.spawn[i] != spawn[i])
                printf("[byte %d: %02X, sent %02X] ", i, got.spawn[i], spawn[i]);
    }

    /* Asking again must not create the same ship a second time. */
    {
        const u8 again[2] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
        CHECK(test_client_send_reliable(&joiner, again, 2));
        test_client_drain(&joiner, 500);
        CHECK(got.ships == 1);
    }

cleanup4:
    if (joiner_ok) test_client_disconnect(&joiner);
    if (first_ok) test_client_disconnect(&first);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

/* Counts what a client is told about joining players. */
typedef struct {
    int joins[16];       /* 0x17 joins by wire slot */
    int new_in_game;     /* 0x2A, which only clients send */
} join_news_t;

static void record_news(void *ctx, const u8 *p, int len)
{
    join_news_t *w = ctx;
    if (p[0] == BC_OP_NEW_PLAYER_IN_GAME) w->new_in_game++;
    if (p[0] == BC_OP_DELETE_PLAYER_UI && len >= 18 && p[5] == 0xF1 && p[17] < 16)
        w->joins[p[17]]++;
}

/* A second player of one name: told as it came and then as it is now, as by the
 * original, to the newcomer and to those in the game. */
TEST(a_taken_name_is_told_as_it_came_and_then_numbered)
{
    static bc_test_client_t c[2];
    bc_test_server_t srv;
    bool net_ok = false, srv_ok = false;
    int joined = 0, fail = 0;

    memset(&srv, 0, sizeof(srv));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup_twin; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, JF_PORT + 9, MANIFEST_PATH));
    srv_ok = true;

    for (int i = 0; i < 2; i++) {
        CHECK(test_client_connect(&c[i], JF_PORT + 9, "Twin", (u8)i, GAME_DIR));
        joined++;
        for (int j = 0; j <= i; j++) test_client_drain(&c[j], 300);
    }

    /* Everybody also hears their own name once a second from then on. */
    CHECK(c[0].introductions[2] >= 1 && strcmp(c[0].known[2], "Twin") == 0);
    CHECK(c[0].introductions[3] == 2 && c[1].introductions[3] >= 2);
    for (int i = 0; i < 2; i++) {
        CHECK(strcmp(c[i].first_known[3], "Twin") == 0);
        CHECK(strcmp(c[i].known[3], "Twin1") == 0);
    }
    CHECK(strcmp(c[1].known[2], "Twin") == 0);

cleanup_twin:
    for (int i = 0; i < joined; i++) test_client_disconnect(&c[i]);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

/* A player is told its own name once. After five quiet seconds it gets the one byte
 * the original sends then, and no name again. */
TEST(a_quiet_line_gets_nothing_and_no_name_again)
{
    static bc_test_client_t c;
    bc_test_server_t srv;
    bool net_ok = false, srv_ok = false, in = false;
    int fail = 0;

    memset(&srv, 0, sizeof(srv));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup_quiet; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, JF_PORT + 10, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect(&c, JF_PORT + 10, "Quiet", 0, GAME_DIR));
    in = true;
    test_client_drain(&c, 7000);
    CHECK(c.nothings >= 1);
    CHECK(c.introductions[2] == 1);

cleanup_quiet:
    if (in) test_client_disconnect(&c);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

/* The real game crashed, or fell silent, when it was told that a player it had
 * never been introduced to was joining. */
TEST(players_are_introduced_before_they_are_named)
{
    static bc_test_client_t c[3];
    static const char *const names[3] = { "Nova", "Nova2", "Late" };
    bc_test_server_t srv;
    join_news_t news[3];
    bool net_ok = false, srv_ok = false;
    int joined = 0, fail = 0;

    memset(&srv, 0, sizeof(srv));
    memset(news, 0, sizeof(news));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup5; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, JF_PORT + 4, MANIFEST_PATH));
    srv_ok = true;

    for (int i = 0; i < 3; i++) {
        CHECK(test_client_connect_observed(&c[i], JF_PORT + 4, names[i], (u8)i,
                                           GAME_DIR, record_news, &news[i]));
        joined++;
        for (int j = 0; j <= i; j++) test_client_drain(&c[j], 300);
    }

    for (int i = 0; i < 3; i++) {
        CHECK(c[i].strangers == 0);
        CHECK(news[i].new_in_game == 0);
        for (int j = 0; j < 3; j++) {
            CHECK(strcmp(c[i].known[j + 2], names[j]) == 0);
            /* One 0x17 per join, to those present: none about earlier players */
            CHECK(news[i].joins[j + 2] == (j >= i ? 1 : 0));
        }
    }

cleanup5:
    for (int i = 0; i < joined; i++) test_client_disconnect(&c[i]);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

/* Introductions are repeated until acknowledged, and acknowledging one says
 * nothing about the game message that happens to have the same number. */
TEST(introductions_and_game_messages_are_acknowledged_separately)
{
    static bc_test_client_t first, second;
    bc_test_server_t srv;
    bool net_ok = false, srv_ok = false, first_ok = false, second_ok = false;
    int fail = 0, seen, dups;

    memset(&srv, 0, sizeof(srv));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup6; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, JF_PORT + 5, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect(&first, JF_PORT + 5, "Nova", 0, GAME_DIR));
    first_ok = true;
    test_client_drain(&first, 300);

    seen = first.seen_count;
    first.skip_game_acks = first.skip_identity_acks = true;
    CHECK(test_client_connect(&second, JF_PORT + 5, "Nova2", 1, GAME_DIR));
    second_ok = true;
    test_client_drain(&first, 300);
    /* On a busy machine it may have been repeated already: nobody acknowledged it. */
    CHECK(first.introductions[3] >= 1);
    /* The announcement waits for the introduction's acknowledgement; a line of chat
     * is a game message that does not */
    {
        u8 chat[64];
        int len = bc_build_chat(chat, sizeof(chat), 3,       /* the second's number */
                                false, "hello");
        CHECK(len > 0 && test_client_send_reliable(&second, chat, len));
    }
    test_client_drain(&first, 300);
    CHECK(first.seen_count > seen);

    /* Acknowledge the new game messages, but as if they were introductions */
    for (int i = seen; i < first.seen_count; i++)
        tc_send_low_ack(&first, first.seen_seq[i % TC_SEEN_WINDOW]);
    dups = first.dup_count;
    const int told = first.introductions[3];
    test_client_drain(&first, 3500);
    CHECK(first.introductions[3] > told);
    CHECK(first.dup_count > dups);

    /* Acknowledged properly, both stop */
    first.skip_game_acks = first.skip_identity_acks = false;
    test_client_drain(&first, 3500);
    seen = first.introductions[3];
    dups = first.dup_count;
    test_client_drain(&first, 3500);
    CHECK(first.introductions[3] == seen);
    CHECK(first.dup_count == dups);

cleanup6:
    if (second_ok) test_client_disconnect(&second);
    if (first_ok) test_client_disconnect(&first);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

/* A test client's port is one the system picks, and another test's server may still be
 * sending to whoever had it before. A game hears its own server only. */
#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto done; \
    } \
} while(0)

TEST(a_packet_from_elsewhere_is_not_heard)
{
    bc_test_client_t cli;
    bc_socket_t server, other;
    int fail = 0;
    memset(&cli, 0, sizeof(cli));
    cli.sock.fd = server.fd = other.fd = -1;
    CHECK(bc_net_init());
    CHECK(bc_socket_open_at(&server, htonl(0x7F000001), (u16)JF_STRAY_PORT));
    CHECK(bc_socket_open(&other, 0));
    CHECK(bc_socket_open(&cli.sock, 0));
    cli.server_addr.ip = htonl(0x7F000001);
    cli.server_addr.port = htons(JF_STRAY_PORT);

    u8 hello[] = { BC_DIR_CLIENT, 0 }, buf[64];
    tc_send_raw(&cli, hello, sizeof(hello));
    bc_addr_t at;
    int got = 0;
    for (int i = 0; i < 2000 && got <= 0; i++, Sleep(1))
        got = bc_socket_recv(&server, &at, buf, sizeof(buf));
    CHECK(got > 0);

    /* a reliable message of another game first, then the server's */
    u8 stray[] = { 0x01, 1, 0x32, 6, 0x80, 0, 1, 0x1D };
    u8 own[]   = { 0x01, 1, 0x32, 6, 0x80, 0, 1, 0x20 };
    alby_cipher_encrypt(stray, sizeof(stray));
    alby_cipher_encrypt(own, sizeof(own));
    bc_socket_send(&other, &at, stray, sizeof(stray));
    bc_socket_send(&server, &at, own, sizeof(own));

    CHECK(tc_recv_raw(&cli, TC_HANDSHAKE_MS) == (int)sizeof(own));
    CHECK(cli.recv_buf[7] == 0x20);
    CHECK(tc_recv_raw(&cli, 200) == 0);
done:
    bc_socket_close(&cli.sock);
    bc_socket_close(&server);
    bc_socket_close(&other);
    bc_net_shutdown();
    ASSERT(fail == 0);
}
#undef CHECK

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto done; \
    } \
} while (0)

TEST(a_program_that_is_not_the_original_is_told_apart)
{
    bc_test_server_t srv;
    bc_test_client_t plain, other;
    int fail = 0;
    bool net_ok = false, srv_ok = false;
    memset(&plain, 0, sizeof(plain));
    memset(&other, 0, sizeof(other));
    plain.sock.fd = other.sock.fd = -1;

    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, JF_PORT + 6, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect(&plain, JF_PORT + 6, "Plain", 0, GAME_DIR));
    tc_ready_mark = 'D';
    CHECK(test_client_connect(&other, JF_PORT + 6, "Other", 1, GAME_DIR));
    tc_ready_mark = 0;
    test_server_stop(&srv);
    srv_ok = false;

    {
        char path[256], line[512];
        int marked = 0;
        snprintf(path, sizeof(path), "server_test_%u%s.log", JF_PORT + 6,
                 test_part_tag());
        FILE *f = fopen(path, "r");
        CHECK(f != NULL);
        while (fgets(line, sizeof(line), f))
            if (strstr(line, "another program than the original")) marked++;
        fclose(f);
        CHECK(marked == 1);
    }

done:
    tc_ready_mark = 0;
    if (plain.sock.fd != -1) test_client_disconnect(&plain);
    if (other.sock.fd != -1) test_client_disconnect(&other);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);
}
#undef CHECK

/* Both DLLs, a Lua filter bound by TOML and the real UDP path. A sender
 * correction, a muted player and a module-only length limit distinguish the
 * configured path from the built-in relay. */
TEST(chat_modules_on_loopback)
{
    static bc_test_client_t first, second;
    bc_test_server_t srv = {0};
    bool net_ok = false, srv_ok = false, first_ok = false, second_ok = false;
    int fail = 0;
    const char *path = "build/tests/chat_modules.toml";
    FILE *file = fopen(path, "wb");
    ASSERT(file);
    fputs("[game]\nmode_file = 'modes/deathmatch.toml'\n"
          "mission_file = 'tests/fixtures/binding-mission.toml'\n"
          "[[modules]]\nname='protocol'\ndll='build/modules/protocol" MODULE_EXT "'\n"
          "[[modules]]\nname='chat'\ndll='build/modules/chat" MODULE_EXT "'\n"
          "[modules.config]\nmax_message_length=8\n"
          "[[modules]]\nname='filter'\nlua='tests/fixtures/wave2.lua'\n", file);
    ASSERT_EQ_INT(0, fclose(file));
#define CHECK(expr) do { if (!(expr)) { printf("Failed: %s\n", #expr); fail++; goto done; } } while (0)
    g_test_server_args[0] = "--config";
    g_test_server_args[1] = path;
    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, JF_PORT + 7, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect(&first, JF_PORT + 7, "First", 0, GAME_DIR));
    first_ok = true;
    CHECK(test_client_connect(&second, JF_PORT + 7, "Second", 1, GAME_DIR));
    second_ok = true;
    test_client_drain(&first, 300);
    test_client_drain(&second, 300);
    u8 wire[64];
    int len = bc_build_chat(wire, sizeof(wire), 2, false, "muted");
    CHECK(len > 0 && test_client_send_reliable(&first, wire, len));
    len = bc_build_chat(wire, sizeof(wire), 3, false, "too-long!");
    CHECK(len > 0 && test_client_send_reliable(&second, wire, len));
    len = bc_build_chat(wire, sizeof(wire), 2, false, "accepted");
    CHECK(len > 0 && test_client_send_reliable(&second, wire, len));
    bc_test_client_t *client[] = { &first, &second };
    for (int i = 0; i < 2; ++i) {
        int got;
        bc_chat_event_t chat;
        const u8 *msg = test_client_expect_opcode(client[i], BC_MSG_CHAT, &got, 3000);
        CHECK(msg && bc_parse_chat_message(msg, got, &chat));
        CHECK(chat.sender_id == 3 && !strcmp(chat.message, "accepted"));
        CHECK(!test_client_expect_opcode(client[i], BC_MSG_CHAT, &got, 500));
    }
done:
    if (second_ok) test_client_disconnect(&second);
    if (first_ok) test_client_disconnect(&first);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    g_test_server_args[0] = g_test_server_args[1] = NULL;
    remove(path);
    ASSERT(fail == 0);
#undef CHECK
}

TEST_MAIN_BEGIN()
    RUN(chat_modules_on_loopback);
    RUN(join_sends_delete_player_ui_to_self);
    RUN(join_sends_delete_player_ui_to_others);
    RUN(who_leaves_loses_the_ship_and_the_number);
    RUN(a_silent_player_coming_back_leaves_before_they_arrive);
    RUN(existing_ships_come_after_the_mission);
    RUN(players_are_introduced_before_they_are_named);
    RUN(a_taken_name_is_told_as_it_came_and_then_numbered);
    RUN(a_quiet_line_gets_nothing_and_no_name_again);
    RUN(introductions_and_game_messages_are_acknowledged_separately);
    RUN(a_packet_from_elsewhere_is_not_heard);
    RUN(a_program_that_is_not_the_original_is_told_apart);
TEST_MAIN_END()
