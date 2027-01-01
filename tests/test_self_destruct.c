/* ports: 29881-29889 29920-29922 */
#include "test_util.h"
#include "test_harness.h"
#include "openbc/game_builders.h"
#include "openbc/buffer.h"
#include "openbc/opcodes.h"
#include "openbc/player_ids.h"
#include "bot/world_view.h"
#include "ship_systems.h"

#include <stdlib.h>
#include <math.h>
#include <string.h>

#define SD_PORT       29881     /* to 29889; test_stock_checksums has the next */
#define SD_LEAVER_PORT 29920
#define MANIFEST_PATH "tests/fixtures/manifest.json"
#define GAME_DIR      "tests/fixtures/"

/* Reused from test_battle.c: valid serialized ship blob payload. */
static const u8 TEST_SHIP_DATA[] = {
    0x08, 0x80, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x3F, 0x01, 0x00, 0x00, 0xB0,
    0x42, 0x00, 0x00, 0x84, 0xC2, 0x00, 0x00, 0x92, 0xC2, 0xF5, 0x4A, 0x6F,
    0x3F, 0xFE, 0x8C, 0x96, 0x3E, 0x84, 0xE3, 0x4B, 0x3E, 0x38, 0x78, 0x4E,
    0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x4E, 0x6F, 0x76,
    0x61, 0x32, 0x06, 0x4D, 0x75, 0x6C, 0x74, 0x69, 0x31, 0xFF, 0xFF, 0x64,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x64, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x64, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0x64, 0x60, 0x01, 0xFF, 0xFF, 0xFF, 0x64, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x64, 0x00, 0xFF, 0x64, 0xFF, 0xFF, 0xFF, 0x64, 0x01, 0xFF,
};

static i32 read_i32_le(const u8 *p)
{
    return (i32)((u32)p[0] |
                 ((u32)p[1] << 8) |
                 ((u32)p[2] << 16) |
                 ((u32)p[3] << 24));
}

static f32 read_f32_le(const u8 *p)
{
    f32 v = 0.0f;
    memcpy(&v, p, sizeof(v));
    return v;
}

static bool parse_score_change(const u8 *msg, int msg_len,
                               i32 *killer_id, i32 *killer_kills,
                               i32 *killer_score, i32 *victim_id,
                               i32 *victim_deaths, u8 *extra_count)
{
    int pos = 1;

    if (!msg || msg_len < 10) return false;
    if (msg[0] != BC_MSG_SCORE_CHANGE) return false;
    if (!killer_id || !killer_kills || !killer_score ||
        !victim_id || !victim_deaths || !extra_count) return false;

    if (msg_len < pos + 4) return false;
    *killer_id = read_i32_le(msg + pos);
    pos += 4;

    *killer_kills = 0;
    *killer_score = 0;
    if (*killer_id != 0) {
        if (msg_len < pos + 8) return false;
        *killer_kills = read_i32_le(msg + pos);
        pos += 4;
        *killer_score = read_i32_le(msg + pos);
        pos += 4;
    }

    if (msg_len < pos + 9) return false;
    *victim_id = read_i32_le(msg + pos);
    pos += 4;
    *victim_deaths = read_i32_le(msg + pos);
    pos += 4;
    *extra_count = msg[pos++];

    if (msg_len < pos + (int)(*extra_count) * 8) return false;
    return true;
}

static int build_env_collision_effect(u8 *buf, int buf_size,
                                      i32 target_object_id,
                                      f32 collision_force)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_COLLISION_EFFECT)) return -1;
    if (!bc_buf_write_i32(&b, 0x00008124)) return -1; /* event class */
    if (!bc_buf_write_i32(&b, 0x00800050)) return -1; /* event code */
    if (!bc_buf_write_i32(&b, 0)) return -1;          /* source=environment */
    if (!bc_buf_write_i32(&b, target_object_id)) return -1;
    if (!bc_buf_write_u8(&b, 1)) return -1;           /* one contact point */
    if (!bc_buf_write_u8(&b, 0)) return -1;
    if (!bc_buf_write_u8(&b, 0)) return -1;
    if (!bc_buf_write_u8(&b, 0)) return -1;
    if (!bc_buf_write_u8(&b, 0)) return -1;
    if (!bc_buf_write_f32(&b, collision_force)) return -1;

    return (int)b.pos;
}

static void write_i32_le(u8 *p, i32 v)
{
    u32 x = (u32)v;
    p[0] = (u8)(x);
    p[1] = (u8)(x >> 8);
    p[2] = (u8)(x >> 16);
    p[3] = (u8)(x >> 24);
}

static void write_f32_le(u8 *p, f32 v)
{
    memcpy(p, &v, sizeof(v));
}

static bool log_file_contains(const char *path, const char *needle)
{
    FILE *fp = fopen(path, "r");
    if (!fp) return false;

    char line[1024];
    bool found = false;
    while (fgets(line, sizeof(line), fp)) {
        if (strstr(line, needle)) {
            found = true;
            break;
        }
    }

    fclose(fp);
    return found;
}

