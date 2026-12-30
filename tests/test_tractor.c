/* Tractor beams, held by a ship on the server's own copy of another.
 * The rules and numbers are read from the rebuilt game, the ships are stock. */

#include "test_util.h"
#include "openbc/world.h"
#include "openbc/combat.h"
#include "openbc/movement.h"
#include "openbc/game_builders.h"
#include "openbc/ship_data.h"
#include "openbc/ship_power.h"
#include "openbc/ship_state.h"
#include "openbc/tractor.h"
#include <math.h>
#include <string.h>

#define STEP (1.0f / 30.0f)

static bc_game_registry_t g_reg;
static const bc_ship_class_t *g_galaxy;
static bc_ship_state_t g_ship, g_target;
static const bc_vec3_t CENTRE = { 0.0f, 0.0f, 0.0f };

TEST(load_registry)
{
    ASSERT(bc_registry_load_dir(&g_reg, "data/vanilla-1.1"));
    g_galaxy = bc_registry_find_ship(&g_reg, 3);
    ASSERT(g_galaxy != NULL);
}

/* The slot in the ship's list of its first system of a type, or of its weapons */
static int entry_of(const char *type)
{
    for (int i = 0; i < g_galaxy->ser_list.count; i++) {
        f32 max;
        const bc_subsystem_def_t *part =
            bc_ship_part(g_galaxy, g_galaxy->ser_list.entries[i].hp_index, &max);
        if (part && strcmp(part->type, type) == 0) return i;
    }
    return -1;
}

static f32 *health_of(const char *type)
{
    return &g_ship.subsystem_hp[g_galaxy->ser_list.entries[entry_of(type)].hp_index];
}

/* Two Galaxies at rest, one at the origin facing +Y that holds the other. */
static bool hold_at(f32 x, f32 y, f32 z)
{
    bc_ship_init(&g_ship, g_galaxy, 2, bc_make_ship_id(0), 0, 0);
    bc_ship_init(&g_target, g_galaxy, 2, bc_make_ship_id(1), 1, 1);
    bc_ship_assign_subsystem_ids(&g_ship, g_galaxy);
    g_target.pos = (bc_vec3_t){ x, y, z };
    return bc_tractor_hold(&g_ship, g_galaxy, g_target.object_id, CENTRE);
}

static bool pull(f32 seconds)
{
    bool on = false;
    int steps = (int)(seconds / STEP + 0.5f);
    for (int i = 0; i < steps; i++)
        on = bc_tractor_tick(&g_ship, g_galaxy, &g_target, g_galaxy, STEP, NULL, NULL);
    return on;
}

static bool near(f32 a, f32 b, f32 tolerance) { return fabsf(a - b) <= tolerance; }

TEST(system_is_told_from_the_others)
{
    ASSERT(hold_at(0, 60, 0));
    ASSERT_EQ_INT(bc_tractor_system_id(&g_ship, g_galaxy), g_ship.object_id + 28);

    const bc_ship_class_t *bop = bc_registry_find_ship(&g_reg, 6);  /* has none */
    static bc_ship_state_t other;
    bc_ship_init(&other, bop, 5, bc_make_ship_id(2), 2, 0);
    bc_ship_assign_subsystem_ids(&other, bop);
    ASSERT_EQ_INT(bc_tractor_system_id(&other, bop), -1);
    ASSERT(!bc_tractor_hold(&other, bop, g_target.object_id, CENTRE));
}

/* A Galaxy's forward beam has 50 to spend a second on a mass of 120. Half of it goes on
 * taking back the way the last pull gave the target, as in the original. */
TEST(target_at_rest_is_drawn_in)
{
    ASSERT(hold_at(0, 60, 0));
    ASSERT(pull(1.0f));
    ASSERT(near(g_target.pos.y, 60.0f - 50.0f / 120.0f / 2.0f, 0.02f));
    ASSERT(near(g_ship.pos.y, 0.0f, 0.0f));
    /* It stops off the projector, not at the ship */
    ASSERT(pull(300.0f));
    ASSERT(g_target.pos.y > 10.0f && g_target.pos.y < 13.0f);
}

