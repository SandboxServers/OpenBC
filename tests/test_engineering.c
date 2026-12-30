/* Repair teams and shields that are switched off, as the original's host does it. */
#include "test_util.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/ship_data.h"
#include "openbc/ship_power.h"
#include "openbc/ship_state.h"
#include <math.h>
#include <string.h>

static bc_game_registry_t g_reg;
static bc_ship_state_t g_ship;

static int system_by_type(const bc_ship_class_t *cls, const char *type)
{
    for (int i = 0; i < cls->subsystem_count; i++)
        if (strcmp(cls->subsystems[i].type, type) == 0) return i;
    return -1;
}

static int system_by_name(const bc_ship_class_t *cls, const char *name)
{
    for (int i = 0; i < cls->subsystem_count; i++)
        if (strcmp(cls->subsystems[i].name, name) == 0) return i;
    return -1;
}

static const bc_ship_class_t *fresh(u16 species)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, species);
    if (!cls) return NULL;
    bc_ship_init(&g_ship, cls, 0, bc_make_ship_id(0), 0, 0);
    bc_ship_assign_subsystem_ids(&g_ship, cls);
    return cls;
}

static bool switch_type(const bc_ship_class_t *cls, const char *type, bool on)
{
    int i = system_by_type(cls, type);
    return i >= 0 &&
           bc_ship_switch_system(&g_ship, cls, g_ship.subsys_obj_id[i], on) >= 0;
}

/* Shields: a second's normal power of all six facings on a Sovereign. */
#define NORMAL 450.0f

TEST(load_registry)
{
    ASSERT(bc_registry_load_dir(&g_reg, "data/vanilla-1.1"));
}

TEST(repair_teams_rest_while_their_system_is_off)
{
    const bc_ship_class_t *cls = fresh(5);
    ASSERT(cls != NULL);
    bc_ship_set_hull_hp(&g_ship, cls, 10000.0f);
    int sensor = system_by_type(cls, "sensor");
    g_ship.subsystem_hp[sensor] = 0.0f;
    ASSERT(bc_repair_add(&g_ship, (u8)sensor));
    bc_repair_auto_queue(&g_ship, cls);
    ASSERT_EQ_INT(2, g_ship.repair_count);

    ASSERT(switch_type(cls, "repair", false));
    bc_repair_event_t events[BC_MAX_SUBSYSTEMS];
    int count = -1;
    bc_repair_tick(&g_ship, cls, 10.0f, events, BC_MAX_SUBSYSTEMS, &count);
    ASSERT(g_ship.hull_hp == 10000.0f);
    ASSERT_EQ_INT(0, count);
    ASSERT_EQ_INT(2, g_ship.repair_count);

    ASSERT(switch_type(cls, "repair", true));
    bc_repair_tick(&g_ship, cls, 1.0f, events, BC_MAX_SUBSYSTEMS, &count);
    ASSERT(g_ship.hull_hp > 10000.0f);
    ASSERT_EQ_INT(1, count);            /* the sensors are beyond repair */
}

/* As recorded: every multi-system hit on a Sovereign in a battle on a stock server was
 * announced in this order, 60 of 60, with the hull last in all 41 that hurt it. */
TEST(a_hit_lists_systems_in_order_and_the_hull_last)
{
    const bc_ship_class_t *cls = fresh(5);
    ASSERT(cls != NULL);
    int hull = bc_ship_hull_index(cls);
    u8 order[BC_MAX_SUBSYSTEMS];
    int count = bc_ship_hit_order(cls, order);
    ASSERT_EQ_INT(cls->ser_list.total_hp_slots, count);
    ASSERT_EQ_INT(hull, order[count - 1]);
    bool seen[BC_MAX_SUBSYSTEMS] = { false };
    for (int i = 0; i < count; i++) {
        ASSERT(!seen[order[i]]);
        seen[order[i]] = true;
    }

    int phaser = system_by_name(cls, "Ventral Phaser 3");
    int sensor = system_by_type(cls, "sensor");
    ASSERT(phaser < hull && hull < sensor);     /* by number it would be this order */
    g_ship.subsystem_hp[phaser] -= 10.0f;
    g_ship.subsystem_hp[sensor] -= 10.0f;
    bc_ship_set_hull_hp(&g_ship, cls, cls->hull_hp - 10.0f);
    bc_repair_auto_queue(&g_ship, cls);
    ASSERT_EQ_INT(3, g_ship.repair_count);
    ASSERT_EQ_INT(sensor, g_ship.repair_queue[0]);
    ASSERT_EQ_INT(phaser, g_ship.repair_queue[1]);
    ASSERT_EQ_INT(hull, g_ship.repair_queue[2]);
}

