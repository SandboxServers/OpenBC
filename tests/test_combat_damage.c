/*
 * test_combat_damage.c — Regression tests for issue #87
 *
 * and what weapons do once they are through the shields.
 *
 *   A. The hull and every subsystem hit each take the full damage; neither
 *      shields the other. #87 had subsystems absorb first and the hull take the
 *      rest, but the captured stock collisions (test_collision_damage.c) hurt
 *      both in full. The ship is lost with its first critical system.
 *
 *   B. Full per-contact damage to each hit subsystem (no 0.5x multiplier),
 *      and no 25% propagation to parent containers.
 *
 *   C. search_radius parameter scales each subsystem's own radius
 *      for the hit test (was incorrectly used as shield HP multiplier).
 *
 * Test ship: Galaxy-class (species_id=3, loaded from registry).
 * Subsystems referenced:
 *   Forward Torpedo 1..4  torpedo_tube  pos=[0,-0.25,-0.25]  r=0.20  HP=2400
 *   Sensor Array          sensor        pos=[0,-0.45,-0.50]  r=0.28  HP=8000
 *   Shield Generator      shield        pos=[0,-0.40, 0.20]  r=0.50  HP=12000
 *   Hull                  hull          pos=[0,-1.50,-0.50]  r=1.00  HP=15000
 *
 * All tests use a default-oriented ship (fwd={0,1,0}, up={0,0,1}),
 * so local_impact == impact_dir inside bc_combat_apply_damage.
 */

#include "test_util.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/combat.h"
#include "openbc/hull.h"
#include "openbc/movement.h"
#include "openbc/game_builders.h"
#include <string.h>
#include <math.h>
#include <stdio.h>

#define REGISTRY_DIR "data/vanilla-1.1"

static bc_game_registry_t g_reg;

TEST(load_registry)
{
    ASSERT(bc_registry_load_dir(&g_reg, REGISTRY_DIR));
}

static int part_named(const bc_ship_class_t *cls, const char *name)
{
    for (int i = 0; i < cls->subsystem_count; i++)
        if (strcmp(cls->subsystems[i].name, name) == 0) return i;
    return -1;
}

static void bare_galaxy(bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    bc_ship_init(ship, cls, 2, bc_make_ship_id(0), 0, 0);
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) ship->shield_hp[i] = 0.0f;
}

TEST(hull_and_subsystem_each_take_the_whole_hit)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3); /* Galaxy */
    ASSERT(cls != NULL);
    int sensor = part_named(cls, "Sensor Array");
    ASSERT(sensor >= 0);

    bc_ship_state_t ship;
    bare_galaxy(&ship, cls);
    f32 before = ship.subsystem_hp[sensor];
    bc_combat_apply_damage(&ship, cls, 3000.0f, 0.1f,
                           cls->subsystems[sensor].position, false, 1.0f);
    ASSERT(fabsf(before - ship.subsystem_hp[sensor] - 3000.0f) < 0.01f);
    ASSERT(fabsf(cls->hull_hp - ship.hull_hp - 3000.0f) < 0.01f);
}

/* A Galaxy's hull is centred on its stern half, so a shot from ahead still aims
 * behind the ship's centre. The shields it meets are the forward ones. */
TEST(weapon_meets_the_shields_that_face_the_shooter)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    int core = part_named(cls, "Warp Core");
    ASSERT(core >= 0);
    bc_vec3_t ahead = { 0.0f, 50.0f, 0.0f };
    bc_vec3_t aim = cls->subsystems[core].position;
    ASSERT(aim.y < 0.0f);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    f32 full = cls->shield_hp[0];
    f32 rear = ship.shield_hp[1];
    f32 core_before = ship.subsystem_hp[core];

    /* A strong shield stops all of it. */
    bc_combat_apply_weapon(&ship, cls, 900.0f, 0.15f, ahead, aim);
    ASSERT(fabsf(ship.shield_hp[0] - (full - 900.0f)) < 0.01f);
    ASSERT(ship.subsystem_hp[core] == core_before);
    ASSERT(ship.hull_hp == cls->hull_hp);

    /* One that breaks passes on what it cannot stop. */
    bc_combat_apply_weapon(&ship, cls, full + 100.0f, 0.15f, ahead, aim);
    ASSERT(ship.shield_hp[0] == 0.0f);
    ASSERT(ship.shield_hp[1] == rear);
    ASSERT(fabsf(core_before - ship.subsystem_hp[core] - 1000.0f) < 0.01f);
    ASSERT(fabsf(cls->hull_hp - ship.hull_hp - 1000.0f) < 0.01f);
}

/* Between a tenth and six tenths a shield lets part of a hit through. */
TEST(weak_shields_let_part_of_a_hit_through)
{
    static const struct { f32 level, through; } cases[] = {
        { 0.05f, 1.0f }, { 0.1001f, 0.6f }, { 0.35f, 0.3f }, { 0.5f, 0.12f },
        { 0.6f, 0.0f }, { 1.0f, 0.0f },
    };
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    bc_vec3_t ahead = { 0.0f, 50.0f, 0.0f }, aim = { 0.0f, 0.0f, 0.0f };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
        f32 level = ship.shield_hp[0] = cls->shield_hp[0] * cases[i].level;
        bc_combat_apply_weapon(&ship, cls, 200.0f, 0.01f, ahead, aim);
        f32 through = cls->hull_hp - ship.hull_hp;
        ASSERT(fabsf(through - 200.0f * cases[i].through) < 0.5f);
        f32 stopped = cases[i].through < 1.0f ? 200.0f - through : 0.0f;
        ASSERT(fabsf(level - ship.shield_hp[0] - stopped) < 0.5f);
    }
}

TEST(no_shields_without_a_working_generator)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    int gen = part_named(cls, "Shield Generator");
    ASSERT(gen >= 0);
    bc_vec3_t ahead = { 0.0f, 50.0f, 0.0f }, aim = { 0.0f, 0.0f, 0.0f };
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    ship.subsystem_hp[gen] = cls->subsystems[gen].max_condition *
                             (cls->subsystems[gen].disabled_pct - 0.01f);
    bc_combat_apply_weapon(&ship, cls, 200.0f, 0.01f, ahead, aim);
    ASSERT(fabsf(cls->hull_hp - ship.hull_hp - 200.0f) < 0.01f);
    bc_combat_shield_tick(&ship, cls, 1.0f, 0.1f);
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) ASSERT(ship.shield_hp[i] == 0.0f);
}

TEST(weapon_that_breaks_a_critical_system_destroys_the_ship)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    int core = part_named(cls, "Warp Core");
    int sensor = part_named(cls, "Sensor Array");
    ASSERT(core >= 0 && sensor >= 0);
    ASSERT(cls->subsystems[core].is_critical && !cls->subsystems[sensor].is_critical);
    bc_vec3_t ahead = { 0.0f, 50.0f, 0.0f };

    bc_ship_state_t ship;
    bare_galaxy(&ship, cls);
    ship.subsystem_hp[sensor] = 100.0f;
    bc_combat_apply_weapon(&ship, cls, 200.0f, 0.01f, ahead,
                           cls->subsystems[sensor].position);
    ASSERT(ship.subsystem_hp[sensor] == 0.0f);
    ASSERT(ship.alive);

    bare_galaxy(&ship, cls);
    ship.subsystem_hp[core] = 100.0f;
    bc_combat_apply_weapon(&ship, cls, 200.0f, 0.01f, ahead,
                           cls->subsystems[core].position);
    ASSERT(ship.subsystem_hp[core] == 0.0f);
    ASSERT(ship.hull_hp > 0.0f);
    ASSERT(!ship.alive);
}

