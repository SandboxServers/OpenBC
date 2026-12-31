#include "openbc/ship_state.h"
#include "openbc/telemetry.h"
#include "openbc/buffer.h"
#include "openbc/game_builders.h"
#include "openbc/combat.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

void bc_ship_init(bc_ship_state_t *ship,
                  const bc_ship_class_t *cls,
                  int class_index,
                  i32 object_id,
                  u8 owner_slot,
                  u8 team_id)
{
    memset(ship, 0, sizeof(*ship));
    ship->class_index = class_index;
    ship->object_id = object_id;
    ship->owner_slot = owner_slot;
    ship->team_id = team_id;
    ship->instance = bc_tel_next_ship();
    bc_tel_ship(owner_slot, ship->instance);
    ship->alive = true;
    ship->phaser_target_id = -1;
    ship->tractor_target_id = -1;
    ship->tractor_beam = -1;

    /* Spawn decloaked with shields active. shield_delay_timer = 0 (no pending
     * change), so bc_cloak_shields_active() returns shield_active_now. */
    ship->shield_active_now = 1;
    ship->shields_seen = 1;
    ship->shield_delay_pending = 1;
    ship->shield_delay_timer = 0.0f;
    ship->cloak_time = cls->cloak_time;
    ship->cloak_shield_delay = cls->cloak_shield_delay;

    /* Full HP */
    ship->hull_hp = cls->hull_hp;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) {
        ship->shield_hp[i] = cls->shield_hp[i];
    }
    /* Initialize flat subsystem HP */
    for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
        ship->subsystem_hp[i] = cls->subsystems[i].max_condition;
    }
    /* Initialize container HP slots from serialization list.
     * Entry-level containers (e.g. "Torpedoes", "Phasers") and their
     * children (e.g. "Port Impulse", "Star Impulse") may have
     * hp_index values beyond subsystem_count -- these are virtual slots
     * allocated by load_serialization_list() for subsystem groups that
     * don't map 1:1 to a flat subsystem.  Without this, children default
     * to 0.0 HP and the client sees 0% health bars. */
    const bc_ss_list_t *sl = &cls->ser_list;
    for (int i = 0; i < sl->count; i++) {
        const bc_ss_entry_t *e = &sl->entries[i];
        /* Entry-level container */
        if (e->hp_index >= cls->subsystem_count && e->hp_index < BC_MAX_SUBSYSTEMS) {
            ship->subsystem_hp[e->hp_index] = e->max_condition;
        }
        /* Child-level containers */
        for (int c = 0; c < e->child_count; c++) {
            int cidx = e->child_hp_index[c];
            if (cidx >= cls->subsystem_count && cidx < BC_MAX_SUBSYSTEMS) {
                ship->subsystem_hp[cidx] = e->child_max_condition[c];
            }
        }
    }

    /* Default orientation: facing forward (+Y), up (+Z) */
    ship->fwd = (bc_vec3_t){0.0f, 1.0f, 0.0f};
    ship->up  = (bc_vec3_t){0.0f, 0.0f, 1.0f};
    ship->quat[0] = 1.0f; /* w=1, identity rotation */
    ship->told.whole_time = ship->told.guess_time = ship->told.pos_time = -1.0f;
    ship->told.fwd_time = ship->told.up_time = ship->told.speed_time = -1.0f;

    /* Weapons at full charge */
    int phaser_idx = 0, tube_idx = 0;
    for (int i = 0; i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *ss = &cls->subsystems[i];
        if (strcmp(ss->type, "phaser") == 0 || strcmp(ss->type, "pulse_weapon") == 0) {
            if (phaser_idx < BC_MAX_PHASER_BANKS) {
                ship->phaser_charge[phaser_idx++] = ss->max_charge;
            }
        } else if (strcmp(ss->type, "torpedo_tube") == 0) {
            if (tube_idx < BC_MAX_TORPEDO_TUBES) {
                ship->torpedo_cooldown[tube_idx++] = 0.0f; /* ready */
            }
        }
    }

    /* Power allocation: all powered entries at 100%, enabled */
    for (int i = 0; i < sl->count && i < BC_SS_MAX_ENTRIES; i++) {
        ship->power_pct[i] = 100;
        ship->power_time[i] = -1.0f;
        ship->subsys_enabled[i] = true;
        ship->efficiency[i] = 1.0f;
        ship->since_drawn[i] = 0.0f;
    }

    /* Phaser intensity: default MEDIUM */
    ship->phaser_level = 1;

    /* Batteries: start fully charged */
    ship->main_battery = cls->main_battery_limit;
    ship->backup_battery = cls->backup_battery_limit;
    ship->main_conduit_remaining = cls->main_conduit_capacity;
    ship->backup_conduit_remaining = cls->backup_conduit_capacity;
    ship->power_tick_accum = 0.0f;
    ship->weapon_tick_accum = 0.0f;
}

