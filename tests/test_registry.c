#include "test_util.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/ship_power.h"
#include "openbc/movement.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/opcodes.h"
#include <string.h>
#include <math.h>

#define REGISTRY_DIR  "data/vanilla-1.1"

static bc_game_registry_t g_reg;

/* Find the POWERED serialization entry that powers a given subsystem type.
 *
 * The runtime ser_list is FLAT (see #186): former weapon/engine children are
 * their own BASE entries linked to their POWERED parent via parent_idx (==
 * parent entry's hp_index).  power_mode lives on the POWERED parent.  So we
 * look for the powered entry whose own subsystem is that type, or that has a
 * flat child subsystem of that type pointing back to it. */
static int find_ser_entry_for_type(const bc_ship_class_t *cls, const char *type)
{
    const bc_ss_list_t *sl = &cls->ser_list;
    for (int i = 0; i < sl->count; i++) {
        const bc_ss_entry_t *e = &sl->entries[i];
        if (e->format != BC_SS_FORMAT_POWERED) continue;

        /* (a) The powered entry itself is the typed subsystem. */
        if (e->hp_index >= 0 && e->hp_index < cls->subsystem_count &&
            strcmp(cls->subsystems[e->hp_index].type, type) == 0) {
            return i;
        }
        /* (b) A flat child subsystem of this powered parent matches the type. */
        for (int j = 0; j < cls->subsystem_count; j++) {
            if (cls->subsystems[j].parent_idx == e->hp_index &&
                strcmp(cls->subsystems[j].type, type) == 0) {
                return i;
            }
        }
    }
    return -1;
}

static int find_subsystem_by_type(const bc_ship_class_t *cls, const char *type)
{
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, type) == 0) return i;
    }
    return -1;
}

static bool subsystem_ids_in_slot_range(const bc_ship_state_t *ship,
                                        const bc_ship_class_t *cls,
                                        int game_slot)
{
    i32 min_id = bc_make_ship_id(game_slot) + 1;
    i32 max_id = bc_make_ship_id(game_slot + 1);
    int assigned = 0;

    for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
        i32 obj_id = ship->subsys_obj_id[i];
        if (obj_id <= 0) continue;
        if (obj_id < min_id || obj_id >= max_id) return false;
        assigned++;
    }

    return assigned > 0;
}

/* === Load registry (directory format) === */

TEST(load_registry)
{
    ASSERT(bc_registry_load_dir(&g_reg, REGISTRY_DIR));
    ASSERT(g_reg.loaded);
    ASSERT_EQ(g_reg.ship_count, 16);
    ASSERT_EQ(g_reg.projectile_count, 15);
}

TEST(load_registry_power)
{
    /* Verify power.json fields load correctly for Akira (species_id=1) */
    const bc_ship_class_t *akira = bc_registry_find_ship(&g_reg, 1);
    ASSERT(akira != NULL);
    ASSERT(fabsf(akira->power_output - 800.0f) < 1.0f);
    ASSERT(akira->main_battery_limit > 0.0f);
    ASSERT(akira->backup_battery_limit > 0.0f);
    ASSERT(akira->main_conduit_capacity > 0.0f);
    ASSERT(akira->backup_conduit_capacity > 0.0f);
}

TEST(load_registry_power_modes)
{
    /* Directory load: tractor should be backup-first, cloak backup-only. */
    const bc_ship_class_t *galaxy = bc_registry_find_ship(&g_reg, 3);
    ASSERT(galaxy != NULL);
    int tractor = find_ser_entry_for_type(galaxy, "tractor_beam");
    ASSERT(tractor >= 0);
    ASSERT_EQ(galaxy->ser_list.entries[tractor].power_mode, BC_POWER_MODE_BACKUP_FIRST);

    int phaser = find_ser_entry_for_type(galaxy, "phaser");
    ASSERT(phaser >= 0);
    ASSERT_EQ(galaxy->ser_list.entries[phaser].power_mode, BC_POWER_MODE_MAIN_FIRST);

    const bc_ship_class_t *bop = bc_registry_find_ship(&g_reg, 6);
    ASSERT(bop != NULL);
    int cloak = find_ser_entry_for_type(bop, "cloak");
    ASSERT(cloak >= 0);
    ASSERT_EQ(bop->ser_list.entries[cloak].power_mode, BC_POWER_MODE_BACKUP_ONLY);
}

/* === Ship lookups === */

TEST(galaxy_stats)
{
    const bc_ship_class_t *s = bc_registry_find_ship(&g_reg, 3); /* Galaxy */
    ASSERT(s != NULL);
    ASSERT(strcmp(s->name, "Galaxy") == 0);
    ASSERT(strcmp(s->faction, "Federation") == 0);
    ASSERT(fabsf(s->hull_hp - 15000.0f) < 1.0f);
    ASSERT(fabsf(s->mass - 120.0f) < 1.0f);
    ASSERT(fabsf(s->max_speed - 6.3f) < 0.1f);
    ASSERT(!s->can_cloak);
    ASSERT(s->has_tractor);
    ASSERT_EQ(s->torpedo_tubes, 6);
    ASSERT_EQ(s->phaser_banks, 8);
    ASSERT_EQ(s->tractor_beams, 4);
    ASSERT(s->subsystem_count > 20);

    /* Shield HP: front=8000, others=4000 */
    ASSERT(fabsf(s->shield_hp[0] - 8000.0f) < 1.0f);
    ASSERT(fabsf(s->shield_hp[1] - 4000.0f) < 1.0f);
}

TEST(shuttle_stats)
{
    const bc_ship_class_t *s = bc_registry_find_ship(&g_reg, 15); /* Shuttle */
    ASSERT(s != NULL);
    ASSERT(strcmp(s->name, "Shuttle") == 0);
    ASSERT(fabsf(s->hull_hp - 1600.0f) < 1.0f);
    ASSERT(fabsf(s->mass - 15.0f) < 1.0f);
    ASSERT_EQ(s->phaser_banks, 1);
    ASSERT_EQ(s->torpedo_tubes, 0);
}

