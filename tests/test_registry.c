#include "test_util.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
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

static bool subsystem_ids_follow_serialization_order(const bc_ship_state_t *ship,
                                                     const bc_ship_class_t *cls)
{
    i32 expected = ship->object_id + 1;
    const bc_ss_list_t *sl = &cls->ser_list;

    for (int i = 0; i < sl->count; i++) {
        int idx = sl->entries[i].hp_index;
        if (idx >= 0 && idx < cls->subsystem_count && idx < BC_MAX_SUBSYSTEMS) {
            if (ship->subsys_obj_id[idx] != expected) return false;
        }
        expected++;

        for (int c = 0; c < sl->entries[i].child_count; c++) {
            int cidx = sl->entries[i].child_hp_index[c];
            if (cidx >= 0 && cidx < cls->subsystem_count && cidx < BC_MAX_SUBSYSTEMS) {
                if (ship->subsys_obj_id[cidx] != expected) return false;
            }
            expected++;
        }
    }

    return true;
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

TEST(subsystem_ids_follow_serialization_order)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(2), 2, 1);
    bc_ship_assign_subsystem_ids(&ship, cls);

    ASSERT(subsystem_ids_in_slot_range(&ship, cls, 2));
    ASSERT(subsystem_ids_follow_serialization_order(&ship, cls));

    int repair_idx = find_subsystem_by_type(cls, "repair");
    ASSERT(repair_idx >= 0);
    ASSERT(ship.subsys_obj_id[repair_idx] > 0);
    ASSERT_EQ_INT(ship.repair_subsys_obj_id, ship.subsys_obj_id[repair_idx]);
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
    int len = bc_combat_fire_torpedo(&ship, cls, 0, -1, dir, buf, sizeof(buf));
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

    bc_combat_switch_torpedo_type(&ship, cls, 3); /* switch to quantum */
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

TEST(shield_dead_recharge_uses_backup_battery)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    int shield_ss = find_subsystem_by_type(cls, "shield");
    ASSERT(shield_ss >= 0);
    ship.subsystem_hp[shield_ss] = 0.0f; /* dead shield generator */

    ship.shield_hp[BC_SHIELD_FRONT] = cls->shield_hp[BC_SHIELD_FRONT] - 100.0f;
    ship.shield_hp[BC_SHIELD_REAR] = 0.0f; /* depleted facing should not recover */
    ship.backup_battery = 50.0f;

    f32 backup_before = ship.backup_battery;
    f32 front_before = ship.shield_hp[BC_SHIELD_FRONT];
    f32 rear_before = ship.shield_hp[BC_SHIELD_REAR];

    bc_combat_shield_tick(&ship, cls, 1.0f, 1.0f);

    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] > front_before);
    ASSERT(fabsf(ship.shield_hp[BC_SHIELD_REAR] - rear_before) < 0.01f);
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

