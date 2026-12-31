/* ports: 29960-29961 */
#include "test_util.h"
#include "test_harness.h"

#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/buffer.h"
#include "openbc/opcodes.h"
#include "openbc/handshake.h"
#include "ship_systems.h"

#include <math.h>
#include <string.h>

#define SA_PORT      29960
#define SA_MANIFEST  "tests/fixtures/manifest.json"
#define SA_GAME_DIR  "tests/fixtures/"
#define SA_TIMEOUT   2000

/* Minimal ObjCreateTeam with parseable ship blob header. */
static int build_synthetic_spawn(u8 *buf, int buf_size, u8 owner_slot, u8 team_id)
{
    u8 blob[256];
    memset(blob, 0, sizeof(blob));
    blob[0] = 0x08; blob[1] = 0x80; blob[2] = 0x00; blob[3] = 0x00;   /* a ship */
    {
        i32 obj_id = bc_make_ship_id(owner_slot);
        memcpy(blob + 4, &obj_id, 4);
    }
    blob[8] = 1; /* species_id */
    return bc_build_object_create_team(buf, buf_size, owner_slot, team_id,
                                       blob,
                                       test_ship_systems(blob, (int)sizeof(blob)));
}

static int build_owner_stateupdate(i32 object_id,
                                   f32 x, f32 y, f32 z,
                                   f32 speed,
                                   u8 *out, int out_size)
{
    u8 fields[96];
    bc_buffer_t fb;
    bc_buf_init(&fb, fields, sizeof(fields));

    if (!bc_buf_write_f32(&fb, x)) return -1;
    if (!bc_buf_write_f32(&fb, y)) return -1;
    if (!bc_buf_write_f32(&fb, z)) return -1;
    if (!bc_buf_write_bit(&fb, false)) return -1; /* no hash payload */
    if (!bc_buf_write_cv3(&fb, 0.0f, 1.0f, 0.0f)) return -1;
    if (!bc_buf_write_cv3(&fb, 0.0f, 0.0f, 1.0f)) return -1;
    if (!bc_buf_write_cf16(&fb, speed)) return -1;

    return bc_build_state_update(out, out_size,
                                 object_id, 42.0f,
                                 (u8)(BC_DIRTY_POSITION_ABS |
                                      BC_DIRTY_ORIENT_FWD |
                                      BC_DIRTY_ORIENT_UP |
                                      BC_DIRTY_SPEED),
                                 fields, (int)fb.pos);
}

/* Injected owner-update values -- the test asserts these propagate downstream. */
#define SA_INJ_X      123.0f
#define SA_INJ_Y      (-77.0f)
#define SA_INJ_Z      19.0f
#define SA_INJ_SPEED  3.0f
#define SA_NEAR       10.0f   /* the server's copy closes 95% of a gap in 3 s */

/* goto-cleanup check: log the failed condition, flag failure, jump to cleanup.
 * Used instead of raw ASSERT once sockets/server are live so the cleanup path
 * (disconnect / server stop / bc_net_shutdown) always runs and port 29960 is
 * released even on early failure. */
#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        failed = true; \
        goto cleanup; \
    } \
} while(0)