/* Our data gives the bridge the type "hull". It is still a system of its own. */
TEST(bridge_can_be_hit)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    int bridge = part_named(cls, "Bridge");
    ASSERT(bridge >= 0);
    bc_ship_state_t ship;
    bare_galaxy(&ship, cls);
    f32 before = ship.subsystem_hp[bridge];
    bc_vec3_t ahead = { 0.0f, 50.0f, 0.0f };
    bc_combat_apply_weapon(&ship, cls, 700.0f, 0.15f, ahead,
                           cls->subsystems[bridge].position);
    ASSERT(fabsf(before - ship.subsystem_hp[bridge] - 700.0f) < 0.01f);
}

/* The size a client scales an aim point by, read from the running game. */
TEST(ships_have_the_size_clients_use)
{
    ASSERT(fabsf(bc_registry_find_ship(&g_reg, 1)->radius - 2.7568f) < 0.001f);
    ASSERT(fabsf(bc_registry_find_ship(&g_reg, 3)->radius - 4.3665f) < 0.001f);
    ASSERT(fabsf(bc_registry_find_ship(&g_reg, 5)->radius - 3.9295f) < 0.001f);
    for (int i = 0; i < g_reg.ship_count; i++)
        ASSERT(g_reg.ships[i].radius > 0.0f);
}

/*
 * Issue #87-B: No 25% propagation to parent container.
 *
 * Torpedo tubes have a parent container ("Torpedoes" system HP slot).
 * The old code propagated 25% of sub_dmg to the parent's HP slot.
 * The new code only modifies the directly hit subsystem's HP.
 */
TEST(no_parent_propagation)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    /* Find first torpedo tube that has a parent container */
    int child_ss = -1;
    int parent_slot = -1;
    for (int i = 0; i < cls->subsystem_count; i++) {
        int p = cls->subsystems[i].parent_idx;
        if (strcmp(cls->subsystems[i].type, "torpedo_tube") == 0 &&
            cls->subsystems[i].radius > 0.0f && p >= 0) {
            child_ss = i;
            parent_slot = p;
            break;
        }
    }
    if (child_ss < 0) return; /* Skip — ship has no parent-child torpedo pair */

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) ship.shield_hp[i] = 0.0f;

    f32 parent_hp_before = ship.subsystem_hp[parent_slot]; /* "Torpedoes" HP */

    /* damage_radius=0.1 at the torpedo position triggers subsystem search and
     * hits the torpedo tube (and nearby subsystems — see file header).
     * The torpedo parent slot is a container with no spatial position/radius,
     * so it is not in the hit list itself. */
    bc_vec3_t impact = cls->subsystems[child_ss].position;
    bc_combat_apply_damage(&ship, cls, 3000.0f, 0.1f, impact, false, 1.0f);

    /* Parent HP slot must be unchanged — no 25% propagation.
     * Old code: parent_hp -= overflow*0.5*0.25 = 375 (observable change).
     * New code: parent_hp untouched. */
    ASSERT(fabsf(ship.subsystem_hp[parent_slot] - parent_hp_before) < 0.01f);
}

/*
 * Issue #87-C: search_radius scales each subsystem's own radius.
 *
 * Impact placed at (ss_pos.y + ss_r * 1.2) on the Y axis — just outside the
 * 1.0x radius boundary but inside the 1.5x boundary.
 *
 * search_radius=1.0: effective ss radius = ss_r → impact outside → torpedo tube NOT hit → HP unchanged.
 * search_radius=1.5: effective ss radius = 1.5*ss_r → impact inside → torpedo tube HIT → HP decreases.
 *
 * The torpedo tube HP is checked directly (not hull_delta) to avoid interference
 * from other large-radius subsystems (e.g. Shield Generator r=0.50) that may
 * overlap the impact point independently of search_radius.
 *
 * A tiny positive damage_radius (0.001) is used to trigger the subsystem search
 * path (effective_radius > 0) without meaningfully expanding the hit zone.
 */
TEST(search_radius_expands_hit_set)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    /* Use first torpedo tube: pos=[0,-0.25,-0.25], radius=0.2 */
    int torp_ss = -1;
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, "torpedo_tube") == 0 &&
            cls->subsystems[i].radius > 0.0f) {
            torp_ss = i;
            break;
        }
    }
    ASSERT(torp_ss >= 0);

    f32 ss_r = cls->subsystems[torp_ss].radius;  /* 0.2 */
    bc_vec3_t ss_pos = cls->subsystems[torp_ss].position; /* [0,-0.25,-0.25] */

    /* Impact at 1.2*ss_r beyond the subsystem center on Y (= -0.25 + 0.24 = -0.01).
     * With sr=1.0: ss_r_test=0.2, impact_y=-0.01 > ss_pos.y+0.2=-0.05 → NOT hit.
     * With sr=1.5: ss_r_test=0.3, impact_y=-0.01 <= ss_pos.y+0.3=0.05  → HIT. */
    bc_vec3_t impact = { ss_pos.x, ss_pos.y + ss_r * 1.2f, ss_pos.z };
    f32 damage = 1000.0f;
    f32 damage_radius = 0.001f; /* tiny positive value to enter subsystem search */

    /* --- search_radius=1.0: impact outside torpedo tube effective radius → tube not hit --- */
    {
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
        for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) ship.shield_hp[i] = 0.0f;
        f32 torp_hp_before = ship.subsystem_hp[torp_ss];

        bc_combat_apply_damage(&ship, cls, damage, damage_radius, impact, false, 1.0f);

        /* Torpedo tube is outside 1.0x effective radius → HP must be unchanged.
         * Other systems nearer the impact may be hurt; only this one is checked. */
        ASSERT(fabsf(ship.subsystem_hp[torp_ss] - torp_hp_before) < 0.01f);
    }

    /* --- search_radius=1.5: impact inside expanded radius → torpedo tube is hit --- */
    {
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
        for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) ship.shield_hp[i] = 0.0f;
        f32 torp_hp_before = ship.subsystem_hp[torp_ss];

        bc_combat_apply_damage(&ship, cls, damage, damage_radius, impact, false, 1.5f);

        /* Torpedo tube is inside 1.5x effective radius → HP must have decreased. */
        ASSERT(ship.subsystem_hp[torp_ss] < torp_hp_before - 0.01f);
    }
}