TEST(cloak_shield_delay_absorption_and_recharge)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);
    const bc_vec3_t impact = {0, 1, 0};
    f32 hull = ship.hull_hp;
    f32 rate = cls->shield_recharge[BC_SHIELD_FRONT];
    ASSERT(rate > 0.0f);

    /* Leave room on every facing to avoid recharge redistribution. */
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++)
        ship.shield_hp[i] = 100.0f;

    ASSERT(bc_cloak_start(&ship, cls));
    ASSERT(!bc_cloak_can_fire(&ship));
    ASSERT(bc_cloak_shields_active(&ship));
    bc_cloak_tick(&ship, 1.0f, 0.75f);
    ASSERT(bc_cloak_shields_active(&ship));
    bc_combat_apply_damage(&ship, cls, 10.0f, 0.0f, impact, false, 1.0f);
    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] == 90.0f);
    ASSERT(ship.hull_hp == hull);

    bc_combat_shield_tick(&ship, cls, 1.0f, 0.25f);
    f32 shield = 90.0f + rate * 0.25f;
    ASSERT(fabsf(ship.shield_hp[BC_SHIELD_FRONT] - shield) < 0.001f);
    bc_cloak_tick(&ship, 1.0f, 0.25f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_CLOAKING);
    ASSERT(!bc_cloak_shields_active(&ship));
    bc_combat_apply_damage(&ship, cls, 10.0f, 0.0f, impact, false, 1.0f);
    bc_combat_shield_tick(&ship, cls, 1.0f, 0.25f);
    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] == shield);
    ASSERT(ship.hull_hp == hull - 10.0f);

    bc_cloak_tick(&ship, 1.0f, BC_CLOAK_TRANSITION_TIME - 1.0f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_CLOAKED);
    ASSERT(!bc_cloak_shields_active(&ship));
    ASSERT(bc_cloak_stop(&ship));
    ship.shield_hp[BC_SHIELD_REAR] = 0.0f;
    bc_combat_shield_tick(&ship, cls, 1.0f, BC_CLOAK_TRANSITION_TIME);
    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] == shield);
    ASSERT(ship.shield_hp[BC_SHIELD_REAR] == 0.0f);
    bc_cloak_tick(&ship, 1.0f, BC_CLOAK_TRANSITION_TIME);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);
    ASSERT(bc_cloak_can_fire(&ship));
    ASSERT(!bc_cloak_shields_active(&ship));
    ASSERT(ship.shield_hp[BC_SHIELD_REAR] == 1.0f);

    bc_cloak_tick(&ship, 1.0f, 0.75f);
    ASSERT(!bc_cloak_shields_active(&ship));
    bc_combat_apply_damage(&ship, cls, 10.0f, 0.0f, impact, false, 1.0f);
    bc_combat_shield_tick(&ship, cls, 1.0f, 0.25f);
    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] == shield);
    ASSERT(ship.shield_hp[BC_SHIELD_REAR] == 1.0f);
    ASSERT(ship.hull_hp == hull - 20.0f);

    bc_cloak_tick(&ship, 1.0f, 0.25f);
    ASSERT(bc_cloak_shields_active(&ship));
    bc_combat_apply_damage(&ship, cls, 10.0f, 0.0f, impact, false, 1.0f);
    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] == shield - 10.0f);
    ASSERT(ship.hull_hp == hull - 20.0f);
    bc_combat_shield_tick(&ship, cls, 1.0f, 0.25f);
    ASSERT(ship.shield_hp[BC_SHIELD_FRONT] > shield - 10.0f);
}

TEST(cloak_shield_delay_interrupted_transitions)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);

    ASSERT(bc_cloak_start(&ship, cls));
    bc_cloak_tick(&ship, 1.0f, 0.25f);
    ASSERT(bc_cloak_stop(&ship));
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKING);
    ASSERT(bc_cloak_shields_active(&ship));
    bc_cloak_tick(&ship, 1.0f, 0.75f);
    ASSERT(!bc_cloak_shields_active(&ship));

    bc_cloak_tick(&ship, 1.0f, BC_CLOAK_TRANSITION_TIME - 0.75f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);
    ASSERT(!bc_cloak_shields_active(&ship));
    bc_cloak_tick(&ship, 1.0f, 0.75f);
    ASSERT(bc_cloak_start(&ship, cls));
    ASSERT(!bc_cloak_shields_active(&ship));
    bc_cloak_tick(&ship, 1.0f, 0.25f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_CLOAKING);
    ASSERT(!bc_cloak_shields_active(&ship));
}

