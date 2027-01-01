/* ports: 29951-29955 29957 */
#include "test_util.h"
#include "test_harness.h"
#include "openbc/game_builders.h"
#include "openbc/opcodes.h"
#include "bot/world_view.h"
#include "ship_systems.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LAB_PORT      29951
#define MANIFEST_PATH "tests/fixtures/manifest.json"
#define GAME_DIR      "tests/fixtures/"
#define ORDERS        "test_lab_orders.txt"
#define TRACK         "test_lab_orders.tsv"

#ifdef _WIN32
#define SERVER "build\\openbc-server.exe"
#define popen  _popen
#define pclose _pclose
#else
#define SERVER "build/openbc-server"
#endif

/* Reused from test_self_destruct.c: an Akira as its client sends it. */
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

static rc_world_t g_shown;
static int        g_listed;     /* systems said to be on the repair list */

static void write_orders(const char *text)
{
    FILE *f = fopen(ORDERS, "wb");
    if (!f) return;
    fputs(text, f);
    fclose(f);
}

static void watch(bc_test_client_t *cli, int ms)
{
    u32 start = bc_ms_now();
    while ((int)(bc_ms_now() - start) < ms) {
        int len = 0;
        const u8 *msg = test_client_recv_msg(cli, &len, 100);
        if (!msg || len <= 0) continue;
        if (msg[0] == BC_OP_STATE_UPDATE) rc_on_message(&g_shown, msg, len);
        if (msg[0] == BC_OP_PYTHON_EVENT && len >= 17 &&
            (msg[5] | msg[6] << 8 | msg[7] << 16 | (u32)msg[8] << 24) ==
                (u32)BC_EVENT_ADD_TO_REPAIR)
            g_listed++;
    }
}

/* How many of the systems shown are not whole, and what the worst of them shows. */
static int hurt(int *worst)
{
    const rc_ship_t *s = rc_find_ship(&g_shown, bc_make_ship_id(0));
    int count = 0, seen = 0;
    *worst = 255;
    for (int e = 0; s && e < RC_MAX_ENTRIES; e++) {
        if (!s->entry_seen[e]) continue;
        seen++;
        for (int c = 0; c <= RC_MAX_CHILDREN; c++) {
            if (s->entry_cond[e][c] == 0 || s->entry_cond[e][c] == 255) continue;
            count++;
            if (s->entry_cond[e][c] < *worst) *worst = s->entry_cond[e][c];
        }
    }
    return seen ? count : -1;
}

/* One server, one Akira: what its client is told of the orders' file. */
static bool run(u16 port, bool with_option, int *count, int *worst)
{
    bc_test_server_t srv;
    bc_test_client_t cli;
    u8 spawn[256];
    bool ok = false, cli_ok = false;
    memset(&cli, 0, sizeof(cli));
    memset(&g_shown, 0, sizeof(g_shown));
    g_listed = 0;
    remove(ORDERS);
    g_test_server_args[0] = with_option ? "--lab-orders" : NULL;
    g_test_server_args[1] = with_option ? ORDERS : NULL;
    if (!test_server_start(&srv, port, MANIFEST_PATH)) return false;
    cli_ok = test_client_connect(&cli, port, "Akira", 0, GAME_DIR);
    int len = bc_build_object_create_team(spawn, sizeof(spawn), 0, 2, TEST_SHIP_DATA,
                                          (int)sizeof(TEST_SHIP_DATA));
    if (cli_ok && len > 0 && test_client_send_reliable(&cli, spawn, len)) {
        rc_on_message(&g_shown, spawn, len);
        watch(&cli, 500);
        /* A quarter of a pod, the other by the game's name; a line not yet whole. */
        write_orders("1 condition Akira 500 Port_Impulse\n"
                     "2 condition Akira 500 Star_Impulse\n"
                     "3 hull Akira 1");
        watch(&cli, 3000);
        *count = hurt(worst);
        ok = true;
    }
    if (cli_ok) test_client_disconnect(&cli);
    else bc_socket_close(&cli.sock);
    test_server_stop(&srv);
    g_test_server_args[0] = g_test_server_args[1] = NULL;
    remove(ORDERS);
    return ok;
}

TEST(without_the_option_a_file_changes_nothing)
{
    int count = -1, worst = 0;
    ASSERT(bc_net_init());
    bool ran = run(LAB_PORT, false, &count, &worst);
    bc_net_shutdown();
    ASSERT(ran);
    ASSERT_EQ(count, 0);
    ASSERT_EQ(g_listed, 0);
}

TEST(an_order_sets_that_system_and_tells_it_as_damage)
{
    int count = -1, worst = 0;
    ASSERT(bc_net_init());
    bool ran = run(LAB_PORT + 1, true, &count, &worst);
    bc_net_shutdown();
    ASSERT(ran);
    ASSERT_EQ(count, 2);        /* two pods, each 500 of 2000, and nothing else */
    ASSERT(worst >= 62 && worst <= 75); /* repair works on it while we look */
    ASSERT_EQ(g_listed, 2);
}

