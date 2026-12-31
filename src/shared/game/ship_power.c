#include "openbc/ship_power.h"
#include <string.h>
#include <math.h>
#include "openbc/buffer.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/movement.h"
#include "openbc/opcodes.h"

/* --- Hierarchical health serializer (flag 0x20) --- */

/* Encode condition as u8: truncate(current / max * 255) */
static u8 encode_condition(f32 current, f32 max)
{
    if (max <= 0.0f) return 0;
    f32 ratio = current / max;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    return (u8)(ratio * 255.0f);
}

static const char *entry_type(const bc_ship_class_t *cls, const bc_ss_entry_t *e)
{
    const bc_subsystem_def_t *part = bc_ship_own_part(cls, e->hp_index);
    if (!part && e->child_count > 0)
        part = bc_ship_own_part(cls, e->child_hp_index[0]);
    return part ? part->type : e->weapons;
}

int bc_ship_build_spawn_health(const bc_ship_state_t *ship,
                               const bc_ship_class_t *cls, u8 *buf, int size)
{
    bc_buffer_t b;
    bool ok = true;
    bc_buf_init(&b, buf, (size_t)size);

    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        const char *type = entry_type(cls, e);

        ok = ok && bc_buf_write_u8(&b, !ship ? 0xFF :
            encode_condition(ship->subsystem_hp[e->hp_index], e->max_condition));
        for (int c = 0; c < e->child_count; c++)
            ok = ok && bc_buf_write_u8(&b, !ship ? 0xFF :
                encode_condition(ship->subsystem_hp[e->child_hp_index[c]],
                                 e->child_max_condition[c]));

        /* Power in percent, negative while the system is off, as a cloak is. */
        i8 power = strcmp(type, "cloak") == 0 ? -100 : 100;
        if (ship && strcmp(type, "cloak") != 0)
            power = (i8)(ship->subsys_enabled[i] ? ship->power_pct[i]
                                                 : -(int)ship->power_pct[i]);
        bool cloaked = ship && ship->cloak_requested;
        if (cloaked && strcmp(type, "cloak") == 0) power = 100;

        if (e->format == BC_SS_FORMAT_POWER) {              /* batteries */
            /* A host writes them full into a spawn, whatever they hold; what is
             * left comes with the state updates. */
            ok = ok && bc_buf_write_u8(&b, 0xFF) && bc_buf_write_u8(&b, 0xFF);
        } else if (e->format == BC_SS_FORMAT_POWERED) {
            ok = ok && bc_buf_write_u8(&b, (u8)power);
        }

        if (strcmp(type, "shield") == 0) {
            if (e->format != BC_SS_FORMAT_POWERED)
                ok = ok && bc_buf_write_u8(&b, (u8)power);
            for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++)
                ok = ok && bc_buf_write_u8(&b, !ship ? 0xFF :
                    encode_condition(ship->shield_hp[f], cls->shield_hp[f]));
        } else if (strcmp(type, "torpedo_tube") == 0) {
            ok = ok && bc_buf_write_bit(&b, false) &&       /* not firing */
                 bc_buf_write_u8(&b, ship ? ship->torpedo_type : 0);
        } else if (strcmp(type, "phaser") == 0) {
            ok = ok && bc_buf_write_bit(&b, false) &&
                 bc_buf_write_u8(&b, ship ? ship->phaser_level : 1);
        } else if (strcmp(type, "tractor_beam") == 0) {
            ok = ok && bc_buf_write_bit(&b, false) && bc_buf_write_u8(&b, 1);
        } else if (strcmp(type, "pulse_weapon") == 0) {
            ok = ok && bc_buf_write_bit(&b, false);
        } else if (strcmp(type, "cloak") == 0) {
            ok = ok && bc_buf_write_bit(&b, cloaked);
        }
    }
    return ok ? (int)b.pos : -1;
}

/* The next byte, which must be there and no more than most. */
static bool byte_up_to(bc_buffer_t *b, u8 most)
{
    u8 v;
    return bc_buf_read_u8(b, &v) && v <= most;
}

