/*
 * Systems a player switches on and off (0x0A), as a stock client sends it.
 */
#include "test_util.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/ship_data.h"
#include "openbc/ship_power.h"
#include "openbc/ship_state.h"
#include <string.h>

static bc_game_registry_t g_reg;
static const bc_ship_class_t *g_vorcha;
static bc_ship_state_t g_ship;

/* A Vor'cha that lowers its shields on a stock server: system 2 of player 0's ship. */
static const u8 SHIELDS_DOWN[] = {
    0x0A, 0x04, 0x01, 0x00, 0x00, 0xDD, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x40, 0x00
};
/* The same ship's beams, and its cloak. */
#define BEAMS_ID 0x40000003
#define CLOAK_ID 0x40000012

/* The place of a system in the list, by its number within the ship. */
static int entry_of(u8 part)
{
    for (int i = 0; i < g_vorcha->ser_list.count; i++)
        if (g_vorcha->ser_list.entries[i].part == part) return i;
    return -1;
}

static void new_ship(void)
{
    bc_ship_init(&g_ship, g_vorcha, 0, bc_make_ship_id(0), 0, 0);
    bc_ship_assign_subsystem_ids(&g_ship, g_vorcha);
}

TEST(load_registry)
{
    ASSERT(bc_registry_load_dir(&g_reg, "data/vanilla-1.1"));
    for (int i = 0; i < g_reg.ship_count; i++)
        if (strstr(g_reg.ships[i].name, "cha")) g_vorcha = &g_reg.ships[i];
    ASSERT(g_vorcha != NULL);
}

TEST(message_names_system_and_state)
{
    i32 id = 0;
    bool on = true;
    ASSERT(bc_parse_system_switch(SHIELDS_DOWN, (int)sizeof(SHIELDS_DOWN), &id, &on));
    ASSERT_EQ_INT(id, 0x40000001);
    ASSERT(!on);
    for (int len = 0; len < (int)sizeof(SHIELDS_DOWN); len++)
        ASSERT(!bc_parse_system_switch(SHIELDS_DOWN, len, &id, &on));
}

TEST(server_announces_a_cloak_as_the_original_does)
{
    /* Caught from the original's server as a Vor'cha cloaked (run rt1-decloaks). */
    static const u8 CLOAK_ON[] = {
        0x0A, 0x04, 0x01, 0x00, 0x00, 0xDD, 0x00, 0x80, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x00, 0x40, 0x01
    };
    u8 built[32];
    int len = bc_build_system_switch(built, sizeof(built), 0x40000012, true);
    ASSERT_EQ_INT(len, (int)sizeof(CLOAK_ON));
    ASSERT(memcmp(built, CLOAK_ON, sizeof(CLOAK_ON)) == 0);
    ASSERT(bc_build_system_switch(built, (int)sizeof(CLOAK_ON) - 1, 0x40000012, true) < 0);
}

TEST(lowered_shields_stop_nothing)
{
    bc_vec3_t front = { 0.0f, 1.0f, 0.0f };
    i32 id;
    bool on;
    new_ship();

    f32 shield = g_ship.shield_hp[BC_SHIELD_FRONT], hull = g_ship.hull_hp;
    bc_combat_apply_damage(&g_ship, g_vorcha, 100.0f, 0.0f, front, false, 1.0f);
    ASSERT(g_ship.shield_hp[BC_SHIELD_FRONT] < shield);
    ASSERT(g_ship.hull_hp == hull);

    ASSERT(bc_parse_system_switch(SHIELDS_DOWN, (int)sizeof(SHIELDS_DOWN), &id, &on));
    ASSERT_EQ_INT(bc_ship_switch_system(&g_ship, g_vorcha, id, on),
                  entry_of(2));
    shield = g_ship.shield_hp[BC_SHIELD_FRONT];
    bc_combat_apply_damage(&g_ship, g_vorcha, 100.0f, 0.0f, front, false, 1.0f);
    ASSERT(g_ship.shield_hp[BC_SHIELD_FRONT] == shield);
    ASSERT(g_ship.hull_hp < hull);

    hull = g_ship.hull_hp;
    ASSERT(bc_ship_switch_system(&g_ship, g_vorcha, id, true) >= 0);
    bc_combat_apply_damage(&g_ship, g_vorcha, 100.0f, 0.0f, front, false, 1.0f);
    ASSERT(g_ship.shield_hp[BC_SHIELD_FRONT] < shield);
    ASSERT(g_ship.hull_hp == hull);
}

/* Someone who joins later gets the power of a system that is off as a negative. */
TEST(late_joiner_hears_that_a_system_is_off)
{
    u8 before[256], after[256];
    new_ship();
    int len = bc_ship_build_spawn_health(&g_ship, g_vorcha, before, (int)sizeof(before));
    ASSERT(len > 0);
    ASSERT(bc_ship_switch_system(&g_ship, g_vorcha, 0x40000001, false) >= 0);
    ASSERT_EQ_INT(bc_ship_build_spawn_health(&g_ship, g_vorcha, after,
                                             (int)sizeof(after)), len);
    int changed = 0;
    for (int i = 0; i < len; i++) {
        if (before[i] == after[i]) continue;
        changed++;
        ASSERT_EQ_INT((i8)before[i], 100);
        ASSERT_EQ_INT((i8)after[i], -100);
    }
    ASSERT_EQ_INT(changed, 1);
}

TEST(only_systems_with_a_switch_of_this_ship_count)
{
    new_ship();
    ASSERT_EQ_INT(bc_ship_switch_system(&g_ship, g_vorcha, BEAMS_ID, false),
                  entry_of(4));
    ASSERT(bc_ship_switch_system(&g_ship, g_vorcha, CLOAK_ID, false) < 0);
    ASSERT(bc_ship_switch_system(&g_ship, g_vorcha, 0x40000000, false) < 0); /* hull */
    ASSERT(bc_ship_switch_system(&g_ship, g_vorcha, 0x40000002, false) < 0); /* core */
    ASSERT(bc_ship_switch_system(&g_ship, g_vorcha, 0, false) < 0);
    ASSERT(bc_ship_switch_system(&g_ship, g_vorcha, bc_make_ship_id(1) + 2, false) < 0);
    int off = 0;
    for (int i = 0; i < g_vorcha->ser_list.count; i++) off += !g_ship.subsys_enabled[i];
    ASSERT_EQ_INT(off, 1);
}

TEST_MAIN_BEGIN()
    RUN(load_registry);
    RUN(message_names_system_and_state);
    RUN(server_announces_a_cloak_as_the_original_does);
    RUN(lowered_shields_stop_nothing);
    RUN(late_joiner_hears_that_a_system_is_off);
    RUN(only_systems_with_a_switch_of_this_ship_count);
TEST_MAIN_END()