TEST(light_target_is_drawn_in_no_faster_than_three_a_second)
{
    const bc_ship_class_t *shuttle = bc_registry_find_ship(&g_reg, 15);
    ASSERT(shuttle != NULL);
    ASSERT(hold_at(0, 60, 0));
    ASSERT(bc_tractor_tick(&g_ship, g_galaxy, &g_target, shuttle, 0.1f, NULL, NULL));
    ASSERT(near(g_target.pos.y, 59.7f, 0.01f));     /* the force would do for 0.33 */
}

TEST(moving_target_is_slowed_first)
{
    ASSERT(hold_at(0, 60, 0));
    g_target.vel = (bc_vec3_t){ 4.0f, 0, 0 };
    g_target.spin = (bc_vec3_t){ 0, 0, 0.2f };
    g_target.told.speed = -4.0f;
    ASSERT(pull(1.0f));
    ASSERT(near(g_target.vel.x, 4.0f - 50.0f / 120.0f, 0.01f));
    ASSERT(near(g_target.spin.z, 0.2f * g_target.vel.x / 4.0f, 0.001f));
    ASSERT(near(g_target.speed, -g_target.vel.x, 0.001f));  /* it flies backward */
    ASSERT(near(g_target.pos.y, 60.0f, 0.0f));
}

/* The original works out a drag on the ship with the beam, but forgets it before the
 * engines look. No damage either. */
TEST(beam_costs_no_speed_and_no_health)
{
    ASSERT(hold_at(0, 60, 0));
    g_ship.speed = 5.0f;
    g_ship.vel = (bc_vec3_t){ 0, 5.0f, 0 };
    static bc_ship_state_t whole;
    whole = g_target;
    ASSERT(pull(2.0f));
    ASSERT(near(g_ship.speed, 5.0f, 0.0f) && near(g_ship.vel.y, 5.0f, 0.0f));
    ASSERT(memcmp(whole.subsystem_hp, g_target.subsystem_hp, sizeof(whole.subsystem_hp)) == 0);
    ASSERT(memcmp(whole.shield_hp, g_target.shield_hp, sizeof(whole.shield_hp)) == 0);
}

TEST(damage_weakens_the_beam)
{
    ASSERT(hold_at(0, 60, 0));
    g_target.vel.x = 4.0f;
    int slot = g_galaxy->ser_list.entries[entry_of("impulse_engine")].child_hp_index[0];
    g_ship.subsystem_hp[slot] = 0.0f;                       /* one engine of three */
    *health_of("tractor_beam") *= 0.9f;
    ASSERT(pull(1.0f));
    ASSERT(near(4.0f - g_target.vel.x, 50.0f / 120.0f * 0.9f * 2.0f / 3.0f, 0.01f));
}

TEST(range_and_arcs_end_a_beam_but_not_the_hold)
{
    ASSERT(hold_at(0, 60, 0) && pull(STEP));
    g_target.pos.y = 125.0f;                                /* 118 from the projector */
    ASSERT(!pull(STEP));
    ASSERT_EQ_INT(g_ship.tractor_target_id, g_target.object_id);
    g_target.pos.y = 100.0f;
    ASSERT(pull(STEP));

    int ahead = g_ship.tractor_beam;
    g_target.pos = (bc_vec3_t){ 100.0f, 0, 0 };             /* abeam: no arc */
    ASSERT(!pull(STEP));
    g_target.pos = (bc_vec3_t){ 0, -60.0f, 0 };             /* astern: another beam */
    ASSERT(pull(STEP));
    ASSERT(g_ship.tractor_beam != ahead);
}

