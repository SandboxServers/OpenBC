#include "test_util.h"

#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/ship_power.h"
#include "openbc/game_builders.h"
#include "openbc/buffer.h"
#include "openbc/combat.h"
#include "openbc/game_events.h"
#include "openbc/opcodes.h"

#include <math.h>
#include <string.h>

static int find_first_powered_entry(const bc_ship_class_t *cls)
{
    for (int i = 0; i < cls->ser_list.count; i++) {
        if (cls->ser_list.entries[i].format == BC_SS_FORMAT_POWERED)
            return i;
    }
    return -1;
}

static const bc_ship_class_t *pick_ship_with_power(const bc_game_registry_t *reg,
                                                   int *entry_idx_out)
{
    for (int i = 0; i < reg->ship_count; i++) {
        int entry = find_first_powered_entry(&reg->ships[i]);
        if (entry >= 0) {
            *entry_idx_out = entry;
            return &reg->ships[i];
        }
    }
    *entry_idx_out = -1;
    return NULL;
}

static int build_single_entry_power_update(const bc_ship_state_t *ship,
                                           const bc_ship_class_t *cls,
                                           int entry_idx,
                                           u8 power_byte,
                                           u8 *out,
                                           int out_size)
{
    const bc_ss_entry_t *e = &cls->ser_list.entries[entry_idx];
    if (e->format != BC_SS_FORMAT_POWERED) return -1;

    u8 fields[128];
    bc_buffer_t fb;
    bc_buf_init(&fb, fields, sizeof(fields));

    if (!bc_buf_write_u8(&fb, (u8)entry_idx)) return -1; /* start_idx */
    if (!bc_buf_write_u8(&fb, 0xFF)) return -1;          /* condition */
    for (int c = 0; c < e->child_count; c++) {
        if (!bc_buf_write_u8(&fb, 0xFF)) return -1;      /* child conditions */
    }
    if (!bc_buf_write_bit(&fb, true)) return -1;         /* has_power_data */
    if (!bc_buf_write_u8(&fb, power_byte)) return -1;    /* pct/sign-bit */

    return bc_build_state_update(out, out_size,
                                 ship->object_id, 12.5f,
                                 BC_DIRTY_SUBSYSTEM_STATES,
                                 fields, (int)fb.pos);
}

TEST(remote_power_state_updates_percentage)
{
    static bc_game_registry_t reg;
    memset(&reg, 0, sizeof(reg));
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));

    int entry_idx = -1;
    const bc_ship_class_t *cls = pick_ship_with_power(&reg, &entry_idx);
    ASSERT(cls != NULL);
    ASSERT(entry_idx >= 0);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 1, 0);

    u8 pkt[256];
    int len = build_single_entry_power_update(&ship, cls, entry_idx, 55,
                                              pkt, sizeof(pkt));
    ASSERT(len > 0);

    ship.power_pct[entry_idx] = 100;
    ship.subsys_enabled[entry_idx] = true;

    int updated = bc_ship_apply_remote_power_state(pkt, len, cls, &ship);
    ASSERT_EQ_INT(updated, 1);
    ASSERT_EQ_INT(ship.power_pct[entry_idx], 55);
    ASSERT(ship.subsys_enabled[entry_idx]);
}

/* As the original sends it: a system that is off keeps its percentage in updates. A
 * negative made other players' games set its power to minus 100 percent. */
TEST(a_system_that_is_off_keeps_its_percentage_in_updates)
{
    static bc_game_registry_t reg;
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));
    const bc_ship_class_t *cls = bc_registry_find_ship(&reg, 3);
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 1, 0);
    for (int start = 0; start < cls->ser_list.count; start++) {
        u8 on[256], off[256], next;
        int len = bc_ship_build_health_update(&ship, cls, 7.0f, (u8)start, &next, false,
                                              on, sizeof(on));
        for (int i = 0; i < cls->ser_list.count; i++) ship.subsys_enabled[i] = false;
        ASSERT(len > 0);
        ASSERT_EQ_INT(bc_ship_build_health_update(&ship, cls, 7.0f, (u8)start, &next,
                                                  false, off, sizeof(off)), len);
        ASSERT(memcmp(on, off, (size_t)len) == 0);
        for (int i = 0; i < cls->ser_list.count; i++) ship.subsys_enabled[i] = true;
    }
}