TEST(self_destruct_pipeline_matches_stock)
{
    bool net_ok = false;
    bool srv_ok = false;
    bool cli_ok = false;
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

    static rc_world_t shown;        /* what the owner's client makes of it */
    memset(&shown, 0, sizeof(shown));

    CHECK(bc_net_init());
    net_ok = true;

    CHECK(test_server_start(&srv, SD_PORT, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&cli, SD_PORT, "SelfDestruct", 0, GAME_DIR));
    cli_ok = true;

    /* Spawn one ship so HostMsg self-destruct is accepted. */
    {
        u8 spawn[256];
        int slen = bc_build_object_create_team(spawn, sizeof(spawn), 0, 2,
                                               TEST_SHIP_DATA,
                                               (int)sizeof(TEST_SHIP_DATA));
        CHECK(slen > 0);
        CHECK(test_client_send_reliable(&cli, spawn, slen));
        rc_on_message(&shown, spawn, slen);
    }

    Sleep(150);
    test_client_drain(&cli, 200);

    /* Trigger self-destruct: HostMsg is a single-byte opcode 0x13. */
    {
        const u8 host_msg[1] = { BC_OP_HOST_MSG };
        CHECK(test_client_send_reliable(&cli, host_msg, (int)sizeof(host_msg)));
    }

    bool got_exploding = false;
    bool got_score_change = false;
    bool got_zero_health_feedback = false;
    bool saw_destroy_obj = false;
    bool saw_server_respawn = false;
    int add_to_repair_events = 0;
    int late_events = 0;            /* those that come when the explosion ends */
    i32 listed[8] = { 0 };
    int exploded_ms = -1, wait_ms = 6200;
    f32 lifetime_ms = 0.0f;
    int zero_health_delay_ms = -1;
    const i32 ship_id = bc_make_ship_id(0);

    /* Observe for >5s to catch old auto-respawn timer behavior, and until the
     * explosion is over. */
    u32 start = bc_ms_now();
    while ((int)(bc_ms_now() - start) < wait_ms) {
        int msg_len = 0;
        const u8 *msg = test_client_recv_msg(&cli, &msg_len, 150);
        if (!msg || msg_len <= 0) continue;

        if (msg[0] == BC_OP_DESTROY_OBJ) {
            saw_destroy_obj = true;
            continue;
        }
        if (msg[0] == BC_OP_OBJ_CREATE_TEAM) {
            saw_server_respawn = true;
            continue;
        }
        if (msg[0] == BC_MSG_SCORE_CHANGE) {
            got_score_change = true;
            continue;
        }
        if (msg[0] == BC_OP_STATE_UPDATE && msg_len >= 12) {
            rc_on_message(&shown, msg, msg_len);
            const rc_ship_t *ship = rc_find_ship(&shown, ship_id);
            CHECK(ship && shown.malformed == 0);
            /* The phasers are the Akira's sixth system. */
            if (ship->entry_seen[5] && ship->entry_cond[5][0] == 0 &&
                !got_zero_health_feedback) {
                got_zero_health_feedback = true;
                zero_health_delay_ms = (int)(bc_ms_now() - start);
            }
            continue;
        }
        if (msg[0] == BC_OP_PYTHON_EVENT && msg_len >= 17) {
            i32 factory_id = read_i32_le(msg + 1);
            i32 event_type = read_i32_le(msg + 5);
            if (factory_id == BC_FACTORY_SUBSYSTEM_EVENT &&
                event_type == BC_EVENT_ADD_TO_REPAIR) {
                if (exploded_ms >= 0 && (int)(bc_ms_now() - start) - exploded_ms >
                                        (int)lifetime_ms - 1000) late_events++;
                if (add_to_repair_events < 8)
                    listed[add_to_repair_events] = read_i32_le(msg + 9);
                add_to_repair_events++;
                continue;
            }
            if (msg_len < 25) continue;
            if (factory_id == BC_FACTORY_OBJECT_EXPLODING &&
                event_type == BC_EVENT_OBJECT_EXPLODING) {
                CHECK(add_to_repair_events == 0); /* those come after it */
                i32 source_obj = read_i32_le(msg + 9);
                i32 dest_obj = read_i32_le(msg + 13);
                f32 lifetime = read_f32_le(msg + 21);
                CHECK(source_obj == 0);
                CHECK(dest_obj == ship_id);
                CHECK(lifetime >= 5.0f && lifetime < 15.0f);
                got_exploding = true;
                exploded_ms = (int)(bc_ms_now() - start);
                lifetime_ms = lifetime * 1000.0f;
                if (exploded_ms + (int)lifetime_ms + 1500 > wait_ms)
                    wait_ms = exploded_ms + (int)lifetime_ms + 1500;
            }
        }
    }

    CHECK(got_zero_health_feedback);
    CHECK(zero_health_delay_ms >= 0 && zero_health_delay_ms <= 1000);
    CHECK(got_exploding);
    CHECK(got_score_change);
    CHECK(!saw_destroy_obj);
    CHECK(!saw_server_respawn);
    /* Hull, phasers, torpedoes, tractors at once; the Warp Core and the Shield
     * Generator when the explosion ends. */
    CHECK(add_to_repair_events == 6);
    CHECK(late_events == 2);
    for (int i = 4; i < 6; i++)
        for (int j = 0; j < i; j++) CHECK(listed[i] != listed[j]);

cleanup:
    if (cli_ok) test_client_disconnect(&cli);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

TEST(collision_death_no_auto_respawn_and_repair_events_bounded)
{
    bool net_ok = false;
    bool srv_ok = false;
    bool cli_ok = false;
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

    CHECK(test_server_start(&srv, SD_PORT + 2, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&cli, SD_PORT + 2, "CollisionDeath", 0, GAME_DIR));
    cli_ok = true;

    /* Spawn one ship so collision damage can target it. */
    {
        u8 spawn[256];
        int slen = bc_build_object_create_team(spawn, sizeof(spawn), 0, 2,
                                               TEST_SHIP_DATA,
                                               (int)sizeof(TEST_SHIP_DATA));
        CHECK(slen > 0);
        CHECK(test_client_send_reliable(&cli, spawn, slen));
    }

    Sleep(150);
    test_client_drain(&cli, 200);

    /* Trigger an environment collision with very large force to ensure death. */
    {
        u8 coll[64];
        int clen = build_env_collision_effect(coll, sizeof(coll),
                                              bc_make_ship_id(0),
                                              1000000.0f);
        CHECK(clen > 0);
        CHECK(test_client_send_reliable(&cli, coll, clen));
    }

    bool got_exploding = false;
    bool got_score_change = false;
    bool saw_destroy_obj = false;
    bool saw_server_respawn = false;
    bool saw_explosion_0x29 = false;
    int add_to_repair_events = 0;
    const i32 ship_id = bc_make_ship_id(0);

    /* Observe for >5s to catch old server auto-respawn behavior. */
    u32 start = bc_ms_now();
    while ((int)(bc_ms_now() - start) < 6200) {
        int msg_len = 0;
        const u8 *msg = test_client_recv_msg(&cli, &msg_len, 150);
        if (!msg || msg_len <= 0) continue;

        if (msg[0] == BC_OP_DESTROY_OBJ) {
            saw_destroy_obj = true;
            continue;
        }
        if (msg[0] == BC_OP_OBJ_CREATE_TEAM) {
            saw_server_respawn = true;
            continue;
        }
        if (msg[0] == BC_MSG_SCORE_CHANGE) {
            got_score_change = true;
            continue;
        }
        /* Issue #60: collision kills must NOT produce Explosion (0x29). */
        if (msg[0] == BC_OP_EXPLOSION) {
            saw_explosion_0x29 = true;
            continue;
        }
        if (msg[0] == BC_OP_PYTHON_EVENT && msg_len >= 17) {
            i32 factory_id = read_i32_le(msg + 1);
            i32 event_type = read_i32_le(msg + 5);

            if (factory_id == BC_FACTORY_SUBSYSTEM_EVENT &&
                event_type == BC_EVENT_ADD_TO_REPAIR) {
                add_to_repair_events++;
                continue;
            }

            if (msg_len >= 25 &&
                factory_id == BC_FACTORY_OBJECT_EXPLODING &&
                event_type == BC_EVENT_OBJECT_EXPLODING) {
                i32 dest_obj = read_i32_le(msg + 13);
                f32 lifetime = read_f32_le(msg + 21);
                CHECK(dest_obj == ship_id);
                CHECK(lifetime >= 5.0f && lifetime < 15.0f);
                got_exploding = true;
            }
        }
    }

    CHECK(got_exploding);
    CHECK(got_score_change);
    CHECK(!saw_destroy_obj);
    CHECK(!saw_server_respawn);
    CHECK(!saw_explosion_0x29);
    /* Death repair burst (issue #61) raises the upper bound. */
    CHECK(add_to_repair_events <= 30);

cleanup:
    if (cli_ok) test_client_disconnect(&cli);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

TEST(weapon_kill_emits_score_change)
{
    bool net_ok = false;
    bool srv_ok = false;
    bool killer_ok = false;
    bool victim_ok = false;
    int fail = 0;

    const u16 port = SD_PORT + 4;
    const i32 killer_ship_id = bc_make_ship_id(0);
    const i32 victim_ship_id = bc_make_ship_id(1);
    const i32 expected_killer_id = bc_player_id_from_game_slot(0);
    const i32 expected_victim_id = bc_player_id_from_game_slot(1);

    bc_test_server_t srv;
    bc_test_client_t killer;
    bc_test_client_t victim;

    memset(&srv, 0, sizeof(srv));
    memset(&killer, 0, sizeof(killer));
    memset(&victim, 0, sizeof(victim));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;

    CHECK(test_server_start(&srv, port, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&killer, port, "WeaponKiller", 0, GAME_DIR));
    killer_ok = true;
    CHECK(test_client_connect(&victim, port, "WeaponVictim", 1, GAME_DIR));
    victim_ok = true;

    /* Build weapon test spawns from known-good captured wire blob format.
     * species_id is blob byte[8], pos starts at byte[9]. */
    {
        u8 spawn_blob[256];
        u8 spawn_pkt[320];
        memcpy(spawn_blob, TEST_SHIP_DATA, sizeof(TEST_SHIP_DATA));
        write_i32_le(spawn_blob + 4, killer_ship_id);  /* object_id */
        spawn_blob[8] = 0x07;                          /* species_id = Vor'cha */
        write_f32_le(spawn_blob + 9, -10.0f);          /* pos.x */
        write_f32_le(spawn_blob + 13, 0.0f);           /* pos.y */
        write_f32_le(spawn_blob + 17, 0.0f);           /* pos.z */

        int slen = bc_build_object_create_team(spawn_pkt, sizeof(spawn_pkt),
                                               0, 2,
                                               spawn_blob,
                                               test_ship_systems(spawn_blob,
                                                                 (int)sizeof(spawn_blob)));
        CHECK(slen > 0);
        CHECK(test_client_send_reliable(&killer, spawn_pkt, slen));
    }
    {
        u8 spawn_blob[256];
        u8 spawn_pkt[320];
        memcpy(spawn_blob, TEST_SHIP_DATA, sizeof(TEST_SHIP_DATA));
        write_i32_le(spawn_blob + 4, victim_ship_id);  /* object_id */
        spawn_blob[8] = 0x0F;                          /* species_id = Shuttle */
        write_f32_le(spawn_blob + 9, 0.0f);            /* pos.x */
        write_f32_le(spawn_blob + 13, 0.0f);           /* pos.y */
        write_f32_le(spawn_blob + 17, 0.0f);           /* pos.z */

        int slen = bc_build_object_create_team(spawn_pkt, sizeof(spawn_pkt),
                                               1, 4,
                                               spawn_blob,
                                               test_ship_systems(spawn_blob,
                                                                 (int)sizeof(spawn_blob)));
        CHECK(slen > 0);
        CHECK(test_client_send_reliable(&victim, spawn_pkt, slen));
    }

    Sleep(250);
    test_client_drain(&killer, 200);
    test_client_drain(&victim, 200);

    bool got_killer_score_change = false;
    i32 killer_id = 0;
    i32 killer_kills = 0;
    i32 killer_score = 0;
    i32 killed_id = 0;
    i32 killed_deaths = 0;
    u8 extra_count = 0;

    /* Fire its cannon, part 7, until the victim dies and SCORE_CHANGE is emitted. */
    for (int attempt = 0; attempt < 20 && !got_killer_score_change; attempt++) {
        u8 pulse[64];
        int plen = bc_build_pulse_fire(pulse, sizeof(pulse),
                                      killer_ship_id + 7, 0x01,
                                      1.0f, 0.0f, 0.0f,
                                      true, victim_ship_id);
        CHECK(plen > 0);
        CHECK(test_client_send_reliable(&killer, pulse, plen));

        u32 wait_start = bc_ms_now();
        while ((int)(bc_ms_now() - wait_start) < 700) {
            int msg_len = 0;
            const u8 *msg = test_client_recv_msg(&killer, &msg_len, 100);
            if (!msg || msg_len <= 0) continue;
            if (msg[0] != BC_MSG_SCORE_CHANGE) continue;

            CHECK(parse_score_change(msg, msg_len,
                                     &killer_id, &killer_kills,
                                     &killer_score, &killed_id,
                                     &killed_deaths, &extra_count));
            got_killer_score_change = true;
            break;
        }
    }

    CHECK(got_killer_score_change);
    CHECK(killer_id == expected_killer_id);
    CHECK(killer_kills == 1);
    CHECK(killer_score > 0);
    CHECK(killed_id == expected_victim_id);
    CHECK(killed_deaths == 1);
    CHECK(extra_count == 0);

    /* SCORE_CHANGE must be broadcast to all clients, including victim. */
    {
        i32 v_killer_id = 0;
        i32 v_killer_kills = 0;
        i32 v_killer_score = 0;
        i32 v_killed_id = 0;
        i32 v_killed_deaths = 0;
        u8 v_extra_count = 0;
        bool got_victim_score_change = false;
        u32 wait_start = bc_ms_now();

        while ((int)(bc_ms_now() - wait_start) < 2000) {
            int msg_len = 0;
            const u8 *msg = test_client_recv_msg(&victim, &msg_len, 100);
            if (!msg || msg_len <= 0) continue;
            if (msg[0] != BC_MSG_SCORE_CHANGE) continue;

            CHECK(parse_score_change(msg, msg_len,
                                     &v_killer_id, &v_killer_kills,
                                     &v_killer_score, &v_killed_id,
                                     &v_killed_deaths, &v_extra_count));
            got_victim_score_change = true;
            break;
        }

        CHECK(got_victim_score_change);
        CHECK(v_killer_id == killer_id);
        CHECK(v_killer_kills == killer_kills);
        CHECK(v_killer_score == killer_score);
        CHECK(v_killed_id == killed_id);
        CHECK(v_killed_deaths == killed_deaths);
        CHECK(v_extra_count == extra_count);
    }

cleanup:
    if (victim_ok) test_client_disconnect(&victim);
    if (killer_ok) test_client_disconnect(&killer);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

static bool spawn_ship(bc_test_client_t *c, int owner, int team, i32 object_id,
                       u8 species, f32 x)
{
    u8 blob[256], pkt[320];
    memcpy(blob, TEST_SHIP_DATA, sizeof(TEST_SHIP_DATA));
    write_i32_le(blob + 4, object_id);
    blob[8] = species;
    write_f32_le(blob + 9, x);
    write_f32_le(blob + 13, 0.0f);
    write_f32_le(blob + 17, 0.0f);
    int len = bc_build_object_create_team(pkt, sizeof(pkt), (u8)owner, (u8)team, blob,
                                          test_ship_systems(blob, (int)sizeof(blob)));
    return len > 0 && test_client_send_reliable(c, pkt, len);
}

/* The next score change that says this one was lost, within so many milliseconds. */
static bool wait_loss(bc_test_client_t *c, i32 victim_id, int ms, i32 *killer_id,
                      i32 *kills, i32 *score, u8 *extra)
{
    const u32 start = bc_ms_now();
    while ((int)(bc_ms_now() - start) < ms) {
        int len = 0;
        const u8 *msg = test_client_recv_msg(c, &len, 100);
        i32 killed, deaths;
        if (msg && len > 0 && msg[0] == BC_MSG_SCORE_CHANGE &&
            parse_score_change(msg, len, killer_id, kills, score, &killed, &deaths,
                               extra) &&
            killed == victim_id)
            return true;
    }
    return false;
}

/* A torpedo that arrives after its player has left is still theirs: the original names
 * their number, counts the kill and gives the points (JOIN-21). */
enum { STAYS_AWAY, BACK_IN_FLIGHT, BACK_AFTERWARDS };

/* The score rows a joiner is told: the kills of each player number. */
static void on_row(void *ctx, const u8 *p, int len)
{
    const i32 id = len >= 17 && p[0] == BC_MSG_SCORE ? read_i32_le(p + 1) : -1;
    if (id >= 0 && id < 16) ((i32 *)ctx)[id] = read_i32_le(p + 5);
}

/* What the server's own log says the victim's hits counted, shields and hull, and how
 * many full torpedoes of 200 hit. What gets through a shield can have a line of its own,
 * so the lines themselves are not the hits. */
static f32 logged_damage(u16 port, int *hits)
{
    char name[64], line[1024];
    f32 sum = 0.0f;
    *hits = 0;
    snprintf(name, sizeof(name), "server_test_%u%s.log", port, test_part_tag());
    FILE *f = fopen(name, "r");
    if (!f) return 0.0f;
    while (fgets(line, (int)sizeof(line), f)) {
        if (strstr(line, "torpedo hit: ") && strstr(line, " -> Stays, 200.0 dmg")) ++*hits;
        const char *at = strstr(line, "torpedo counts: ");
        if (!at || !(at = strstr(at, " -> Stays, shields "))) continue;
        f32 shields, hull;
        if (sscanf(at, " -> Stays, shields %f, hull %f", &shields, &hull) != 2) continue;
        sum += shields + hull;
    }
    fclose(f);
    return sum;
}

static int leavers_kill(u16 port, int back)
{
    bool net_ok = false, srv_ok = false, killer_ok = false, victim_ok = false;
    int fail = 0;
    const i32 killer_ship = bc_make_ship_id(0), victim_ship = bc_make_ship_id(1);
    const i32 killer_number = bc_player_id_from_game_slot(0);
    const i32 victim_number = bc_player_id_from_game_slot(1);
    bc_test_server_t srv;
    bc_test_client_t killer, victim, again;
    bool again_ok = false;
    i32 by = 0, kills = 0, score = 0;
    u8 extra = 0;

    memset(&srv, 0, sizeof(srv));
    memset(&killer, 0, sizeof(killer));
    memset(&victim, 0, sizeof(victim));
    memset(&again, 0, sizeof(again));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, port, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect(&killer, port, "Gone", 0, GAME_DIR));
    killer_ok = true;
    CHECK(test_client_connect(&victim, port, "Stays", 1, GAME_DIR));
    victim_ok = true;
    CHECK(spawn_ship(&killer, 0, 2, killer_ship, 0x07, -200.0f));    /* Vor'cha */
    CHECK(spawn_ship(&victim, 1, 4, victim_ship, 0x0F, 0.0f));      /* Shuttle */
    Sleep(250);
    test_client_drain(&killer, 200);
    test_client_drain(&victim, 200);

    /* The ninth volley is the one that kills: leave as soon as it is off. */
    for (int volley = 0; volley < 9; volley++) {
        u8 pulse[64];
        int len = bc_build_pulse_fire(pulse, sizeof(pulse), killer_ship + 7, 0x01,
                                      1.0f, 0.0f, 0.0f, true, victim_ship);
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&killer, pulse, len));
        if (volley < 8)
            CHECK(!wait_loss(&victim, victim_number, 700, &by, &kills, &score, &extra));
    }
    test_client_disconnect(&killer);
    killer_ok = false;

    if (back == BACK_IN_FLIGHT) {
        Sleep(2300);        /* one may not come back sooner; the torpedo flies on */
        CHECK(test_client_connect(&again, port, "Gone", 0, GAME_DIR));
        again_ok = true;
    }
    CHECK(wait_loss(&victim, victim_number, 8000, &by, &kills, &score, &extra));
    /* Back in time, it is the number they have now; else the one they had. */
    CHECK(back == BACK_IN_FLIGHT ? by != killer_number && by != victim_number
                                 : by == killer_number);
    CHECK(kills == 1);
    CHECK(score > 0);
    CHECK(extra == 0);
    if (back == BACK_AFTERWARDS) {
        static i32 told[16];
        memset(told, 0, sizeof(told));
        Sleep(2300);
        CHECK(test_client_connect_observed(&again, port, "Gone", 0, GAME_DIR, on_row,
                                           told));
        again_ok = true;
        test_client_drain(&again, 500);
        CHECK(again.number > 0 && again.number < 16);
        CHECK(told[again.number] == 1);     /* kept by name (JOIN-22) */
    }

cleanup:
    if (again_ok) test_client_disconnect(&again);
    if (victim_ok) test_client_disconnect(&victim);
    if (killer_ok) test_client_disconnect(&killer);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    /* All they did counts, the last hit too, though who is back has no ship yet: the
     * score is a tenth of what the nine hits counted. Not the score of another run:
     * a server held up between two hits lets the shields charge longer, and the same
     * nine hits then count for some points more or less. */
    if (!fail) {
        int hits = 0;
        const f32 counted = logged_damage(port, &hits);
        if (hits != 9 || abs((int)(score - (i32)(counted / 10.0f))) > 1) {
            printf("FAIL\n    %s:%d: %d hits of 9 counted %.1f, scored %d\n", __FILE__,
                   __LINE__, hits, (double)counted, (int)score);
            fail++;
        }
    }
    return fail;

#undef CHECK
}

