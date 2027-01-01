/* ports: 29816-29818 29831-29833 */
#include "test_util.h"
#include "test_harness.h"
#include "openbc/opcodes.h"
#include "openbc/game_builders.h"
#include "openbc/ship_state.h"
#include "openbc/world.h"
#include "ship_systems.h"

#include <string.h>
#ifdef _WIN32
#  include <direct.h>
#else
#  include <sys/stat.h>
#endif

#define RESTART_PORT   29832
#define MANIFEST_PATH  "tests/fixtures/manifest.json"
#define GAME_DIR       "tests/fixtures/"

static bool saw_opcode_within(bc_test_client_t *cli, u8 opcode, int timeout_ms)
{
    u32 start = bc_ms_now();
    while ((int)(bc_ms_now() - start) < timeout_ms) {
        int remaining = timeout_ms - (int)(bc_ms_now() - start);
        if (remaining > 150) remaining = 150;

        int msg_len = 0;
        const u8 *msg = test_client_recv_msg(cli, &msg_len, remaining);
        if (!msg || msg_len <= 0) continue;
        if (msg[0] == opcode) return true;
    }
    return false;
}

TEST(restart_requires_host_slot)
{
    bool net_ok = false;
    bool srv_ok = false;
    bool host_ok = false;
    bool guest_ok = false;
    int fail = 0;

    bc_test_server_t srv;
    bc_test_client_t host;
    bc_test_client_t guest;
    memset(&srv, 0, sizeof(srv));
    memset(&host, 0, sizeof(host));
    memset(&guest, 0, sizeof(guest));

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

    CHECK(bc_net_init());
    net_ok = true;

    CHECK(test_server_start(&srv, RESTART_PORT, MANIFEST_PATH));
    srv_ok = true;

    CHECK(test_client_connect(&host, RESTART_PORT, "Host", 0, GAME_DIR));
    host_ok = true;

    CHECK(test_client_connect(&guest, RESTART_PORT, "Guest", 1, GAME_DIR));
    guest_ok = true;

    test_client_drain(&host, 250);
    test_client_drain(&guest, 250);

    {
        const u8 restart[1] = { BC_MSG_RESTART };
        CHECK(test_client_send_reliable(&guest, restart, (int)sizeof(restart)));
        const u8 malformed[] = { BC_MSG_RESTART, 0 };
        CHECK(test_client_send_reliable(&host, malformed, (int)sizeof(malformed)));
    }

    CHECK(!saw_opcode_within(&host, BC_MSG_RESTART, 1200));
    CHECK(!saw_opcode_within(&guest, BC_MSG_RESTART, 1200));

    {
        const u8 restart[1] = { BC_MSG_RESTART };
        CHECK(test_client_send_reliable(&host, restart, (int)sizeof(restart)));
    }

    CHECK(saw_opcode_within(&host, BC_MSG_RESTART, 2000));
    CHECK(saw_opcode_within(&guest, BC_MSG_RESTART, 2000));

    /* The host leaves: the next in line can go on. */
    test_client_disconnect(&host);
    host_ok = false;
    test_client_drain(&guest, 600);
    {
        const u8 restart[1] = { BC_MSG_RESTART };
        CHECK(test_client_send_reliable(&guest, restart, (int)sizeof(restart)));
    }
    CHECK(saw_opcode_within(&guest, BC_MSG_RESTART, 2000));

cleanup:
    if (guest_ok) test_client_disconnect(&guest);
    if (host_ok) test_client_disconnect(&host);
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);

}

static bool spawn_and_ask(bc_test_client_t *owner, bc_test_client_t *other,
                          i32 own_id, i32 asked_id, bool *answered)
{
    u8 blob[256], msg[320];
    i32 cls = 0x00008008;
    memset(blob, 0, sizeof(blob));
    memcpy(blob, &cls, 4);
    memcpy(blob + 4, &own_id, 4);
    blob[8] = 3;
    int len = bc_build_object_create_team(msg, sizeof(msg), 0, 0, blob,
                                          test_ship_systems(blob, (int)sizeof(blob)));
    if (len <= 0 || !test_client_send_reliable(owner, msg, len)) return false;
    if (!saw_opcode_within(other, BC_OP_OBJ_CREATE_TEAM, 2000)) return false;
    test_client_drain(other, 300);

    u8 ask[5] = { BC_OP_REQUEST_OBJ, (u8)asked_id, (u8)(asked_id >> 8),
                  (u8)(asked_id >> 16), (u8)(asked_id >> 24) };
    if (!test_client_send_reliable(other, ask, (int)sizeof(ask))) return false;
    /* Longer than the second after which the server sends again what was not
     * acknowledged: one datagram a busy machine loses must not read as no answer. */
    *answered = saw_opcode_within(other, BC_OP_OBJ_CREATE_TEAM, 2500);
    return true;
}