void bc_ship_shuffle_clocks(bc_ship_state_t *ship)
{
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) {
        ship->phaser_look[i] = (f32)rand() / (f32)RAND_MAX * BC_BEAM_STEP_SEC;
        ship->phaser_drain[i] = (f32)rand() / (f32)RAND_MAX * BC_BEAM_STEP_SEC;
    }
    /* The cloaking device's too, from a draw made already: one more would shift all
     * later chance. */
    ship->cloak_clock = ship->phaser_drain[BC_MAX_PHASER_BANKS - 1] / BC_BEAM_STEP_SEC *
                        BC_CLOAK_TICK;
}

void bc_ship_place(bc_ship_state_t *ship, f32 x, f32 y, f32 z)
{
    ship->pos = (bc_vec3_t){ x, y, z };
    ship->pos_ref = ship->pos;
    ship->told.pos = ship->pos;
    ship->told.fwd = ship->fwd;
    ship->told.up = ship->up;
    ship->told.speed = ship->speed;
    ship->fly_left = 0.0f;
    ship->vel = ship->accel = ship->spin = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
}

/* The original's host lets a ship out of warp the warp time and this much after its
 * game began it: 8.55 to 8.59 s at a warp time of 5, measured on a stock server. */
#define WARP_BESIDES 3.55f
/* From there the original's arrival takes this much more: twice the warp effect's second. */
#define WARP_ARRIVAL 2.0f

void bc_ship_warp(bc_ship_state_t *ship, u8 to, f32 warp_time)
{
    if (!(warp_time >= 0.0f && warp_time <= 60.0f)) warp_time = 5.0f;
    /* The original starts another sequence for a repeat, and the one that runs still
     * arrives on its time. So a repeat never makes the way longer: else a game that
     * sends it every few seconds could not be hit at all. */
    if (ship->place != BC_PLACE_WARPING || warp_time + WARP_BESIDES < ship->warp_left)
        ship->warp_left = warp_time + WARP_BESIDES;
    ship->place = BC_PLACE_WARPING;
    ship->warp_to = to;
    ship->arriving = ship->bodies_spare = ship->fly_left = 0.0f;
    ship->warp_exit_given = false;              /* the caller says where, if it knows */
}

/* A game that has just arrived reports (0,0,0) for some 3 s and only then flies its ship
 * in, from WARP_FLY_IN short of where it said it would arrive, along its heading, to
 * there (WarpEngineSubsystem, seen in recordings). The original's host flies its own
 * copy in from the arrival on, so ours does, and its player's game takes over with its
 * first real position. After FLY_WINDOW a report of (0,0,0) is a position again. */
#define WARP_FLY_IN   700.0f
#define WARP_FLY_SEC  2.0f
#define FLY_WINDOW    8.0f