TEST(main_battery_starts_and_ends_a_beam)
{
    f32 full = g_galaxy->main_battery_limit;
    ASSERT(hold_at(0, 60, 0));
    g_ship.main_battery = full * 0.04f;                     /* the backup is full */
    ASSERT(!pull(STEP));
    g_ship.main_battery = full * 0.06f;
    ASSERT(pull(STEP));
    g_ship.main_battery = full * 0.011f;
    ASSERT(pull(STEP));
    g_ship.main_battery = full * 0.009f;
    ASSERT(!pull(STEP));
    g_ship.main_battery = full * 0.04f;
    ASSERT(!pull(STEP));
}

TEST(beam_takes_power_only_while_it_is_on)
{
    ASSERT(hold_at(0, 60, 0) && pull(STEP));
    bc_ship_power_tick(&g_ship, g_galaxy, 0.5f);            /* before the reactor adds */
    f32 on = g_galaxy->main_battery_limit - g_ship.main_battery;

    ASSERT(hold_at(0, 200, 0) && !pull(STEP));              /* held, but out of range */
    bc_ship_power_tick(&g_ship, g_galaxy, 0.5f);
    f32 off = g_galaxy->main_battery_limit - g_ship.main_battery;
    ASSERT(near(on - off, 300.0f, 0.5f));                   /* 600 a second */
}

TEST(cloaks_and_blind_sensors_end_a_beam)
{
    ASSERT(hold_at(0, 60, 0) && pull(STEP));
    g_ship.cloak_state = BC_CLOAK_CLOAKED;
    ASSERT(!pull(STEP));
    g_ship.cloak_state = BC_CLOAK_CLOAKING;
    ASSERT(pull(STEP));

    f32 *sensors = health_of("sensor"), whole = *sensors;
    *sensors = whole * 0.49f;
    ASSERT(!pull(STEP));
    *sensors = whole;
    ASSERT(pull(STEP));
    g_ship.power_pct[entry_of("sensor")] = 0;
    ASSERT(!pull(STEP));
}

/* The Nebula's aft projector reaches 700, past the 500 of a charge of one. */
TEST(a_full_charge_of_five_lets_a_beam_reach_the_projectors_distance)
{
    const bc_ship_class_t *nebula = bc_registry_find_ship(&g_reg, 4);
    ASSERT(nebula);
    static bc_ship_state_t me, it;
    bc_ship_init(&me, nebula, 3, bc_make_ship_id(0), 0, 0);
    bc_ship_init(&it, nebula, 3, bc_make_ship_id(1), 1, 1);
    bc_ship_assign_subsystem_ids(&me, nebula);
    static const f32 astern[2] = { 690.0f, 720.0f };
    for (int i = 0; i < 2; i++) {
        it.pos = (bc_vec3_t){ 0.0f, -astern[i], 0.0f };
        ASSERT(bc_tractor_hold(&me, nebula, it.object_id, CENTRE));
        bool on = bc_tractor_tick(&me, nebula, &it, nebula, STEP, NULL, NULL);
        ASSERT(on == (i == 0));
        bc_tractor_release(&me);
    }
}

TEST(ships_have_their_base_sensor_range)
{
    ASSERT(bc_registry_find_ship(&g_reg, 1)->sensor_range == 2000.0f);    /* Akira */
    ASSERT(g_galaxy->sensor_range == 2000.0f);
}