/* A system's power byte: percent, not above 0 while it is off. Exactly 0 does not
 * say: a system that is on and given no power reads the same. */
static bool switch_byte(bc_buffer_t *b, i8 *on)
{
    u8 v;
    if (!bc_buf_read_u8(b, &v)) return false;
    if (on && v) *on = (i8)v > 0;
    return true;
}

static bool walk_spawn_state(const bc_ship_class_t *cls, const u8 *state, int len,
                             i8 *switches)
{
    bc_buffer_t b;
    bool ok = len >= 0, bit;
    bc_buf_init(&b, (u8 *)state, ok ? (size_t)len : 0);

    /* In the order bc_ship_build_spawn_health writes it */
    for (int i = 0; ok && i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        const char *type = entry_type(cls, e);

        i8 *on = switches && i < BC_SS_MAX_ENTRIES ? &switches[i] : NULL;
        for (int c = 0; c <= e->child_count; c++) ok = ok && byte_up_to(&b, 0xFF);
        if (e->format == BC_SS_FORMAT_POWER)
            ok = ok && byte_up_to(&b, 0xFF) && byte_up_to(&b, 0xFF);
        else if (e->format == BC_SS_FORMAT_POWERED)
            ok = ok && switch_byte(&b, on);

        if (strcmp(type, "shield") == 0) {
            if (e->format != BC_SS_FORMAT_POWERED) ok = ok && switch_byte(&b, on);
            for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++)
                ok = ok && byte_up_to(&b, 0xFF);
        } else if (strcmp(type, "torpedo_tube") == 0) {
            /* The loaded slot: the one a ship starts with, or one whose kind the
             * data names. A mod may leave slots between them empty. */
            u8 slot = 0;
            ok = ok && bc_buf_read_bit(&b, &bit) && bc_buf_read_u8(&b, &slot) &&
                 (slot == 0 || (slot < BC_MAX_AMMO_TYPES && cls->torpedo_types[slot]));
        } else if (strcmp(type, "phaser") == 0) {
            ok = ok && bc_buf_read_bit(&b, &bit) && byte_up_to(&b, 2);
        } else if (strcmp(type, "tractor_beam") == 0) {
            ok = ok && bc_buf_read_bit(&b, &bit) && byte_up_to(&b, 5);
        } else if (strcmp(type, "pulse_weapon") == 0 || strcmp(type, "cloak") == 0) {
            ok = ok && bc_buf_read_bit(&b, &bit);
        }
    }
    return ok && b.pos == (size_t)len;
}

bool bc_ship_spawn_state_is_sound(const bc_ship_class_t *cls, const u8 *state, int len)
{
    return walk_spawn_state(cls, state, len, NULL);
}

bool bc_ship_spawn_switches(const bc_ship_class_t *cls, const u8 *state, int len,
                            i8 switches[BC_SS_MAX_ENTRIES])
{
    memset(switches, -1, BC_SS_MAX_ENTRIES);
    return walk_spawn_state(cls, state, len, switches);
}