/* A torpedo that arrives after its player has left is still theirs: the original names
 * their number, counts the kill and gives the points (JOIN-21). */
TEST(leavers_torpedo_kill_is_theirs)
{
    ASSERT(leavers_kill(SD_LEAVER_PORT, STAYS_AWAY) == 0);
}

TEST(leavers_torpedo_kill_follows_them_back_in_flight)
{
    ASSERT(leavers_kill(SD_LEAVER_PORT + 1, BACK_IN_FLIGHT) == 0);
}

TEST(leavers_torpedo_kill_is_theirs_when_they_come_back)
{
    ASSERT(leavers_kill(SD_LEAVER_PORT + 2, BACK_AFTERWARDS) == 0);
}

TEST(mission_init_total_slots_matches_server_limit)
{
    bool net_ok = false;
    bool srv_ok = false;
    bool cli_ok = false;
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

    CHECK(test_server_start(&srv, SD_PORT + 1, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&cli, SD_PORT + 1, "MissionInitProbe", 0, GAME_DIR));
    cli_ok = true;

    /* Re-send NewPlayerInGame; server should answer with MissionInit again. */
    {
        const u8 npig[2] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20 };
        CHECK(test_client_send_reliable(&cli, npig, (int)sizeof(npig)));
    }

    {
        int msg_len = 0;
        const u8 *msg = test_client_expect_opcode(&cli, BC_MSG_MISSION_INIT,
                                                  &msg_len, 2000);
        CHECK(msg != NULL);
        CHECK(msg_len >= 2);
        CHECK(msg[1] == BC_MISSION_INIT_PLAYER_LIMIT);
    }