/* The boundaries, with a range of 1000. */
TEST(sensors_see_a_target_by_range_power_condition_nebula_and_cloak)
{
    static bc_ship_class_t cls;
    static bc_ship_state_t me, it;
    cls = *g_galaxy;
    cls.sensor_range = 1000.0f;
    bc_ship_init(&me, &cls, 0, 1, 0, 0);
    bc_ship_init(&it, &cls, 0, 2, 0, 0);
    int sensors = -1;
    for (int i = 0; i < cls.ser_list.count; i++) {
        int slot = cls.ser_list.entries[i].hp_index;
        if (slot >= 0 && slot < cls.subsystem_count &&
            strcmp(cls.subsystems[slot].type, "sensor") == 0) sensors = i;
    }
    ASSERT(sensors >= 0);
    int slot = cls.ser_list.entries[sensors].hp_index;
#define SEEN_AT(at, nebula) \
    (it.pos.x = (at), bc_ship_sees_target(&me, &cls, &it, nebula, (at)))

    ASSERT(SEEN_AT(1000.0f, false));
    ASSERT(!SEEN_AT(1001.0f, false));
    me.power_pct[sensors] = 25;                 /* a quarter of the range */
    ASSERT(SEEN_AT(250.0f, false));
    ASSERT(!SEEN_AT(251.0f, false));
    me.power_pct[sensors] = 100;
    me.subsystem_hp[slot] *= 0.8f;              /* and by its condition */
    ASSERT(SEEN_AT(799.0f, false));
    ASSERT(!SEEN_AT(801.0f, false));
    me.subsystem_hp[slot] = cls.subsystems[slot].max_condition;

    me.power_pct[sensors] = 120;                /* not yet overpowered */
    ASSERT(!SEEN_AT(1201.0f, false));
    me.power_pct[sensors] = 121;
    ASSERT(SEEN_AT(100000.0f, false));
    ASSERT(!SEEN_AT(100000.0f, true));
    ASSERT(SEEN_AT(1210.0f, true));             /* there the power counts as anywhere */
    ASSERT(!SEEN_AT(1220.0f, true));
    /* The distance the sensors measure decides, not where the target is. */
    it.pos.x = 5000.0f;
    ASSERT(bc_ship_sees_target(&me, &cls, &it, true, -10.0f));
    it.pos.x = 10.0f;
    ASSERT(!bc_ship_sees_target(&me, &cls, &it, true, 5000.0f));

    me.power_pct[sensors] = 100;
    it.cloak_state = BC_CLOAK_CLOAKING;
    ASSERT(SEEN_AT(10.0f, false));
    it.cloak_state = BC_CLOAK_CLOAKED;
    ASSERT(!SEEN_AT(10.0f, false));
    it.cloak_state = BC_CLOAK_DECLOAKED;

    me.subsys_enabled[sensors] = false;
    ASSERT(!SEEN_AT(10.0f, false));
    me.subsys_enabled[sensors] = true;

    cls.sensor_range = 0.0f;                    /* not known: nothing is refused */
    ASSERT(SEEN_AT(100000.0f, false));
#undef SEEN_AT
}

TEST(broken_system_does_not_work)
{
    ASSERT(hold_at(0, 60, 0));
    ASSERT(bc_tractor_works(&g_ship, g_galaxy));
    f32 *group = health_of("tractor_beam"), whole = *group;
    *group = whole * 0.74f;
    ASSERT(!bc_tractor_works(&g_ship, g_galaxy));
    *group = whole;
    g_ship.subsys_enabled[entry_of("tractor_beam")] = false;
    ASSERT(!bc_tractor_works(&g_ship, g_galaxy));
    ASSERT(!bc_tractor_hold(&g_ship, g_galaxy, 7, CENTRE));
    g_ship.subsys_enabled[entry_of("tractor_beam")] = true;

    /* A lost projector makes way for the next; the last one ends the system. */
    ASSERT(pull(STEP));
    const bc_ss_entry_t *e = &g_galaxy->ser_list.entries[entry_of("tractor_beam")];
    int first = g_ship.tractor_beam;
    g_ship.subsystem_hp[e->child_hp_index[first]] = 0.0f;
    ASSERT(pull(STEP));
    ASSERT(g_ship.tractor_beam != first);
    for (int i = 0; i < e->child_count; i++)
        g_ship.subsystem_hp[e->child_hp_index[i]] = 0.0f;
    ASSERT(!bc_tractor_works(&g_ship, g_galaxy));
}

static bool in_the_way(bc_vec3_t from, bc_vec3_t to, void *user_data)
{
    (void)from; (void)to;
    return *(bool *)user_data;
}