bool bc_ship_write_health(bc_buffer_t *fb, const bc_ship_state_t *ship,
                          const bc_ship_class_t *cls,
                          u8 start_idx, u8 *next_idx, bool is_own_ship)
{
    const bc_ss_list_t *sl = &cls->ser_list;
    size_t start_pos = fb->pos;
    bool ok = true;

    /* Clamp start_idx */
    if ((int)start_idx >= sl->count)
        start_idx = 0;

    /* Write start_index byte (counts toward 10-byte budget) */
    ok &= bc_buf_write_u8(fb, start_idx);

    int cursor = (int)start_idx;
    int initial = cursor;

    while (1) {
        const bc_ss_entry_t *e = &sl->entries[cursor];

        /* The system's own condition, then one condition byte per child. */
        ok &= bc_buf_write_u8(fb, encode_condition(
            ship->subsystem_hp[e->hp_index], e->max_condition));
        for (int c = 0; c < e->child_count; c++) {
            ok &= bc_buf_write_u8(fb, encode_condition(
                ship->subsystem_hp[e->child_hp_index[c]],
                e->child_max_condition[c]));
        }

        /* Format-specific extras. The has_power bits of one window share a bit
         * byte, up to five per byte, wherever the other bytes fall. Captured
         * stock windows show this; do not reset bit_count between entries. */
        if (e->format == BC_SS_FORMAT_POWERED ||
            e->format == BC_SS_FORMAT_SHIELD) {
            if (is_own_ship) {
                /* The owner's client has its own power state: no pct follows. */
                ok &= bc_buf_write_bit(fb, false);
            } else {
                /* The others get the slider's position. Not whether the system
                 * is off: 0x0A says that, and only the state a ship is
                 * introduced with has a negative for it. A client takes a
                 * negative here as the percentage itself. */
                ok &= bc_buf_write_bit(fb, true);
                ok &= bc_buf_write_u8(fb, ship->power_pct[cursor]);
            }
            /* Strength of each shield facing. Without these bytes a stock
             * client reads every later value in the window as another system. */
            if (e->format == BC_SS_FORMAT_SHIELD) {
                for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++)
                    ok &= bc_buf_write_u8(fb, encode_condition(ship->shield_hp[f],
                                                          cls->shield_hp[f]));
            }
        } else if (e->format == BC_SS_FORMAT_POWER) {
            /* Battery percentages: truncate(current / limit * 255) */
            u8 main_pct = (cls->main_battery_limit > 0.0f)
                ? (u8)(ship->main_battery / cls->main_battery_limit * 255.0f)
                : 0;
            u8 backup_pct = (cls->backup_battery_limit > 0.0f)
                ? (u8)(ship->backup_battery / cls->backup_battery_limit * 255.0f)
                : 0;
            ok &= bc_buf_write_u8(fb, main_pct);
            ok &= bc_buf_write_u8(fb, backup_pct);
        }

        /* Advance cursor */
        cursor++;
        if (cursor >= sl->count) cursor = 0;

        /* Stop conditions */
        if (cursor == initial) break; /* full cycle */

        if (fb->pos - start_pos >= 10) break; /* budget exhausted */
    }

    *next_idx = (u8)cursor;

    return ok;
}

int bc_ship_build_health_update(const bc_ship_state_t *ship,
                                 const bc_ship_class_t *cls,
                                 f32 game_time,
                                 u8 start_idx, u8 *next_idx,
                                 bool is_own_ship,
                                 u8 *buf, int buf_size)
{
    u8 field[128];
    bc_buffer_t fb;

    if (cls->ser_list.count == 0) {
        *next_idx = 0;
        return 0;
    }
    bc_buf_init(&fb, field, sizeof(field));
    if (!bc_ship_write_health(&fb, ship, cls, start_idx, next_idx, is_own_ship)) return -1;
    return bc_build_state_update(buf, buf_size,
                                  ship->object_id, game_time, 0x20,
                                  field, (int)fb.pos);
}