/* Every ship players fly has a hull shape, and a line through it meets it. */
TEST(hulls_can_be_traced)
{
    int known = 0;
    for (int i = 0; i < g_reg.ship_count; i++) {
        const bc_ship_class_t *cls = &g_reg.ships[i];
        if (!cls->hull.known) continue;
        known++;
        const bc_hull_shape_t *h = &cls->hull;
        bc_vec3_t mid = bc_vec3_scale(bc_vec3_add(h->low, h->high), 0.5f), at;
        /* Lines from well outside the ship: the starbase is some 300 units tall. They go
         * a little ahead of the ship's origin and off the line between two cells: the
         * Akira has openings in its middle, on the original too. */
        mid = (bc_vec3_t){ 0.02f * (h->high.x - h->low.x), 0.1f * (h->high.y - h->low.y),
                           0.0f };
        bc_vec3_t above = { mid.x, mid.y, h->high.z + 50.0f };
        bc_vec3_t below = { mid.x, mid.y, h->low.z - 50.0f };
        f32 wide = h->high.y - h->low.y + 50.0f;
        /* A station has openings too, CardStarbase one right there: go on sideways. */
        for (int k = 1; cls->server_only && k <= 10 && !bc_hull_trace(cls, above, below, &at); k++)
            mid.x = above.x = below.x = 0.02f * (f32)k * (h->high.x - h->low.x);
        ASSERT(bc_hull_trace(cls, above, below, &at));
        ASSERT(at.z >= h->low.z && at.z <= h->high.z);
        f32 top = at.z;
        ASSERT(bc_hull_trace(cls, below, above, &at));
        ASSERT(at.z <= top + 0.001f);
        /* Past the ship, and short of it */
        ASSERT(!bc_hull_trace(cls, (bc_vec3_t){ h->high.x + 0.1f, wide, 0.0f },
                              (bc_vec3_t){ h->high.x + 0.1f, -wide, 0.0f }, &at));
        ASSERT(!bc_hull_trace(cls, above, (bc_vec3_t){ mid.x, mid.y, h->high.z + 40.0f },
                              &at));
        ASSERT(!bc_hull_trace(cls, above, above, &at));
    }
    ASSERT_EQ_INT(known, 25);    /* the flyable ships, the starbase and nine stations */
}

/* Every pulse weapon fires something we know. */
TEST(pulse_weapons_have_a_projectile)
{
    int found = 0;
    for (int i = 0; i < g_reg.ship_count; i++)
        for (int s = 0; s < g_reg.ships[i].subsystem_count; s++) {
            const bc_subsystem_def_t *ss = &g_reg.ships[i].subsystems[s];
            if (strcmp(ss->type, "pulse_weapon") != 0) continue;
            const bc_projectile_def_t *p = bc_registry_find_projectile(&g_reg, ss->projectile);
            ASSERT(p != NULL && p->damage > 0.0f && p->launch_speed > 0.0f);
            found++;
        }
    ASSERT_EQ_INT(found, 31);     /* 20 of them on the three Cardassian stations */
    ASSERT(bc_registry_find_projectile(&g_reg, "") == NULL);
}

/* Ships are flat and so is the bubble: a shot from ahead that comes in a little low
 * meets the bottom shield. The original does this throughout a recorded battle. */
TEST(low_shots_from_ahead_meet_the_bottom_shield)
{
    const bc_ship_class_t *akira = bc_registry_find_ship(&g_reg, 1);
    ASSERT(akira != NULL);
    bc_vec3_t centre = { 0.0f, 0.0f, 0.0f };
    bc_vec3_t level = { 0.0f, 50.0f, 0.0f }, low = { 0.0f, 50.0f, -15.0f };
    bc_vec3_t high = { 0.0f, 50.0f, 15.0f }, astern = { 0.0f, -50.0f, 0.0f };
    ASSERT_EQ_INT(bc_shield_trace(akira, level, centre, NULL), BC_SHIELD_FRONT);
    ASSERT_EQ_INT(bc_shield_trace(akira, low, centre, NULL), BC_SHIELD_BOTTOM);
    ASSERT_EQ_INT(bc_shield_trace(akira, high, centre, NULL), BC_SHIELD_TOP);
    ASSERT_EQ_INT(bc_shield_trace(akira, astern, centre, NULL), BC_SHIELD_REAR);
    /* From within, going out */
    ASSERT_EQ_INT(bc_shield_trace(akira, centre, level, NULL), BC_SHIELD_FRONT);
    ASSERT_EQ_INT(bc_shield_trace(akira, level, (bc_vec3_t){ 0.0f, 20.0f, 0.0f }, NULL), -1);
}

/* Through a shield that is gone, a shot hurts what is near the hull it meets, not what
 * it was aimed at deep inside. */
TEST(shots_stop_at_the_hull)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    int sensors = part_named(cls, "Sensor Array");
    ASSERT(sensors >= 0);
    bc_ship_state_t ship;
    bc_hits_t hits;
    bare_galaxy(&ship, cls);
    bc_vec3_t aim = cls->subsystems[sensors].position;
    bc_shot_t shot = { { aim.x, aim.y, 60.0f }, { aim.x, aim.y, aim.z - 10.0f },
                       100.0f, 0.15f, false, false };
    ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));    /* from above */
    ASSERT(ship.hull_hp == cls->hull_hp - 100.0f);
    ASSERT(ship.subsystem_hp[sensors] == cls->subsystems[sensors].max_condition);

    /* Straight up from below, the sensors are right behind the hull. */
    shot.from = (bc_vec3_t){ aim.x, aim.y, -60.0f };
    shot.to = (bc_vec3_t){ aim.x, aim.y, 10.0f };
    f32 hull = ship.hull_hp;
    ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
    ASSERT(ship.subsystem_hp[sensors] < cls->subsystems[sensors].max_condition);
    ASSERT(ship.hull_hp == hull - 100.0f);    /* a system does not spare the hull */

    shot.from = (bc_vec3_t){ 0.0f, 60.0f, 9.0f };
    shot.to = (bc_vec3_t){ 0.0f, -60.0f, 9.0f };
    ASSERT(!bc_combat_apply_shot(&ship, cls, &shot, &hits));
}

/* The original's points: all of a hit at the shield, and what came through again. */
TEST(hits_count_with_their_full_strength)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    int sensors = part_named(cls, "Sensor Array");
    ASSERT(sensors >= 0);
    bc_ship_state_t ship;
    bc_hits_t hits;
    bare_galaxy(&ship, cls);
    bc_vec3_t aim = cls->subsystems[sensors].position;
    bc_shot_t shot = { { aim.x, aim.y, -60.0f }, { aim.x, aim.y, 10.0f },
                       100.0f, 0.15f, false, false };

    /* No shields, hull and system hurt: the points count the hit once. */
    ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
    ASSERT(ship.hull_hp == cls->hull_hp - 100.0f);
    ASSERT(hits.shields == 0.0f && hits.hull == 100.0f);

    /* A shield at half strength lets 12 % through. */
    int below = BC_SHIELD_BOTTOM;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    ship.shield_hp[below] = cls->shield_hp[below] * 0.5f;
    ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
    ASSERT(hits.shields == 100.0f);
    ASSERT(fabsf(hits.hull - 12.0f) < 0.01f);

    /* More than the ship had left: all of it, and the 90 it had no health for again */
    bare_galaxy(&ship, cls);
    bc_ship_set_hull_hp(&ship, cls, 10.0f);
    ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
    ASSERT(!ship.alive && hits.hull == 190.0f);
}

