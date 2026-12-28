#include "test_util.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_handshake.h"
#include "openbc/server_state.h"
#include "server_ships.h"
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
    bc_torpedo_mgr_init(&g_torpedoes);
    g_peers.peers[1].state = PEER_IN_GAME;
    g_peers.peers[1].has_ship = true;
    g_peers.peers[1].ship.alive = true;
    g_peers.peers[1].ship.object_id = 0x3fffffff;
    g_peers.peers[2].state = PEER_IN_GAME;
}

/* How many messages of this kind the joiner is sent; of holes, also the forward place
 * of the first. */
static int sent(u8 opcode, int *first_forward)
{
    bc_reliable_queue_t *q = &g_peers.peers[2].reliable_out;
    bc_reliable_clear(q);
    bc_send_late_join_state(2);

    int n = 0;
    for (const bc_reliable_entry_t *e = q->first; e; e = e->next) {
        /* [type][length][flags][number:2] then the message */
        const u8 *msg = e->data + 5;
        if (msg[0] != opcode) continue;
        if (n++ == 0 && first_forward) *first_forward = (i8)msg[6];
    }
    bc_reliable_clear(q);
    return n;
}

static int holes_sent(int *first_forward)
{
    return sent(BC_OP_EXPLOSION, first_forward);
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

/* Mission5: the server's own starbase, told to whoever joins as the original does. */
static bool mission5(void)
{
    one_ship();
    /* The first player's ship has the starbase's id in this file's setup. */
    g_peers.peers[1].ship.object_id = 0x4000000e;
    g_registry_loaded = bc_registry_load_dir(&g_registry, "data/vanilla-1.1");
    g_map_name = "Multiplayer.Episode.Mission5.Mission5";
    g_system_index = 3;
    bc_server_ships_start();
    return g_registry_loaded;
}

static void mission1(void)
{
    g_map_name = "Multiplayer.Episode.Mission1.Mission1";
    g_registry_loaded = false;
}

TEST(a_joiner_is_told_of_the_starbase)
{
    ASSERT(mission5());
    const bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    ASSERT(base->has_ship);
    ASSERT_EQ(base->ship.object_id, 0x3fffffff);    /* the first of all */
    f32 off = bc_vec3_len(base->ship.pos);
    ASSERT(off > 380.0f && off < 393.0f);
    ASSERT_EQ(bc_server_ship_slot(0x3fffffff), BC_BASE_SLOT);
    ASSERT_EQ(find_peer_by_object(0x3fffffff), BC_BASE_SLOT);
    ASSERT_EQ(sent(BC_OP_OBJ_CREATE, NULL), 1);
    ASSERT_EQ(base->spawn_payload[1], 0);           /* nobody's */
    int len = 0;
    const u8 *system = bc_star_system_of(base, &len);
    ASSERT(system != NULL && len == 6 && memcmp(system, "Multi3", 6) == 0);
    mission1();
}

TEST(other_missions_have_no_starbase)
{
    one_ship();
    mission1();
    bc_server_ships_start();
    ASSERT(!g_peers.peers[BC_BASE_SLOT].has_ship);
    ASSERT_EQ(sent(BC_OP_OBJ_CREATE, NULL), 0);
}

TEST(a_new_round_makes_the_starbase_again)
{
    ASSERT(mission5());
    g_peers.peers[BC_BASE_SLOT].ship.hull_hp = 1.0f;
    i32 before = g_peers.peers[BC_BASE_SLOT].ship.object_id;
    g_game_ended = true;
    bc_keep_empty_server_open();        /* starts a round */
    const bc_peer_t *base = &g_peers.peers[BC_BASE_SLOT];
    ASSERT(base->has_ship);
    ASSERT(base->ship.hull_hp > 200000.0f);
    ASSERT(base->ship.object_id != before);
    ASSERT_EQ(bc_server_ship_slot(before), -1);
    mission1();
}

TEST(a_new_round_has_no_holes)
{
    one_ship();
    hit(1.0f);
    g_game_ended = true;
    bc_keep_empty_server_open();        /* starts a round */
    ASSERT_EQ_INT(g_holes[1].count, 0);
}

/* The original's host sends a torpedo with what it kept of the launch. */
TEST(a_torpedo_outlives_its_shooter)
{
    one_ship();
    bc_torpedo_mgr_init(&g_torpedoes);
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    ASSERT(bc_player_id_take(&g_player_ids, 1, 1) > 0);
    /* a spawn with no name, in the system "abc" */
    bc_peer_t *shooter = &g_peers.peers[1];
    memcpy(shooter->spawn_payload + 48, "\003abc", 4);
    shooter->spawn_len = 52;

    bc_torpedo_t *t = &g_torpedoes.torpedoes[0];
    t->active = true;
    t->shooter_slot = 1;
    bc_torpedo_launched(0, 1);
    ASSERT_EQ_INT(t->system_len, 3);

    shooter->state = PEER_EMPTY;        /* gone, and its torpedo counts for nobody */
    shooter->has_ship = false;
    t->shooter_slot = 0;
    ASSERT_EQ_INT(sent(BC_OP_OBJ_CREATE, NULL), 1);
}

TEST(a_number_given_again_has_no_old_entry)
{
    memset(&g_peers, 0, sizeof(g_peers));
    memset(&g_player_ids, 0, sizeof(g_player_ids));
    memset(g_gone_scores, 0, sizeof(g_gone_scores));
    bc_peers_add(&g_peers, &(bc_addr_t){ 0 });      /* the host's own seat */
    g_info.maxplayers = 9;
    g_gone_scores[BC_FIRST_PLAYER_ID].listed = true;

    const bc_addr_t from = { 0x0100007F, 0x0500 };
    bc_handle_connect(&from, 1);
    ASSERT(!g_gone_scores[BC_FIRST_PLAYER_ID].listed);
}

TEST_MAIN_BEGIN()
    RUN(holes_are_sent_and_the_oldest_give_way);
    RUN(a_lost_ship_is_not_marked);
    RUN(a_new_ship_has_no_holes);
    RUN(a_new_round_has_no_holes);
    RUN(a_torpedo_outlives_its_shooter);
    RUN(a_number_given_again_has_no_old_entry);
    RUN(a_joiner_is_told_of_the_starbase);
    RUN(other_missions_have_no_starbase);
    RUN(a_new_round_makes_the_starbase_again);
TEST_MAIN_END()