static void fly_in(bc_ship_state_t *ship, f32 dt)
{
    ship->fly_left -= dt;
    if (ship->fly_left <= 0.0f) {
        ship->fly_left = 0.0f;
        return;
    }
    f32 done = (FLY_WINDOW - ship->fly_left) / WARP_FLY_SEC;
    if (done > 1.0f) done = 1.0f;
    const f32 short_of = WARP_FLY_IN * (1.0f - done);
    ship->pos.x = ship->warp_exit.x - ship->fwd.x * short_of;
    ship->pos.y = ship->warp_exit.y - ship->fwd.y * short_of;
    ship->pos.z = ship->warp_exit.z - ship->fwd.z * short_of;
    ship->speed = done < 1.0f ? WARP_FLY_IN / WARP_FLY_SEC : 0.0f;
    ship->vel = (bc_vec3_t){ ship->fwd.x * ship->speed, ship->fwd.y * ship->speed,
                             ship->fwd.z * ship->speed };
    ship->accel = ship->spin = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    ship->told.pos = ship->pos;                 /* pos_ref stays its game's own */
    ship->told.speed = ship->speed;
}

bool bc_ship_warp_tick(bc_ship_state_t *ship, f32 dt)
{
    if (ship->place != BC_PLACE_WARPING) {
        if (ship->arriving > 0.0f) ship->arriving -= dt;
        if (ship->fly_left > 0.0f) fly_in(ship, dt);
        return false;
    }
    ship->warp_left -= dt;
    if (ship->warp_left > 0.0f) return false;
    ship->place = ship->warp_to;
    ship->arriving = WARP_ARRIVAL;
    const bc_vec3_t ref = ship->pos_ref;
    ship->fwd = ship->told.fwd;
    ship->up = ship->told.up;
    ship->speed = ship->told.speed;
    bc_ship_place(ship, ship->told.pos.x, ship->told.pos.y, ship->told.pos.z);
    ship->pos_ref = ref;        /* the game's next steps are counted from it */
    if (ship->warp_exit_given) {
        if (bc_vec3_len(ship->fwd) < 0.5f) ship->fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
        ship->fly_left = FLY_WINDOW;
        fly_in(ship, 0.0f);
    }
    return true;
}

int bc_ship_hull_index(const bc_ship_class_t *cls)
{
    for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
        if (strcmp(cls->subsystems[i].type, "hull") == 0) return i;
    }
    return -1;
}

static void add_slot(u8 *out, int *count, bool taken[BC_MAX_SUBSYSTEMS], int slot)
{
    if (slot < 0 || slot >= BC_MAX_SUBSYSTEMS || taken[slot]) return;
    taken[slot] = true;
    out[(*count)++] = (u8)slot;
}

int bc_ship_hit_order(const bc_ship_class_t *cls, u8 out[BC_MAX_SUBSYSTEMS])
{
    bool taken[BC_MAX_SUBSYSTEMS] = { false };
    int count = 0;
    int hull = bc_ship_hull_index(cls);
    if (hull >= 0) taken[hull] = true;

    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        add_slot(out, &count, taken, e->hp_index);
        for (int c = 0; c < e->child_count; c++)
            add_slot(out, &count, taken, e->child_hp_index[c]);
    }
    for (int i = 0; i < cls->subsystem_count; i++) add_slot(out, &count, taken, i);
    if (hull >= 0) out[count++] = (u8)hull;
    return count;
}

void bc_ship_set_hull_hp(bc_ship_state_t *ship,
                         const bc_ship_class_t *cls,
                         f32 hp)
{
    if (hp < 0.0f) hp = 0.0f;
    ship->hull_hp = hp;
    int idx = bc_ship_hull_index(cls);
    if (idx >= 0) ship->subsystem_hp[idx] = hp;
}