TEST(remote_power_state_ignores_non_subsystem_updates)
{
    static bc_game_registry_t reg;
    memset(&reg, 0, sizeof(reg));
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));

    int entry_idx = -1;
    const bc_ship_class_t *cls = pick_ship_with_power(&reg, &entry_idx);
    ASSERT(cls != NULL);
    ASSERT(entry_idx >= 0);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 1, 0);

    u8 fields[16];
    bc_buffer_t fb;
    bc_buf_init(&fb, fields, sizeof(fields));
    ASSERT(bc_buf_write_cf16(&fb, 12.0f)); /* speed field */

    u8 pkt[64];
    int len = bc_build_state_update(pkt, sizeof(pkt),
                                    ship.object_id, 3.0f,
                                    BC_DIRTY_SPEED,
                                    fields, (int)fb.pos);
    ASSERT(len > 0);

    ship.power_pct[entry_idx] = 77;
    ship.subsys_enabled[entry_idx] = true;

    int updated = bc_ship_apply_remote_power_state(pkt, len, cls, &ship);
    ASSERT_EQ_INT(updated, 0);
    ASSERT_EQ_INT(ship.power_pct[entry_idx], 77);
    ASSERT(ship.subsys_enabled[entry_idx]);
}

/* Locate the 0x20 subsystem payload inside a built StateUpdate that carries
 * ONLY the SUBSYSTEM dirty flag (so the payload is [start_idx][entries...]).
 * Returns a pointer to the start_idx byte and the remaining length. */
static const u8 *find_sub_payload(const u8 *pkt, int len, int *out_remaining)
{
    /* layout: [op:1][obj:4][time:4][dirty:1][start_idx][...] */
    if (len < 11) return NULL;
    *out_remaining = len - 10;
    return pkt + 10;
}

TEST(power_bits_share_one_byte)
{
    /* The has_power bits of a window share one byte, placed where the first bit
     * is written. Later powered systems add their bit to it, even with other
     * bytes or unpowered systems in between. The captured owner window in
     * test_stock_vectors.c shows this from stock. */
    static bc_game_registry_t reg;
    memset(&reg, 0, sizeof(reg));
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));

    const bc_ship_class_t *cls = bc_registry_find_ship(&reg, 3); /* Galaxy */
    ASSERT(cls != NULL);

    bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 1, 0);
    ship.power_pct[3] = 80;    /* Sensors, no children */
    ship.power_pct[4] = 70;    /* Torpedoes, six tubes */

    u8 pkt[256];
    u8 next_idx;
    int len = bc_ship_build_health_update(&ship, cls, 12.5f, 3, &next_idx,
                                          false /* remote */,
                                          pkt, sizeof(pkt));

    /* start 3 | Sensors: cond, bits, 80 | Torpedoes: cond, 6 tubes, 70 */
    static const u8 want[] = {
        3, 0xFF, 0x43, 80, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 70
    };
    int rem = 0;
    const u8 *p = find_sub_payload(pkt, len, &rem);
    ASSERT(p != NULL);
    ASSERT_EQ_INT(rem, (int)sizeof(want));
    ASSERT(memcmp(p, want, sizeof(want)) == 0);
    ASSERT_EQ_INT(next_idx, 5);
}

TEST(whole_cycle_round_trips)
{
    /* Build a real remote health window spanning several entries (so it
     * crosses powered/base boundaries), apply it
     * on a fresh ship, and confirm the powered entries decode correctly. */
    static bc_game_registry_t reg;
    memset(&reg, 0, sizeof(reg));
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));

    const bc_ship_class_t *cls = bc_registry_find_ship(&reg, 3); /* Galaxy */
    ASSERT(cls != NULL);

    bc_ship_state_t sender;
    bc_ship_init(&sender, cls, 0, bc_make_ship_id(0), 1, 0);
    /* Set distinct power values on every powered entry. */
    for (int i = 0; i < cls->ser_list.count; i++) {
        if (cls->ser_list.entries[i].format == BC_SS_FORMAT_POWERED) {
            sender.power_pct[i] = (u8)(40 + i);
            sender.subsys_enabled[i] = true;
        }
    }

    bc_ship_state_t receiver;
    bc_ship_init(&receiver, cls, 0, bc_make_ship_id(0), 1, 0);

    /* Walk the whole round-robin cycle, applying each window. */
    u8 cursor = 0;
    int total_updated = 0;
    int safety = cls->ser_list.count + 2;
    do {
        u8 pkt[256];
        u8 next_idx;
        int len = bc_ship_build_health_update(&sender, cls, 7.0f,
                                              cursor, &next_idx,
                                              false /* remote */,
                                              pkt, sizeof(pkt));
        ASSERT(len > 0);
        int upd = bc_ship_apply_remote_power_state(pkt, len, cls, &receiver);
        total_updated += upd;
        if (next_idx == cursor) break;
        cursor = next_idx;
    } while (cursor != 0 && --safety > 0);

    ASSERT(total_updated > 0);

    /* Every powered entry's value must have round-tripped intact. */
    for (int i = 0; i < cls->ser_list.count; i++) {
        if (cls->ser_list.entries[i].format == BC_SS_FORMAT_POWERED) {
            ASSERT_EQ_INT(receiver.power_pct[i], sender.power_pct[i]);
            ASSERT(receiver.subsys_enabled[i]);
        }
    }
}