/* Asking for a ship that is gone must not bring the one its player flies now. */
TEST(a_lost_ships_number_brings_no_other)
{
    bool srv_ok = false, a_ok = false, b_ok = false, answered = false;
    int fail = 0;
    bc_test_server_t srv;
    bc_test_client_t a, b;

    CHECK(bc_net_init());
    CHECK(test_server_start(&srv, RESTART_PORT + 1, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect(&a, RESTART_PORT + 1, "Owner", 0, GAME_DIR));
    a_ok = true;
    CHECK(test_client_connect(&b, RESTART_PORT + 1, "Other", 1, GAME_DIR));
    b_ok = true;
    test_client_drain(&b, 250);

    i32 first = bc_make_ship_id(0);
    CHECK(spawn_and_ask(&a, &b, first, first, &answered) && answered);
    CHECK(spawn_and_ask(&a, &b, first + 64, first, &answered) && !answered);
    CHECK(spawn_and_ask(&a, &b, first + 128, first + 128, &answered) && answered);
cleanup:
    if (b_ok) test_client_disconnect(&b);
    if (a_ok) test_client_disconnect(&a);
    if (srv_ok) test_server_stop(&srv);
    bc_net_shutdown();
    ASSERT(fail == 0);
}

/* A second create for a ship that is there reaches nobody; a new number still does. */
TEST(a_ship_is_created_once)
{
    bool srv_ok = false, a_ok = false, b_ok = false, answered = false;
    int fail = 0;
    bc_test_server_t srv;
    bc_test_client_t a, b;

    CHECK(bc_net_init());
    CHECK(test_server_start(&srv, RESTART_PORT - 16, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect(&a, RESTART_PORT - 16, "Owner", 0, GAME_DIR));
    a_ok = true;
    CHECK(test_client_connect(&b, RESTART_PORT - 16, "Other", 1, GAME_DIR));
    b_ok = true;
    test_client_drain(&b, 250);

    i32 first = bc_make_ship_id(0);
    CHECK(spawn_and_ask(&a, &b, first, first, &answered) && answered);
    CHECK(!spawn_and_ask(&a, &b, first, first, &answered));
    CHECK(spawn_and_ask(&a, &b, first + 64, first + 64, &answered) && answered);

cleanup:
    if (b_ok) test_client_disconnect(&b);
    if (a_ok) test_client_disconnect(&a);
    if (srv_ok) test_server_stop(&srv);
    bc_net_shutdown();
    ASSERT(fail == 0);
}

/* The system byte of the next MissionInit, -1 if the restart comes first or neither. */
static int map_told_before_restart(bc_test_client_t *cli, int timeout_ms)
{
    u32 start = bc_ms_now();
    int map = -1;
    while ((int)(bc_ms_now() - start) < timeout_ms) {
        int msg_len = 0;
        const u8 *msg = test_client_recv_msg(cli, &msg_len, 150);
        if (!msg || msg_len <= 0) continue;
        /* No time limit goes with a change of map: see bc_rotation_clock(). */
        if (msg[0] == BC_MSG_MISSION_INIT && msg_len >= 4) map = msg[3] == 255 ? msg[2] : -2;
        if (msg[0] == BC_MSG_RESTART) return map;
    }
    return -1;
}

/* The systems of the MissionInits a client was sent, in their order. */
typedef struct {
    int count, maps[16];
    bool clock[16];             /* the MissionInit carries a time limit */
    bool said_time_left;
} maps_told_t;

static void hear_maps(void *ctx, const u8 *msg, int len)
{
    maps_told_t *told = ctx;
    if (len >= 4 && msg[0] == BC_MSG_MISSION_INIT && told->count < 16) {
        told->maps[told->count] = msg[2];
        told->clock[told->count++] = msg[3] != 255;
    }
    static const char left[] = "minutes left in this round";
    for (int at = 0; at + (int)sizeof(left) - 1 <= len; at++)
        if (!memcmp(msg + at, left, sizeof(left) - 1)) told->said_time_left = true;
}

/* With a list of maps every round is on the next, told to the players who stay. */
TEST(each_round_is_on_the_next_map)
{
    bool srv_ok = false, a_ok = false, b_ok = false;
    int fail = 0;
    bc_test_server_t srv;
    bc_test_client_t a, b;
    const u8 restart[1] = { BC_MSG_RESTART };
    const int expected[4] = { 4, 7, 1, 4 };
    maps_told_t told_a = { 0 };

    CHECK(bc_net_init());
    g_test_server_args[0] = "--maps";
    g_test_server_args[1] = "4,7,1";
    g_test_server_args[2] = "--time-limit";
    g_test_server_args[3] = "20";
    CHECK(test_server_start(&srv, RESTART_PORT - 1, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect_observed(&a, RESTART_PORT - 1, "Host", 0, GAME_DIR,
                                       hear_maps, &told_a));
    a_ok = true;
    CHECK(test_client_connect(&b, RESTART_PORT - 1, "Guest", 1, GAME_DIR));
    b_ok = true;
    test_client_drain(&a, 250);
    test_client_drain(&b, 250);
    CHECK(told_a.count == 1 && !told_a.clock[0]);    /* no clock to be left standing */
    CHECK(told_a.said_time_left);

    for (int i = 0; i < 4; i++) {
        CHECK(test_client_send_reliable(&a, restart, (int)sizeof(restart)));
        CHECK(map_told_before_restart(&a, 2000) == expected[i]);
        CHECK(map_told_before_restart(&b, 2000) == expected[i]);
    }

cleanup:
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    if (b_ok) test_client_disconnect(&b);
    if (a_ok) test_client_disconnect(&a);
    if (srv_ok) test_server_stop(&srv);
    bc_net_shutdown();
    ASSERT(fail == 0);
}

/* With --all-maps who joins is told every map, the one to start on last, and only that
 * one starts a clock; a new round is on the same and tells none. */
TEST(every_map_at_once_is_told_at_the_join)
{
    bool srv_ok = false, a_ok = false;
    int fail = 0;
    bc_test_server_t srv;
    bc_test_client_t a;
    const u8 restart[1] = { BC_MSG_RESTART };
    const int expected[9] = { 1, 2, 4, 5, 6, 7, 8, 9, 3 };
    maps_told_t told = { 0 };

    CHECK(bc_net_init());
    g_test_server_args[0] = "--all-maps";
    g_test_server_args[1] = "--system";
    g_test_server_args[2] = "3";
    g_test_server_args[3] = "--time-limit";
    g_test_server_args[4] = "20";
    CHECK(test_server_start(&srv, 29818, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect_observed(&a, 29818, "Host", 0, GAME_DIR, hear_maps, &told));
    a_ok = true;
    test_client_drain(&a, 1000);
    CHECK(told.count == 9);
    for (int i = 0; i < 9; i++) CHECK(told.maps[i] == expected[i]);
    for (int i = 0; i < 9; i++) CHECK(told.clock[i] == (i == 8));

    CHECK(test_client_send_reliable(&a, restart, (int)sizeof(restart)));
    CHECK(saw_opcode_within(&a, BC_MSG_RESTART, 2000));
    test_client_drain(&a, 500);             /* what may come after it */
    CHECK(told.count == 9);

cleanup:
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    if (a_ok) test_client_disconnect(&a);
    if (srv_ok) test_server_stop(&srv);
    bc_net_shutdown();
    ASSERT(fail == 0);
}

/* A data folder of the stock ships, with maps 2 and 7 not fit for several players. */
static bool write_unfit_data(const char *dir)
{
    char path[160], text[8192];
    static const char *const folders[] = { "", "/maps", "/ships", "/projectiles" };
    for (int i = 0; i < 4; i++) {
        snprintf(path, sizeof(path), "%s%s", dir, folders[i]);
#ifdef _WIN32
        _mkdir(path);
#else
        mkdir(path, 0755);
#endif
    }
    snprintf(path, sizeof(path), "%s/manifest.json", dir);
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fputs("{\"version\":\"vanilla-test\",\"ships\":[\"../../data/vanilla-1.1/ships/galaxy\"],"
          "\"projectiles\":[\"../../data/vanilla-1.1/projectiles/photontorpedo\"]}", f);
    bool ok = fclose(f) == 0;
    for (int n = 1; ok && n <= 9; n++) {
        snprintf(path, sizeof(path), "data/vanilla-1.1/maps/system-%d.json", n);
        FILE *from = fopen(path, "rb");
        if (!from) return false;
        const size_t len = fread(text, 1, sizeof(text), from);
        fclose(from);
        snprintf(path, sizeof(path), "%s/maps/system-%d.json", dir, n);
        FILE *to = fopen(path, "wb");
        if (!to) return false;
        if (n == 2 || n == 7)
            fputs("{\"name\":\"Odd\",\"unfit\":\"another each time\",\"bodies\":[],\"nebulae\":[]}", to);
        else ok = len < sizeof(text) && fwrite(text, 1, len, to) == len;
        ok = fclose(to) == 0 && ok;
    }
    return ok;
}

/* Players are never told a map that is not fit for several of them. */
TEST(a_map_that_is_not_fit_is_not_among_them)
{
    bool srv_ok = false, a_ok = false;
    int fail = 0;
    bc_test_server_t srv;
    bc_test_client_t a;
    const int expected[7] = { 1, 4, 5, 6, 8, 9, 3 };
    maps_told_t told = { 0 };

    CHECK(bc_net_init());
    CHECK(write_unfit_data("test_unfit_data"));
    g_test_server_args[0] = "--all-maps";
    g_test_server_args[1] = "--system";
    g_test_server_args[2] = "3";
    g_test_server_args[3] = "--data";
    g_test_server_args[4] = "test_unfit_data";
    CHECK(test_server_start(&srv, 29816, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect_observed(&a, 29816, "Host", 0, GAME_DIR, hear_maps, &told));
    a_ok = true;
    test_client_drain(&a, 1000);
    CHECK(told.count == 7);
    for (int i = 0; i < 7; i++) CHECK(told.maps[i] == expected[i]);

cleanup:
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    if (a_ok) test_client_disconnect(&a);
    if (srv_ok) test_server_stop(&srv);
    bc_net_shutdown();
    ASSERT(fail == 0);
}

/* A server is not started on one, nor on a list of nothing else. */
TEST(a_list_goes_without_the_maps_that_are_not_fit)
{
    static bc_world_t w;
    bool damaged = true;
    ASSERT(write_unfit_data("test_unfit_data"));
    ASSERT(!bc_world_load(&w, "test_unfit_data", 2, &damaged));
    ASSERT(!damaged && !strcmp(w.unfit, "another each time") && w.place_count == 0);
    ASSERT(bc_world_load(&w, "test_unfit_data", 1, &damaged) && !w.unfit[0]);
    const int bodies = w.body_count;
    ASSERT(!bc_world_add(&w, "test_unfit_data", 7, &damaged) && !damaged && w.unfit[0]);
    ASSERT(w.place_count == 1 && w.body_count == bodies && bodies > 0);     /* as it was */
    ASSERT(bc_world_add(&w, "test_unfit_data", 4, &damaged) && !w.unfit[0]);
}

static bool names_region(bc_test_client_t *cli, const char *region, int timeout_ms)
{
    u32 start = bc_ms_now();
    const size_t n = strlen(region);
    while ((int)(bc_ms_now() - start) < timeout_ms) {
        int len = 0;
        const u8 *msg = test_client_recv_msg(cli, &len, 150);
        /* the server's own ship has no team byte: BC_OP_OBJ_CREATE */
        if (!msg || len <= 0 ||
            (msg[0] != BC_OP_OBJ_CREATE && msg[0] != BC_OP_OBJ_CREATE_TEAM)) continue;
        for (int i = 0; i + (int)n <= len; i++)
            if (memcmp(msg + i, region, n) == 0) return true;
    }
    return false;
}

/* The server's own ship is told in the region the new map's data names, which for the
 * original's eighth and ninth is not the name of their scripts. */
TEST(a_change_of_map_takes_the_region_from_its_data)
{
    bool srv_ok = false, a_ok = false;
    int fail = 0;
    bc_test_server_t srv;
    bc_test_client_t a;
    const u8 restart[1] = { BC_MSG_RESTART };
    const char *const regions[4] = { "Albirea3", "Poseidon2", "Multi1", "Albirea3" };

    CHECK(bc_net_init());
    g_test_server_mission = "Multiplayer.Episode.Mission5.Mission5";
    g_test_server_args[0] = "--maps";
    g_test_server_args[1] = "8,9,1";
    CHECK(test_server_start(&srv, 29817, MANIFEST_PATH));
    srv_ok = true;
    CHECK(test_client_connect(&a, 29817, "Host", 0, GAME_DIR));
    a_ok = true;
    test_client_drain(&a, 400);

    for (int i = 0; i < 4; i++) {
        CHECK(test_client_send_reliable(&a, restart, (int)sizeof(restart)));
        CHECK(names_region(&a, regions[i], 3000));
        test_client_drain(&a, 200);
    }

cleanup:
    g_test_server_mission = NULL;
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    if (a_ok) test_client_disconnect(&a);
    if (srv_ok) test_server_stop(&srv);
    bc_net_shutdown();
    ASSERT(fail == 0);
}

#undef CHECK

TEST_MAIN_BEGIN()
    RUN(restart_requires_host_slot);
    RUN(a_lost_ships_number_brings_no_other);
    RUN(a_ship_is_created_once);
    RUN(each_round_is_on_the_next_map);
    RUN(every_map_at_once_is_told_at_the_join);
    RUN(a_map_that_is_not_fit_is_not_among_them);
    RUN(a_list_goes_without_the_maps_that_are_not_fit);
    RUN(a_change_of_map_takes_the_region_from_its_data);
TEST_MAIN_END()