TEST(bop_cloak)
{
    const bc_ship_class_t *s = bc_registry_find_ship(&g_reg, 6); /* BirdOfPrey */
    ASSERT(s != NULL);
    ASSERT(s->can_cloak);
    ASSERT(!s->has_tractor);
    ASSERT_EQ(s->pulse_weapons, 2);
    ASSERT(fabsf(s->hull_hp - 4000.0f) < 1.0f);
}

TEST(sovereign_shields)
{
    const bc_ship_class_t *s = bc_registry_find_ship(&g_reg, 5); /* Sovereign */
    ASSERT(s != NULL);
    /* Front shields = 11000 */
    ASSERT(fabsf(s->shield_hp[0] - 11000.0f) < 1.0f);
    /* Total shields = 49500 */
    f32 total = 0;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) total += s->shield_hp[i];
    ASSERT(fabsf(total - 49500.0f) < 1.0f);
}

TEST(all_ships_present)
{
    for (int i = 0; i < g_reg.ship_count; i++) {
        const bc_ship_class_t *s = bc_registry_get_ship(&g_reg, i);
        ASSERT(s != NULL);
        ASSERT(s->species_id >= 1 && s->species_id <= 16);
        ASSERT(s->hull_hp > 0);
        ASSERT(s->mass > 0);
        ASSERT(s->subsystem_count > 0);
    }
}

/* === Projectile lookups === */

TEST(photon_torpedo)
{
    const bc_projectile_def_t *p = bc_registry_get_projectile(&g_reg, 2); /* PHOTON */
    ASSERT(p != NULL);
    ASSERT(strcmp(p->name, "Photon") == 0);
    ASSERT(fabsf(p->damage - 500.0f) < 1.0f);
    ASSERT(fabsf(p->launch_speed - 19.0f) < 0.1f);
    ASSERT(fabsf(p->guidance_lifetime - 6.0f) < 0.1f);
}

TEST(disruptor_unguided)
{
    const bc_projectile_def_t *p = bc_registry_get_projectile(&g_reg, 1); /* DISRUPTOR */
    ASSERT(p != NULL);
    ASSERT(fabsf(p->damage - 400.0f) < 1.0f);
    ASSERT(fabsf(p->guidance_lifetime) < 0.01f); /* unguided */
    ASSERT(fabsf(p->lifetime - 8.0f) < 0.1f);
}

TEST(kessok_disruptor_massive)
{
    const bc_projectile_def_t *p = bc_registry_get_projectile(&g_reg, 11); /* KESSOK */
    ASSERT(p != NULL);
    ASSERT(fabsf(p->damage - 2000.0f) < 1.0f);
}

TEST(all_projectiles_present)
{
    for (int i = 0; i < g_reg.projectile_count; i++) {
        ASSERT(g_reg.projectiles[i].net_type_id >= 1);
        ASSERT(g_reg.projectiles[i].damage > 0);
        ASSERT(g_reg.projectiles[i].launch_speed > 0);
    }
}

/* === Subsystem details === */

TEST(galaxy_subsystem_phaser)
{
    const bc_ship_class_t *s = bc_registry_find_ship(&g_reg, 3); /* Galaxy */
    ASSERT(s != NULL);

    /* Find first phaser subsystem */
    const bc_subsystem_def_t *phaser = NULL;
    for (int i = 0; i < s->subsystem_count; i++) {
        if (strcmp(s->subsystems[i].type, "phaser") == 0) {
            phaser = &s->subsystems[i];
            break;
        }
    }
    ASSERT(phaser != NULL);
    ASSERT(phaser->max_damage > 0);
    ASSERT(phaser->max_charge > 0);
    ASSERT(phaser->max_damage_distance > 0);
}

/* === Ship state === */

TEST(ship_init_galaxy)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    i32 oid = bc_make_ship_id(0);
    bc_ship_init(&ship, cls, 2, oid, 0, 1);

    ASSERT(ship.alive);
    ASSERT(fabsf(ship.hull_hp - 15000.0f) < 1.0f);
    ASSERT(fabsf(ship.shield_hp[0] - 8000.0f) < 1.0f);
    ASSERT_EQ(ship.owner_slot, 0);
    ASSERT_EQ(ship.team_id, 1);
    ASSERT_EQ(ship.cloak_state, BC_CLOAK_DECLOAKED);
    ASSERT_EQ(ship.tractor_target_id, -1);

    /* All subsystems at full HP */
    for (int i = 0; i < cls->subsystem_count; i++) {
        ASSERT(fabsf(ship.subsystem_hp[i] - cls->subsystems[i].max_condition) < 1.0f);
    }
}

TEST(ship_init_all_types)
{
    /* Init all 16 ship types, verify HP matches registry */
    for (int i = 0; i < g_reg.ship_count; i++) {
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_reg, i);
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, i, bc_make_ship_id(i), (u8)i, 0);
        ASSERT(ship.alive);
        ASSERT(fabsf(ship.hull_hp - cls->hull_hp) < 1.0f);
    }
}

TEST(subsystem_ids_use_owner_slot_range)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 1);
    bc_ship_assign_subsystem_ids(&ship, cls);

    ASSERT(subsystem_ids_in_slot_range(&ship, cls, 0));

    int repair_idx = find_subsystem_by_type(cls, "repair");
    ASSERT(repair_idx >= 0);
    ASSERT(ship.repair_subsys_obj_id > 0);
    ASSERT_EQ_INT(ship.repair_subsys_obj_id, ship.subsys_obj_id[repair_idx]);
}

/* Systems a stock server reported as lost, by the number in its events. Which
 * system each number is follows from the health sent in the same second: those
 * were the systems at zero. child is -1 for the top-level system itself. */