/* What a stock client sends (flags 0x80) after its ship appears, and when a slider
 * is pushed all the way up: 204 is 100%, 255 is 125%. */
TEST(power_sliders_of_a_stock_client)
{
    static const u8 whole[] = { 0x1C, 0xFF, 0xFF, 0xFF, 0x3F, 0, 0, 0, 0, 0x80,
                                0x05, 0xCC, 0x06, 0xCC, 0x07, 0xCC };
    static const u8 up[] = { 0x1C, 0xFF, 0xFF, 0xFF, 0x3F, 0, 0, 0, 0, 0x80,
                             0x02, 0xFF, 0x04, 0xFF, 0x05, 0xFF, 0x01, 0xFF, 0x63, 0xFF };
    bc_state_update_t su;
    ASSERT(bc_parse_state_update(whole, (int)sizeof(whole), &su));
    ASSERT_EQ_INT(3, su.power_count);
    ASSERT_EQ_INT(6, su.power[1].index);
    ASSERT_EQ_INT(100, su.power[1].percent);
    ASSERT(!bc_parse_state_update(whole, (int)sizeof(whole) - 1, &su));

    static bc_game_registry_t reg;
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));
    const bc_ship_class_t *galaxy = bc_registry_find_ship(&reg, 3);
    ASSERT(galaxy != NULL);
    static bc_ship_state_t normal, boosted;
    bc_ship_init(&normal, galaxy, 0, bc_make_ship_id(0), 0, 0);
    bc_ship_init(&boosted, galaxy, 0, bc_make_ship_id(0), 0, 0);

    /* Shield generator, torpedoes and phasers; the warp core has no slider, and
     * there is no system 0x63. */
    ASSERT(bc_parse_state_update(up, (int)sizeof(up), &su));
    ASSERT_EQ_INT(5, su.power_count);
    int set = 0;
    for (int i = 0; i < su.power_count; i++)
        set += bc_ship_set_power(&boosted, galaxy, su.power[i].index, su.power[i].percent);
    ASSERT_EQ_INT(3, set);

    bc_ship_state_t *ships[2] = { &normal, &boosted };
    for (int i = 0; i < 2; i++) {
        ships[i]->phaser_charge[0] = 0.0f;
        ships[i]->torpedo_cooldown[0] = 30.0f;
        ships[i]->shield_hp[0] = 0.0f;
        bc_combat_charge_tick(ships[i], galaxy, 1.0f, 1.0f);
        bc_combat_torpedo_tick(ships[i], galaxy, 1.0f);
        bc_combat_shield_tick(ships[i], galaxy, 1.0f, 1.0f);
    }
    ASSERT(normal.phaser_charge[0] > 0.0f && normal.shield_hp[0] > 0.0f);
    ASSERT(fabsf(boosted.phaser_charge[0] / normal.phaser_charge[0] - 1.25f) < 0.001f);
    ASSERT(fabsf(boosted.shield_hp[0] / normal.shield_hp[0] - 1.25f) < 0.001f);
    ASSERT(fabsf(normal.torpedo_cooldown[0] - 29.0f) < 0.001f);
    ASSERT(fabsf(boosted.torpedo_cooldown[0] - 28.75f) < 0.001f);
}

/* A cloaked ship's shields are off and take no power, whether or not its client has
 * said that it switched them off (the original's host switches them off itself, and the
 * original's client does not always say). */
