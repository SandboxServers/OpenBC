/* Which ship a hit, or a start of firing, is for: the one with exactly the number it
 * names, the base's and burning wrecks among them. */
#include "test_util.h"
#include "openbc/game_builders.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_state.h"

#include <string.h>

static void sit(int seat, i32 object_id, bool has_ship, f32 dying)
{
    bc_peer_t *p = &g_peers.peers[seat];
    p->ship.object_id = object_id;
    p->has_ship = has_ship;
    p->ship.alive = has_ship;
    p->ship.dying_time = dying;
}

TEST(a_ship_in_play_and_a_burning_wreck_are_found)
{
    memset(&g_peers, 0, sizeof(g_peers));
    sit(1, bc_make_ship_id(0), true, 0.0f);
    sit(2, bc_make_ship_id(1), false, 4.0f);
    ASSERT_EQ_INT(1, find_hit_ship(bc_make_ship_id(0)));
    ASSERT_EQ_INT(2, find_hit_ship(bc_make_ship_id(1)));
    sit(2, bc_make_ship_id(1), false, 0.0f);    /* burnt out */
    ASSERT_EQ_INT(-1, find_hit_ship(bc_make_ship_id(1)));
}

/* A torpedo still on its way to the old ship must not find the new one. */
TEST(a_seats_next_ship_is_not_its_last)
{
    memset(&g_peers, 0, sizeof(g_peers));
    i32 old = bc_make_ship_id(1);
    sit(2, old + 34, true, 0.0f);
    ASSERT_EQ_INT(-1, find_hit_ship(old));
    ASSERT_EQ_INT(2, find_hit_ship(old + 34));
}

/* What a tractor beam, a request for a ship or a report of a collision names. */
TEST(a_number_names_its_own_ship_in_play_and_no_other)
{
    memset(&g_peers, 0, sizeof(g_peers));
    i32 old = bc_make_ship_id(1);
    sit(2, old + 34, true, 0.0f);
    sit(3, bc_make_ship_id(2), false, 4.0f);
    sit(BC_BASE_SLOT, bc_make_ship_id(0) + 500, true, 0.0f);
    ASSERT_EQ_INT(-1, find_peer_by_object(old));
    ASSERT_EQ_INT(2, find_peer_by_object(old + 34));
    ASSERT_EQ_INT(-1, find_peer_by_object(bc_make_ship_id(2)));    /* burning */
    ASSERT_EQ_INT(BC_BASE_SLOT, find_peer_by_object(bc_make_ship_id(0) + 500));
}

TEST(the_dead_base_is_found_whatever_its_number)
{
    memset(&g_peers, 0, sizeof(g_peers));
    i32 base = bc_make_ship_id(0) + 500;        /* within a player's range */
    sit(1, bc_make_ship_id(0), true, 0.0f);
    sit(BC_BASE_SLOT, base, false, 4.0f);
    ASSERT_EQ_INT(BC_BASE_SLOT, find_hit_ship(base));
}

TEST_MAIN_BEGIN()
    RUN(a_ship_in_play_and_a_burning_wreck_are_found);
    RUN(a_seats_next_ship_is_not_its_last);
    RUN(a_number_names_its_own_ship_in_play_and_no_other);
    RUN(the_dead_base_is_found_whatever_its_number);
TEST_MAIN_END()
