/* ports: 29905 */
/* A server set to the 16 players the original's game holds: they all join, a 17th is
 * turned away, the server list names them, and the last to join gets every ship. */

#include "test_util.h"
#include "test_harness.h"
#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/opcodes.h"
#include "ship_systems.h"

#include <stdio.h>
#include <string.h>

#define PORT      29905
#define PLAYERS   16
#define MANIFEST  "tests/fixtures/manifest.json"
#define GAME_DIR  "tests/fixtures/"

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        fail++; \
        goto cleanup; \
    } \
} while (0)

typedef struct {
    int limit;          /* as MissionInit told it */
    int ships;          /* told of, one bit for each seat */
    int ship_count;
} heard_t;

static void hear(void *ctx, const u8 *msg, int len)
{
    heard_t *h = ctx;
    if (len >= 2 && msg[0] == BC_MSG_MISSION_INIT) h->limit = msg[1];
    if (len >= 3 && msg[0] == BC_OP_OBJ_CREATE_TEAM && msg[1] < PLAYERS) {
        h->ships |= 1 << msg[1];
        h->ship_count++;
    }
}

static bool flies(bc_test_client_t *c, int seat)
{
    u8 blob[256], msg[320];
    const i32 cls = 0x00008008, id = bc_make_ship_id(seat);
    memset(blob, 0, sizeof(blob));
    memcpy(blob, &cls, 4);
    memcpy(blob + 4, &id, 4);
    blob[8] = 3;
    const int len = bc_build_object_create_team(msg, sizeof(msg), (u8)seat, 0, blob,
                                        test_ship_systems(blob, (int)sizeof(blob)));
    return len > 0 && test_client_send_reliable(c, msg, len);
}

/* How many players a server list's question is told of. */
static int names_listed(void)
{
    static const char query[] = "\\status\\";
    static const char key[] = "\\player_";
    bc_socket_t s;
    bc_addr_t at = { 0, 0 }, from;
    const u8 ip[4] = { 127, 0, 0, 1 }, port[2] = { PORT >> 8, PORT & 0xFF };
    u8 buf[1600];
    int names = 0, len;
    memcpy(&at.ip, ip, 4);
    memcpy(&at.port, port, 2);
    if (!bc_socket_open(&s, 0)) return -1;
    bc_socket_send(&s, &at, (const u8 *)query, (int)sizeof(query) - 1);
    Sleep(500);
    while ((len = bc_socket_recv(&s, &from, buf, sizeof(buf))) > 0)
        for (int i = 0; i + (int)sizeof(key) - 1 <= len; i++)
            names += memcmp(buf + i, key, sizeof(key) - 1) == 0;
    bc_socket_close(&s);
    return names;
}

TEST(sixteen_join_and_a_seventeenth_does_not)
{
    static bc_test_client_t c[PLAYERS], more;
    static heard_t heard[PLAYERS];
    bc_test_server_t srv;
    bool srv_ok = false, net_ok = false;
    int in = 0, fail = 0;

    CHECK(bc_net_init());
    net_ok = true;
    g_test_server_args[0] = "--max";
    g_test_server_args[1] = "17";
    CHECK(test_server_start(&srv, PORT, MANIFEST));
    srv_ok = true;

    for (int i = 0; i < PLAYERS; i++) {
        char name[32];
        /* A name of the greatest length, so that the list's answer is at its longest. */
        snprintf(name, sizeof(name), "Captain %02d of a long long name", i);
        CHECK(test_client_connect_observed(&c[i], PORT, name, (u8)i, GAME_DIR,
                                           hear, &heard[i]));
        in = i + 1;
        if (i < PLAYERS - 1) CHECK(flies(&c[i], i));
        for (int k = 0; k <= i; k++) test_client_drain(&c[k], 20);
    }
    test_client_drain(&c[PLAYERS - 1], 1500);

    CHECK(heard[0].limit == PLAYERS && heard[PLAYERS - 1].limit == PLAYERS);
    CHECK(heard[PLAYERS - 1].ships == (1 << (PLAYERS - 1)) - 1);
    CHECK(heard[PLAYERS - 1].ship_count == PLAYERS - 1);
    /* Sixteen: the server's own entry goes when the first player is in. */
    CHECK(names_listed() == PLAYERS);
    CHECK(!test_client_connect(&more, PORT, "One too many", PLAYERS, GAME_DIR));

cleanup:
    for (int i = 0; i < in; i++) test_client_disconnect(&c[i]);
    g_test_server_args[0] = g_test_server_args[1] = NULL;
    Sleep(100);
    if (srv_ok) test_server_stop(&srv);
    if (net_ok) bc_net_shutdown();
    ASSERT(fail == 0);
}

/* With every range somebody's, a newcomer's torpedoes are never numbered in their own,
 * nor where a ship's numbers reach. With one range free they are where they were. */
TEST(late_torpedoes_are_numbered_clear_of_the_newcomer_and_of_ships)
{
    for (int seat = 0; seat < PLAYERS; seat++) {
        const i32 first = bc_late_torpedo_ids(seat, true);
        const int range = bc_object_id_to_slot(first);
        ASSERT(range >= 0 && range != seat);
        ASSERT(first - bc_make_ship_id(range) == BC_LATE_TORPEDO_HIGH);
        ASSERT(bc_object_id_to_slot(first + 0xFFFF) == range);
        ASSERT(bc_late_torpedo_ids(seat, false) == BC_LATE_TORPEDO_IDS);
    }
}

TEST_MAIN_BEGIN()
    RUN(late_torpedoes_are_numbered_clear_of_the_newcomer_and_of_ships);
    RUN(sixteen_join_and_a_seventeenth_does_not);
TEST_MAIN_END()