TEST(ship_in_between_breaks_the_beam)
{
    bool blocked = true;
    ASSERT(hold_at(0, 60, 0));
    ASSERT(!bc_tractor_tick(&g_ship, g_galaxy, &g_target, g_galaxy, STEP,
                            in_the_way, &blocked));
    ASSERT(near(g_target.pos.y, 60.0f, 0.0f));
    blocked = false;
    ASSERT(bc_tractor_tick(&g_ship, g_galaxy, &g_target, g_galaxy, STEP,
                           in_the_way, &blocked));
}

/* The distance sensors measure on map 5, held against what was flown on the original
 * (a ship in the nebula lost at 1167 of 2400; one outside still seen from within at
 * 2887) and against its own arithmetic. */
TEST(nebulae_bend_the_distance_as_the_original_does)
{
    static bc_world_t world;
    bool damaged;
    ASSERT(bc_world_load(&world, "data/vanilla-1.1", 5, &damaged));
    static const struct { f32 sensors; bc_vec3_t from, to; f32 seen; } WAYS[] = {
        { 0.5f, { 200, 1000, 0 }, { 200, 0, 0 }, 2006.6f },
        { 0.5f, { 200, 0, 0 }, { 200, 1000, 0 }, 220.7f },
        { 0.5f, { 200, -500, 0 }, { 200, 500, 0 }, 755.0f },
        { 0.5f, { 1200, 0, 0 }, { 200, 0, 0 }, 1295.0f },
        { 2.0f, { 200, 1000, 0 }, { 200, 0, 0 }, -1013.3f },
        { 2.0f, { 200, 0, 0 }, { 200, 1000, 0 }, 2558.5f },
        { 2.0f, { 200, -500, 0 }, { 200, 500, 0 }, 1490.0f },
        { 1.0f, { 200, 1000, 0 }, { 200, 0, 0 }, 1000.0f },
    };
    int right = 0, all = (int)(sizeof(WAYS) / sizeof(WAYS[0]));
    for (int i = 0; i < all; i++) {
        for (int k = 0; k < world.nebula_count; k++)
            world.nebulae[k].sensors = WAYS[i].sensors;
        f32 seen = bc_world_seen_distance(&world, 0, WAYS[i].from, WAYS[i].to);
        if (near(seen, WAYS[i].seen, 0.2f)) right++;
        else printf("way %d: %.1f, not %.1f\n", i, seen, WAYS[i].seen);
    }
    ASSERT_EQ_INT(all, right);
    /* Nowhere near one, the distance is what it is. */
    bc_vec3_t far = { 9000, 0, 0 }, further = { 9000, 700, 0 };
    ASSERT(near(bc_world_seen_distance(&world, 0, far, further), 700.0f, 0.01f));
}

TEST_MAIN_BEGIN()
    RUN(load_registry);
    RUN(system_is_told_from_the_others);
    RUN(target_at_rest_is_drawn_in);
    RUN(light_target_is_drawn_in_no_faster_than_three_a_second);
    RUN(moving_target_is_slowed_first);
    RUN(beam_costs_no_speed_and_no_health);
    RUN(damage_weakens_the_beam);
    RUN(range_and_arcs_end_a_beam_but_not_the_hold);
    RUN(main_battery_starts_and_ends_a_beam);
    RUN(beam_takes_power_only_while_it_is_on);
    RUN(cloaks_and_blind_sensors_end_a_beam);
    RUN(a_full_charge_of_five_lets_a_beam_reach_the_projectors_distance);
    RUN(ships_have_their_base_sensor_range);
    RUN(sensors_see_a_target_by_range_power_condition_nebula_and_cloak);
    RUN(nebulae_bend_the_distance_as_the_original_does);
    RUN(broken_system_does_not_work);
    RUN(ship_in_between_breaks_the_beam);
TEST_MAIN_END()