TEST(systems_have_the_numbers_stock_gives_them)
{
    static const struct { u8 species, entry; i8 child; u8 part; } k[] = {
        /* Galaxy: dorsal 2, dorsal 3, ventral 1, forward tractor 1, hull */
        { 3, 5, 1, 14 }, { 3, 5, 4, 17 }, { 3, 5, 5, 18 }, { 3, 8, 2, 33 },
        { 3, 0, -1, 1 },
        /* dorsal 4, ventral 4, bridge, torpedoes, phasers, tractors */
        { 3, 5, 2, 15 }, { 3, 5, 6, 19 }, { 3, 9, -1, 31 }, { 3, 4, -1, 5 },
        { 3, 5, -1, 12 }, { 3, 8, -1, 28 },
        /* warp core, shield generator, engineering (as the repair system) */
        { 3, 1, -1, 2 }, { 3, 2, -1, 3 }, { 3, 10, -1, 32 },

        /* Sovereign: sensors, dorsal 2, 4, 3, ventral 1, 4, forward tractors */
        { 5, 2, -1, 3 }, { 5, 7, 1, 14 }, { 5, 7, 2, 15 }, { 5, 7, 4, 17 },
        { 5, 7, 5, 18 }, { 5, 7, 6, 19 }, { 5, 8, 2, 32 }, { 5, 8, 3, 33 },
        /* bridge, hull, dorsal 1, ventral 2, torpedoes, phasers, tractors */
        { 5, 10, -1, 29 }, { 5, 0, -1, 1 }, { 5, 7, 3, 16 }, { 5, 7, 7, 20 },
        { 5, 5, -1, 6 }, { 5, 7, -1, 26 }, { 5, 8, -1, 27 },
        /* warp core, shield generator, repair; forward tube 1 as it fired */
        { 5, 3, -1, 4 }, { 5, 1, -1, 2 }, { 5, 6, -1, 25 }, { 5, 5, 0, 7 },

        /* Nebula: dorsal 2, 3, ventral 2, 3, forward tractor, bridge */
        { 4, 5, 1, 10 }, { 4, 5, 2, 11 }, { 4, 5, 5, 14 }, { 4, 5, 6, 15 },
        { 4, 9, 1, 31 }, { 4, 10, -1, 29 },
        /* phasers, torpedoes, tractors, warp core, shield generator, repair */
        { 4, 5, -1, 6 }, { 4, 7, -1, 8 }, { 4, 9, -1, 28 }, { 4, 3, -1, 4 },
        { 4, 1, -1, 2 }, { 4, 8, -1, 27 },
    };
    int wrong = 0;
    for (size_t i = 0; i < sizeof(k) / sizeof(k[0]); i++) {
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, k[i].species);
        ASSERT(cls != NULL);
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 0, bc_make_ship_id(2), 2, 1);
        bc_ship_assign_subsystem_ids(&ship, cls);
        const bc_ss_entry_t *e = &cls->ser_list.entries[k[i].entry];
        int hp = k[i].child < 0 ? e->hp_index : e->child_hp_index[k[i].child];
        int got = ship.subsys_obj_id[hp] - ship.object_id;
        if (got != k[i].part) {
            printf("\n    %s entry %d child %d: %d, stock %d", cls->name,
                   k[i].entry, k[i].child, got, k[i].part);
            wrong++;
        }
    }
    ASSERT_EQ_INT(wrong, 0);
}

TEST(subsystem_ids_are_scoped_per_player_slot)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    bc_ship_state_t ship_a, ship_b;
    bc_ship_init(&ship_a, cls, 2, bc_make_ship_id(0), 0, 0);
    bc_ship_init(&ship_b, cls, 2, bc_make_ship_id(1), 1, 1);
    bc_ship_assign_subsystem_ids(&ship_a, cls);
    bc_ship_assign_subsystem_ids(&ship_b, cls);

    ASSERT(subsystem_ids_in_slot_range(&ship_a, cls, 0));
    ASSERT(subsystem_ids_in_slot_range(&ship_b, cls, 1));

    for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
        if (ship_a.subsys_obj_id[i] <= 0 || ship_b.subsys_obj_id[i] <= 0)
            continue;
        ASSERT(ship_a.subsys_obj_id[i] != ship_b.subsys_obj_id[i]);
    }

    ASSERT(ship_a.repair_subsys_obj_id != ship_b.repair_subsys_obj_id);
}

TEST(ship_serialize_galaxy)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 1);
    ship.pos = (bc_vec3_t){100.0f, 200.0f, 300.0f};

    u8 blob[1024];
    int len = bc_ship_serialize(&ship, cls, blob, (int)sizeof(blob));
    ASSERT(len > 0);
    /* Minimum: 4(oid) + 1(species) + 12(pos) + 16(quat) + 24(fwd+up)
     * + 4(speed) + 4(hull) + 24(shields) + 2(ss_count) + 4*N(ss_hp) + 2 */
    ASSERT(len > 80);
}

TEST(ship_create_packet)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 1);

    u8 pkt[1024];
    int len = bc_ship_build_create_packet(&ship, cls, pkt, (int)sizeof(pkt));
    ASSERT(len > 0);
    ASSERT_EQ(pkt[0], BC_OP_OBJ_CREATE_TEAM);
    ASSERT_EQ(pkt[1], 0); /* owner slot */
    ASSERT_EQ(pkt[2], 1); /* team id */
}

/* === Movement === */

TEST(move_tick_advances_position)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    ship.pos = (bc_vec3_t){0, 0, 0};
    ship.fwd = (bc_vec3_t){0, 1, 0};
    bc_ship_set_speed(&ship, cls, 5.0f);

    bc_ship_move_tick(&ship, 1.0f, 1.0f);
    ASSERT(fabsf(ship.pos.y - 5.0f) < 0.01f);
    ASSERT(fabsf(ship.pos.x) < 0.01f);

    bc_ship_move_tick(&ship, 1.0f, 0.5f);
    ASSERT(fabsf(ship.pos.y - 7.5f) < 0.01f);
}

/* The server's copy of a ship trails the one its player reports, as on the original:
 * its turning is limited, and a second's pull closes what gap there is. */
static f32 angle_between(bc_vec3_t a, bc_vec3_t b)
{
    f32 c = bc_vec3_dot(bc_vec3_normalize(a), bc_vec3_normalize(b));
    return acosf(c > 1.0f ? 1.0f : c < -1.0f ? -1.0f : c);
}

