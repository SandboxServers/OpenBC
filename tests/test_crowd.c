/* TRIAL, --crowd: more ships than a client has places. The first captains have seat
 * bytes of their own after the people's; the rest are sent with the last seat's byte
 * and numbered in blocks of its range.
 *
 * Needs openbc-bot beside the server. */

#include "test_util.h"
#include "test_harness.h"
#include "openbc/opcodes.h"
#include "openbc/game_builders.h"

#include <stdio.h>
#include <string.h>

#define PORT      29908
#define MANIFEST  "tests/fixtures/manifest.json"
#define GAME_DIR  "tests/fixtures/"

typedef struct {
    int seat, shared, others, ids;
    u32 blocks;                              /* of the shared seat's range, seen */
} heard_t;

static void hear(void *ctx, const u8 *msg, int len)
{
    heard_t *h = ctx;
    if (len < 11 || msg[0] != BC_OP_OBJ_CREATE_TEAM) return;
    u32 id;
    memcpy(&id, msg + 7, 4);
    h->ids++;
    if (msg[1] != BC_CROWD_SEAT) { h->others++; return; }
    h->shared++;
    const u32 block = (id - BC_CROWD_FIRST_ID) / BC_CROWD_BLOCK;
    if (block < 32) h->blocks |= 1u << block;
}

static int ones(u32 v) { int n = 0; for (; v; v >>= 1) n += (int)(v & 1u); return n; }

TEST(thirty_two_captains_and_two_people)
{
    static bc_test_client_t a;
    static heard_t h;
    bc_test_server_t srv;
    bool srv_ok, a_ok = false;

    ASSERT(bc_net_init());
    g_test_server_args[0] = "--max";
    g_test_server_args[1] = "3";            /* 2 people */
    g_test_server_args[2] = "--captains";
    g_test_server_args[3] = "32";
    g_test_server_args[4] = "--crowd";
    srv_ok = test_server_start(&srv, PORT, MANIFEST);
    if (srv_ok) {
        Sleep(8000);                        /* they join and make their ships */
        a_ok = test_client_connect_observed(&a, PORT, "Ann", 34, GAME_DIR, hear, &h);
        if (a_ok) test_client_drain(&a, 6000);
    }
    if (a_ok) test_client_disconnect(&a);
    memset(g_test_server_args, 0, sizeof(g_test_server_args));
    if (srv_ok) test_server_stop(&srv);
    bc_net_shutdown();

    printf("(%d ships: %d on the shared seat in %d blocks) ", h.ids, h.shared, ones(h.blocks));
    ASSERT(srv_ok && a_ok);
    ASSERT_EQ_INT(13, h.others);
    ASSERT_EQ_INT(19, ones(h.blocks));
}

TEST_MAIN_BEGIN()
    RUN(thirty_two_captains_and_two_people);
TEST_MAIN_END()