/* A cell says only that the hull is somewhere in it: the middle is the best guess. */
TEST(hull_hits_are_in_the_middle_of_a_cell)
{
    static bc_ship_class_t cls;
    memset(&cls, 0, sizeof(cls));
    cls.hull.known = true;
    cls.hull.low = (bc_vec3_t){ -1.0f, -4.0f, -1.0f };
    cls.hull.high = (bc_vec3_t){ 1.0f, 4.0f, 1.0f };
    cls.hull.cells[0] = cls.hull.cells[2] = 1;
    cls.hull.cells[1] = 8;
    cls.hull.filled[0] = 1 << 2;                      /* y from -2 to -1 */
    bc_vec3_t at;
    ASSERT(bc_hull_trace(&cls, (bc_vec3_t){ 0, -20, 0 }, (bc_vec3_t){ 0, 20, 0 }, &at));
    ASSERT(fabsf(at.y + 1.5f) < 0.001f);
    ASSERT(bc_hull_trace(&cls, (bc_vec3_t){ 0, 20, 0 }, (bc_vec3_t){ 0, -20, 0 }, &at));
    ASSERT(fabsf(at.y + 1.5f) < 0.001f);
    /* A line that ends just inside the cell */
    ASSERT(bc_hull_trace(&cls, (bc_vec3_t){ 0, -20, 0 }, (bc_vec3_t){ 0, -1.9f, 0 }, &at));
    ASSERT(fabsf(at.y + 1.5f) < 0.001f);
}

/* The underside of a Galaxy's neck is steep, and one column of cells spans 0.08 of its
 * height. A torpedo from straight below stops where the original's does: 0.002 behind the
 * middle it met the hull at z -0.071 (scene repairhits), where ours said -0.116, near
 * enough to the torpedo tubes for its second strike to hurt them. */
TEST(a_steep_hull_is_met_where_the_original_meets_it)
{
    const bc_ship_class_t *galaxy = NULL;
    for (int i = 0; i < g_reg.ship_count; i++)
        if (strcmp(g_reg.ships[i].name, "Galaxy") == 0) galaxy = &g_reg.ships[i];
    ASSERT(galaxy != NULL);
    bc_vec3_t at;
    ASSERT(bc_hull_trace(galaxy, (bc_vec3_t){ 0.001f, -0.003f, -5.0f },
                         (bc_vec3_t){ 0.001f, -0.003f, 5.0f }, &at));
    ASSERT(fabsf(at.z + 0.072f) < 0.006f);
    /* A torpedo is traced a step at a time: a step that ends short of the hull has not met
     * it, and the next one does, at the same place. */
    ASSERT(!bc_hull_trace(galaxy, (bc_vec3_t){ 0.001f, -0.003f, -1.0f },
                          (bc_vec3_t){ 0.001f, -0.003f, -0.09f }, &at));
    ASSERT(bc_hull_trace(galaxy, (bc_vec3_t){ 0.001f, -0.003f, -0.09f },
                         (bc_vec3_t){ 0.001f, -0.003f, 0.8f }, &at));
    ASSERT(fabsf(at.z + 0.072f) < 0.006f);
    /* Whole and in steps of any length, the same point */
    bc_vec3_t whole;
    ASSERT(bc_hull_trace(galaxy, (bc_vec3_t){ 0.4f, -0.2f, -3.0f },
                         (bc_vec3_t){ -0.3f, 0.3f, 3.0f }, &whole));
    for (int n = 5; n < 120; n += 7) {
        bool met = false;
        for (int i = 0; i < n && !met; i++) {
            const f32 a = (f32)i / (f32)n, b = (f32)(i + 1) / (f32)n;
            met = bc_hull_trace(galaxy,
                      (bc_vec3_t){ 0.4f - 0.7f * a, -0.2f + 0.5f * a, -3.0f + 6.0f * a },
                      (bc_vec3_t){ 0.4f - 0.7f * b, -0.2f + 0.5f * b, -3.0f + 6.0f * b }, &at);
        }
        ASSERT(met);
        ASSERT(bc_vec3_dist(at, whole) < 0.002f);
    }
}

/* A grid can be very fine along a line. A trace through it stops after a fixed number of
 * steps, so one shot costs no more than a small bound however many cells the line would
 * cross: a hull within that reach is still found, one past it is not. */
TEST(a_trace_through_a_fine_grid_is_bounded)
{
    static bc_ship_class_t cls;
    memset(&cls, 0, sizeof(cls));
    cls.hull.known = true;
    cls.hull.low = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    cls.hull.high = (bc_vec3_t){ 40000.0f, 1.0f, 1.0f };
    cls.hull.cells[0] = 40000;                 /* 40000 unit cells along x, one each way else */
    cls.hull.cells[1] = cls.hull.cells[2] = 1;
    bc_vec3_t from = { 0.0f, 0.5f, 0.5f }, to = { 40000.0f, 0.5f, 0.5f }, at;

    /* The only hull is far down the line, past the step bound: the trace gives up and
     * places the shot coarsely at the box entry, rather than losing it as a miss. */
    memset(cls.hull.filled, 0, sizeof(cls.hull.filled));
    cls.hull.filled[20000 / 8] = (u8)(1u << (20000 % 8));
    ASSERT(bc_hull_trace(&cls, from, to, &at) == BC_HULL_COARSE);
    ASSERT(at.x >= 0.0f && at.x <= 1.0f);

    /* A hull near the start, within the bound: still found exactly, in that cell. */
    memset(cls.hull.filled, 0, sizeof(cls.hull.filled));
    cls.hull.filled[100 / 8] = (u8)(1u << (100 % 8));
    ASSERT(bc_hull_trace(&cls, from, to, &at) == BC_HULL_HIT);
    ASSERT(at.x >= 99.0f && at.x <= 102.0f);
}

/* A fine grid that spends the trace's step budget still lands a hull strike, placed
 * coarsely, through bc_combat_strike -- the path nearest_ship takes for a known hull --
 * rather than reporting a miss and losing the shot. */
TEST(a_budget_bound_trace_still_strikes_the_hull)
{
    static bc_ship_class_t cls;
    memset(&cls, 0, sizeof(cls));
    cls.hull.known = true;
    cls.hull.low = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    cls.hull.high = (bc_vec3_t){ 40000.0f, 1.0f, 1.0f };
    cls.hull.cells[0] = 40000;
    cls.hull.cells[1] = cls.hull.cells[2] = 1;
    cls.hull.filled[20000 / 8] = (u8)(1u << (20000 % 8));   /* past the step bound */
    cls.bounding_extent = 40000.0f;

    static bc_ship_state_t ship;
    memset(&ship, 0, sizeof(ship));
    ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    ship.up  = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };     /* world == ship frame; shields down */

    bc_vec3_t from = { -10.0f, 0.5f, 0.5f }, to = { 40000.0f, 0.5f, 0.5f };
    int facing = -1;
    bc_vec3_t local = { 0.0f, 0.0f, 0.0f };
    ASSERT(bc_combat_strike(&ship, &cls, from, to, &facing, &local) == BC_STRIKE_HULL);
    ASSERT(local.x >= 0.0f && local.x <= 1.0f);     /* coarse, at the hull box entry */
}