TEST(copy_trails_a_turning_ship)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    bc_ship_place(&ship, 10.0f, 20.0f, 30.0f);

    /* Straight and level: it gets up to speed and stays close */
    ship.told.speed = cls->max_speed;
    for (int i = 0; i < 300; i++) bc_ship_follow_tick(&ship, cls, 1.0f, 1.0f / 30.0f);
    ASSERT(bc_vec3_dist(ship.pos, ship.told.pos) < 0.6f);
    ASSERT(angle_between(ship.fwd, ship.told.fwd) < 0.01f);
    ASSERT(fabsf(ship.speed - cls->max_speed) < 0.05f);

    /* A hard turn: it falls behind, then catches up */
    f32 heading = 0.0f, most = 0.0f;
    for (int i = 0; i < 90; i++) {
        heading += cls->max_angular_velocity / 30.0f;
        ship.told.fwd = (bc_vec3_t){ sinf(heading), cosf(heading), 0.0f };
        bc_ship_follow_tick(&ship, cls, 1.0f, 1.0f / 30.0f);
        f32 behind = angle_between(ship.fwd, ship.told.fwd);
        if (behind > most) most = behind;
    }
    ASSERT(most > 0.15f);
    ASSERT(bc_vec3_dist(ship.pos, ship.told.pos) > 0.5f);
    for (int i = 0; i < 600; i++) bc_ship_follow_tick(&ship, cls, 1.0f, 1.0f / 30.0f);
    ASSERT(angle_between(ship.fwd, ship.told.fwd) < 0.02f);
    ASSERT(bc_vec3_dist(ship.pos, ship.told.pos) < 0.6f);
    ASSERT(fabsf(bc_vec3_dot(ship.fwd, ship.up)) < 0.001f);

    /* Stopped, it takes the reported attitude at once and settles on the spot */
    ship.told.speed = 0.0f;
    ship.told.fwd = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    ship.told.up = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
    bc_ship_follow_tick(&ship, cls, 1.0f, 1.0f / 30.0f);
    ASSERT(angle_between(ship.fwd, ship.told.fwd) < 0.001f);
    for (int i = 0; i < 300; i++) bc_ship_follow_tick(&ship, cls, 1.0f, 1.0f / 30.0f);
    ASSERT(bc_vec3_dist(ship.pos, ship.told.pos) < 0.001f);

    /* Backward */
    ship.told.speed = -2.0f;
    for (int i = 0; i < 300; i++) bc_ship_follow_tick(&ship, cls, 1.0f, 1.0f / 30.0f);
    ASSERT(fabsf(ship.speed + 2.0f) < 0.05f);
    ASSERT(bc_vec3_dist(ship.pos, ship.told.pos) < 0.6f);
}

TEST(engine_power_follows_damage_and_settings)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    ASSERT(fabsf(bc_ship_engine_power(&ship, cls) - 1.0f) < 0.001f);
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, "impulse_engine") != 0) continue;
        ship.subsystem_hp[i] = 0.0f;
    }
    ASSERT(bc_ship_engine_power(&ship, cls) < 0.001f);
}

TEST(speed_clamped_to_max)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    bc_ship_set_speed(&ship, cls, 999.0f);
    ASSERT(fabsf(ship.speed - cls->max_speed) < 0.01f);

    bc_ship_set_speed(&ship, cls, -10.0f);
    ASSERT(fabsf(ship.speed) < 0.01f);
}

TEST(turn_toward_respects_rate)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    ship.pos = (bc_vec3_t){0, 0, 0};
    ship.fwd = (bc_vec3_t){0, 1, 0};

    /* Target is to the right (+X) */
    bc_vec3_t target = {100, 0, 0};
    bc_ship_turn_toward(&ship, cls, target, 0.1f);

    /* Ship should have started turning but not fully turned */
    ASSERT(ship.fwd.x > 0.0f); /* started turning right */
    ASSERT(ship.fwd.y > 0.0f); /* still has forward component */
}

TEST(state_update_dirty_flags)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t prev, cur;
    bc_ship_init(&prev, cls, 2, bc_make_ship_id(0), 0, 0);
    memcpy(&cur, &prev, sizeof(cur));

    /* No change -> 0 bytes */
    u8 buf[256];
    int len = bc_ship_build_state_update(&cur, &prev, 1.0f, buf, sizeof(buf));
    ASSERT_EQ(len, 0);

    /* Move position */
    cur.pos.x = 100.0f;
    len = bc_ship_build_state_update(&cur, &prev, 1.0f, buf, sizeof(buf));
    ASSERT(len > 0);
    ASSERT_EQ(buf[0], 0x1C); /* StateUpdate opcode */
    /* dirty flags at offset 9 should have POS_ABS bit set */
    ASSERT(buf[9] & BC_DIRTY_POS_ABS);
}

TEST(state_update_speed_change)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t prev, cur;
    bc_ship_init(&prev, cls, 2, bc_make_ship_id(0), 0, 0);
    memcpy(&cur, &prev, sizeof(cur));

    cur.speed = 5.0f;
    u8 buf[256];
    int len = bc_ship_build_state_update(&cur, &prev, 1.0f, buf, sizeof(buf));
    ASSERT(len > 0);
    ASSERT(buf[9] & BC_DIRTY_SPEED);
    ASSERT(!(buf[9] & BC_DIRTY_POS_ABS)); /* position didn't change */
}

/* === Combat: Phaser fire === */

TEST(phaser_requires_min_charge)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    /* Full charge -> can fire */
    ASSERT(bc_combat_can_fire_phaser(&ship, cls, 0));

    /* Deplete charge */
    ship.phaser_charge[0] = 0.0f;
    ASSERT(!bc_combat_can_fire_phaser(&ship, cls, 0));

    /* Partial charge below min -> still can't */
    ship.phaser_charge[0] = 1.0f;
    ASSERT(!bc_combat_can_fire_phaser(&ship, cls, 0));
}

TEST(phaser_fire_resets_charge)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    u8 buf[128];
    int len = bc_combat_fire_phaser(&ship, cls, 0, -1, buf, sizeof(buf));
    ASSERT(len > 0);
    ASSERT(ship.phaser_charge[0] < 0.01f); /* charge reset */
}