/* The hull in the last row the server recorded of this ship, or -1. */
static f32 track_hull(const char *name)
{
    static char line[4096];
    f32 hull = -1.0f;
    FILE *f = fopen(TRACK, "rb");
    while (f && fgets(line, sizeof(line), f)) {
        char *field = line;
        bool ship = false, named = false;
        for (int n = 0; field; n++) {
            char *end = strchr(field, '\t');
            if (end) *end = '\0';
            if (n == 2) ship = strcmp(field, "ship") == 0;
            if (n == 4) named = strcmp(field, name) == 0;
            if (n == 10 && ship && named) hull = (f32)atof(field);
            field = end ? end + 1 : NULL;
        }
    }
    if (f) fclose(f);
    return hull;
}

/* A server with the starbase takes these orders: the hull it then has, or -1. */
static f32 starbase_after(u16 port, const char *orders)
{
    bc_test_server_t srv;
    bc_test_client_t cli;
    memset(&cli, 0, sizeof(cli));
    memset(&g_shown, 0, sizeof(g_shown));
    g_listed = 0;
    remove(ORDERS);
    if (!bc_net_init()) return -1.0f;
    g_test_server_mission = "Multiplayer.Episode.Mission5.Mission5";
    g_test_server_args[0] = "--lab-orders";
    g_test_server_args[1] = ORDERS;
    g_test_server_args[2] = "--track";
    g_test_server_args[3] = TRACK;
    remove(TRACK);
    bool up = test_server_start(&srv, port, MANIFEST_PATH);
    bool in = up && test_client_connect(&cli, port, "Watcher", 0, GAME_DIR);
    if (in) {
        watch(&cli, 500);
        write_orders(orders);
        watch(&cli, 3000);
        test_client_disconnect(&cli);
    }
    if (up) test_server_stop(&srv);
    g_test_server_mission = NULL;
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    remove(ORDERS);
    bc_net_shutdown();
    f32 hull = in ? track_hull("Starbase") : -1.0f;
    remove(TRACK);
    return hull;
}

TEST(the_starbase_takes_orders_too)
{
    /* After a line too long to be an order. */
    static char orders[512];
    memset(orders, 'x', 300);
    memcpy(orders, "1 ", 2);
    strcpy(orders + 300, "\n2 condition Starbase 0 Sensor_Array\n3 hull Starbase 6000\n"
                         "4 condition Starbase 0 system_of_Dorsal_Phaser_1\n"
                         "5 condition Starbase 0 Dorsal_Phaser_1\n");
    f32 hull = starbase_after(LAB_PORT + 3, orders);
    ASSERT(hull > 2.0f && hull < 3.5f);     /* 6000 of 220000 */
    /* The sensors, the hull, the phaser system, and then the bank, whole until then. */
    ASSERT_EQ(g_listed, 4);
}

TEST(a_star_means_every_ship_whose_name_begins_so)
{
    f32 hull = starbase_after(LAB_PORT + 6, "1 hull Star* 44000\n2 hull Starship* 9000\n");
    ASSERT(hull > 19.0f && hull < 21.0f);   /* 44000 of 220000: the second is not for it */
}

TEST(an_order_ends_the_round_as_a_limit_does)
{
    bc_test_server_t srv;
    bc_test_client_t cli;
    int ends = 0;
    memset(&cli, 0, sizeof(cli));
    remove(ORDERS);
    ASSERT(bc_net_init());
    g_test_server_args[0] = "--lab-orders";
    g_test_server_args[1] = ORDERS;
    bool up = test_server_start(&srv, LAB_PORT + 4, MANIFEST_PATH);
    bool in = up && test_client_connect(&cli, LAB_PORT + 4, "Watcher", 0, GAME_DIR);
    if (in) {
        write_orders("1 end\n");
        u32 start = bc_ms_now();
        while ((int)(bc_ms_now() - start) < 3000) {
            int len = 0;
            const u8 *msg = test_client_recv_msg(&cli, &len, 100);
            if (msg && len >= 5 && msg[0] == BC_MSG_END_GAME && msg[1] == 1) ends++;
        }
        test_client_disconnect(&cli);
    }
    if (up) test_server_stop(&srv);
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    remove(ORDERS);
    bc_net_shutdown();
    ASSERT(in);
    ASSERT_EQ(ends, 1);         /* once, with the reason "time is up" */
}

TEST(a_server_that_announces_itself_takes_no_orders)
{
    /* The only master it may know is on this PC, should the refusal fail. */
    FILE *p = popen(SERVER " --lab-orders " ORDERS " --master 127.0.0.1:9"
                    " --bind 127.0.0.1 -p 29953 --no-log-file 2>&1", "r");
    ASSERT(p != NULL);
    char line[512];
    bool said = false;
    while (fgets(line, sizeof(line), p))
        if (strstr(line, "needs --no-master")) said = true;
    int rc = pclose(p);
    ASSERT(said);
    ASSERT(rc != 0);
}

TEST_MAIN_BEGIN()
    RUN(without_the_option_a_file_changes_nothing);
    RUN(an_order_sets_that_system_and_tells_it_as_damage);
    RUN(the_starbase_takes_orders_too);
    RUN(a_star_means_every_ship_whose_name_begins_so);
    RUN(an_order_ends_the_round_as_a_limit_does);
    RUN(a_server_that_announces_itself_takes_no_orders);
TEST_MAIN_END()