static bool skip_stateupdate_prefix_to_subsystems(bc_buffer_t *buf, u8 *dirty_out)
{
    u8 opcode;
    i32 object_id;
    f32 game_time;
    u8 dirty;

    if (!bc_buf_read_u8(buf, &opcode)) return false;
    if (opcode != BC_OP_STATE_UPDATE) return false;
    if (!bc_buf_read_i32(buf, &object_id)) return false;
    if (!bc_buf_read_f32(buf, &game_time)) return false;
    if (!bc_buf_read_u8(buf, &dirty)) return false;
    (void)object_id;
    (void)game_time;
    if (dirty_out) *dirty_out = dirty;

    if (dirty & BC_DIRTY_POSITION_ABS) {
        bool has_hash = false;
        u16 hash16;
        f32 x, y, z;
        if (!bc_buf_read_f32(buf, &x)) return false;
        if (!bc_buf_read_f32(buf, &y)) return false;
        if (!bc_buf_read_f32(buf, &z)) return false;
        if (!bc_buf_read_bit(buf, &has_hash)) return false;
        if (has_hash) {
            if (!bc_buf_read_u16(buf, &hash16)) return false;
        }
    }
    if (dirty & BC_DIRTY_POSITION_DELTA) {
        f32 dx, dy, dz;
        if (!bc_buf_read_cv4(buf, &dx, &dy, &dz)) return false;
    }
    if (dirty & BC_DIRTY_ORIENT_FWD) {
        f32 fx, fy, fz;
        if (!bc_buf_read_cv3(buf, &fx, &fy, &fz)) return false;
    }
    if (dirty & BC_DIRTY_ORIENT_UP) {
        f32 ux, uy, uz;
        if (!bc_buf_read_cv3(buf, &ux, &uy, &uz)) return false;
    }
    if (dirty & BC_DIRTY_SPEED) {
        f32 speed;
        if (!bc_buf_read_cf16(buf, &speed)) return false;
    }

    return true;
}

int bc_ship_apply_remote_power_state(const u8 *state_update,
                                     int state_update_len,
                                     const bc_ship_class_t *cls,
                                     bc_ship_state_t *ship)
{
    if (!state_update || state_update_len <= 0 || !cls || !ship)
        return 0;

    const bc_ss_list_t *sl = &cls->ser_list;
    if (sl->count <= 0) return 0;

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)state_update, (size_t)state_update_len);

    u8 dirty = 0;
    if (!skip_stateupdate_prefix_to_subsystems(&buf, &dirty))
        return 0;

    if (!(dirty & BC_DIRTY_SUBSYSTEM_STATES))
        return 0;

    /* The 0x20 block has no explicit length field. Keep parsing constrained
     * to cases where no unknown variable-length tail (0x80 weapon block) can
     * follow it in the same packet. */
    if (dirty & BC_DIRTY_POWER)
        return 0;

    if (dirty & BC_DIRTY_CLOAK_STATE)
        return 0;

    u8 start_idx;
    if (!bc_buf_read_u8(&buf, &start_idx))
        return 0;

    int cursor = (int)start_idx;
    if (cursor < 0 || cursor >= sl->count)
        cursor = 0;

    int updated = 0;
    int start_cursor = cursor;

    /* The block has no count: read systems until the payload runs out, wrapping
     * at the end of the list. Layout and bit sharing match the builder above. */
    while (bc_buf_remaining(&buf) > 0) {
        const bc_ss_entry_t *e = &sl->entries[cursor];
        u8 condition_byte;

        if (!bc_buf_read_u8(&buf, &condition_byte))
            break;
        bool truncated = false;
        for (int c = 0; c < e->child_count && !truncated; c++)
            truncated = !bc_buf_read_u8(&buf, &condition_byte);
        if (truncated) break;

        if (e->format == BC_SS_FORMAT_POWERED ||
            e->format == BC_SS_FORMAT_SHIELD) {
            bool has_power_data = false;
            if (!bc_buf_read_bit(&buf, &has_power_data))
                return updated;

            if (has_power_data) {
                u8 raw_pct;
                if (!bc_buf_read_u8(&buf, &raw_pct))
                    return updated;

                /* A slider goes to 125. */
                ship->power_pct[cursor] = raw_pct > 125 ? 125 : raw_pct;
                updated++;
            }
            /* Shield strength is the server's own; read past the sender's. */
            if (e->format == BC_SS_FORMAT_SHIELD) {
                u8 skip;
                for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++)
                    if (!bc_buf_read_u8(&buf, &skip)) return updated;
            }
        } else if (e->format == BC_SS_FORMAT_POWER) {
            /* Battery percentages follow the power entry; consume for
             * stream alignment but keep server battery authority local. */
            u8 skip;
            if (!bc_buf_read_u8(&buf, &skip)) return updated;
            if (!bc_buf_read_u8(&buf, &skip)) return updated;
        }

        cursor++;
        if (cursor >= sl->count) cursor = 0;
        /* One full round-robin pass only: ignore any trailing bytes after we
         * wrap back to the starting cursor so malformed input can't re-overwrite
         * subsystems on a second cycle. */
        if (cursor == start_cursor) break;
    }

    return updated;
}