/* REPAIR-07: with four damaged systems and three teams the hull waits. */
TEST(the_hull_waits_for_a_free_team)
{
    const bc_ship_class_t *cls = fresh(5);
    ASSERT(cls != NULL);
    ASSERT_EQ_INT(3, cls->num_repair_teams);
    int tractor = system_by_name(cls, "Aft Tractor 2");
    int others[3] = { tractor, system_by_name(cls, "Aft Torpedo 1"),
                      system_by_type(cls, "sensor") };
    f32 before[3];
    for (int i = 0; i < 3; i++) {
        ASSERT(others[i] >= 0);
        before[i] = g_ship.subsystem_hp[others[i]] *= 0.4f;
    }
    f32 hurt = cls->hull_hp * 0.92f;
    bc_ship_set_hull_hp(&g_ship, cls, hurt);
    bc_repair_auto_queue(&g_ship, cls);
    ASSERT_EQ_INT(4, g_ship.repair_count);

    for (int t = 0; t < 300; t++) bc_repair_tick(&g_ship, cls, 0.1f, NULL, 0, NULL);
    ASSERT(g_ship.hull_hp == hurt);
    for (int i = 0; i < 3; i++) ASSERT(g_ship.subsystem_hp[others[i]] > before[i]);
    /* A third of 50 points a second by complexity 7, as measured on the original:
     * 0.16 percent of 1500 a second. */
    ASSERT(fabsf(g_ship.subsystem_hp[tractor] - before[0] - 30.0f * 50.0f / 3.0f / 7.0f)
           < 0.1f);

    /* One of them is done: the hull gets its team. */
    g_ship.subsystem_hp[others[2]] = cls->subsystems[others[2]].max_condition;
    bc_repair_tick(&g_ship, cls, 0.1f, NULL, 0, NULL);
    bc_repair_tick(&g_ship, cls, 0.1f, NULL, 0, NULL);
    ASSERT(g_ship.hull_hp > hurt);
}

/* Two empty facings take their share, the four full ones give theirs back. */
TEST(lowered_shields_charge_from_the_main_battery)
{
    const bc_ship_class_t *cls = fresh(5);
    ASSERT(cls != NULL);
    ASSERT(switch_type(cls, "shield", false));
    int entry = -1;
    for (int i = 0; i < cls->ser_list.count; i++)
        if (cls->ser_list.entries[i].format == BC_SS_FORMAT_SHIELD) entry = i;
    ASSERT(bc_ship_set_power(&g_ship, cls, entry, 0));  /* the slider does not matter */
    g_ship.shield_hp[0] = g_ship.shield_hp[1] = 0.0f;
    g_ship.main_battery = 10000.0f;
    g_ship.backup_battery = 5000.0f;
    f32 conduit = g_ship.main_conduit_remaining;

    bc_combat_shield_tick(&g_ship, cls, 1.0f, 0.5f);
    ASSERT(g_ship.shield_hp[0] == 0.0f);                /* not yet */
    bc_combat_shield_tick(&g_ship, cls, 1.0f, 0.17f);
    ASSERT(fabsf(g_ship.shield_hp[0] - cls->shield_recharge[0]) < 0.01f);
    ASSERT(fabsf(g_ship.shield_hp[1] - cls->shield_recharge[1]) < 0.01f);
    ASSERT(fabsf(g_ship.main_battery - (10000.0f - NORMAL / 3.0f)) < 0.1f);
    ASSERT(g_ship.backup_battery == 5000.0f);
    ASSERT(g_ship.main_conduit_remaining == conduit);
    ASSERT(!g_ship.subsys_enabled[entry]);

    /* 20 seconds hold 30 charges. */
    g_ship.shield_hp[0] = 0.0f;
    g_ship.shield_step_accum = 0.0f;
    for (int t = 0; t < 200; t++) bc_combat_shield_tick(&g_ship, cls, 1.0f, 0.1f);
    ASSERT(fabsf(g_ship.shield_hp[0] - 30.0f * cls->shield_recharge[0]) < 0.1f);
}