TEST(cloaked_cannot_fire)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    ship.cloak_state = BC_CLOAK_CLOAKED;
    ASSERT(!bc_combat_can_fire_phaser(&ship, cls, 0));
    ASSERT(!bc_combat_can_fire_torpedo(&ship, cls, 0));
}

/* === Combat: Torpedo fire === */

TEST(torpedo_respects_cooldown)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    /* Initially ready */
    ASSERT(bc_combat_can_fire_torpedo(&ship, cls, 0));

    /* Fire */
    u8 buf[128];
    bc_vec3_t dir = {0, 1, 0};
    int len = bc_combat_fire_torpedo(&ship, cls, 0, -1, dir, 2, buf, sizeof(buf));
    ASSERT(len > 0);

    /* Now on cooldown */
    ASSERT(!bc_combat_can_fire_torpedo(&ship, cls, 0));
    ASSERT(ship.torpedo_cooldown[0] > 0.0f);

    /* After enough ticks, ready again */
    bc_combat_torpedo_tick(&ship, cls, 999.0f);
    ASSERT(bc_combat_can_fire_torpedo(&ship, cls, 0));
}

TEST(torpedo_type_switch_imposes_reload)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    bc_combat_switch_torpedo_type(&ship, cls, 1);
    ASSERT(ship.torpedo_switching);
    ASSERT(!bc_combat_can_fire_torpedo(&ship, cls, 0));

    /* After timer expires */
    bc_combat_torpedo_tick(&ship, cls, 999.0f);
    ASSERT(!ship.torpedo_switching);
    ASSERT(bc_combat_can_fire_torpedo(&ship, cls, 0));
}

/* === Combat: Damage === */

TEST(shield_absorbs_damage)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    f32 hull_before = ship.hull_hp;
    f32 front_before = ship.shield_hp[BC_SHIELD_FRONT];

    /* Hit from the front (impact_dir = -fwd, i.e. toward the ship's front) */
    bc_vec3_t impact = {0, 1, 0}; /* toward the ship's forward */
    bc_combat_apply_damage(&ship, cls, 100.0f, 0.0f, impact, false, 1.0f);

    /* Shield should have absorbed it */
    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] < front_before);
    ASSERT(fabsf(ship.hull_hp - hull_before) < 0.01f); /* hull untouched */
}

TEST(overflow_penetrates_hull)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    /* Drop front shields */
    ship.shield_hp[BC_SHIELD_FRONT] = 10.0f;
    f32 hull_before = ship.hull_hp;

    bc_vec3_t impact = {0, 1, 0};
    bc_combat_apply_damage(&ship, cls, 100.0f, 0.0f, impact, false, 1.0f);

    /* Shield gone, hull damaged by overflow */
    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] < 0.01f);
    ASSERT(ship.hull_hp < hull_before);
    f32 expected_hull = hull_before - 90.0f; /* 100 - 10 shield */
    ASSERT(fabsf(ship.hull_hp - expected_hull) < 1.0f);
}

TEST(hull_zero_means_death)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 15); /* Shuttle: 1600 HP */
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 14, bc_make_ship_id(0), 0, 0);

    /* Strip all shields */
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) ship.shield_hp[i] = 0;

    bc_vec3_t impact = {0, 1, 0};
    bc_combat_apply_damage(&ship, cls, 99999.0f, 0.0f, impact, false, 1.0f);
    ASSERT(!ship.alive);
    ASSERT(ship.hull_hp < 0.01f);
}

TEST(shield_recharge_tick)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    ship.shield_hp[0] = 0.0f;
    bc_combat_shield_tick(&ship, cls, 1.0f, 1.0f);
    ASSERT(ship.shield_hp[0] > 0.0f); /* recharging */
    ASSERT(ship.shield_hp[0] <= cls->shield_hp[0]); /* not over max */
}

/* The original numbers the systems of every ship its own way, and looks a tube up
 * by its number without checking what it finds. */
TEST(ships_fire_their_own_torpedoes)
{
    static const struct { int species; u8 slot; f32 damage; } want[] = {
        { 3, 0, 500.0f }, { 1, 0, 500.0f }, { 1, 1, 900.0f },   /* Galaxy, Akira */
        { 5, 0, 550.0f }, { 5, 1, 900.0f },                     /* Sovereign */
        { 6, 0, 1400.0f }, { 7, 0, 1400.0f }, { 7, 1, 500.0f }, /* Bird of Prey, Vor'cha */
        { 10, 0, 600.0f }, { 12, 0, 440.0f }, { 13, 0, 2200.0f },
    };
    for (size_t i = 0; i < sizeof(want) / sizeof(want[0]); i++) {
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, (u16)want[i].species);
        ASSERT(cls != NULL);
        const bc_projectile_def_t *kind =
            bc_registry_get_torpedo(&g_reg, cls, want[i].slot);
        ASSERT(kind != NULL);
        ASSERT(fabsf(kind->damage - want[i].damage) < 0.5f);
    }
}

TEST(every_ship_has_the_originals_part_numbers)
{
    for (int i = 0; i < g_reg.ship_count; i++) {
        const bc_ship_class_t *cls = &g_reg.ships[i];
        bool used[256] = { false };
        if (cls->species_id == 16) continue;    /* no player can choose it */
        for (int e = 0; e < cls->ser_list.count; e++) {
            const bc_ss_entry_t *entry = &cls->ser_list.entries[e];
            for (int c = 0; c <= entry->child_count; c++) {
                u8 part = c == 0 ? entry->part : entry->child_part[c - 1];
                ASSERT(part != 0 && !used[part]);
                used[part] = true;
            }
        }
    }

    const bc_ship_class_t *akira = bc_registry_find_ship(&g_reg, 1);
    bc_ship_state_t ship;
    int idx = bc_registry_find_ship_index(&g_reg, 1);
    bc_ship_init(&ship, akira, idx, 1000, 0, 0);
    bc_ship_assign_subsystem_ids(&ship, akira);
    int tubes = 0;
    for (int i = 0; i < akira->subsystem_count; i++) {
        if (strcmp(akira->subsystems[i].name, "Forward Torp 1") == 0) {
            ASSERT_EQ_INT(ship.subsys_obj_id[i], 1014);
            tubes++;
        } else if (strcmp(akira->subsystems[i].name, "Aft Torp 1") == 0) {
            ASSERT_EQ_INT(ship.subsys_obj_id[i], 1016);
            tubes++;
        }
    }
    ASSERT_EQ_INT(tubes, 2);
}