/* What a lost system had no health for hits the ship once more. */
TEST(damage_left_over_hits_again)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    int sensors = part_named(cls, "Sensor Array");
    bc_ship_state_t ship;
    bc_hits_t hits;
    bare_galaxy(&ship, cls);
    ship.subsystem_hp[sensors] = 30.0f;
    bc_vec3_t aim = cls->subsystems[sensors].position;
    bc_shot_t shot = { { aim.x, aim.y, -60.0f }, { aim.x, aim.y, 10.0f },
                       100.0f, 0.15f, false, false };
    ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
    ASSERT(ship.subsystem_hp[sensors] == 0.0f);
    ASSERT(fabsf(ship.hull_hp - (cls->hull_hp - 170.0f)) < 0.01f);
}

/* The torpedo that takes the warp core takes the ship. What the core had no health for
 * still counts: in the lab a kill paid some 85 points more for it on the original. */
TEST(the_last_blow_counts_whole)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 5);
    int core = part_named(cls, "Warp Core");
    bc_ship_state_t ship;
    bc_hits_t hits;
    bare_galaxy(&ship, cls);
    ship.subsystem_hp[core] = 550.0f;
    bc_vec3_t aim = cls->subsystems[core].position;
    bc_shot_t shot = { { aim.x, aim.y, -60.0f }, { aim.x, aim.y, 10.0f },
                       1400.0f, 0.2f, true, false };
    ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
    ASSERT(!ship.alive);
    ASSERT(fabsf(hits.hull - (1400.0f + 850.0f)) < 0.5f);
    /* The second hit is told apart, its blast shrunk to what is left: the original
     * marks it as a hole of its own. */
    ASSERT(fabsf(hits.again - 850.0f) < 0.5f);
    ASSERT(fabsf(hits.again_radius - 0.2f * 850.0f / 1400.0f) < 0.001f);
}

/* Through a weak shield, a torpedo that reaches the hull a step later still has its
 * second hit there; one that reaches it in the same step has not, and a beam never. */
TEST(damage_left_over_behind_a_shield)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    int sensors = part_named(cls, "Sensor Array");
    bc_vec3_t aim = cls->subsystems[sensors].position;
    for (int torpedo = 0; torpedo < 3; torpedo++) {    /* beam, torpedo, one in two steps */
        bc_ship_state_t ship;
        bc_hits_t hits;
        bare_galaxy(&ship, cls);
        for (int i = 0; i < 6; i++) ship.shield_hp[i] = cls->shield_hp[i] * 0.3f;
        ship.subsystem_hp[sensors] = 30.0f;
        bc_shot_t shot = { { aim.x, aim.y, -60.0f }, { aim.x, aim.y, 10.0f },
                           1000.0f, 0.6f, torpedo != 0, false };
        if (torpedo == 2) {
            /* The step ends between the bubble and the hull */
            bc_vec3_t at;
            ASSERT(bc_shield_trace(cls, shot.from, shot.to, &at) >= 0);
            shot.to = (bc_vec3_t){ at.x, at.y, at.z + 0.01f };
            ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
            ASSERT(hits.shields == 1000.0f && hits.hull == 0.0f);
            ASSERT(fabsf(hits.flies_on - 360.0f) < 0.5f);
            ASSERT(ship.subsystem_hp[sensors] == 30.0f);
            shot.from = shot.to;
            shot.to = (bc_vec3_t){ aim.x, aim.y, 10.0f };
            shot.damage_radius *= hits.flies_on / shot.damage;
            shot.damage = hits.flies_on;
        }
        ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
        ASSERT(torpedo == 2 || hits.shields == 1000.0f);
        ASSERT(ship.subsystem_hp[sensors] == 0.0f);
        printf("    %d: hull %.0f\n", torpedo, hits.hull);
        ASSERT(fabsf(hits.hull - (torpedo == 2 ? 360.0f + 330.0f : 360.0f)) < 0.5f);
    }
}

/* The original works out how strong a facing is only when it charges it, so two hits
 * in between bleed alike: its pulses passed 16.2 and 16.2, then 31.6 and 31.6. */
TEST(hits_between_two_charges_bleed_alike)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_vec3_t ahead = { 0.0f, 50.0f, 0.0f }, aim = { 0.0f, 0.0f, 0.0f };
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    ship.shield_hp[0] = cls->shield_hp[0] * 0.5f;
    f32 lost[3], hull = ship.hull_hp;
    for (int i = 0; i < 3; i++) {
        if (i == 2) bc_combat_shield_tick(&ship, cls, 1.0f, 0.7f);
        hull = ship.hull_hp;
        bc_combat_apply_weapon(&ship, cls, 200.0f, 0.01f, ahead, aim);
        lost[i] = hull - ship.hull_hp;
    }
    ASSERT(lost[0] > 0.0f && fabsf(lost[1] - lost[0]) < 0.01f);
    ASSERT(lost[2] > lost[0] + 1.0f);
}

/* Where shots of a stock server met the shields of a Sovereign that sat still: points
 * in its own frame, from astern. */
static bool goes_past(const bc_ship_state_t *ship, int bank)
{
    bool past[BC_MAX_PHASER_BANKS];
    bc_combat_release_past_shields(ship, past);
    return past[bank];
}

static int how_many_past(const bc_ship_state_t *ship)
{
    int n = 0;
    for (int bank = 0; bank < BC_MAX_PHASER_BANKS; bank++) n += goes_past(ship, bank);
    return n;
}