TEST(stateupdate_downstream_is_server_shaped)
{
    bc_test_server_t srv;
    bc_test_client_t a, b;
    bool failed = false;
    bool net_up = false, srv_up = false, a_up = false, b_up = false;

    memset(&srv, 0, sizeof(srv));
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));

    CHECK(bc_net_init());           net_up = true;
    CHECK(test_server_start(&srv, SA_PORT, SA_MANIFEST)); srv_up = true;
    CHECK(test_client_connect(&a, SA_PORT, "SA_A", 0, SA_GAME_DIR)); a_up = true;
    CHECK(test_client_connect(&b, SA_PORT, "SA_B", 1, SA_GAME_DIR)); b_up = true;

    test_client_drain(&a, 500);
    test_client_drain(&b, 500);

    /* Ensure both peers have ships so the 10 Hz lane broadcaster is active. */
    {
        u8 spawn_a[320], spawn_b[320];
        int len_a = build_synthetic_spawn(spawn_a, sizeof(spawn_a), 0, 0);
        int len_b = build_synthetic_spawn(spawn_b, sizeof(spawn_b), 1, 1);
        CHECK(len_a > 0);
        CHECK(len_b > 0);
        CHECK(test_client_send_reliable(&a, spawn_a, len_a));
        CHECK(test_client_send_reliable(&b, spawn_b, len_b));
    }

    Sleep(250);
    test_client_drain(&a, 300);
    test_client_drain(&b, 300);

    /* Send an owner-style movement update from A. */
    u8 su[128];
    int su_len = build_owner_stateupdate(bc_make_ship_id(0),
                                         SA_INJ_X, SA_INJ_Y, SA_INJ_Z,
                                         SA_INJ_SPEED,
                                         su, sizeof(su));
    CHECK(su_len > 0);
    CHECK(test_client_send_unreliable(&a, su, su_len));

    i32 ship_a_id = bc_make_ship_id(0);

    bool saw_state = false;
    bool saw_subsystems = false;
    bool saw_mixed_3x = false;
    bool saw_weapon_flag = false;
    bool saw_verbatim = false;
    bool saw_transform = false; /* downstream 0x1C for ship A with our values */

    u32 start = GetTickCount();
    while ((int)(GetTickCount() - start) < 6000) {
        int msg_len = 0;
        const u8 *msg = test_client_recv_msg(&b, &msg_len, 100);
        if (!msg || msg_len <= 0) continue;
        if (msg[0] != BC_OP_STATE_UPDATE) continue;

        saw_state = true;
        if (msg_len == su_len && memcmp(msg, su, (size_t)su_len) == 0) {
            saw_verbatim = true;
        }

        if (msg_len > 9) {
            u8 dirty = msg[9];
            if (dirty & BC_DIRTY_SUBSYSTEM_STATES) saw_subsystems = true;
            if ((dirty & BC_DIRTY_SUBSYSTEM_STATES) && (dirty & 0x1C))
                saw_mixed_3x = true;
            if (dirty & BC_DIRTY_POWER) saw_weapon_flag = true;
        }

        /* Decode the authoritative transform and verify A's injected
         * owner-update actually propagated, not merely that some server-shaped
         * 0x1C arrived.  The server's copy of the ship starts at the origin and
         * flies after the injected position, which moves along +Y. */
        if (!saw_transform) {
            bc_state_update_t out;
            if (bc_parse_state_update(msg, msg_len, &out) &&
                out.object_id == ship_a_id &&
                (out.dirty & BC_DIRTY_POSITION_ABS) &&
                (out.dirty & BC_DIRTY_SPEED) &&
                fabsf(out.pos_x - SA_INJ_X) < SA_NEAR &&
                fabsf(out.pos_z - SA_INJ_Z) < SA_NEAR &&
                fabsf(out.speed - SA_INJ_SPEED) < 0.1f &&
                out.pos_y >= (SA_INJ_Y - SA_NEAR) &&
                out.pos_y <= (SA_INJ_Y + SA_INJ_SPEED * 5.0f)) {
                saw_transform = true;
            }
        }
    }

    CHECK(saw_state);
    CHECK(saw_subsystems);
    CHECK(saw_mixed_3x);
    CHECK(!saw_weapon_flag);
    CHECK(!saw_verbatim);
    CHECK(saw_transform);

cleanup:
    if (b_up) test_client_disconnect(&b);
    if (a_up) test_client_disconnect(&a);
    Sleep(100);
    if (srv_up) test_server_stop(&srv);
    if (net_up) bc_net_shutdown();

    if (failed) {
        test_fail++;
        return;
    }
}