static f32 drawn_cloaked(const bc_ship_class_t *cls, bool said_off)
{
    static bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 1, 0);
    for (int i = 0; i < cls->ser_list.count; i++)
        if (cls->ser_list.entries[i].format == BC_SS_FORMAT_SHIELD && said_off)
            ship.subsys_enabled[i] = false;
    if (!bc_cloak_start(&ship, cls)) return -1.0f;
    for (int i = 0; i < 160; i++) bc_cloak_tick(&ship, 1.0f, 1.0f / 32.0f);
    f32 before = ship.main_battery + ship.backup_battery;
    for (int i = 0; i < 320; i++) bc_ship_power_tick(&ship, cls, 1.0f / 32.0f);
    return before - ship.main_battery - ship.backup_battery;
}

TEST(a_cloaked_ship_does_not_pay_for_its_shields)
{
    static bc_game_registry_t reg;
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));
    const bc_ship_class_t *vorcha = bc_registry_find_ship(&reg, 7);
    ASSERT(vorcha != NULL);
    f32 kept = drawn_cloaked(vorcha, false), off = drawn_cloaked(vorcha, true);
    ASSERT(kept > 0.0f);
    ASSERT(fabsf(kept - off) < 1.0f);
}

/* What a ship with every facing full is left with after 20 s at green alert's shields. */
static f32 kept_in_batteries(const bc_ship_class_t *cls, bool lowered, bool own)
{
    static bc_ship_state_t ship;
    bc_ship_init(&ship, cls, 0, bc_make_ship_id(0), 1, 0);
    for (int i = 0; i < cls->ser_list.count; i++)
        if (cls->ser_list.entries[i].format == BC_SS_FORMAT_SHIELD && lowered)
            ship.subsys_enabled[i] = false;
    ship.main_battery = ship.backup_battery = 1000.0f;
    for (int i = 0; i < 640; i++)
        if (own) bc_ship_power_own_tick(&ship, cls, 1.0f / 32.0f);
        else bc_ship_power_tick(&ship, cls, 1.0f / 32.0f);
    return ship.main_battery + ship.backup_battery;
}

TEST(lowered_shields_still_cost_the_host_their_power)
{
    static bc_game_registry_t reg;
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));
    const bc_ship_class_t *vorcha = bc_registry_find_ship(&reg, 7);
    ASSERT(vorcha != NULL);
    f32 raised = kept_in_batteries(vorcha, false, false);
    ASSERT(fabsf(kept_in_batteries(vorcha, true, false) - raised) < 1.0f);
    /* The player's game, which the bots play, asks for nothing for them. */
    ASSERT(kept_in_batteries(vorcha, true, true) >
           kept_in_batteries(vorcha, false, true) + 1000.0f);
}

/* Lowered facings with room fill without costing more than the draw already takes. */
TEST(lowered_facings_refill_on_the_power_already_drawn)
{
    static bc_game_registry_t reg;
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));
    const bc_ship_class_t *vorcha = bc_registry_find_ship(&reg, 7);
    ASSERT(vorcha != NULL);
    static bc_ship_state_t full, drained;
    bc_ship_state_t *both[2] = { &full, &drained };
    for (int k = 0; k < 2; k++) {
        bc_ship_init(both[k], vorcha, 0, bc_make_ship_id(0), 1, 0);
        for (int i = 0; i < vorcha->ser_list.count; i++)
            if (vorcha->ser_list.entries[i].format == BC_SS_FORMAT_SHIELD)
                both[k]->subsys_enabled[i] = false;
        both[k]->main_battery = both[k]->backup_battery = 1000.0f;
    }
    drained.shield_hp[0] = drained.shield_hp[1] = 0.0f;
    for (int i = 0; i < 640; i++)
        for (int k = 0; k < 2; k++) {
            bc_ship_power_tick(both[k], vorcha, 1.0f / 32.0f);
            bc_combat_shield_tick(both[k], vorcha, 1.0f, 1.0f / 32.0f);
        }
    ASSERT(drained.shield_hp[0] > 0.0f);
    ASSERT(fabsf(full.main_battery + full.backup_battery -
                 drained.main_battery - drained.backup_battery) < 1.0f);
}

