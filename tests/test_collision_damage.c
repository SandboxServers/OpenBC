/*
 * test_collision_damage.c -- what a CollisionEffect (0x15) does to a ship.
 *
 * The packets are captured from stock clients. All of them are head-on hits:
 * the contact points lie almost straight ahead of the reporting ship. For the
 * three in STOCK_HITS the stock server's answer was captured as well.
 */
#include "test_util.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/ship_data.h"
#include "openbc/ship_power.h"
#include "openbc/ship_state.h"

#include <math.h>
#include <string.h>

static bc_game_registry_t g_reg;

/* One contact, force 1281.02 */
static const u8 HEAD_ON_1[] = {
    0x15, 0x24, 0x81, 0x00, 0x00, 0x50, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xFF, 0xFF, 0xFF, 0x3F, 0x01, 0x0D, 0x7E, 0x00, 0xD9, 0xBB, 0x20, 0xA0, 0x44
};
/* Two contacts, force 927.05 */
static const u8 HEAD_ON_2[] = {
    0x15, 0x24, 0x81, 0x00, 0x00, 0x50, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xFF, 0xFF, 0xFF, 0x3F, 0x02, 0x0F, 0x7E, 0x00, 0xDA, 0x00, 0x7E, 0xFF, 0xD8,
    0x51, 0xC3, 0x67, 0x44
};
/* Full-speed hits on an asteroid, and which systems the stock server's next
 * health updates showed at zero. Every other system stayed at full, and so did
 * the shield generator and its six shields.
 *
 * Single phaser banks are left out here: see the_right_banks_are_lost. */
typedef struct {
    int         species;
    int         len;
    u8          pkt[30];
    const char *lost[8];
    const char *extra;      /* we lose this one, stock did not */
} stock_hit_t;

static const stock_hit_t STOCK_HITS[] = {
    { 3, 30, {   /* Galaxy, force 1453.24, two contacts */
        0x15, 0x24, 0x81, 0x00, 0x00, 0x50, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xFF, 0xFF, 0xFF, 0x3F, 0x02, 0xC7, 0x70, 0x0B, 0xB4, 0x1C, 0x7B, 0x06, 0xA6,
        0xD2, 0xA7, 0xB5, 0x44 },
      { "Hull", "Bridge", "Torpedoes", "Phasers", "Tractors", "Forward Tractor 1" },
      "Forward Tractor 2" },
    { 5, 30, {   /* Sovereign, force 1492.69, two contacts */
        0x15, 0x24, 0x81, 0x00, 0x00, 0x50, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x22, 0x00, 0x00, 0x40, 0x02, 0xDD, 0x79, 0x03, 0xBA, 0x30, 0x75, 0x00, 0xA9,
        0x15, 0x96, 0xBA, 0x44 },
      { "Hull", "Bridge", "Sensor Array", "Torpedoes", "Phasers", "Tractors",
        "Forward Tractor 1", "Forward Tractor 2" },
      NULL },
    { 4, 26, {   /* Nebula, force 1062.45, one contact; the hull survived it */
        0x15, 0x24, 0x81, 0x00, 0x00, 0x50, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x44, 0x00, 0x00, 0x40, 0x01, 0xE9, 0x7C, 0x05, 0xAD, 0x78, 0xCE, 0x84, 0x44 },
      { "Bridge", "Torpedoes", "Phasers", "Tractors", "Forward Tractor" },
      NULL },
};
#define STOCK_HIT_COUNT ((int)(sizeof(STOCK_HITS) / sizeof(STOCK_HITS[0])))

static bc_vec3_t contact_point(const bc_ship_class_t *cls,
                               const bc_hull_point_t *c)
{
    f32 k = cls->radius * ((f32)c->distance / 255.0f) / 127.0f;
    bc_vec3_t p = { (f32)c->dir_x * k, (f32)c->dir_y * k, (f32)c->dir_z * k };
    return p;
}

static f32 apply(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                 const bc_collision_event_t *ev)
{
    bc_vec3_t pts[BC_COLLISION_MAX_CONTACTS];
    int n = ev->contact_count < BC_COLLISION_MAX_CONTACTS
          ? ev->contact_count : BC_COLLISION_MAX_CONTACTS;
    for (int i = 0; i < n; i++) pts[i] = contact_point(cls, &ev->contacts[i]);
    return bc_combat_apply_collision(ship, cls, ev->collision_force,
                                     pts, n);
}