/* What full facings have no use for does not go to the others. */
TEST(each_facing_recharges_by_itself)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    ship.shield_hp[BC_SHIELD_REAR] = 1000.0f;
    bc_combat_shield_tick(&ship, cls, 1.0f, 1.0f);
    ASSERT(fabsf(ship.shield_hp[BC_SHIELD_REAR] - 1000.0f -
                 cls->shield_recharge[BC_SHIELD_REAR] * 0.85f) < 0.01f);
}

TEST(shields_switched_off_recharge_from_the_backup_battery)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    int shield_ss = find_subsystem_by_type(cls, "shield");
    ASSERT(shield_ss >= 0);
    for (int e = 0; e < cls->ser_list.count; e++)
        if (cls->ser_list.entries[e].hp_index == shield_ss)
            ship.subsys_enabled[e] = false;

    ship.shield_hp[BC_SHIELD_FRONT] = cls->shield_hp[BC_SHIELD_FRONT] - 100.0f;
    ship.shield_hp[BC_SHIELD_REAR] = 0.0f;
    ship.backup_battery = 50.0f;

    f32 backup_before = ship.backup_battery;
    f32 front_before = ship.shield_hp[BC_SHIELD_FRONT];
    f32 rear_before = ship.shield_hp[BC_SHIELD_REAR];

    bc_combat_shield_tick(&ship, cls, 1.0f, 1.0f);

    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] > front_before);
    ASSERT(ship.shield_hp[BC_SHIELD_REAR] > rear_before);
    ASSERT(ship.backup_battery < backup_before);
}

TEST(charge_tick_recharges)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    ship.phaser_charge[0] = 0.0f;
    bc_combat_charge_tick(&ship, cls, 1.0f, 1.0f);
    ASSERT(ship.phaser_charge[0] > 0.0f);
}

/* === Cloaking tests === */

/* Helper: cloak a ship and tick through the full transition to CLOAKED */
static void ship_do_full_cloak(bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    ASSERT(bc_cloak_start(ship, cls));
    bc_cloak_tick(ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT_EQ((int)ship->cloak_state, BC_CLOAK_CLOAKED);
}

TEST(cloak_full_cycle)
{
    /* BirdOfPrey (species 6) can cloak */
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    ASSERT(cls != NULL);
    ASSERT(cls->can_cloak);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);

    /* Start cloaking */
    ASSERT(bc_cloak_start(&ship, cls));
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_CLOAKING);
    ASSERT(ship.shield_hp[0] > 0.0f); /* shields preserved (functionally disabled) */

    /* It can fire until the cloak is up */
    ASSERT(bc_cloak_can_fire(&ship));
    /* Issue #192: cloak-up vulnerability window — shields stay ACTIVE for the
     * first ShieldDelay (1.0s) of the transition. */
    ASSERT(bc_cloak_shields_active(&ship));

    /* Tick through transition (exceeds ShieldDelay) → shields now inactive. */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_CLOAKED);
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Can't fire while cloaked */
    ASSERT(!bc_cloak_can_fire(&ship));

    /* Start decloaking */
    ASSERT(bc_cloak_stop(&ship));
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKING);

    /* Vulnerability window: visible and able to fire, but no shields */
    ASSERT(bc_cloak_can_fire(&ship));
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Tick through decloak transition (does NOT consume the post-decloak
     * ShieldDelay — that timer is armed on the completing tick). */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);

    /* Can fire again immediately, but Issue #192 decloak grace window keeps
     * shields down for the first ShieldDelay (1.0s) of full visibility. */
    ASSERT(bc_cloak_can_fire(&ship));
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Advance past the ShieldDelay grace window → shields re-enable. */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_SHIELD_DELAY + 0.1f);
    ASSERT(bc_cloak_shields_active(&ship));
}

/* A cloak turned round halfway takes as long to undo as it had come. */
TEST(cloak_can_be_reversed)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);
    ASSERT(bc_cloak_start(&ship, cls));
    bc_cloak_tick(&ship, 1.0f, 1.0f);
    ASSERT(bc_cloak_stop(&ship));
    bc_cloak_tick(&ship, 1.0f, 0.5f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKING);
    ASSERT(bc_cloak_start(&ship, cls));
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_CLOAKING);
    bc_cloak_tick(&ship, 1.0f, BC_CLOAK_TRANSITION_TIME - 0.4f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_CLOAKED);
}

TEST(cloak_auto_decloak_on_low_power)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);

    ship_do_full_cloak(&ship, cls);

    /* Drop efficiency below threshold → auto-decloak */
    bc_cloak_tick(&ship, /* cloak_efficiency */ BC_CLOAK_ENERGY_THRESHOLD - 0.01f,
                  /* dt */ 0.1f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKING);

    /* Vulnerability window: can fire, no shields */
    ASSERT(bc_cloak_can_fire(&ship));
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Complete decloak transition */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 0.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);

    /* Fully decloaked: can fire immediately. Issue #192 grace window keeps
     * shields down for the first ShieldDelay (1.0s) of full visibility. */
    ASSERT(bc_cloak_can_fire(&ship));
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Advance past the ShieldDelay grace window → shields re-enable. */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 0.0f,
                  /* dt */ BC_CLOAK_SHIELD_DELAY + 0.1f);
    ASSERT(bc_cloak_shields_active(&ship));
}

TEST(cloak_energy_loss_during_transition)
{
    /* Energy threshold only applies in CLOAKED state, not CLOAKING.
     * A ship losing power mid-transition completes cloaking first,
     * then auto-decloaks on the next tick. */
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);

    ASSERT(bc_cloak_start(&ship, cls));
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_CLOAKING);

    /* Low efficiency during CLOAKING — transition completes anyway */
    bc_cloak_tick(&ship, /* cloak_efficiency */ BC_CLOAK_ENERGY_THRESHOLD - 0.01f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_CLOAKED);

    /* Now in CLOAKED, low efficiency triggers auto-decloak */
    bc_cloak_tick(&ship, /* cloak_efficiency */ BC_CLOAK_ENERGY_THRESHOLD - 0.01f,
                  /* dt */ 0.1f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKING);
}