static void shields_switched(bc_ship_state_t *ship, const bc_ship_class_t *cls, bool on)
{
    for (int i = 0; i < cls->ser_list.count; i++)
        if (cls->ser_list.entries[i].format == BC_SS_FORMAT_SHIELD)
            ship->subsys_enabled[i] = on;
}

static void pass(bc_ship_state_t *ship, const bc_ship_class_t *cls, int seconds)
{
    for (int i = 0; i < seconds * 32; i++) {
        bc_cloak_tick(ship, 1.0f, 1.0f / 32.0f);
        bc_ship_power_tick(ship, cls, 1.0f / 32.0f);
        bc_combat_shield_tick(ship, cls, 1.0f, 1.0f / 32.0f);
    }
}

/* A torpedo from ahead: whether the hull was hurt. */
static bool hull_hurt(bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    f32 before = ship->hull_hp;
    bc_vec3_t ahead = { 0.0f, 1.0f, 0.0f };
    bc_combat_apply_torpedo(ship, cls, 500.0f, 0.2f, ahead, ahead);
    return ship->hull_hp < before;
}

/* Hits go through while a ship is cloaked and are stopped again after it has decloaked,
 * for a client that switches the generator off and on itself and for one that never says
 * a word about it. */
TEST(shields_are_down_while_cloaked_and_back_after)
{
    static bc_game_registry_t reg;
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));
    const bc_ship_class_t *vorcha = bc_registry_find_ship(&reg, 7);
    ASSERT(vorcha != NULL);
    for (int says = 0; says < 2; says++) {
        static bc_ship_state_t ship;
        bc_ship_init(&ship, vorcha, 0, bc_make_ship_id(0), 1, 0);
        ASSERT(!hull_hurt(&ship, vorcha));
        ASSERT(bc_cloak_start(&ship, vorcha));
        for (int i = 0; i < vorcha->ser_list.count; i++)
            if (vorcha->ser_list.entries[i].format == BC_SS_FORMAT_SHIELD && says)
                ship.subsys_enabled[i] = false;
        pass(&ship, vorcha, 10);
        ASSERT(hull_hurt(&ship, vorcha));
        ASSERT(bc_cloak_stop(&ship));
        pass(&ship, vorcha, 10);
        for (int i = 0; i < vorcha->ser_list.count; i++)
            if (vorcha->ser_list.entries[i].format == BC_SS_FORMAT_SHIELD)
                ship.subsys_enabled[i] = true;
        pass(&ship, vorcha, 1);                 /* to the next charge */
        ASSERT(!hull_hurt(&ship, vorcha));
    }
}

/* Weapons meet the shields as of their last charge: just switched off, by a cloak, they
 * still take a hit, and just back on they stop nothing until the next charge. */
TEST(shields_hold_until_their_next_charge)
{
    static bc_game_registry_t reg;
    ASSERT(bc_registry_load_dir(&reg, "data/vanilla-1.1"));
    const bc_ship_class_t *vorcha = bc_registry_find_ship(&reg, 7);
    ASSERT(vorcha != NULL);
    static bc_ship_state_t ship;
    bc_ship_init(&ship, vorcha, 0, bc_make_ship_id(0), 1, 0);
    pass(&ship, vorcha, 1);
    ASSERT(bc_cloak_start(&ship, vorcha));
    shields_switched(&ship, vorcha, false);
    ASSERT(!hull_hurt(&ship, vorcha));
    pass(&ship, vorcha, 1);
    ASSERT(hull_hurt(&ship, vorcha));
    ASSERT(bc_cloak_stop(&ship));
    pass(&ship, vorcha, 10);
    shields_switched(&ship, vorcha, true);
    ASSERT(hull_hurt(&ship, vorcha));
}

TEST_MAIN_BEGIN()
    RUN(remote_power_state_updates_percentage);
    RUN(a_system_that_is_off_keeps_its_percentage_in_updates);
    RUN(remote_power_state_ignores_non_subsystem_updates);
    RUN(power_bits_share_one_byte);
    RUN(whole_cycle_round_trips);
    RUN(power_sliders_of_a_stock_client);
    RUN(a_cloaked_ship_does_not_pay_for_its_shields);
    RUN(lowered_shields_still_cost_the_host_their_power);
    RUN(lowered_facings_refill_on_the_power_already_drawn);
    RUN(shields_are_down_while_cloaked_and_back_after);
    RUN(shields_hold_until_their_next_charge);
TEST_MAIN_END()