/* --- Reactor / power simulation --- */

/* Take power from the batteries. Tractors and cloaks tap them directly, everything else
 * gets no more than the conduits carry in a second. Returns what the system is told it
 * got: all it asked for, or what there was when both sources fell short. */
static f32 use_power(bc_ship_state_t *ship, u8 mode, f32 amount)
{
    f32 got = amount;
    if (mode == BC_POWER_MODE_MAIN_FIRST) {
        f32 from_main = fminf(amount, ship->main_conduit_remaining);
        ship->main_conduit_remaining -= from_main;
        ship->main_battery -= from_main;
        f32 rest = amount - from_main;
        if (rest <= ship->backup_conduit_remaining) {
            ship->backup_conduit_remaining -= rest;
            ship->backup_battery -= rest;
        } else {
            /* The original takes the last of the conduit without charging for it */
            ship->backup_conduit_remaining = 0.0f;
            got = from_main;
        }
    } else {
        if (mode != BC_POWER_MODE_BACKUP_ONLY) {
            f32 from_main = fminf(amount, ship->main_battery);
            ship->main_battery -= from_main;
            amount -= from_main;
        }
        if (amount > ship->backup_battery)
            got -= amount - fmaxf(ship->backup_battery, 0.0f);
        ship->backup_battery -= amount;
    }
    if (ship->main_battery < 0.0f) ship->main_battery = 0.0f;
    if (ship->backup_battery < 0.0f) ship->backup_battery = 0.0f;
    return got;
}

/* A cloak and a tractor beam need power while they are on. Shields need none while a
 * cloak holds them off: the client does not always say that it switched them off. */
static bool idle(const bc_ship_state_t *ship, const bc_ss_entry_t *e)
{
    if (e->format == BC_SS_FORMAT_SHIELD) return !bc_cloak_shields_active(ship);
    if (e->power_mode == BC_POWER_MODE_BACKUP_ONLY) return !ship->cloak_requested;
    if (e->power_mode == BC_POWER_MODE_BACKUP_FIRST) return ship->tractor_beam < 0;
    return false;
}

/* Worn below its threshold (at it, still working), or made of parts that all are. */
static bool part_disabled(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                          int i)
{
    const bc_subsystem_def_t *ss = &cls->subsystems[i];
    if (ship->subsystem_hp[i] <= 0.0f ||
        ship->subsystem_hp[i] < ss->max_condition * ss->disabled_pct)
        return true;
    int parts = 0;
    for (int j = 0; j < cls->subsystem_count && j < BC_MAX_SUBSYSTEMS; j++) {
        if (j == i || cls->subsystems[j].parent_idx != i) continue;
        if (!part_disabled(ship, cls, j)) return false;
        parts++;
    }
    return parts > 0;
}

/* part_disabled for any slot: engines can have theirs past the listed systems. */
static bool slot_disabled(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                          int slot)
{
    if (slot < 0 || slot >= BC_MAX_SUBSYSTEMS) return false;
    if (slot < cls->subsystem_count) return part_disabled(ship, cls, slot);
    const bc_subsystem_def_t *part = bc_ship_own_part(cls, slot);
    return part && (ship->subsystem_hp[slot] <= 0.0f ||
                    ship->subsystem_hp[slot] < part->max_condition * part->disabled_pct);
}

static bool entry_disabled(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                           const bc_ss_entry_t *e)
{
    if (e->hp_index >= 0 && e->hp_index < cls->subsystem_count &&
        part_disabled(ship, cls, e->hp_index)) return true;
    /* A weapon group has no condition of its own, only its weapons'. */
    for (int c = 0; c < e->child_count; c++) {
        if (!slot_disabled(ship, cls, e->child_hp_index[c])) return false;
    }
    return e->child_count > 0;
}