cleanup:
    if (cli_ok) test_client_disconnect(&cli);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

TEST(respawn_collision_uses_new_object_id)
{
    bool net_ok = false;
    bool srv_ok = false;
    bool cli_ok = false;
    int fail = 0;

    const u16 port = SD_PORT + 3;
    const i32 respawn_obj = 0x40000021;
    char log_path[64];
    snprintf(log_path, sizeof(log_path), "server_test_%u.log", (unsigned)port);
    remove(log_path);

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

    CHECK(test_server_start(&srv, port, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&cli, port, "RespawnCollision", 0, GAME_DIR));
    cli_ok = true;

    /* Initial spawn uses stock slot-0 ship ID (0x3FFFFFFF). */
    {
        u8 spawn[256];
        int slen = bc_build_object_create_team(spawn, sizeof(spawn), 0, 2,
                                               TEST_SHIP_DATA,
                                               (int)sizeof(TEST_SHIP_DATA));
        CHECK(slen > 0);
        CHECK(test_client_send_reliable(&cli, spawn, slen));
    }
    Sleep(150);
    test_client_drain(&cli, 200);

    /* Self-destruct clears has_ship but leaves mapping state behind. */
    {
        const u8 host_msg[1] = { BC_OP_HOST_MSG };
        CHECK(test_client_send_reliable(&cli, host_msg, (int)sizeof(host_msg)));
    }
    Sleep(200);
    test_client_drain(&cli, 250);

    /* Respawn with a new ship object ID from the same player range. */
    {
        u8 respawn_blob[sizeof(TEST_SHIP_DATA)];
        u8 respawn_pkt[256];
        memcpy(respawn_blob, TEST_SHIP_DATA, sizeof(respawn_blob));
        write_i32_le(respawn_blob + 4, respawn_obj);

        int rlen = bc_build_object_create_team(respawn_pkt, sizeof(respawn_pkt),
                                               0, 2,
                                               respawn_blob,
                                               (int)sizeof(respawn_blob));
        CHECK(rlen > 0);
        CHECK(test_client_send_reliable(&cli, respawn_pkt, rlen));
    }
    Sleep(150);
    test_client_drain(&cli, 250);

    /* Environment collision against the respawned object ID. */
    {
        u8 coll[64];
        int clen = build_env_collision_effect(coll, sizeof(coll),
                                              respawn_obj,
                                              1000000.0f);
        CHECK(clen > 0);
        CHECK(test_client_send_reliable(&cli, coll, clen));
    }

    Sleep(300);
    test_client_drain(&cli, 300);

cleanup:
    if (cli_ok) test_client_disconnect(&cli);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();

    if (fail == 0) {
        if (!log_file_contains(log_path, "Collision:")) {
            printf("FAIL\n    %s:%d: expected collision processing log in %s\n",
                   __FILE__, __LINE__, log_path);
            fail++;
        }
        if (log_file_contains(log_path, "slot=1 collision ownership fail")) {
            printf("FAIL\n    %s:%d: found slot-1 ownership failure log in %s\n",
                   __FILE__, __LINE__, log_path);
            fail++;
        }
    }

    ASSERT(fail == 0);

#undef CHECK
}