const bc_subsystem_def_t *bc_ship_own_part(const bc_ship_class_t *cls, int hp_index)
{
    if (hp_index >= 0 && hp_index < cls->subsystem_count && hp_index < BC_MAX_SUBSYSTEMS)
        return &cls->subsystems[hp_index];
    for (int i = 0; i < cls->engine_count; i++)
        if (cls->engine_slot[i] == hp_index) return &cls->engines[i];
    return NULL;
}

const bc_subsystem_def_t *bc_ship_part(const bc_ship_class_t *cls,
                                       int hp_index, f32 *max)
{
    if (hp_index < 0 || hp_index >= BC_MAX_SUBSYSTEMS) return NULL;
    const bc_subsystem_def_t *own = bc_ship_own_part(cls, hp_index);
    if (own) {
        *max = own->max_condition;
        return own;
    }

    const bc_ss_list_t *sl = &cls->ser_list;
    for (int i = 0; i < sl->count; i++) {
        const bc_ss_entry_t *e = &sl->entries[i];
        if (e->hp_index != hp_index || e->child_count == 0) continue;
        int first = e->child_hp_index[0];
        if (first < 0 || first >= cls->subsystem_count) return NULL;
        *max = e->max_condition;
        return &cls->subsystems[first];
    }
    return NULL;
}

void bc_ship_start_dying(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 seconds)
{
    /* The weapon systems go at once, their banks and tubes do not. */
    for (int i = 0; i < cls->ser_list.count; i++) {
        int idx = cls->ser_list.entries[i].hp_index;
        f32 max;
        const bc_subsystem_def_t *ss = bc_ship_part(cls, idx, &max);
        if (ss && (strcmp(ss->type, "phaser") == 0 ||
                   strcmp(ss->type, "pulse_weapon") == 0 ||
                   strcmp(ss->type, "torpedo_tube") == 0 ||
                   strcmp(ss->type, "tractor_beam") == 0))
            ship->subsystem_hp[idx] = 0.0f;
    }
    ship->dying_time = seconds;
    ship->dying_step = 0.0f;
}

void bc_ship_dying_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 dt)
{
    if (ship->dying_time <= 0.0f || dt <= 0.0f) return;

    ship->dying_step -= dt;
    while (ship->dying_step <= 0.0f) {
        ship->dying_step += BC_DYING_STEP_SEC;
        bc_ship_set_hull_hp(ship, cls,
                            ship->hull_hp - cls->hull_hp * BC_DYING_HULL_LOSS);
    }

    ship->dying_time -= dt;
    if (ship->dying_time < 0.0f) ship->dying_time = 0.0f;
}

/* Give a system the number the data names for it, or, on the second pass, the
 * lowest number nobody has. */
static void assign_part(bc_ship_state_t *ship, bool used[256], bool named_pass,
                        u8 part, int hp_index)
{
    if ((part != 0) != named_pass) return;
    if (part == 0) {
        part = 1;
        while (used[part] && part < 255) part++;
        if (used[part]) return;                 /* the loader lets no such ship through */
    }
    used[part] = true;
    if (hp_index >= 0 && hp_index < BC_MAX_SUBSYSTEMS)
        ship->subsys_obj_id[hp_index] = ship->object_id + part;
}

int bc_ship_last_part(const bc_ship_class_t *cls)
{
    const bc_ss_list_t *sl = &cls->ser_list;
    int last = sl->total_hp_slots > cls->subsystem_count ? sl->total_hp_slots
                                                         : cls->subsystem_count;
    for (int i = 0; i < sl->count; i++) {       /* those without a number fill the gaps */
        const bc_ss_entry_t *e = &sl->entries[i];
        if (e->part > last) last = e->part;
        for (int c = 0; c < e->child_count; c++)
            if (e->child_part[c] > last) last = e->child_part[c];
    }
    return last;
}