bool bc_ship_part_disabled(const bc_ship_state_t *ship, const bc_ship_class_t *cls, int hp)
{
    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        f32 most = 0.0f;
        if (e->hp_index != hp) continue;
        /* A group of weapons fails as its weapons do, which name the threshold. */
        const bc_subsystem_def_t *part = bc_ship_part(cls, hp, &most);
        return entry_disabled(ship, cls, e) ||
               (part && most > 0.0f && ship->subsystem_hp[hp] < most * part->disabled_pct);
    }
    return slot_disabled(ship, cls, hp);
}

f32 bc_ship_power_made(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    const bc_ss_list_t *sl = &cls->ser_list;
    f32 condition = 1.0f;
    if (sl->reactor_entry_idx >= 0) {
        const bc_ss_entry_t *reactor = &sl->entries[sl->reactor_entry_idx];
        if (entry_disabled(ship, cls, reactor)) return 0.0f;
        if (reactor->max_condition > 0.0f)
            condition = ship->subsystem_hp[reactor->hp_index] / reactor->max_condition;
        if (condition < 0.0f) condition = 0.0f;
        if (condition > 1.0f) condition = 1.0f;
    }
    return cls->power_output * condition;
}

/* `own`: the ship is the caller's to fly, and a system that goes short goes without. */
static void power_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 dt,
                       bool own)
{
    if (!ship->alive || dt <= 0.0f) return;

    const bc_ss_list_t *sl = &cls->ser_list;
    if (sl->count == 0) return;

    /* --- Generation (1-second interval) --- */
    ship->power_tick_accum += dt;
    while (ship->power_tick_accum >= 1.0f) {
        ship->power_tick_accum -= 1.0f;

        /* Reactor health ratio */
        f32 condition_pct = 1.0f;
        if (sl->reactor_entry_idx >= 0) {
            const bc_ss_entry_t *reactor = &sl->entries[sl->reactor_entry_idx];
            if (reactor->max_condition > 0.0f)
                condition_pct = ship->subsystem_hp[reactor->hp_index] / reactor->max_condition;
            if (condition_pct < 0.0f) condition_pct = 0.0f;
            if (condition_pct > 1.0f) condition_pct = 1.0f;
        }

        f32 generated = bc_ship_power_made(ship, cls);

        /* Fill main battery first, overflow to backup */
        f32 main_before = ship->main_battery;
        ship->main_battery += generated;
        if (ship->main_battery > cls->main_battery_limit)
            ship->main_battery = cls->main_battery_limit;

        f32 overflow = generated - (ship->main_battery - main_before);
        if (overflow > 0.0f) {
            ship->backup_battery += overflow;
            if (ship->backup_battery > cls->backup_battery_limit)
                ship->backup_battery = cls->backup_battery_limit;
        }

        /* Recompute conduit limits */
        ship->main_conduit_remaining = cls->main_conduit_capacity * condition_pct;
        if (ship->main_conduit_remaining > ship->main_battery)
            ship->main_conduit_remaining = ship->main_battery;

        ship->backup_conduit_remaining = cls->backup_conduit_capacity;
        if (ship->backup_conduit_remaining > ship->backup_battery)
            ship->backup_conduit_remaining = ship->backup_battery;
    }

    /* What the systems use comes out of the batteries. The host never leaves another
     * player's ship short: whatever it asks for counts as received, and the player's
     * own game decides what an empty battery means. */
    for (int i = 0; i < sl->count; i++) {
        const bc_ss_entry_t *e = &sl->entries[i];
        if (e->format != BC_SS_FORMAT_POWERED && e->format != BC_SS_FORMAT_SHIELD) {
            ship->efficiency[i] = 1.0f;
            continue;
        }
        /* The original's host goes on drawing the generator's power for shields that a
         * player lowered (measured: green alert, three pairs each of two scenes), and
         * not for those a cloak holds off. The player's own game asks for nothing. */
        bool switched_on = ship->subsys_enabled[i] ||
                           (!own && e->format == BC_SS_FORMAT_SHIELD);
        bool on = switched_on && e->normal_power > 0.0f;
        f32 had = ship->efficiency[i];
        /* A disabled system wants no power and so has none: a cloaking device
         * then drops the cloak. */
        bool wants = on && !entry_disabled(ship, cls, e);
        ship->efficiency[i] = wants || e->format == BC_SS_FORMAT_SHIELD ? 1.0f : 0.0f;
        if (!wants || idle(ship, e)) continue;
        f32 span = dt;
        if (own) {
            /* The player's game asks for all its systems together, three times a
             * second, in the order they are listed, and a system goes by what it got
             * until the next time. On a ship short of power that decides who is
             * served. */
            ship->since_drawn[i] += dt;
            if (ship->since_drawn[i] < BC_DRAW_INTERVAL) {
                ship->efficiency[i] = had;
                continue;
            }
            span = ship->since_drawn[i] - fmodf(ship->since_drawn[i], BC_DRAW_INTERVAL);
            ship->since_drawn[i] -= span;
        }
        /* The phaser group asks for one frame's worth only: 6 of its 400 in the
         * original's own readings. Its banks charge in full on that. */
        if (own && strcmp(entry_type(cls, e), "phaser") == 0) span = BC_DRAW_FRAME;
        f32 asked = e->normal_power * ((f32)ship->power_pct[i] / 100.0f) * span;
        f32 got = use_power(ship, e->power_mode, asked);
        if (own && asked > 0.0f) ship->efficiency[i] = got / asked;
    }
}