/* Letting go of several banks, only the first one's last damage meets the shields. */
TEST(past_the_first_bank_a_release_goes_through_the_shields)
{
    bc_ship_state_t ship;
    memset(&ship, 0, sizeof(ship));
    ASSERT_EQ_INT(how_many_past(&ship), 0);
    ship.phaser_firing[2] = true;
    ship.phaser_lit[2] = 1.0f;
    ASSERT_EQ_INT(how_many_past(&ship), 0);
    ship.phaser_firing[3] = ship.phaser_firing[5] = true;
    ship.phaser_lit[3] = ship.phaser_lit[5] = 1.0f;
    ASSERT(goes_past(&ship, 3) && goes_past(&ship, 5) && how_many_past(&ship) == 2);

    /* A beam still charging up is not the first: the one after it meets the shields. */
    ship.phaser_lit[2] = 0.1f;
    ASSERT(goes_past(&ship, 5) && how_many_past(&ship) == 1);

    /* a mod's ship has more banks than a number has bits */
    ship.phaser_firing[BC_MAX_PHASER_BANKS - 1] = true;
    ship.phaser_lit[BC_MAX_PHASER_BANKS - 1] = 1.0f;
    ASSERT(goes_past(&ship, BC_MAX_PHASER_BANKS - 1) && how_many_past(&ship) == 2);

    /* One gone past them hurts the hull and leaves every facing as it was. */
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 5);
    bc_hits_t hits;
    for (int past = 0; past < 2; past++) {
        bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);
        bc_vec3_t aim = cls->subsystems[part_named(cls, "Warp Core")].position;
        bc_shot_t shot = { { aim.x, aim.y, -60.0f }, { aim.x, aim.y, 10.0f },
                           100.0f, 0.15f, false, past != 0 };
        ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
        ASSERT((ship.hull_hp < cls->hull_hp) == (past != 0));
        ASSERT((hits.facing < 0) == (past != 0));
        if (past) {   /* met at the bubble, so the system inside keeps its health */
            int core = part_named(cls, "Warp Core");
            ASSERT(hits.at.z < aim.z - 0.5f);     /* the shot comes from below */
            ASSERT(ship.subsystem_hp[core] == cls->subsystems[core].max_condition);
        }
    }
    /* It ends where the beam does: on the hull, if the facing is down or the beam
     * starts inside the bubble, though the bubble's far side lies further on. */
    bc_vec3_t core = cls->subsystems[part_named(cls, "Warp Core")].position, hull_at;
    bc_vec3_t from = { core.x, core.y, -60.0f }, to = { core.x, core.y, 10.0f };
    ASSERT(bc_hull_trace(cls, from, to, &hull_at));
    for (int inside = 0; inside < 2; inside++) {
        bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);
        bc_shot_t shot = { from, to, 100.0f, 0.15f, false, true };
        if (inside) shot.from.z = hull_at.z - 0.2f;
        else ship.shield_hp[bc_shield_side((bc_vec3_t){ 0.0f, 0.0f, -1.0f })] = 0.0f;
        ASSERT(!inside || bc_shield_encloses(cls, shot.from));
        ASSERT(bc_combat_apply_shot(&ship, cls, &shot, &hits));
        ASSERT(hits.facing < 0 && bc_vec3_dist(hits.at, hull_at) < 0.01f);
    }
}

TEST(shields_are_where_the_original_has_them)
{
    static const bc_vec3_t SEEN[] = {
        { -0.026f, -6.228f, -0.016f }, { 0.589f, -5.973f, -0.095f },
        { -0.588f, -5.974f, -0.095f },
    };
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 5);
    for (size_t i = 0; i < sizeof(SEEN) / sizeof(*SEEN); i++) {
        bc_vec3_t from = { SEEN[i].x, -20.0f, SEEN[i].z };
        bc_vec3_t to = { SEEN[i].x, 0.0f, SEEN[i].z }, at;
        ASSERT(bc_shield_trace(cls, from, to, &at) >= 0);
        ASSERT(fabsf(at.y - SEEN[i].y) < 0.01f);
    }
}

/* Where two sides are as near, the original takes front, top, right, rear, bottom,
 * left, in that order. A little more of either part, and that side has it. */
TEST(sides_as_near_as_each_other_are_taken_in_order)
{
    static const struct { bc_vec3_t a, b; int first, second; } pairs[] = {
        /* a and b are the two parts of a tie; first is the side the tie goes to */
        { { 0, 1, 0 }, { 0, 0, 1 }, BC_SHIELD_FRONT, BC_SHIELD_TOP },
        { { 0, 1, 0 }, { 0, 0, -1 }, BC_SHIELD_FRONT, BC_SHIELD_BOTTOM },
        { { 0, 1, 0 }, { 1, 0, 0 }, BC_SHIELD_FRONT, BC_SHIELD_RIGHT },
        { { 0, 1, 0 }, { -1, 0, 0 }, BC_SHIELD_FRONT, BC_SHIELD_LEFT },
        { { 0, 0, 1 }, { 1, 0, 0 }, BC_SHIELD_TOP, BC_SHIELD_RIGHT },
        { { 0, 0, 1 }, { -1, 0, 0 }, BC_SHIELD_TOP, BC_SHIELD_LEFT },
        { { 0, 0, 1 }, { 0, -1, 0 }, BC_SHIELD_TOP, BC_SHIELD_REAR },
        { { 1, 0, 0 }, { 0, -1, 0 }, BC_SHIELD_RIGHT, BC_SHIELD_REAR },
        { { 1, 0, 0 }, { 0, 0, -1 }, BC_SHIELD_RIGHT, BC_SHIELD_BOTTOM },
        { { 0, -1, 0 }, { 0, 0, -1 }, BC_SHIELD_REAR, BC_SHIELD_BOTTOM },
        { { 0, -1, 0 }, { -1, 0, 0 }, BC_SHIELD_REAR, BC_SHIELD_LEFT },
        { { 0, 0, -1 }, { -1, 0, 0 }, BC_SHIELD_BOTTOM, BC_SHIELD_LEFT },
    };
    for (size_t i = 0; i < sizeof(pairs) / sizeof(*pairs); i++) {
        bc_vec3_t a = pairs[i].a, b = pairs[i].b;
        ASSERT_EQ_INT(pairs[i].first, bc_shield_side(bc_vec3_add(a, b)));
        ASSERT_EQ_INT(pairs[i].first,
                      bc_shield_side(bc_vec3_add(bc_vec3_scale(a, 1.001f), b)));
        ASSERT_EQ_INT(pairs[i].second,
                      bc_shield_side(bc_vec3_add(a, bc_vec3_scale(b, 1.001f))));
    }
    ASSERT_EQ_INT(BC_SHIELD_FRONT, bc_shield_side((bc_vec3_t){ 1, 1, 1 }));
    ASSERT_EQ_INT(BC_SHIELD_REAR, bc_shield_side((bc_vec3_t){ -1, -1, -1 }));
}

/* At exactly a tenth a facing stops a shot coming in, and lets one out that comes
 * from within the bubble. */
TEST(a_facing_at_a_tenth_stops_shots_in_and_not_out)
{
    static bc_ship_class_t cls;
    cls = *bc_registry_find_ship(&g_reg, 1);
    cls.shield_hp[BC_SHIELD_FRONT] = 1000.0f;      /* so that 100 is a tenth, exactly */
    bc_vec3_t far = { 0.0f, 50.0f, 0.0f }, centre = { 0.0f, 0.0f, 0.0f }, at;
    ASSERT_EQ_INT(bc_shield_trace(&cls, far, centre, &at), BC_SHIELD_FRONT);
    bc_vec3_t within = { at.x, at.y - 0.02f, at.z };
    ASSERT(bc_shield_encloses(&cls, within));

    static const struct { f32 charge; bool in, out; } cases[] = {
        { 99.9f, false, false }, { 100.0f, true, false }, { 100.1f, true, true },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
        bc_ship_state_t ship;
        bc_ship_init(&ship, &cls, 0, bc_make_ship_id(0), 0, 0);
        ship.shield_hp[BC_SHIELD_FRONT] = cases[i].charge;
        int facing;
        bc_vec3_t hit;
        bc_strike_t in = bc_combat_strike(&ship, &cls, far, centre, &facing, &hit);
        ASSERT((in == BC_STRIKE_SHIELD) == cases[i].in);
        bc_strike_t out = bc_combat_strike(&ship, &cls, within, far, &facing, &hit);
        ASSERT_EQ_INT(cases[i].out ? BC_STRIKE_SHIELD : BC_STRIKE_NONE, out);
    }
}