TEST(lowered_shields_use_the_backup_battery_next)
{
    const bc_ship_class_t *cls = fresh(5);
    ASSERT(cls != NULL);
    ASSERT(switch_type(cls, "shield", false));
    for (int i = 0; i < cls->ser_list.count; i++)       /* at 0 the recharge itself pays */
        if (cls->ser_list.entries[i].format == BC_SS_FORMAT_SHIELD)
            ASSERT(bc_ship_set_power(&g_ship, cls, i, 0));
    memset(g_ship.shield_hp, 0, sizeof(g_ship.shield_hp));
    g_ship.main_battery = 100.0f;
    g_ship.backup_battery = 5000.0f;
    bc_combat_shield_tick(&g_ship, cls, 1.0f, 0.7f);
    ASSERT(g_ship.main_battery == 0.0f);
    ASSERT(fabsf(g_ship.backup_battery - (5000.0f - NORMAL + 100.0f)) < 0.1f);
}

/* The host never leaves a player's ship short, so the charge is free then. */
TEST(lowered_shields_charge_with_empty_batteries)
{
    const bc_ship_class_t *cls = fresh(5);
    ASSERT(cls != NULL);
    ASSERT(switch_type(cls, "shield", false));
    memset(g_ship.shield_hp, 0, sizeof(g_ship.shield_hp));
    g_ship.main_battery = g_ship.backup_battery = 0.0f;
    bc_combat_shield_tick(&g_ship, cls, 1.0f, 0.7f);
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++)
        ASSERT(fabsf(g_ship.shield_hp[i] - cls->shield_recharge[i]) < 0.01f);
    ASSERT(g_ship.main_battery == 0.0f && g_ship.backup_battery == 0.0f);
}

TEST(shields_charge_under_a_cloak)
{
    const bc_ship_class_t *cls = fresh(7);              /* Vor'cha */
    ASSERT(cls != NULL && cls->can_cloak);
    g_ship.shield_hp[0] = 0.0f;
    f32 battery = g_ship.main_battery;
    ASSERT(bc_cloak_start(&g_ship, cls));
    bc_combat_shield_tick(&g_ship, cls, 1.0f, 0.7f);
    ASSERT(fabsf(g_ship.shield_hp[0] - cls->shield_recharge[0]) < 0.01f);
    ASSERT(g_ship.main_battery < battery);

    bc_cloak_tick(&g_ship, 1.0f, 6.0f);
    ASSERT_EQ_INT(BC_CLOAK_CLOAKED, g_ship.cloak_state);
    bc_combat_shield_tick(&g_ship, cls, 1.0f, 0.7f);
    ASSERT(fabsf(g_ship.shield_hp[0] - 2.0f * cls->shield_recharge[0]) < 0.01f);

    /* A disabled generator loses them, cloaked or not, and costs nothing. */
    battery = g_ship.main_battery;
    g_ship.subsystem_hp[system_by_type(cls, "shield")] = 1.0f;
    bc_combat_shield_tick(&g_ship, cls, 1.0f, 0.7f);
    ASSERT(g_ship.shield_hp[0] == 0.0f && g_ship.shield_hp[1] == 0.0f);
    ASSERT(g_ship.main_battery == battery);
}

TEST(raised_shields_without_power_do_not_charge)
{
    const bc_ship_class_t *cls = fresh(5);
    ASSERT(cls != NULL);
    int entry = -1;
    for (int i = 0; i < cls->ser_list.count; i++)
        if (cls->ser_list.entries[i].format == BC_SS_FORMAT_SHIELD) entry = i;
    ASSERT(bc_ship_set_power(&g_ship, cls, entry, 0));
    g_ship.shield_hp[0] = 0.0f;
    for (int t = 0; t < 20; t++) bc_combat_shield_tick(&g_ship, cls, 1.0f, 0.1f);
    ASSERT(g_ship.shield_hp[0] == 0.0f);
}

TEST_MAIN_BEGIN()
    RUN(load_registry);
    RUN(repair_teams_rest_while_their_system_is_off);
    RUN(a_hit_lists_systems_in_order_and_the_hull_last);
    RUN(the_hull_waits_for_a_free_team);
    RUN(lowered_shields_charge_from_the_main_battery);
    RUN(lowered_shields_use_the_backup_battery_next);
    RUN(lowered_shields_charge_with_empty_batteries);
    RUN(shields_charge_under_a_cloak);
    RUN(raised_shields_without_power_do_not_charge);
TEST_MAIN_END()