/* Name of a top-level system. The registry keeps none for the weapon groups. */
static const char *entry_name(const bc_ship_class_t *cls, const bc_ss_entry_t *entry)
{
    f32 max;
    const bc_subsystem_def_t *part = bc_ship_part(cls, entry->hp_index, &max);
    if (!part) return "?";
    if (entry->hp_index < cls->subsystem_count) return part->name;
    if (strcmp(part->type, "torpedo_tube") == 0) return "Torpedoes";
    return strcmp(part->type, "tractor_beam") == 0 ? "Tractors" : "Phasers";
}

static bool in_list(const char *const *list, int n, const char *name)
{
    for (int i = 0; i < n && list[i]; i++) {
        if (strcmp(list[i], name) == 0) return true;
    }
    return false;
}

/* One system after a stock hit: at zero if stock showed it at zero, else full */
static bool matches_stock(const stock_hit_t *hit, const bc_ship_state_t *ship,
                          const char *name, int hp_index, f32 max)
{
    f32 hp = ship->subsystem_hp[hp_index];
    if (hit->extra && strcmp(hit->extra, name) == 0) return true;
    bool lost = in_list(hit->lost, 8, name);
    if (strcmp(name, "Hull") == 0 && !lost) return hp > 0.0f && hp < max;
    if (lost ? hp == 0.0f : hp == max) return true;
    printf("    species %d: %s has %.0f of %.0f, stock %s it\n",
           hit->species, name, hp, max, lost ? "lost" : "kept");
    return false;
}

TEST(registry_loads)
{
    ASSERT(bc_registry_load_dir(&g_reg, "data/vanilla-1.1"));
}

TEST(captured_contacts_are_parsed)
{
    bc_collision_event_t ev;
    ASSERT(bc_parse_collision_effect(HEAD_ON_2, (int)sizeof(HEAD_ON_2), &ev));
    ASSERT_EQ_INT(2, ev.contact_count);
    ASSERT_EQ_INT(0x0F, ev.contacts[0].dir_x);
    ASSERT_EQ_INT(0x7E, ev.contacts[0].dir_y);
    ASSERT_EQ_INT(0xDA, ev.contacts[0].distance);
    ASSERT_EQ_INT(-1, ev.contacts[1].dir_z);
    ASSERT_EQ_INT(0xD8, ev.contacts[1].distance);
    ASSERT(fabsf(ev.collision_force - 927.05f) < 0.01f);
}

TEST(extra_contacts_are_bounded)
{
    /* 255 contacts: the stored list stays in bounds and the force is found. */
    u8 pkt[18 + 255 * 4 + 4];
    memset(pkt, 0x11, sizeof(pkt));
    memcpy(pkt, HEAD_ON_1, 17);
    pkt[17] = 255;
    f32 force = 1000.0f;
    memcpy(pkt + 18 + 255 * 4, &force, sizeof(force));

    bc_collision_event_t ev;
    ASSERT(bc_parse_collision_effect(pkt, (int)sizeof(pkt), &ev));
    ASSERT_EQ_INT(255, ev.contact_count);
    ASSERT(fabsf(ev.collision_force - 1000.0f) < 0.01f);
    ASSERT(!bc_parse_collision_effect(pkt, (int)sizeof(pkt) - 1, &ev));
}

TEST(stock_hits_destroy_the_same_systems)
{
    for (int h = 0; h < STOCK_HIT_COUNT; h++) {
        const stock_hit_t *hit = &STOCK_HITS[h];
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, hit->species);
        ASSERT(cls != NULL);
        bc_collision_event_t ev;
        ASSERT(bc_parse_collision_effect(hit->pkt, hit->len, &ev));

        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
        ASSERT(apply(&ship, cls, &ev) > 0.0f);
        const bc_ss_list_t *sl = &cls->ser_list;
        int wrong = 0;
        for (int e = 0; e < sl->count; e++) {
            const bc_ss_entry_t *entry = &sl->entries[e];
            if (!matches_stock(hit, &ship, entry_name(cls, entry),
                               entry->hp_index, entry->max_condition))
                wrong++;
            for (int c = 0; c < entry->child_count; c++) {
                int idx = entry->child_hp_index[c];
                if (idx < cls->subsystem_count &&
                    strcmp(cls->subsystems[idx].type, "phaser") == 0) continue;
                if (idx < cls->subsystem_count &&
                    !matches_stock(hit, &ship, cls->subsystems[idx].name, idx,
                                   cls->subsystems[idx].max_condition))
                    wrong++;
            }
        }
        ASSERT_EQ_INT(0, wrong);
        ASSERT(!ship.alive);
    }
}