/* A client numbers a freighter's systems as it loads them, its repair system fourth.
 * Events that name others are about nothing it holds. */
TEST(a_freighters_systems_have_the_clients_numbers)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 16);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    bc_ship_assign_subsystem_ids(&ship, cls);
    ASSERT_EQ_INT(ship.object_id + 4, ship.repair_subsys_obj_id);
}

/* A mod's ship may be larger than the collision grid has room for: it still collides. */
TEST(a_ship_too_large_for_the_grid_still_collides)
{
    static bc_ship_class_t cls;
    memset(&cls, 0, sizeof(cls));
    bc_hull_shape_t *h = &cls.hull;
    h->known = true;
    h->low = (bc_vec3_t){ -5.0f, -5.0f, -5.0f };
    h->high = (bc_vec3_t){ 5.0f, 5.0f, 5.0f };
    h->cells[0] = h->cells[1] = h->cells[2] = 4;
    memset(h->filled, 0xFF, 8);
    bc_hull_build_solid(h);
    ASSERT(h->solid_cube > 0.15f);
    bc_hull_pose_t a = { &cls, { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }, b = a;
    b.pos.y = 0.1f;
    ASSERT(bc_hulls_touch(&a, &b, NULL));
    b.pos.y = 30.0f;
    ASSERT(!bc_hulls_touch(&a, &b, NULL));
}

/* A game may send two directions that are one and the same: its ship is still met. */
TEST(a_ship_with_slanting_axes_is_met_as_well)
{
    static bc_ship_class_t one, two;
    bc_ship_class_t *const both[] = { &one, &two };
    const int cell[] = { (15 * 16 + 15) * 16 + 8, (8 * 16 + 8) * 16 + 8 };
    for (int i = 0; i < 2; i++) {
        memset(both[i], 0, sizeof(*both[i]));
        bc_hull_shape_t *h = &both[i]->hull;
        h->known = true;
        h->low = (bc_vec3_t){ -1.0f, -1.0f, -1.0f };
        h->high = (bc_vec3_t){ 1.0f, 1.0f, 1.0f };
        h->cells[0] = h->cells[1] = h->cells[2] = 16;
        h->filled[cell[i] / 8] = (u8)(1u << (cell[i] % 8));
        bc_hull_build_solid(h);
    }
    const bc_hull_pose_t a = { &one, { 0.0625f, -1.8125f, 0.0625f }, { 0, 1, 0 }, { 0, 1, 0 } };
    const bc_hull_pose_t b = { &two, { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    ASSERT(bc_hulls_touch(&a, &b, NULL));
}

/* A shape in cells longer than the cubes of the grid is as solid as any other. */
TEST(a_coarse_shape_has_no_gaps)
{
    static bc_ship_class_t cls;
    memset(&cls, 0, sizeof(cls));
    bc_hull_shape_t *h = &cls.hull;
    h->known = true;
    h->low = (bc_vec3_t){ -1.0f, -1.0f, -1.0f };
    h->high = (bc_vec3_t){ 1.0f, 1.0f, 1.0f };
    h->cells[0] = h->cells[1] = h->cells[2] = 4;
    memset(h->filled, 0xFF, 8);
    bc_hull_build_solid(h);
    bc_hull_pose_t a = { &cls, { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }, b = a;
    for (int i = 1; i < 16; i++) {
        b.pos.y = (f32)i * 0.1f;
        ASSERT(bc_hulls_touch(&a, &b, NULL));
    }
    b.pos.y = 2.5f;
    ASSERT(!bc_hulls_touch(&a, &b, NULL));

    /* Cells of exactly five cubes: 20 or 21 to a side, by rounding, and 20 are solid. */
    h->low = (bc_vec3_t){ -1.5f, -1.5f, -1.5f };
    h->high = (bc_vec3_t){ 1.5f, 1.5f, 1.5f };
    bc_hull_build_solid(h);
    int solid = 0, all = h->solid_cells[0] * h->solid_cells[1] * h->solid_cells[2];
    for (int n = 0; n < all; n++) solid += h->solid[n / 8] >> (n % 8) & 1;
    ASSERT(solid >= 20 * 20 * 20);

    /* So a sliver wholly inside meets it wherever it is, whichever is asked first. */
    static bc_ship_class_t thin;
    memset(&thin, 0, sizeof(thin));
    thin.hull.known = true;
    thin.hull.low = (bc_vec3_t){ -0.01f, -0.01f, -0.01f };
    thin.hull.high = (bc_vec3_t){ 0.01f, 0.01f, 0.01f };
    thin.hull.cells[0] = thin.hull.cells[1] = thin.hull.cells[2] = 1;
    thin.hull.filled[0] = 1;
    bc_hull_build_solid(&thin.hull);
    b = a;
    b.cls = &thin;
    for (int side = 0; side < 3; side++) {
        for (int i = -28; i <= 28; i++) {       /* 0.75 among them, the gap once found */
            f32 at = (f32)i * 0.05f;
            b.pos = (bc_vec3_t){ side == 0 ? at : 0.0f, side == 1 ? at : 0.0f,
                                 side == 2 ? at : 0.0f };
            ASSERT(bc_hulls_touch(&a, &b, NULL));
            ASSERT(bc_hulls_touch(&b, &a, NULL));
        }
    }
}

/* A box of no size, or none that ends, is not one to make the shields of. */
TEST(a_box_of_no_size_is_refused)
{
    bc_vec3_t none = { 0, 0, 0 }, one = { 1, 1, 1 }, flat = { 1, 1, 0 };
    bc_vec3_t endless = { 1, 1, INFINITY }, odd = { 1, NAN, 1 };
    ASSERT(bc_hull_box_ok(none, one));
    ASSERT(!bc_hull_box_ok(none, none));
    ASSERT(!bc_hull_box_ok(one, none));
    ASSERT(!bc_hull_box_ok(none, flat));
    ASSERT(!bc_hull_box_ok(none, endless));
    ASSERT(!bc_hull_box_ok(none, odd));
}

/* A mod's ship has no hull shape. What goes through its shield counts there and at the hull
 * again, as it does for a stock ship. */
TEST(a_hit_without_a_hull_shape_counts_in_full)
{
    static const struct { f32 damage, shields_lost; bool hurt; f32 again, shields, hull; } HITS[] = {
        { 100.0f, 100.0f, false,  0.0f, 100.0f,   0.0f },   /* the shield stops it */
        { 100.0f,  60.0f, true,   0.0f, 100.0f,  40.0f },   /* it goes through */
        { 100.0f,   0.0f, true,   0.0f,   0.0f, 100.0f },   /* there is none */
        { 100.0f,   0.0f, true,  30.0f,   0.0f, 130.0f },   /* and a system is lost */
        { 100.0f,   0.0f, false,  0.0f,   0.0f,   0.0f },   /* it did nothing */
    };
    for (size_t i = 0; i < sizeof(HITS) / sizeof(HITS[0]); i++) {
        bc_hits_t hits = { 0 };
        bc_combat_count_hit(&hits, HITS[i].damage, HITS[i].shields_lost, HITS[i].hurt,
                            HITS[i].again);
        ASSERT(hits.shields == HITS[i].shields && hits.hull == HITS[i].hull);
    }
}

/* With the shields down, what a lost system had no health for hits once more, with a hull
 * shape or without. Through a shield it does not. */
TEST(a_lost_system_passes_the_rest_on_without_a_hull_shape_too)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 1);
    ASSERT(cls != NULL);
    int part = -1;
    for (int i = 0; i < cls->subsystem_count && part < 0; i++)
        if (strcmp(cls->subsystems[i].type, "sensor") == 0) part = i;
    ASSERT(part >= 0);
    for (int up = 0; up < 2; up++) {
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 0, 0x40000000, 2, 0);
        for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++)
            ship.shield_hp[f] = up ? cls->shield_hp[f] : 0.0f;
        ship.subsystem_hp[part] = 40.0f;
        f32 hull = ship.hull_hp;
        bc_vec3_t ahead = { 0.0f, 100.0f, 0.0f };
        f32 again = bc_combat_apply_weapon(&ship, cls, 100.0f, 0.01f, ahead,
                                           cls->subsystems[part].damage_point);
        if (up) {
            ASSERT(again == 0.0f);
        } else {
            ASSERT(ship.subsystem_hp[part] == 0.0f);
            ASSERT(fabsf(again - 60.0f) < 0.01f);
            ASSERT(fabsf(hull - ship.hull_hp - 160.0f) < 0.05f);
        }
    }
}