/* Two players, one on each team, destroy their own ships one after the other. */
static int g_team_kills_seen[2];

static bool team_self_destruct(u16 port, const char *mission)
{
    bc_test_server_t srv;
    bc_test_client_t cli[2];
    bool srv_ok = false, open[2] = { false, false }, ok = false;
    memset(&srv, 0, sizeof(srv));
    memset(cli, 0, sizeof(cli));
    g_team_kills_seen[0] = g_team_kills_seen[1] = -1;

#define NEED(cond) do { if (!(cond)) { printf("FAIL\n    %s:%d: %s\n", \
    __FILE__, __LINE__, #cond); goto cleanup; } } while (0)

    NEED(bc_net_init());
    g_test_server_mission = mission;
    srv_ok = test_server_start(&srv, port, MANIFEST_PATH);
    g_test_server_mission = NULL;
    NEED(srv_ok);
    for (int i = 0; i < 2; i++) {
        u8 msg[256], ship[sizeof(TEST_SHIP_DATA)];
        open[i] = test_client_connect(&cli[i], port, i ? "Second" : "First", (u8)i,
                                      GAME_DIR);
        NEED(open[i]);

        /* The team choice comes back to the one who made it, as from the original. */
        int len = bc_build_team_message(msg, sizeof(msg), bc_player_id_from_game_slot(i),
                                        (u8)i);
        NEED(len > 0 && test_client_send_reliable(&cli[i], msg, len));
        NEED(test_client_expect_bytes(&cli[i], BC_MSG_TEAM_MESSAGE, msg, len, 2000));

        memcpy(ship, TEST_SHIP_DATA, sizeof(ship));
        /* In Mission5 the first numbers are the starbase's and its parts': a client is
         * told of it and starts after them, as on the original (0x4000000E). */
        write_i32_le(ship + 4, bc_make_ship_id(i) + 15);
        write_f32_le(ship + 9, 200.0f * (f32)i);
        len = bc_build_object_create_team(msg, sizeof(msg), (u8)i, (u8)(i + 2), ship,
                                          (int)sizeof(ship));
        NEED(len > 0 && test_client_send_reliable(&cli[i], msg, len));
    }
    Sleep(150);
    for (int i = 0; i < 2; i++) {
        const u8 host_msg[1] = { BC_OP_HOST_MSG };
        NEED(test_client_send_reliable(&cli[i], host_msg, 1));
        NEED(test_client_expect_opcode(&cli[i], 0x36, &(int){ 0 }, 2000));
        for (int team = 0; team < 2; team++) {
            int len = 0;
            const u8 *m = test_client_expect_opcode(&cli[i], BC_MSG_TEAM_SCORE, &len, 2000);
            NEED(m && len >= 6 && m[1] < 2);
            g_team_kills_seen[m[1]] = read_i32_le(m + 2);
        }
    }
    ok = true;
cleanup:
    for (int i = 0; i < 2; i++)
        if (open[i]) test_client_disconnect(&cli[i]);
    if (srv_ok) test_server_stop(&srv);
    bc_net_shutdown();
    return ok;
#undef NEED
}