TEST(collisions_never_touch_the_shields)
{
    for (int s = 0; s < g_reg.ship_count; s++) {
        const bc_ship_class_t *cls = &g_reg.ships[s];
        for (int h = 0; h < STOCK_HIT_COUNT; h++) {
            bc_collision_event_t ev;
            ASSERT(bc_parse_collision_effect(STOCK_HITS[h].pkt, STOCK_HITS[h].len, &ev));
            bc_ship_state_t ship;
            bc_ship_init(&ship, cls, s, bc_make_ship_id(0), 0, 0);
            ASSERT(apply(&ship, cls, &ev) > 0.0f);
            ASSERT(memcmp(ship.shield_hp, cls->shield_hp, sizeof(ship.shield_hp)) == 0);
        }
    }
}

/* The Nebula died from losing its bridge, with hull left. Stock then showed its
 * hull at 1C, 0F, 02 and 0 of FF: a dying ship loses 5% of its hull at a time. */
TEST(dying_ship_burns_down_like_stock)
{
    static const u8 shown[] = { 0x1C, 0x0F, 0x02, 0x00, 0x00 };
    const stock_hit_t *hit = &STOCK_HITS[2];
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, hit->species);
    ASSERT(cls != NULL);
    bc_collision_event_t ev;
    ASSERT(bc_parse_collision_effect(hit->pkt, hit->len, &ev));
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    apply(&ship, cls, &ev);
    ASSERT(!ship.alive);

    bc_ship_start_dying(&ship, cls, 9.5f);
    for (int i = 0; i < (int)sizeof(shown); i++) {
        /* Clients still get health for a dying ship: byte 11 is the hull. */
        bc_ship_dying_tick(&ship, cls, i == 0 ? 0.1f : BC_DYING_STEP_SEC);
        u8 buf[128], next = 0;
        ASSERT(bc_ship_build_health_update(&ship, cls, 1.0f, 0, &next, true,
                                           buf, (int)sizeof(buf)) > 11);
        ASSERT_EQ_INT(shown[i], buf[11]);
    }

    ASSERT(ship.dying_time > 0.0f);
    for (int i = 0; i < 100; i++) bc_ship_dying_tick(&ship, cls, 0.1f);
    ASSERT(ship.dying_time == 0.0f);
}

/* The original's host goes on damaging a ship that is already burning: a rammer's
 * wreck, still pressed against the other, reads no hull within a second of dying. */
TEST(a_wreck_is_still_hurt_by_what_it_touches)
{
    const stock_hit_t *hit = &STOCK_HITS[2];
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, hit->species);
    ASSERT(cls != NULL);
    bc_collision_event_t ev;
    ASSERT(bc_parse_collision_effect(hit->pkt, hit->len, &ev));
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    apply(&ship, cls, &ev);
    ASSERT(!ship.alive);
    f32 left = ship.hull_hp;
    ASSERT(left > 0.0f);

    ASSERT(apply(&ship, cls, &ev) == 0.0f);     /* not yet burning: nothing */
    bc_ship_start_dying(&ship, cls, 9.5f);
    ASSERT(apply(&ship, cls, &ev) > 0.0f);
    ASSERT(ship.hull_hp < left);
    ASSERT(!ship.alive);
}

/* So is a torpedo's: the original's damage does not ask whether the ship is burning. */
TEST(a_torpedo_still_hurts_a_wreck)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, STOCK_HITS[2].species);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    ship.alive = false;
    bc_vec3_t from = { 0.0f, 1.0f, 0.0f }, at = { 0.0f, cls->radius, 0.0f };
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) ship.shield_hp[i] = 0.0f;

    f32 left = ship.hull_hp;
    bc_combat_apply_torpedo(&ship, cls, 500.0f, 0.3f, from, at);
    ASSERT(ship.hull_hp == left);               /* gone, not burning: nothing */
    bc_ship_start_dying(&ship, cls, 9.5f);
    bc_combat_apply_torpedo(&ship, cls, 500.0f, 0.3f, from, at);
    ASSERT(ship.hull_hp < left);
    ASSERT(!ship.alive);
}