/* A ship whose shape nobody has read is hit where a shot comes into the box around its
 * systems, not at the point aimed at: that is inside, and always beside the same system.
 * Held against the shapes the stock ships do have. */
TEST(a_ship_without_a_shape_is_hit_from_outside)
{
    static const bc_vec3_t WAYS[] = { { 0, 60, 0 }, { 0, -60, 0 }, { 60, 0, 0 }, { -60, 0, 0 },
                                      { 0, 0, 60 }, { 0, 0, -60 }, { 40, 40, 10 } };
    f32 rough = 0.0f, inside = 0.0f;
    int shots = 0;
    for (int s = 0; s < g_reg.ship_count; s++) {
        const bc_ship_class_t *cls = &g_reg.ships[s];
        if (!cls->hull.known || cls->server_only) continue;
        bc_ship_state_t ship;
        bare_galaxy(&ship, cls);
        ship.pos = (bc_vec3_t){ 5.0f, -3.0f, 2.0f };
        for (size_t w = 0; w < sizeof(WAYS) / sizeof(WAYS[0]); w++) {
            const bc_vec3_t middle = { 0.0f, 0.0f, 0.0f };
            bc_vec3_t from = bc_vec3_add(ship.pos, WAYS[w]), real;
            int facing;
            if (bc_combat_strike(&ship, cls, from, bc_vec3_sub(ship.pos, WAYS[w]), &facing,
                                 &real) != BC_STRIKE_HULL) continue;
            bc_vec3_t hit = bc_combat_rough_hit(&ship, cls, from, middle);
            rough += bc_vec3_dist(hit, real) / cls->radius;
            inside += bc_vec3_dist(middle, real) / cls->radius;
            shots++;
        }
    }
    printf("(%d shots, off by %.2f of the radius, aimed at %.2f) ", shots,
           (double)(rough / (f32)shots), (double)(inside / (f32)shots));
    ASSERT(shots > 50 && rough < inside * 0.6f);
}

/* A shot that passes the box, or a ship without systems, leaves the point aimed at. */
TEST(a_rough_hit_has_a_place_whatever_the_ship)
{
    static bc_ship_class_t bare;
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 1);
    bc_ship_state_t ship;
    ASSERT(cls != NULL);
    bare_galaxy(&ship, cls);
    const bc_vec3_t aim = { 0.1f, 0.2f, 0.3f }, far_off = { 90.0f, 90.0f, 90.0f };
    bc_vec3_t hit = bc_combat_rough_hit(&ship, &bare, (bc_vec3_t){ 0, 50, 0 }, aim);
    ASSERT(hit.x == aim.x && hit.y == aim.y && hit.z == aim.z);
    hit = bc_combat_rough_hit(&ship, cls, (bc_vec3_t){ 90, 0, 90 }, far_off);
    ASSERT(hit.x == far_off.x && hit.y == far_off.y && hit.z == far_off.z);
    hit = bc_combat_rough_hit(&ship, cls, aim, aim);        /* fired from inside */
    ASSERT(hit.x == aim.x && hit.y == aim.y && hit.z == aim.z);
}

TEST_MAIN_BEGIN()
    RUN(load_registry);
    RUN(hull_and_subsystem_each_take_the_whole_hit);
    RUN(weapon_meets_the_shields_that_face_the_shooter);
    RUN(weak_shields_let_part_of_a_hit_through);
    RUN(no_shields_without_a_working_generator);
    RUN(weapon_that_breaks_a_critical_system_destroys_the_ship);
    RUN(bridge_can_be_hit);
    RUN(ships_have_the_size_clients_use);
    RUN(no_parent_propagation);
    RUN(search_radius_expands_hit_set);
    RUN(hulls_can_be_traced);
    RUN(pulse_weapons_have_a_projectile);
    RUN(low_shots_from_ahead_meet_the_bottom_shield);
    RUN(shots_stop_at_the_hull);
    RUN(hits_count_with_their_full_strength);
    RUN(hull_hits_are_in_the_middle_of_a_cell);
    RUN(a_steep_hull_is_met_where_the_original_meets_it);
    RUN(a_trace_through_a_fine_grid_is_bounded);
    RUN(a_budget_bound_trace_still_strikes_the_hull);
    RUN(damage_left_over_hits_again);
    RUN(the_last_blow_counts_whole);
    RUN(damage_left_over_behind_a_shield);
    RUN(hits_between_two_charges_bleed_alike);
    RUN(shields_are_where_the_original_has_them);
    RUN(past_the_first_bank_a_release_goes_through_the_shields);
    RUN(sides_as_near_as_each_other_are_taken_in_order);
    RUN(a_facing_at_a_tenth_stops_shots_in_and_not_out);
    RUN(a_freighters_systems_have_the_clients_numbers);
    RUN(a_ship_too_large_for_the_grid_still_collides);
    RUN(a_box_of_no_size_is_refused);
    RUN(a_ship_with_slanting_axes_is_met_as_well);
    RUN(a_coarse_shape_has_no_gaps);
    RUN(a_hit_without_a_hull_shape_counts_in_full);
    RUN(a_lost_system_passes_the_rest_on_without_a_hull_shape_too);
    RUN(a_ship_without_a_shape_is_hit_from_outside);
    RUN(a_rough_hit_has_a_place_whatever_the_ship);
TEST_MAIN_END()