void bc_ship_power_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 dt)
{
    power_tick(ship, cls, dt, false);
}

void bc_ship_power_own_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 dt)
{
    power_tick(ship, cls, dt, true);
}

bool bc_ship_engines_starved(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    for (int i = 0; i < cls->ser_list.count && i < BC_SS_MAX_ENTRIES; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        if (strcmp(entry_type(cls, e), "impulse_engine") != 0) continue;
        return ship->subsys_enabled[i] && ship->power_pct[i] > 0 &&
               ship->efficiency[i] <= 0.0f && !entry_disabled(ship, cls, e);
    }
    return false;
}

f32 bc_ship_power_to(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                     int subsystem)
{
    if (subsystem < 0 || subsystem >= cls->subsystem_count) return 1.0f;
    int parent = cls->subsystems[subsystem].parent_idx;
    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        if (e->hp_index != subsystem && (parent < 0 || e->hp_index != parent)) continue;
        if (e->format != BC_SS_FORMAT_POWERED && e->format != BC_SS_FORMAT_SHIELD)
            return 1.0f;
        return ship->efficiency[i] * (f32)ship->power_pct[i] / 100.0f;
    }
    return 1.0f;
}

f32 bc_ship_engine_power(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
        const bc_subsystem_def_t *ss = &cls->subsystems[i];
        if (strcmp(ss->type, "impulse_engine") != 0) continue;
        if (part_disabled(ship, cls, i)) return 0.0f;
        f32 whole = 0.0f;
        int engines = 0;
        for (int k = 0; k < cls->ser_list.count; k++) {
            const bc_ss_entry_t *e = &cls->ser_list.entries[k];
            if (e->hp_index != i) continue;
            for (int c = 0; c < e->child_count; c++) {
                int j = e->child_hp_index[c];
                const bc_subsystem_def_t *engine = bc_ship_own_part(cls, j);
                if (!engine || engine->max_condition <= 0.0f) continue;
                engines++;
                if (!slot_disabled(ship, cls, j))
                    whole += ship->subsystem_hp[j] / engine->max_condition;
            }
        }
        return bc_ship_power_to(ship, cls, i) *
               (engines > 0 ? whole / (f32)engines : 1.0f);
    }
    return 1.0f;
}