TEST(each_side_has_its_own_shield)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 1);
    ASSERT(cls != NULL);
    static const struct { bc_vec3_t at; int facing; } sides[] = {
        { {  0,  1,  0 }, BC_SHIELD_FRONT },  { {  0, -1,  0 }, BC_SHIELD_REAR },
        { {  0,  0,  1 }, BC_SHIELD_TOP },    { {  0,  0, -1 }, BC_SHIELD_BOTTOM },
        { {  1,  0,  0 }, BC_SHIELD_RIGHT },  { { -1,  0,  0 }, BC_SHIELD_LEFT },
    };
    for (int i = 0; i < 6; i++) {
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
        bc_combat_apply_damage_local(&ship, cls, 100.0f, 0.0f, sides[i].at, false, 1.0f);
        ASSERT(ship.shield_hp[sides[i].facing] < cls->shield_hp[sides[i].facing]);

        /* World space, unrotated ship: same axes. */
        ASSERT_EQ_INT(sides[i].facing, bc_combat_shield_facing(&ship, sides[i].at));
    }

    /* Ship turned to face +X: something at world +X is now ahead of it, and
     * something at world -Y is to starboard. */
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    ship.fwd = (bc_vec3_t){ 1.0f, 0.0f, 0.0f };
    ASSERT_EQ_INT(BC_SHIELD_FRONT,
                  bc_combat_shield_facing(&ship, (bc_vec3_t){ 1.0f, 0.0f, 0.0f }));
    ASSERT_EQ_INT(BC_SHIELD_RIGHT,
                  bc_combat_shield_facing(&ship, (bc_vec3_t){ 0.0f, -1.0f, 0.0f }));
}

TEST(same_report_gives_same_damage_anywhere)
{
    bc_collision_event_t ev;
    ASSERT(bc_parse_collision_effect(HEAD_ON_1, (int)sizeof(HEAD_ON_1), &ev));
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 1);
    ASSERT(cls != NULL);

    bc_ship_state_t a, b;
    bc_ship_init(&a, cls, 0, bc_make_ship_id(0), 0, 0);
    bc_ship_init(&b, cls, 0, bc_make_ship_id(0), 0, 0);
    b.pos = (bc_vec3_t){ 900.0f, -300.0f, 40.0f };
    b.fwd = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    b.up  = (bc_vec3_t){ 1.0f, 0.0f, 0.0f };

    apply(&a, cls, &ev);
    apply(&b, cls, &ev);
    ASSERT(a.hull_hp == b.hull_hp);
    ASSERT(memcmp(a.subsystem_hp, b.subsystem_hp, sizeof(a.subsystem_hp)) == 0);
    ASSERT(memcmp(a.shield_hp, b.shield_hp, sizeof(a.shield_hp)) == 0);
}

/* Which phaser banks the stock server took from each ship, in the order it lists
 * them: L = lost, K = kept, k = kept, but we take it. Those lie less than half a unit
 * inside the reach of a contact. Stock works the damage out a frame after the hit, when
 * a ship at full speed has moved and turned a little. In rams without that, all banks
 * agree. */
TEST(the_right_banks_are_lost)
{
    static const char *const banks[3] = { "KLLKLLLK", "KLLLLLLL", "KLLKKLLK" };
    for (int h = 0; h < 3; h++) {
        const stock_hit_t *hit = &STOCK_HITS[h];
        const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, hit->species);
        ASSERT(cls != NULL);
        bc_collision_event_t ev;
        ASSERT(bc_parse_collision_effect(hit->pkt, hit->len, &ev));
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
        apply(&ship, cls, &ev);

        char got[9] = "";
        int n = 0;
        for (int e = 0; e < cls->ser_list.count; e++) {
            const bc_ss_entry_t *entry = &cls->ser_list.entries[e];
            for (int c = 0; c < entry->child_count && n < 8; c++) {
                int hp = entry->child_hp_index[c];
                if (hp < cls->subsystem_count &&
                    strcmp(cls->subsystems[hp].type, "phaser") == 0)
                    got[n++] = ship.subsystem_hp[hp] == 0.0f ? 'L' : 'K';
            }
        }
        printf("    %s: %s, stock %s\n", cls->name, got, banks[h]);
        ASSERT_EQ_INT(8, n);
        for (int i = 0; i < n; i++)
            ASSERT(got[i] == (banks[h][i] == 'K' ? 'K' : 'L'));
    }
}