TEST(cloak_shield_delay_partial_ticks)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++)
        ship.shield_hp[i] = 100.0f;
    f32 rate = cls->shield_recharge[BC_SHIELD_FRONT];
    ASSERT(rate > 0.0f);

    /* Only the first quarter-second of this half-second tick is active. */
    ASSERT(bc_cloak_start(&ship, cls));
    bc_cloak_tick(&ship, 1.0f, 0.75f);
    bc_combat_shield_tick(&ship, cls, 1.0f, 0.5f);
    bc_cloak_tick(&ship, 1.0f, 0.5f);
    ASSERT(!bc_cloak_shields_active(&ship));
    f32 expected = 100.0f + rate * 0.25f;
    ASSERT(fabsf(ship.shield_hp[BC_SHIELD_FRONT] - expected) < 0.001f);

    bc_cloak_tick(&ship, 1.0f, BC_CLOAK_TRANSITION_TIME);
    ASSERT(bc_cloak_stop(&ship));
    bc_cloak_tick(&ship, 1.0f, BC_CLOAK_TRANSITION_TIME + 0.75f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Only the last quarter-second of this tick is active. */
    bc_combat_shield_tick(&ship, cls, 1.0f, 0.5f);
    bc_cloak_tick(&ship, 1.0f, 0.5f);
    ASSERT(bc_cloak_shields_active(&ship));
    expected += rate * 0.25f;
    ASSERT(fabsf(ship.shield_hp[BC_SHIELD_FRONT] - expected) < 0.001f);

    /* One tick can cover decloak completion and the entire delay. */
    ship_do_full_cloak(&ship, cls);
    ASSERT(bc_cloak_stop(&ship));
    ship.shield_hp[BC_SHIELD_FRONT] = 0.0f;
    f32 dt = BC_CLOAK_TRANSITION_TIME + 1.25f;
    bc_combat_shield_tick(&ship, cls, 1.0f, dt);
    bc_cloak_tick(&ship, 1.0f, dt);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);
    ASSERT(bc_cloak_shields_active(&ship));
    expected = 1.0f + rate * 0.25f;
    ASSERT(fabsf(ship.shield_hp[BC_SHIELD_FRONT] - expected) < 0.001f);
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
    ASSERT(ship.shield_hp[0] > 0.0f); /* shields preserved */

    /* Can't fire while cloaking */
    ASSERT(!bc_cloak_can_fire(&ship));
    ASSERT(bc_cloak_shields_active(&ship));

    /* Tick through transition */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_CLOAKED);

    /* Still can't fire while cloaked */
    ASSERT(!bc_cloak_can_fire(&ship));

    /* Start decloaking */
    ASSERT(bc_cloak_stop(&ship));
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKING);

    /* Vulnerability window: visible but no shields/weapons */
    ASSERT(!bc_cloak_can_fire(&ship));
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Tick through decloak transition */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);

    /* Weapons are ready immediately, shields only after their delay. */
    ASSERT(bc_cloak_can_fire(&ship));
    ASSERT(!bc_cloak_shields_active(&ship));
    bc_cloak_tick(&ship, 1.0f, 0.9f);
    ASSERT(bc_cloak_shields_active(&ship));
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

    /* Vulnerability window: can't fire, no shields */
    ASSERT(!bc_cloak_can_fire(&ship));
    ASSERT(!bc_cloak_shields_active(&ship));

    /* Complete decloak transition */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 0.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT_EQ((int)ship.cloak_state, BC_CLOAK_DECLOAKED);

    /* A forced decloak uses the same delay, with 0.1s already elapsed. */
    ASSERT(bc_cloak_can_fire(&ship));
    ASSERT(!bc_cloak_shields_active(&ship));
    bc_cloak_tick(&ship, 0.0f, 0.75f);
    ASSERT(!bc_cloak_shields_active(&ship));
    bc_cloak_tick(&ship, 0.0f, 0.15f);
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

    /* Cloak and verify can't fire */
    bc_cloak_start(&ship, cls);
    ASSERT(!bc_combat_can_fire_phaser(&ship, cls, 0));

    /* Complete cloak, still can't fire */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT(!bc_combat_can_fire_phaser(&ship, cls, 0));

    /* Decloak, still can't fire during transition */
    bc_cloak_stop(&ship);
    ASSERT(!bc_combat_can_fire_phaser(&ship, cls, 0));

    /* Complete decloak, now can fire */
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f);
    ASSERT(bc_combat_can_fire_phaser(&ship, cls, 0));
}

TEST(cloak_no_charge_while_cloaked)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 6);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 5, bc_make_ship_id(0), 0, 0);

    ship.phaser_charge[0] = 0.0f;
    bc_cloak_start(&ship, cls);
    bc_cloak_tick(&ship, /* cloak_efficiency */ 1.0f,
                  /* dt */ BC_CLOAK_TRANSITION_TIME + 0.1f); /* fully cloaked */

    bc_combat_charge_tick(&ship, cls, 1.0f, 5.0f);
    ASSERT(ship.phaser_charge[0] == 0.0f); /* no recharge while cloaked */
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
    bc_repair_tick(&ship, cls, 1.0f);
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
    bc_repair_tick(&ship, cls, 100.0f);
    ASSERT(ship.subsystem_hp[0] >= max_hp - 0.01f);
    ASSERT_EQ(ship.repair_count, 0); /* removed from queue */
}

static int repair_event_count;
static bool repair_events_reliable;
static u8 repair_event_payloads[3][21];

static void capture_repair_event(const u8 *payload, int len, bool reliable)
{
    int index = repair_event_count++;
    repair_events_reliable = repair_events_reliable && reliable;
    if (index < 3 && len == 21)
        memcpy(repair_event_payloads[index], payload, sizeof(repair_event_payloads[index]));
}