bool bc_ship_set_power(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                       int index, u8 percent)
{
    if (index < 0 || index >= cls->ser_list.count) return false;
    u8 format = (u8)cls->ser_list.entries[index].format;
    if (format != BC_SS_FORMAT_POWERED && format != BC_SS_FORMAT_SHIELD) return false;
    ship->power_pct[index] = percent > 125 ? 125 : percent;
    return true;
}

void bc_ship_take_power(bc_ship_state_t *ship, f32 amount)
{
    use_power(ship, BC_POWER_MODE_BACKUP_FIRST, amount);
}

void bc_ship_return_power(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 amount)
{
    if (amount <= 0.0f) return;
    f32 to_main = fminf(amount, fmaxf(cls->main_battery_limit - ship->main_battery, 0.0f));
    ship->main_battery += to_main;
    ship->backup_battery = fminf(ship->backup_battery + (amount - to_main),
                                 cls->backup_battery_limit);
}

int bc_ship_switch_system(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                          i32 system_id, bool on)
{
    if (system_id == 0) return -1;
    for (int i = 0; i < cls->ser_list.count && i < BC_SS_MAX_ENTRIES; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        if (e->hp_index < 0 || e->hp_index >= BC_MAX_SUBSYSTEMS) continue;
        if (ship->subsys_obj_id[e->hp_index] != system_id) continue;
        if (e->format != BC_SS_FORMAT_POWERED && strcmp(entry_type(cls, e), "shield") != 0)
            return -1;
        if (strcmp(entry_type(cls, e), "cloak") == 0) return -1;
        /* Shields stay off from the start of a cloak to the end of the decloak. */
        if (on && strcmp(entry_type(cls, e), "shield") == 0 &&
            ship->cloak_state != BC_CLOAK_DECLOAKED) return -1;
        ship->subsys_enabled[i] = on;
        return i;
    }
    return -1;
}

#define SHIP_CLASS_ID 0x00008008    /* the original's own number for a ship object */

int bc_ship_build_create(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                         const bc_ship_state_t *health, bool player, const char *name,
                         const char *system, u8 *buf, int size)
{
    bc_buffer_t b;
    f32 q[4];
    size_t name_len = strlen(name), system_len = strlen(system);
    if (name_len > 255 || system_len > 255 || size <= 0) return -1;

    bc_axes_to_quat(ship->fwd, ship->up, q);
    bc_buf_init(&b, buf, (size_t)size);
    bool ok = bc_buf_write_u8(&b, player ? BC_OP_OBJ_CREATE_TEAM : BC_OP_OBJ_CREATE) &&
              bc_buf_write_u8(&b, ship->owner_slot) &&
              (!player || bc_buf_write_u8(&b, ship->team_id)) &&
              bc_buf_write_i32(&b, SHIP_CLASS_ID) &&
              bc_buf_write_i32(&b, ship->object_id) &&
              bc_buf_write_u8(&b, (u8)cls->species_id) &&
              bc_buf_write_f32(&b, ship->pos.x) &&
              bc_buf_write_f32(&b, ship->pos.y) &&
              bc_buf_write_f32(&b, ship->pos.z);
    for (int i = 0; i < 4; i++) ok = ok && bc_buf_write_f32(&b, q[i]);
    for (int i = 0; i < 3; i++) ok = ok && bc_buf_write_u8(&b, 0);   /* heading */
    ok = ok && bc_buf_write_f32(&b, 0.0f) &&                        /* speed */
         bc_buf_write_u8(&b, (u8)name_len) &&
         bc_buf_write_bytes(&b, (const u8 *)name, name_len) &&
         bc_buf_write_u8(&b, (u8)system_len) &&
         bc_buf_write_bytes(&b, (const u8 *)system, system_len);
    if (!ok) return -1;

    int tail = bc_ship_build_spawn_health(health, cls, buf + b.pos, size - (int)b.pos);
    return tail < 0 ? -1 : (int)b.pos + tail;
}