TEST(non_cloaker_cannot_cloak)
{
    /* Galaxy (species 3) has no cloak */
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(!cls->can_cloak);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    ASSERT(!bc_cloak_start(&ship, cls));
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);
}

TEST(cloak_prevents_phaser_fire)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);

    /* Verify can fire when decloaked */
    ASSERT(bc_combat_can_fire_phaser(&ship, cls, 0));

    /* It still can until the cloak is up */
    bc_cloak_start(&ship, cls);
    ASSERT(bc_combat_can_fire_phaser(&ship, cls, 0));

    /* Complete cloak, can't fire */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT(!bc_combat_can_fire_phaser(&ship, cls, 0));

    /* It can as soon as it starts to come down */
    bc_cloak_stop(&ship);
    ASSERT(bc_combat_can_fire_phaser(&ship, cls, 0));

    /* Complete decloak, now can fire */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT(bc_combat_can_fire_phaser(&ship, cls, 0));
}

TEST(phasers_charge_while_cloaked)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);

    ship.phaser_charge[0] = 0.0f;
    bc_cloak_start(&ship, cls);
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f); /* fully cloaked */

    bc_combat_charge_tick(&ship, cls, 1.0f, 5.0f);
    ASSERT(ship.phaser_charge[0] > 0.0f);
}

TEST(cloak_disabled_subsystem_prevents_cloak)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);

    /* Find and destroy the cloaking subsystem */
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, "cloak") == 0) {
            ship.subsystem_hp[i] = 0.0f;
            break;
        }
    }

    ASSERT(!bc_cloak_start(&ship, cls));
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);
}

/* === Tractor beam tests === */

TEST(tractor_engage_disengage)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3); /* Galaxy */
    ASSERT(cls->has_tractor);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    ASSERT(bc_combat_can_tractor(&ship, cls, 0));
    int ss = bc_combat_tractor_engage(&ship, cls, 0, 42);
    ASSERT(ss >= 0);
    ASSERT_EQ(ship.tractor_target_id, 42);

    /* Can't engage again while locked */
    ASSERT(!bc_combat_can_tractor(&ship, cls, 0));

    bc_combat_tractor_disengage(&ship);
    ASSERT_EQ(ship.tractor_target_id, -1);
    ASSERT(bc_combat_can_tractor(&ship, cls, 0));
}

TEST(tractor_applies_drag)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship, target;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    bc_ship_init(&target, cls, 2, bc_make_ship_id(1), 1, 1);

    /* Place target within tractor range */
    ship.pos = (bc_vec3_t){0, 0, 0};
    target.pos = (bc_vec3_t){10, 0, 0};
    bc_ship_set_speed(&ship, cls, cls->max_speed);

    bc_combat_tractor_engage(&ship, cls, 0, target.object_id);
    f32 orig_speed = ship.speed; /* == cls->max_speed */
    bc_combat_tractor_tick(&ship, &target, cls, 1.0f);
    ASSERT(ship.speed < orig_speed * 0.999f); /* meaningful speed reduction */
    ASSERT(ship.tractor_drag < 1.0f);         /* angular velocity reduced */

    /* Tractor drag only applies to the SOURCE ship; target is read-only
     * (only target->pos is used for range checking). */
    ASSERT(target.tractor_drag == 1.0f);
}

TEST(tractor_auto_releases_out_of_range)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship, target;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    bc_ship_init(&target, cls, 2, bc_make_ship_id(1), 1, 1);

    ship.pos = (bc_vec3_t){0, 0, 0};
    target.pos = (bc_vec3_t){200, 0, 0}; /* beyond max_damage_distance (100) */

    bc_combat_tractor_engage(&ship, cls, 0, target.object_id);
    bc_combat_tractor_tick(&ship, &target, cls, 1.0f);
    ASSERT_EQ(ship.tractor_target_id, -1); /* auto-released */
}

TEST(no_tractor_when_cloaked)
{
    /* BOP has both tractor and cloak */
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);

    if (cls->has_tractor) {
        ASSERT(bc_combat_can_tractor(&ship, cls, 0));
        bc_cloak_start(&ship, cls);
        ASSERT(!bc_combat_can_tractor(&ship, cls, 0));
    }
}

/* === Repair system tests === */

TEST(repair_heals_subsystem)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    /* Damage subsystem 0 */
    f32 orig = ship.subsystem_hp[0];
    ship.subsystem_hp[0] = orig * 0.1f; /* 10% HP */

    bc_repair_add(&ship, 0);
    ASSERT_EQ(ship.repair_count, 1);

    f32 before = ship.subsystem_hp[0];
    bc_repair_tick(&ship, cls, 1.0f, NULL, 0, NULL);
    ASSERT(ship.subsystem_hp[0] > before); /* healed */
}

TEST(repair_removes_when_full)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    /* Slightly damaged */
    f32 max_hp = cls->subsystems[0].max_condition;
    ship.subsystem_hp[0] = max_hp - 1.0f;

    bc_repair_add(&ship, 0);
    /* Repair for long time -> should fully heal and auto-remove */
    bc_repair_tick(&ship, cls, 100.0f, NULL, 0, NULL);
    ASSERT(ship.subsystem_hp[0] >= max_hp - 0.01f);
    ASSERT_EQ(ship.repair_count, 0); /* removed from queue */
}