TEST(repair_tick_sends_terminal_events_once)
{
    static const bc_ship_class_t cls = {
        .max_repair_points = 10.0f,
        .num_repair_teams = 1,
        .subsystem_count = 5,
        .subsystems = {
            { .type = "repair", .max_condition = 100.0f },
            { .max_condition = 100.0f },
            { .max_condition = 100.0f },
            { .max_condition = 100.0f },
            { .max_condition = 100.0f },
        },
    };
    static const u8 expected[3][21] = {
        { 0x06, 0x0C, 1, 0, 0, 0x75, 0, 0x80, 0,
          0x34, 0x12, 0, 0x40, 0x35, 0x12, 0, 0x40, 0x35, 0x12, 0, 0x40 },
        { 0x06, 0x0C, 1, 0, 0, 0x74, 0, 0x80, 0,
          0x34, 0x12, 0, 0x40, 0x36, 0x12, 0, 0x40, 0x36, 0x12, 0, 0x40 },
        { 0x06, 0x0C, 1, 0, 0, 0x75, 0, 0x80, 0,
          0x34, 0x12, 0, 0x40, 0x38, 0x12, 0, 0x40, 0x38, 0x12, 0, 0x40 },
    };
    bc_ship_state_t ship = {
        .alive = true,
        .subsystem_hp = { 100.0f, 0.0f, 95.0f, 10.0f, 0.0f },
        .repair_subsys_obj_id = 0x40001234,
        .subsys_obj_id = { 0x40001234, 0x40001235, 0x40001236, 0x40001237, 0x40001238 },
    };
    ASSERT(bc_repair_add(&ship, 1));
    ASSERT(bc_repair_add(&ship, 2));
    ASSERT(bc_repair_add(&ship, 3));
    ASSERT(bc_repair_add(&ship, 4));
    repair_event_count = 0;
    repair_events_reliable = true;
    memset(repair_event_payloads, 0, sizeof(repair_event_payloads));

    bc_repair_tick_with_events(&ship, &cls, 1.0f, capture_repair_event);
    ASSERT_EQ_INT(repair_event_count, 3);
    ASSERT(repair_events_reliable);
    ASSERT(memcmp(repair_event_payloads, expected, sizeof(expected)) == 0);
    ASSERT(ship.subsystem_hp[1] == 0.0f && ship.subsystem_hp[4] == 0.0f);
    ASSERT(ship.subsystem_hp[2] == 100.0f);
    ASSERT(ship.subsystem_hp[3] == 10.0f);
    ASSERT_EQ_INT(ship.repair_count, 1);
    ASSERT_EQ_INT(ship.repair_queue[0], 3);

    bc_repair_tick_with_events(&ship, &cls, 1.0f, capture_repair_event);
    ASSERT_EQ_INT(repair_event_count, 3);
    ASSERT_EQ_INT(ship.repair_count, 1);
    ASSERT(ship.subsystem_hp[3] == 20.0f);
}

TEST(repair_auto_queue_disabled)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 2, bc_make_ship_id(0), 0, 0);

    /* Damage a subsystem below disabled threshold */
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (cls->subsystems[i].disabled_pct > 0.0f) {
            f32 threshold = cls->subsystems[i].max_condition *
                            (1.0f - cls->subsystems[i].disabled_pct);
            ship.subsystem_hp[i] = threshold - 1.0f;
            break;
        }
    }

    bc_repair_auto_queue(&ship, cls);
    ASSERT(ship.repair_count > 0);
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
    RUN(subsystem_ids_follow_serialization_order);
    RUN(subsystem_ids_are_scoped_per_player_slot);
    RUN(ship_serialize_galaxy);
    RUN(ship_create_packet);
    RUN(move_tick_advances_position);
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
    RUN(shield_dead_recharge_uses_backup_battery);
    RUN(charge_tick_recharges);
    RUN(cloak_shield_delay_absorption_and_recharge);
    RUN(cloak_shield_delay_interrupted_transitions);
    RUN(cloak_shield_delay_partial_ticks);
    RUN(cloak_full_cycle);
    RUN(cloak_auto_decloak_on_low_power);
    RUN(cloak_energy_loss_during_transition);
    RUN(non_cloaker_cannot_cloak);
    RUN(cloak_prevents_phaser_fire);
    RUN(cloak_no_charge_while_cloaked);
    RUN(cloak_disabled_subsystem_prevents_cloak);
    RUN(tractor_engage_disengage);
    RUN(tractor_applies_drag);
    RUN(tractor_auto_releases_out_of_range);
    RUN(no_tractor_when_cloaked);
    RUN(repair_heals_subsystem);
    RUN(repair_removes_when_full);
    RUN(repair_tick_sends_terminal_events_once);
    RUN(repair_auto_queue_disabled);
    RUN(repair_no_duplicates);
TEST_MAIN_END()