TEST(contacts_share_the_force)
{
    bc_collision_event_t ev;
    ASSERT(bc_parse_collision_effect(HEAD_ON_2, (int)sizeof(HEAD_ON_2), &ev));
    ev.collision_force = 480.0f;
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);

    /* 480 / 120 / 2 x 900 + 500, more than a forward tractor's 1500 */
    ASSERT(fabsf(apply(&ship, cls, &ev) - 2300.0f) < 0.5f);
    ASSERT(ship.alive);

    /* Everything the first contact reached took 2300. The hull then takes what the
     * systems lost to it could not absorb from the second. */
    bc_ship_state_t first;
    bc_ship_init(&first, cls, 0, bc_make_ship_id(0), 0, 0);
    ev.contact_count = 1;
    ev.collision_force = 240.0f;
    ASSERT(fabsf(apply(&first, cls, &ev) - 2300.0f) < 0.5f);
    ev.contact_count = 2;
    f32 left = 0.0f;
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
        f32 max = 0.0f;
        if (!bc_ship_part(cls, i, &max)) continue;
        if (first.subsystem_hp[i] == 0.0f && max < 2300.0f) left += 2300.0f - max;
    }
    ASSERT(left > 0.0f);
    ASSERT(fabsf(cls->hull_hp - ship.hull_hp - 2300.0f - left) < 1.0f);

    /* A gentle hit destroys nothing, so its second contact does nothing. */
    ev.collision_force = 24.0f;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    ASSERT(fabsf(apply(&ship, cls, &ev) - 590.0f) < 0.5f);
    ASSERT(fabsf(cls->hull_hp - ship.hull_hp - 590.0f) < 0.5f);

    /* Barely touching: the raw figure is the damage. */
    ev.collision_force = 1.2f;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    ASSERT(fabsf(apply(&ship, cls, &ev) - 0.005f) < 0.0001f);
}

TEST(hidden_systems_are_never_hit)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    int hidden = 0;
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (cls->subsystems[i].is_targetable) continue;
        hidden++;
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
        bc_combat_apply_collision(&ship, cls, 200.0f, &cls->subsystems[i].position, 1);
        ASSERT(ship.subsystem_hp[i] == cls->subsystems[i].max_condition);
    }
    ASSERT(hidden > 0);
}

/* Stock showed all three weapon groups at zero after every kill. */
TEST(weapon_groups_go_with_the_ship)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    bc_vec3_t far_ahead = { 0.0f, 1000.0f, 0.0f };
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    for (int hits = 0; hits < 2; hits++) {
        int groups = 0;
        for (int i = cls->subsystem_count; i < BC_MAX_SUBSYSTEMS; i++) {
            f32 max = 0.0f;
            if (bc_ship_own_part(cls, i) || !bc_ship_part(cls, i, &max)) continue;
            groups++;
            ASSERT(ship.subsystem_hp[i] == (ship.alive ? max : 0.0f));
        }
        ASSERT_EQ_INT(3, groups);
        bc_combat_apply_collision(&ship, cls, 100000.0f, &far_ahead, 1);
        ASSERT(!ship.alive);
    }
}

/* Clients are shown the hull's subsystem slot; the server decides death from
 * hull_hp. They have to be the same number. */
TEST(shown_hull_is_the_real_hull)
{
    for (int s = 0; s < g_reg.ship_count; s++) {
        const bc_ship_class_t *cls = &g_reg.ships[s];
        int hull = bc_ship_hull_index(cls);
        ASSERT(hull >= 0);
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, s, bc_make_ship_id(0), 0, 0);
        bc_ship_assign_subsystem_ids(&ship, cls);
        ASSERT(ship.hull_hp == ship.subsystem_hp[hull]);
        for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) ship.shield_hp[i] = 0.0f;

        /* A hit well away from every subsystem goes to the hull alone. */
        bc_vec3_t far_ahead = { 0.0f, 1000.0f, 0.0f };
        bc_combat_apply_damage_local(&ship, cls, cls->hull_hp * 0.5f, 0.1f,
                                     far_ahead, false, 1.0f);
        ASSERT(fabsf(ship.hull_hp - cls->hull_hp * 0.5f) < 1.0f);
        ASSERT(ship.hull_hp == ship.subsystem_hp[hull]);

        /* Hull is the first system; its condition is the first byte after the
         * 0x1C header (opcode, id, time, flags) and the start index. */
        u8 buf[128], next = 0;
        int len = bc_ship_build_health_update(&ship, cls, 1.0f, 0, &next, true,
                                              buf, (int)sizeof(buf));
        ASSERT(len > 11);
        ASSERT(buf[11] == 0x7F || buf[11] == 0x80);

        bc_repair_add(&ship, (u8)hull);
        bc_repair_tick(&ship, cls, 1.0f, NULL, 0, NULL);
        ASSERT(ship.hull_hp == ship.subsystem_hp[hull]);
    }
}