/* A whole position as a client sends it: with the checksum of its ship's figures. */
static bool send_figures(bc_test_client_t *c, i32 ship, f32 time, u16 checksum)
{
    u8 fields[24], msg[64];
    bc_buffer_t fb;
    bc_buf_init(&fb, fields, sizeof(fields));
    if (!bc_buf_write_f32(&fb, 0.0f) || !bc_buf_write_f32(&fb, 0.0f) ||
        !bc_buf_write_f32(&fb, 0.0f) || !bc_buf_write_bit(&fb, true) ||
        !bc_buf_write_u16(&fb, checksum)) return false;
    int len = bc_build_state_update(msg, sizeof(msg), ship, time, BC_DIRTY_POSITION_ABS,
                                    fields, (int)fb.pos);
    return len > 0 && test_client_send_unreliable(c, msg, len);
}

/* The stock Akira's figures; one of them changed gives another sum. */
#define SA_AKIRA     0xfb37

TEST(a_ship_with_changed_figures_is_thrown_out)
{
    bc_test_server_t srv;
    bc_test_client_t a, b;
    bool failed = false;
    bool net_up = false, srv_up = false, a_up = false, b_up = false;

    memset(&srv, 0, sizeof(srv));
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));

    CHECK(bc_net_init());           net_up = true;
    CHECK(test_server_start(&srv, SA_PORT + 1, SA_MANIFEST)); srv_up = true;
    CHECK(test_client_connect(&a, SA_PORT + 1, "SA_A", 0, SA_GAME_DIR)); a_up = true;
    CHECK(test_client_connect(&b, SA_PORT + 1, "SA_B", 1, SA_GAME_DIR)); b_up = true;
    test_client_drain(&a, 300);
    test_client_drain(&b, 300);

    u8 spawn[320];
    int len = build_synthetic_spawn(spawn, sizeof(spawn), 0, 0);
    CHECK(len > 0 && test_client_send_reliable(&a, spawn, len));
    Sleep(250);

    CHECK(send_figures(&a, bc_make_ship_id(0), 1.0f, SA_AKIRA));
    test_client_drain(&a, 500);
    test_client_drain(&b, 100);
    CHECK(a.boot_reason == 0);

    CHECK(send_figures(&a, bc_make_ship_id(0), 2.0f, SA_AKIRA ^ 1));
    for (int i = 0; i < 100 && !(a.boot_reason && a.number < 16 &&
                                 b.thrown_out[a.number]); i++) {
        test_client_drain(&a, 50);
        test_client_drain(&b, 50);
    }
    CHECK(a.boot_reason == BC_BOOT_BY_HOST);
    CHECK(b.boot_reason == 0);
    CHECK(a.number < 16 && b.thrown_out[a.number] == BC_BOOT_BY_HOST);

cleanup:
    if (b_up) test_client_disconnect(&b);
    if (a_up) test_client_disconnect(&a);
    Sleep(100);
    if (srv_up) test_server_stop(&srv);
    if (net_up) bc_net_shutdown();

    if (failed) {
        test_fail++;
        return;
    }
}

/* A new ship is where the map starts; ships meet only in one place, and none on the way. */
TEST(ships_meet_only_in_one_place)
{
    static bc_ship_state_t a, b;
    ASSERT(a.place == 0 && b.place == 0 && bc_same_place(&a, &b));
    b.place = 2;
    ASSERT(!bc_same_place(&a, &b) && !bc_same_place(&b, &a));
    a.place = 2;
    ASSERT(bc_same_place(&a, &b));
    a.place = b.place = BC_PLACE_WARPING;
    ASSERT(!bc_same_place(&a, &b));
}

TEST_MAIN_BEGIN()
    RUN(ships_meet_only_in_one_place);
    RUN(stateupdate_downstream_is_server_shaped);
    RUN(a_ship_with_changed_figures_is_thrown_out);
TEST_MAIN_END()