/* A click in the engineering menu: to the end if a team is on it, else to the front. */
TEST(repair_clicks_reorder_the_queue)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    int teams = cls->num_repair_teams;
    ASSERT(teams > 0 && teams + 2 < cls->subsystem_count);
    for (int i = 0; i < teams + 2; i++) {
        ship.subsystem_hp[i] = 1.0f;
        bc_repair_add(&ship, (u8)i);
    }
    u8 waiting = (u8)(teams + 1);
    bc_repair_toggle(&ship, cls, waiting);
    ASSERT_EQ_INT(ship.repair_queue[0], waiting);
    ASSERT_EQ_INT(ship.repair_queue[1], 0);
    ASSERT_EQ_INT(ship.repair_queue[teams + 1], teams);
    bc_repair_tick(&ship, cls, 0.1f, NULL, 0, NULL);
    ASSERT(ship.subsystem_hp[waiting] > 1.0f);
    ASSERT(ship.subsystem_hp[teams] == 1.0f);

    bc_repair_toggle(&ship, cls, waiting);
    ASSERT_EQ_INT(ship.repair_queue[teams + 1], waiting);
    ASSERT_EQ_INT(ship.repair_queue[0], 0);
    bc_repair_toggle(&ship, cls, 60);           /* not on the list */
    ASSERT_EQ_INT(ship.repair_count, teams + 2);
}

TEST(data_that_does_not_fit_is_refused)
{
    static bc_game_registry_t reg;
    const char *path = "test_registry_too_many.json";
    for (int ships = BC_MAX_SHIPS; ships <= BC_MAX_SHIPS + 1; ships++) {
        FILE *f = fopen(path, "w");
        ASSERT(f != NULL);
        fputs("{\"ships\":[", f);
        for (int i = 0; i < ships; i++) fputs(i ? ",{}" : "{}", f);
        fputs("],\"projectiles\":[]}", f);
        fclose(f);
        bool loaded = bc_registry_load(&reg, path);
        remove(path);
        ASSERT(loaded == (ships == BC_MAX_SHIPS));
    }
}

TEST(repair_auto_queue_takes_anything_damaged)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    bc_repair_auto_queue(&ship, cls);
    ASSERT_EQ(ship.repair_count, 0);

    ship.subsystem_hp[1] -= 1.0f;       /* a scratch is enough */
    ship.subsystem_hp[2] = 0.0f;        /* beyond repair */
    bc_repair_auto_queue(&ship, cls);
    ASSERT_EQ(ship.repair_count, 1);
    ASSERT_EQ(ship.repair_queue[0], 1);
}

/* Destroyed systems at the head of the list must not keep the teams busy. */
TEST(destroyed_systems_take_no_repair_team)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);
    int gone = cls->num_repair_teams;
    ASSERT(gone > 0 && gone < cls->subsystem_count);
    for (int i = 0; i < gone; i++) {
        ASSERT(bc_repair_add(&ship, (u8)i));
        ship.subsystem_hp[i] = 0.0f;
    }
    f32 hurt = cls->subsystems[gone].max_condition * 0.1f;
    ship.subsystem_hp[gone] = hurt;
    ASSERT(bc_repair_add(&ship, (u8)gone));

    bc_repair_tick(&ship, cls, 0.1f, NULL, 0, NULL);
    ASSERT(ship.subsystem_hp[gone] > hurt);
    ASSERT_EQ(ship.repair_count, 1);
}

TEST(repair_no_duplicates)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    ASSERT(bc_repair_add(&ship, 0));
    ASSERT(!bc_repair_add(&ship, 0)); /* duplicate rejected */
    ASSERT_EQ(ship.repair_count, 1);
}

/* === Run all tests === */

TEST_MAIN_BEGIN()
    RUN(load_registry);
    RUN(load_registry_power);
    RUN(load_registry_power_modes);
    RUN(galaxy_stats);
    RUN(shuttle_stats);
    RUN(bop_cloak);
    RUN(sovereign_shields);
    RUN(all_ships_present);
    RUN(photon_torpedo);
    RUN(disruptor_unguided);
    RUN(kessok_disruptor_massive);
    RUN(all_projectiles_present);
    RUN(galaxy_subsystem_phaser);
    RUN(ship_init_galaxy);
    RUN(ship_init_all_types);
    RUN(subsystem_ids_use_owner_slot_range);
    RUN(systems_have_the_numbers_stock_gives_them);
    RUN(subsystem_ids_are_scoped_per_player_slot);
    RUN(ship_serialize_galaxy);
    RUN(ship_create_packet);
    RUN(move_tick_advances_position);
    RUN(copy_trails_a_turning_ship);
    RUN(engine_power_follows_damage_and_settings);
    RUN(speed_clamped_to_max);
    RUN(turn_toward_respects_rate);
    RUN(state_update_dirty_flags);
    RUN(state_update_speed_change);
    RUN(phaser_requires_min_charge);
    RUN(phaser_fire_resets_charge);
    RUN(cloaked_cannot_fire);
    RUN(torpedo_respects_cooldown);
    RUN(torpedo_type_switch_imposes_reload);
    RUN(shield_absorbs_damage);
    RUN(overflow_penetrates_hull);
    RUN(hull_zero_means_death);
    RUN(shield_recharge_tick);
    RUN(each_facing_recharges_by_itself);
    RUN(ships_fire_their_own_torpedoes);
    RUN(every_ship_has_the_originals_part_numbers);
    RUN(shields_switched_off_recharge_from_the_backup_battery);
    RUN(charge_tick_recharges);
    RUN(cloak_full_cycle);
    RUN(cloak_can_be_reversed);
    RUN(cloak_auto_decloak_on_low_power);
    RUN(cloak_energy_loss_during_transition);
    RUN(non_cloaker_cannot_cloak);
    RUN(cloak_prevents_phaser_fire);
    RUN(phasers_charge_while_cloaked);
    RUN(cloak_disabled_subsystem_prevents_cloak);
    RUN(tractor_engage_disengage);
    RUN(tractor_applies_drag);
    RUN(tractor_auto_releases_out_of_range);
    RUN(no_tractor_when_cloaked);
    RUN(repair_heals_subsystem);
    RUN(repair_removes_when_full);
    RUN(repair_clicks_reorder_the_queue);
    RUN(data_that_does_not_fit_is_refused);
    RUN(repair_auto_queue_takes_anything_damaged);
    RUN(destroyed_systems_take_no_repair_team);
    RUN(repair_no_duplicates);
TEST_MAIN_END()