TEST(ship_dies_with_its_first_critical_system)
{
    for (int s = 0; s < g_reg.ship_count; s++) {
        const bc_ship_class_t *cls = &g_reg.ships[s];
        if (cls->server_only) continue;     /* the starbase takes no collision damage */
        bc_collision_event_t ev;
        ASSERT(bc_parse_collision_effect(HEAD_ON_1, (int)sizeof(HEAD_ON_1), &ev));
        ev.collision_force = cls->mass;     /* 1400 damage a hit */
        bc_ship_state_t ship;
        bc_ship_init(&ship, cls, s, bc_make_ship_id(0), 0, 0);
        int hull = bc_ship_hull_index(cls);

        for (int hits = 0; ship.alive && hits < 100; hits++) {
            apply(&ship, cls, &ev);
            ASSERT(ship.hull_hp == ship.subsystem_hp[hull]);
            bool lost = false;
            for (int i = 0; i < cls->subsystem_count; i++) {
                if (cls->subsystems[i].is_critical && ship.subsystem_hp[i] <= 0.0f)
                    lost = true;
            }
            ASSERT(ship.alive == !lost);
        }
        ASSERT(!ship.alive);
    }
}

/* Repairing the bridge used to overwrite the hull with the bridge's health. */
TEST(repairing_the_bridge_leaves_the_hull_alone)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    int bridge = -1;
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].name, "Bridge") == 0) bridge = i;
    }
    ASSERT(bridge >= 0);
    ship.subsystem_hp[bridge] = 1000.0f;
    ASSERT(bc_repair_add(&ship, (u8)bridge));
    bc_repair_tick(&ship, cls, 1.0f, NULL, 0, NULL);
    ASSERT(ship.subsystem_hp[bridge] > 1000.0f);
    ASSERT(ship.hull_hp == cls->hull_hp);
}

/* A weapon group ("Phasers") has health of its own and must be repairable. */
TEST(damaged_weapon_groups_are_repaired)
{
    const bc_ship_class_t *cls = bc_registry_find_ship(&g_reg, 3);
    ASSERT(cls != NULL);
    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 0, 0);
    int groups = 0;
    for (int i = cls->subsystem_count; i < BC_MAX_SUBSYSTEMS; i++) {
        f32 max = 0.0f;
        if (bc_ship_own_part(cls, i) || !bc_ship_part(cls, i, &max) || max <= 0.0f)
            continue;
        groups++;
        ship.subsystem_hp[i] = max * 0.1f;
        bc_repair_auto_queue(&ship, cls);
        ASSERT_EQ_INT(1, ship.repair_count);
        for (int t = 0; t < 10000 && ship.repair_count > 0; t++)
            bc_repair_tick(&ship, cls, 1.0f, NULL, 0, NULL);
        ASSERT(ship.subsystem_hp[i] == max);
    }
    ASSERT_EQ_INT(3, groups);
}

TEST_MAIN_BEGIN()
    RUN(registry_loads);
    RUN(captured_contacts_are_parsed);
    RUN(extra_contacts_are_bounded);
    RUN(stock_hits_destroy_the_same_systems);
    RUN(collisions_never_touch_the_shields);
    RUN(dying_ship_burns_down_like_stock);
    RUN(a_wreck_is_still_hurt_by_what_it_touches);
    RUN(a_torpedo_still_hurts_a_wreck);
    RUN(each_side_has_its_own_shield);
    RUN(same_report_gives_same_damage_anywhere);
    RUN(the_right_banks_are_lost);
    RUN(contacts_share_the_force);
    RUN(hidden_systems_are_never_hit);
    RUN(weapon_groups_go_with_the_ship);
    RUN(shown_hull_is_the_real_hull);
    RUN(ship_dies_with_its_first_critical_system);
    RUN(repairing_the_bridge_leaves_the_hull_alone);
    RUN(damaged_weapon_groups_are_repaired);
TEST_MAIN_END()