void bc_ship_assign_subsystem_ids(bc_ship_state_t *ship,
                                  const bc_ship_class_t *cls)
{
    const bc_ss_list_t *sl = &cls->ser_list;
    bool used[256] = { false };

    memset(ship->subsys_obj_id, 0, sizeof(ship->subsys_obj_id));

    /* A client numbers the systems of a ship by itself, so events must use its
     * numbers. The data has them for every ship a player can choose; systems
     * without one, as in mods, fill the gaps in list order. */
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < sl->count; i++) {
            const bc_ss_entry_t *e = &sl->entries[i];
            assign_part(ship, used, pass == 0, e->part, e->hp_index);
            for (int c = 0; c < e->child_count; c++)
                assign_part(ship, used, pass == 0, e->child_part[c],
                            e->child_hp_index[c]);
        }
    }

    /* Find and record the repair subsystem's object ID */
    ship->repair_subsys_obj_id = -1;
    for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
        if (strcmp(cls->subsystems[i].type, "repair") == 0) {
            ship->repair_subsys_obj_id = ship->subsys_obj_id[i];
            break;
        }
    }
}

int bc_ship_serialize(const bc_ship_state_t *ship,
                      const bc_ship_class_t *cls,
                      u8 *buf, int buf_size)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    /* Object ID */
    if (!bc_buf_write_i32(&b, ship->object_id)) return -1;

    /* Species ID (u8) -- BC 1.1 wire format confirmed by bc_parse_ship_blob_header */
    if (!bc_buf_write_u8(&b, (u8)cls->species_id)) return -1;

    /* Position (3x f32) */
    if (!bc_buf_write_f32(&b, ship->pos.x)) return -1;
    if (!bc_buf_write_f32(&b, ship->pos.y)) return -1;
    if (!bc_buf_write_f32(&b, ship->pos.z)) return -1;

    /* Quaternion (4x f32) */
    if (!bc_buf_write_f32(&b, ship->quat[0])) return -1;
    if (!bc_buf_write_f32(&b, ship->quat[1])) return -1;
    if (!bc_buf_write_f32(&b, ship->quat[2])) return -1;
    if (!bc_buf_write_f32(&b, ship->quat[3])) return -1;

    /* Forward + Up (6x f32) */
    if (!bc_buf_write_f32(&b, ship->fwd.x)) return -1;
    if (!bc_buf_write_f32(&b, ship->fwd.y)) return -1;
    if (!bc_buf_write_f32(&b, ship->fwd.z)) return -1;
    if (!bc_buf_write_f32(&b, ship->up.x)) return -1;
    if (!bc_buf_write_f32(&b, ship->up.y)) return -1;
    if (!bc_buf_write_f32(&b, ship->up.z)) return -1;

    /* Speed */
    if (!bc_buf_write_f32(&b, ship->speed)) return -1;

    /* Hull HP */
    if (!bc_buf_write_f32(&b, ship->hull_hp)) return -1;

    /* Shield HP (6 facings) */
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) {
        if (!bc_buf_write_f32(&b, ship->shield_hp[i])) return -1;
    }

    /* Subsystem count + HP per subsystem */
    if (!bc_buf_write_u16(&b, (u16)cls->subsystem_count)) return -1;
    for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
        if (!bc_buf_write_f32(&b, ship->subsystem_hp[i])) return -1;
    }

    /* Cloak state */
    if (!bc_buf_write_u8(&b, ship->cloak_state)) return -1;

    /* Torpedo type */
    if (!bc_buf_write_u8(&b, ship->torpedo_type)) return -1;

    return (int)b.pos;
}

int bc_ship_build_create_packet(const bc_ship_state_t *ship,
                                const bc_ship_class_t *cls,
                                u8 *buf, int buf_size)
{
    /* Serialize the ship blob first into a temp buffer */
    u8 blob[1024];
    int blob_len = bc_ship_serialize(ship, cls, blob, (int)sizeof(blob));
    if (blob_len < 0) return -1;

    return bc_build_object_create_team(buf, buf_size,
                                       ship->owner_slot, ship->team_id,
                                       blob, blob_len);
}