TEST(own_hand_is_nobodys_kill_in_team_games)
{
    ASSERT(team_self_destruct(SD_PORT + 7, "Multiplayer.Episode.Mission2.Mission2"));
    ASSERT_EQ_INT(0, g_team_kills_seen[0]);
    ASSERT_EQ_INT(0, g_team_kills_seen[1]);
}

/* Attackers are team 0, defenders team 1. */
TEST(own_hand_of_an_attacker_counts_for_the_defenders)
{
    ASSERT(team_self_destruct(SD_PORT + 8, "Multiplayer.Episode.Mission5.Mission5"));
    ASSERT_EQ_INT(0, g_team_kills_seen[0]);
    ASSERT_EQ_INT(1, g_team_kills_seen[1]);
}

TEST(normal_respawn_keeps_player_and_death_count)
{
    const u16 port = SD_PORT + 5;
    const int seat = 0;
    const u8 host_msg[] = { BC_OP_HOST_MSG };
    bc_test_server_t srv = { 0 };
    bc_test_client_t owner = { 0 }, observer = { 0 };
    bool net_ok = false, srv_ok = false, owner_ok = false, observer_ok = false;
    int fail = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;
    CHECK(test_server_start(&srv, port, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect(&owner, port, "RespawnOwner", seat, GAME_DIR));
    owner_ok = true;
    CHECK(test_client_connect(&observer, port, "RespawnObserver", 1, GAME_DIR));
    observer_ok = true;

    const i32 player = owner.number;
    CHECK(player >= BC_FIRST_PLAYER_ID && bc_is_valid_player_id(player));
    CHECK(player != observer.number);

    for (int life = 0; life < 2; life++) {
        const i32 ship_id = bc_ship_number(seat, 0, life, 0x80);
        if (life > 0) CHECK(ship_id != bc_make_ship_id(seat));
        u8 blob[sizeof(TEST_SHIP_DATA)], spawn[256];
        memcpy(blob, TEST_SHIP_DATA, sizeof(blob));
        write_i32_le(blob + 4, ship_id);
        int len = bc_build_object_create_team(spawn, sizeof(spawn), seat,
                                              (u8)player, blob, sizeof(blob));
        CHECK(len > 0);
        CHECK(test_client_send_reliable(&owner, spawn, len));
        CHECK(test_client_expect_bytes(&observer, BC_OP_OBJ_CREATE_TEAM,
                                       spawn, len, 3000));

        CHECK(test_client_send_reliable(&owner, host_msg, sizeof(host_msg)));
        bool scored = false, exploded = false;
        u32 explosion_ms = 0, lifetime_ms = 0;
        const u32 start = bc_ms_now();
        while ((!scored || !exploded) && bc_ms_now() - start < 3000) {
            const u8 *msg = test_client_recv_msg(&owner, &len, 100);
            if (!msg || len <= 0) continue;

            if (msg[0] == BC_MSG_SCORE_CHANGE) {
                i32 killer, kills, points, victim, deaths;
                u8 extra;
                CHECK(parse_score_change(msg, len, &killer, &kills, &points,
                                         &victim, &deaths, &extra));
                CHECK(victim == player && deaths == life + 1);
                CHECK(killer == 0 && extra == 0);
                scored = true;
            } else if (msg[0] == BC_OP_PYTHON_EVENT && len >= 25 &&
                       read_i32_le(msg + 1) == BC_FACTORY_OBJECT_EXPLODING &&
                       read_i32_le(msg + 5) == BC_EVENT_OBJECT_EXPLODING) {
                CHECK(read_i32_le(msg + 13) == ship_id);
                const f32 lifetime = read_f32_le(msg + 21);
                CHECK(lifetime >= 5.0f && lifetime < 15.0f);
                explosion_ms = bc_ms_now();
                lifetime_ms = (u32)(lifetime * 1000.0f);
                exploded = true;
            }
        }
        CHECK(scored && exploded);

        if (life == 0) {
            /* Keep both connections serviced until ship selection can resume. */
            while (bc_ms_now() - explosion_ms < lifetime_ms + 100) {
                test_client_drain(&owner, 50);
                test_client_drain(&observer, 50);
            }
        }
    }

cleanup:
    if (observer_ok) test_client_disconnect(&observer);
    if (owner_ok) test_client_disconnect(&owner);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

#undef CHECK
}

TEST_MAIN_BEGIN()
    RUN(own_hand_is_nobodys_kill_in_team_games);
    RUN(own_hand_of_an_attacker_counts_for_the_defenders);
    RUN(self_destruct_pipeline_matches_stock);
    RUN(collision_death_no_auto_respawn_and_repair_events_bounded);
    RUN(weapon_kill_emits_score_change);
    RUN(leavers_torpedo_kill_is_theirs);
    RUN(leavers_torpedo_kill_follows_them_back_in_flight);
    RUN(leavers_torpedo_kill_is_theirs_when_they_come_back);
    RUN(mission_init_total_slots_matches_server_limit);
    RUN(respawn_collision_uses_new_object_id);
    RUN(normal_respawn_keeps_player_and_death_count);
TEST_MAIN_END()
