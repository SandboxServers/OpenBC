/* Which ship a hit, or a start of firing, is for: the one with exactly the number it
 * names, the base's and burning wrecks among them. */
#include "test_util.h"
#include "openbc/game_builders.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_state.h"
#include "server_lab.h"

#include <math.h>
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

/* A scene sets a ship's batteries to where a limit on them bites. */
TEST(a_lab_order_sets_a_ships_batteries)
{
    const char *orders = "test_hit_ship_orders.txt";
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    memset(&g_peers, 0, sizeof(g_peers));
    sit(1, bc_make_ship_id(0), true, 0.0f);
    strcpy(g_peers.peers[1].name, "Alpha");
    g_peers.peers[1].class_index = 0;
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, 0);
    ASSERT(cls);
    FILE *f = fopen(orders, "w");
    ASSERT(f);
    fputs("1 charge Alpha 6 100\n", f);
    fclose(f);
    bc_lab_orders_start(orders);
    bc_lab_orders_tick(5000);
    remove(orders);
    ASSERT(fabsf(g_peers.peers[1].ship.main_battery - cls->main_battery_limit * 0.06f) < 1.0f);
    ASSERT(fabsf(g_peers.peers[1].ship.backup_battery - cls->backup_battery_limit) < 1.0f);
}

/* A scene puts a computer ship in and sends it to another region. */
TEST(a_lab_order_puts_a_computer_ship_in_and_warps_it)
{
    const char *orders = "test_hit_ship_warp.txt";
    memset(&g_peers, 0, sizeof(g_peers));
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    g_registry_loaded = true;
    memset(&g_world, 0, sizeof(g_world));
    strcpy(g_world.places[0], "Multi1");
    g_world.place_count = 1;
    FILE *f = fopen(orders, "w");
    ASSERT(f);
    fputs("1 ship Runner 1 0 30 0\n2 warp Runner Systems.Biranu.Biranu1 5 25 0\n"
          "3 warp Nobody Systems.Biranu.Biranu1 0 0 0\n"
          "4 ship Odd 1junk 0 0 0\n5 ship Big 65537 0 0 0\n", f);
    fclose(f);
    bc_lab_orders_start(orders);
    bc_lab_orders_tick(10000);
    remove(orders);
    const int slot = BC_BASE_SLOT + 1;
    ASSERT(g_peers.peers[slot].has_ship);
    ASSERT_EQ_INT(BC_PLACE_WARPING, g_peers.peers[slot].ship.place);
    for (u32 t = 10100; t < 25000; t += 100) bc_lab_orders_tick(t);
    ASSERT(g_peers.peers[slot].ship.place != BC_PLACE_WARPING);
    ASSERT(g_peers.peers[slot].ship.place != 0);
    ASSERT(fabsf(g_peers.peers[slot].ship.pos.y - 25.0f) < 1.0f);
    ASSERT(g_peers.peers[slot].ship.arriving <= 0.0f);     /* it can be destroyed again */
    ASSERT(!g_peers.peers[slot + 1].has_ship);             /* no species is 1junk or 65537 */
}

TEST_MAIN_BEGIN()
    RUN(a_ship_in_play_and_a_burning_wreck_are_found);
    RUN(a_seats_next_ship_is_not_its_last);
    RUN(a_number_names_its_own_ship_in_play_and_no_other);
    RUN(the_dead_base_is_found_whatever_its_number);
    RUN(a_lab_order_sets_a_ships_batteries);
    RUN(a_lab_order_puts_a_computer_ship_in_and_warps_it);
TEST_MAIN_END()
