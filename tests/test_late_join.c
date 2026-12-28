#include "test_util.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_handshake.h"
#include "openbc/server_state.h"
#include "server_updates.h"
#include <string.h>

/*
 * What a player who joins is told of the holes in the hulls, with the server's own
 * code in this process.
 */

/* One player with a ship, and one who joins. */
static void one_ship(void)
{
    memset(&g_peers, 0, sizeof(g_peers));
    memset(g_holes, 0, sizeof(g_holes));
    g_peers.peers[1].state = PEER_IN_GAME;
    g_peers.peers[1].has_ship = true;
    g_peers.peers[1].ship.alive = true;
    g_peers.peers[1].ship.object_id = 0x3fffffff;
    g_peers.peers[2].state = PEER_IN_GAME;
}

/* How many holes the joiner is sent, and the forward place of the first. */
static int holes_sent(int *first_forward)
{
    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    bc_reliable_clear(q);
    bc_send_late_join_state(2);

    int n = 0;
    for (const bc_reliable_entry_t *e = q->first; e; e = e->next) {
        /* [type][length][flags][number:2] then the message */
        const u8 *msg = e->data + 5;
        if (msg[0] != BC_OP_EXPLOSION) continue;
        if (n++ == 0 && first_forward) *first_forward = (i8)msg[6];
    }
    bc_reliable_clear(q);
    return n;
}

static void hit(f32 y)
{
    bc_holes_add(1, (bc_vec3_t){ 0.0f, y, 0.0f }, 0.3f, 37.5f);
}

TEST(holes_are_sent_and_the_oldest_give_way)
{
    one_ship();
    ASSERT_EQ_INT(holes_sent(NULL), 0);
    hit(-1.0f);
    int forward = 0;
    ASSERT_EQ_INT(holes_sent(&forward), 1);
    ASSERT_EQ_INT(forward, -127);
    for (int i = 0; i < BC_MAX_HOLES; i++) hit(1.0f);
    ASSERT_EQ_INT(holes_sent(&forward), BC_MAX_HOLES);
    ASSERT_EQ_INT(forward, 127);        /* the first one has gone */
}

TEST(a_lost_ship_is_not_marked)
{
    one_ship();
    hit(1.0f);
    g_peers.peers[1].ship.alive = false;
    ASSERT_EQ_INT(holes_sent(NULL), 0);
}

TEST(a_new_ship_has_no_holes)
{
    one_ship();
    hit(1.0f);
    bc_updates_new_ship(1);
    ASSERT_EQ_INT(holes_sent(NULL), 0);
}

TEST(a_new_round_has_no_holes)
{
    one_ship();
    hit(1.0f);
    g_game_ended = true;
    bc_keep_empty_server_open();        /* starts a round */
    ASSERT_EQ_INT(g_holes[1].count, 0);
}

TEST_MAIN_BEGIN()
    RUN(holes_are_sent_and_the_oldest_give_way);
    RUN(a_lost_ship_is_not_marked);
    RUN(a_new_ship_has_no_holes);
    RUN(a_new_round_has_no_holes);
TEST_MAIN_END()
