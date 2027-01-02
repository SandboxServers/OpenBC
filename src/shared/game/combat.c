#include "openbc/hull.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/ship_power.h"
#include "openbc/telemetry.h"
#include <string.h>
#include <math.h>

/* --- Helpers to find weapon subsystem indices --- */

/* Find the N-th phaser/pulse subsystem in the ship class definition.
 * Returns subsystem index in cls->subsystems[], or -1. */
static int find_phaser_subsys(const bc_ship_class_t *cls, int bank_idx)
{
    int count = 0;
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, "phaser") == 0 ||
            strcmp(cls->subsystems[i].type, "pulse_weapon") == 0) {
            if (count == bank_idx) return i;
            count++;
        }
    }
    return -1;
}

/* Find the N-th torpedo tube subsystem. */
static int find_torpedo_subsys(const bc_ship_class_t *cls, int tube_idx)
{
    int count = 0;
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, "torpedo_tube") == 0) {
            if (count == tube_idx) return i;
            count++;
        }
    }
    return -1;
}

/* Find first subsystem by type string, or -1 if not found. */
static int find_subsys_by_type(const bc_ship_class_t *cls, const char *type)
{
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, type) == 0)
            return i;
    }
    return -1;
}

/* Find serialization list entry by HP slot index, or -1. */
static int find_ser_entry_by_hp_index(const bc_ship_class_t *cls, int hp_index)
{
    const bc_ss_list_t *sl = &cls->ser_list;
    for (int i = 0; i < sl->count; i++) {
        if (sl->entries[i].hp_index == hp_index)
            return i;
    }
    return -1;
}

/* Health of an HP slot, 0-1. */
static f32 condition(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                     int slot)
{
    f32 max = 0.0f;
    if (!bc_ship_part(cls, slot, &max) || max <= 0.0f) return 0.0f;
    return ship->subsystem_hp[slot] / max;
}

/* A weapon is as good as itself and the group it belongs to together. */
static f32 weapon_condition(const bc_ship_state_t *ship,
                            const bc_ship_class_t *cls, int ss_idx)
{
    int group = cls->subsystems[ss_idx].parent_idx;
    f32 own = condition(ship, cls, ss_idx);
    return group >= 0 ? own * condition(ship, cls, group) : own;
}

/* Has the weapon, or its group, lost so much health that it stops working? */
static bool weapon_disabled(const bc_ship_state_t *ship,
                            const bc_ship_class_t *cls, int ss_idx)
{
    f32 health = weapon_condition(ship, cls, ss_idx);
    return health <= 0.0f || health < cls->subsystems[ss_idx].disabled_pct;
}

bool bc_combat_weapon_disabled(const bc_ship_state_t *ship, const bc_ship_class_t *cls, int hp)
{
    return hp < 0 || hp >= cls->subsystem_count || weapon_disabled(ship, cls, hp);
}

/* --- Charge / Cooldown ticks --- */

/* steps: phasers are charged for the time they have rested, and dt is for cannons only */
static void charge_banks(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                         f32 power_level, f32 dt, f32 phaser_factor, bool steps)
{
    if (!ship->alive || (dt <= 0.0f && !steps)) return;

    int bank_idx = 0;
    for (int i = 0; i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *ss = &cls->subsystems[i];
        if (strcmp(ss->type, "phaser") != 0 &&
            strcmp(ss->type, "pulse_weapon") != 0) continue;
        if (bank_idx >= BC_MAX_PHASER_BANKS) break;

        bool phaser = strcmp(ss->type, "phaser") == 0;
        f32 time = dt;
        if (steps && phaser) {
            time = ship->phaser_rested[bank_idx];
            ship->phaser_rested[bank_idx] = 0.0f;
        }

        /* The group has to work; the bank itself only charges more slowly. */
        f32 group = ss->parent_idx >= 0
                  ? condition(ship, cls, ss->parent_idx) : 1.0f;
        const bc_subsystem_def_t *own = bc_ship_own_part(cls, ss->parent_idx);
        if (group > (own ? own->disabled_pct : ss->disabled_pct) && !ship->phaser_firing[bank_idx]) {
            f32 rate = ss->recharge_rate * condition(ship, cls, i) *
                       power_level * bc_ship_power_to(ship, cls, i);
            if (phaser) rate *= phaser_factor;
            ship->phaser_charge[bank_idx] += rate * time;
            if (ship->phaser_charge[bank_idx] > ss->max_charge) {
                ship->phaser_charge[bank_idx] = ss->max_charge;
            }
        }
        bank_idx++;
    }
}

void bc_combat_charge_tick(bc_ship_state_t *ship,
                           const bc_ship_class_t *cls,
                           f32 power_level, f32 dt)
{
    charge_banks(ship, cls, power_level, dt, BC_RECHARGE_FACTOR, false);
}

void bc_combat_charge_step(bc_ship_state_t *ship,
                           const bc_ship_class_t *cls,
                           f32 power_level, f32 cannons_dt)
{
    charge_banks(ship, cls, power_level, cannons_dt, BC_RECHARGE_FACTOR, true);
}

void bc_combat_charge_own_tick(bc_ship_state_t *ship,
                               const bc_ship_class_t *cls,
                               f32 power_level, f32 dt)
{
    charge_banks(ship, cls, power_level, dt, 1.0f, false);
}

void bc_combat_torpedo_tick(bc_ship_state_t *ship,
                            const bc_ship_class_t *cls,
                            f32 dt)
{
    if (!ship->alive || dt <= 0.0f) return;

    /* Type switch timer */
    if (ship->torpedo_switching) {
        ship->torpedo_switch_timer -= dt;
        if (ship->torpedo_switch_timer <= 0.0f) {
            ship->torpedo_switching = false;
            ship->torpedo_switch_timer = 0.0f;
        }
    }

    int tube_idx = 0;
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, "torpedo_tube") != 0) continue;
        if (tube_idx >= BC_MAX_TORPEDO_TUBES) break;

        if (ship->torpedo_cooldown[tube_idx] > 0.0f) {
            ship->torpedo_cooldown[tube_idx] -= dt * bc_ship_power_to(ship, cls, i);
            if (ship->torpedo_cooldown[tube_idx] < 0.0f) {
                ship->torpedo_cooldown[tube_idx] = 0.0f;
            }
        }
        tube_idx++;
    }
}

/* --- Phaser fire --- */

/* Could the phaser at ss_idx fire, given charge? */
static bool phaser_works(const bc_ship_state_t *ship,
                         const bc_ship_class_t *cls, int ss_idx)
{
    return ship->alive && bc_cloak_can_fire(ship) &&
           !weapon_disabled(ship, cls, ss_idx);
}

bool bc_combat_can_fire_phaser(const bc_ship_state_t *ship,
                               const bc_ship_class_t *cls,
                               int bank_idx)
{
    if (bank_idx < 0 || bank_idx >= BC_MAX_PHASER_BANKS) return false;

    int ss_idx = find_phaser_subsys(cls, bank_idx);
    if (ss_idx < 0 || !phaser_works(ship, cls, ss_idx)) return false;

    /* Must have minimum charge */
    return ship->phaser_charge[bank_idx] >=
           cls->subsystems[ss_idx].min_firing_charge;
}

int bc_combat_fire_phaser(bc_ship_state_t *shooter,
                          const bc_ship_class_t *cls,
                          int bank_idx,
                          i32 target_id,
                          u8 *buf, int buf_size)
{
    if (!bc_combat_can_fire_phaser(shooter, cls, bank_idx)) return -1;

    /* Reset charge */
    shooter->phaser_charge[bank_idx] = 0.0f;

    /* Build PulseFire packet with shooter's forward as direction */
    return bc_build_pulse_fire(buf, buf_size,
                               shooter->object_id, 0,
                               shooter->fwd.x, shooter->fwd.y, shooter->fwd.z,
                               (target_id >= 0), target_id);
}

/* --- Torpedo fire --- */

/* Why this tube may not fire; NULL if it may. */
static const char *tube_refuses(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                                int tube_idx)
{
    if (!ship->alive) return "ship lost";
    if (!bc_cloak_can_fire(ship)) return "cloaked";
    if (ship->torpedo_switching) return "switching type";
    if (tube_idx < 0 || tube_idx >= BC_MAX_TORPEDO_TUBES) return "no such tube";

    int ss_idx = find_torpedo_subsys(cls, tube_idx);
    if (ss_idx < 0) return "no such tube";
    if (weapon_disabled(ship, cls, ss_idx)) return "weapon down";

    if (ship->torpedo_cooldown[tube_idx] > 0.0f) return "reloading";

    return NULL;
}

bool bc_combat_can_fire_torpedo(const bc_ship_state_t *ship,
                                const bc_ship_class_t *cls,
                                int tube_idx)
{
    const char *why = tube_refuses(ship, cls, tube_idx);
    if (bc_tel_on && tube_idx >= 0 && tube_idx < BC_MAX_TORPEDO_TUBES) {
        static struct { u32 ship; const char *why; } last[32][BC_MAX_TORPEDO_TUBES];
        int slot = ship->owner_slot < 32 ? ship->owner_slot : 0;
        if (last[slot][tube_idx].ship != ship->instance || last[slot][tube_idx].why != why) {
            last[slot][tube_idx].ship = ship->instance;
            last[slot][tube_idx].why = why;
            TEL("fire.decision", slot, TEL_SHIP(ship->instance), TEL_N("tube", tube_idx),
                TEL_N("may", !why), TEL_S("why", why ? why : "may"),
                TEL_N("reload_left", ship->torpedo_cooldown[tube_idx]),
                TEL_N("torpedo_type", ship->torpedo_type), TEL_N("cloak", ship->cloak_state));
        }
    }
    return !why;
}

int bc_combat_fire_torpedo(bc_ship_state_t *shooter,
                           const bc_ship_class_t *cls,
                           int tube_idx,
                           i32 target_id,
                           bc_vec3_t direction,
                           u8 player_id,
                           u8 *buf, int buf_size)
{
    if (!bc_combat_can_fire_torpedo(shooter, cls, tube_idx)) return -1;

    int ss_idx = find_torpedo_subsys(cls, tube_idx);
    if (ss_idx < 0) return -1;

    /* Set cooldown */
    shooter->torpedo_cooldown[tube_idx] = cls->subsystems[ss_idx].reload_delay;

    /* Build TorpedoFire packet */
    return bc_build_torpedo_fire(buf, buf_size,
                                  shooter->subsys_obj_id[ss_idx],
                                  player_id,
                                  direction.x, direction.y, direction.z,
                                  (target_id >= 0), target_id,
                                  (bc_hull_point_t){0, 0, 0, 0});
}

void bc_combat_switch_torpedo_type(bc_ship_state_t *ship,
                                   const bc_ship_class_t *cls,
                                   u8 new_type)
{
    if (ship->torpedo_type == new_type) return;
    ship->torpedo_type = new_type;
    ship->torpedo_switching = true;

    /* Find max reload delay among all tubes */
    f32 max_delay = 0.0f;
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, "torpedo_tube") == 0) {
            if (cls->subsystems[i].reload_delay > max_delay) {
                max_delay = cls->subsystems[i].reload_delay;
            }
        }
    }
    ship->torpedo_switch_timer = max_delay;
}

/* --- Damage system --- */

/* Rotate a world-space vector into the ship's frame.
 * Local axes: fwd = +Y, up = +Z, right = cross(fwd, up) = +X */
static bc_vec3_t world_to_ship(const bc_ship_state_t *ship, bc_vec3_t v)
{
    bc_vec3_t right = bc_vec3_cross(ship->fwd, ship->up);
    bc_vec3_t local = {
        bc_vec3_dot(v, right),
        bc_vec3_dot(v, ship->fwd),
        bc_vec3_dot(v, ship->up),
    };
    return local;
}

/* --- Held phasers --- */

bool bc_combat_is_phaser_group(const bc_ship_state_t *ship,
                               const bc_ship_class_t *cls, i32 weapon_id)
{
    const bc_ss_list_t *sl = &cls->ser_list;
    bool captured = false;
    for (int i = 0; i < sl->count; i++) {
        const bc_ss_entry_t *e = &sl->entries[i];
        if (e->part != 0) captured = true;
        if (e->hp_index < 0 || e->hp_index >= BC_MAX_SUBSYSTEMS) continue;
        if (ship->subsys_obj_id[e->hp_index] != weapon_id) continue;
        for (int j = 0; j < cls->subsystem_count; j++) {
            if (cls->subsystems[j].parent_idx == e->hp_index &&
                strcmp(cls->subsystems[j].type, "phaser") == 0) return true;
        }
    }
    return !captured && weapon_id > ship->object_id &&
           weapon_id <= ship->object_id + 255;
}

static bool in_arc(const bc_subsystem_def_t *ss, f32 width, f32 height)
{
    return width >= ss->arc_width[0] && width < ss->arc_width[1] &&
           height >= ss->arc_height[0] && height < ss->arc_height[1];
}

/* Some banks, nearly all of them mods', have a forward and an up that are not at right
 * angles, or not of length 1. The original measures with them as they are, which makes
 * the arc another than the two limits say. */
static bool is_askew(const bc_subsystem_def_t *ss)
{
    return fabsf(bc_vec3_dot(ss->forward, ss->up)) > 0.01f ||
           fabsf(bc_vec3_dot(ss->forward, ss->forward) - 1.0f) > 0.02f;
}

/* The angle from an axis to what is left of d without its share along the other one,
 * with the sign of the side it lies on. */
static f32 askew_angle(bc_vec3_t axis, bc_vec3_t d, bc_vec3_t without, bc_vec3_t side)
{
    bc_vec3_t flat = bc_vec3_normalize(
        bc_vec3_sub(d, bc_vec3_scale(without, bc_vec3_dot(d, without))));
    f32 angle = acosf(fmaxf(-1.0f, fminf(1.0f, bc_vec3_dot(axis, flat))));
    return bc_vec3_dot(flat, side) < 0.0f ? -angle : angle;
}

/* How high a point, given from the arc's centre, lies seen from where the beam
 * would leave the arc at this width angle. */
static f32 height_from_arc(const bc_subsystem_def_t *ss, bc_vec3_t d, f32 width)
{
    bc_vec3_t right = bc_vec3_cross(ss->forward, ss->up);
    bc_vec3_t out = bc_vec3_add(bc_vec3_scale(ss->forward, cosf(width)),
                                bc_vec3_scale(right, sinf(width)));
    if (ss->length > 0.0f || ss->width > 0.0f) {
        bc_vec3_t from = bc_vec3_add(
            bc_vec3_scale(ss->forward, cosf(width) * ss->length),
            bc_vec3_scale(right, sinf(width) * ss->width));
        d = bc_vec3_sub(d, from);
        out = bc_vec3_normalize(from);
    }
    if (is_askew(ss)) {
        out = bc_vec3_normalize(out);
        return askew_angle(out, d, bc_vec3_cross(out, ss->up), ss->up);
    }
    return atan2f(bc_vec3_dot(d, ss->up), bc_vec3_dot(d, out));
}

/* Does the bank's firing arc hold a point given in the ship's frame, and at which
 * width angle? It may also do so from the far side of the arc. */
static bool phaser_bears(const bc_subsystem_def_t *ss, bc_vec3_t local, f32 *at)
{
    bc_vec3_t d = bc_vec3_sub(local, ss->arc_centre);
    bc_vec3_t right = bc_vec3_cross(ss->forward, ss->up);
    f32 width = is_askew(ss)
              ? askew_angle(ss->forward, d, ss->up, right)
              : atan2f(bc_vec3_dot(d, right), bc_vec3_dot(d, ss->forward));
    if (!in_arc(ss, width, height_from_arc(ss, d, width))) {
        width += width > 0.0f ? -3.14159265f : 3.14159265f;
        if (!in_arc(ss, width, height_from_arc(ss, d, width))) return false;
    }
    if (at) *at = width;
    return true;
}

/* Where a beam at a point, given in the ship's frame, leaves the bank: the point of
 * its arc that faces it, found anew for every step of fire. A bank whose arc does not
 * hold the point stands at the arc's middle. */
static bc_vec3_t beam_from(const bc_subsystem_def_t *ss, bc_vec3_t local)
{
    f32 width;
    if (strcmp(ss->type, "phaser") != 0 || !phaser_bears(ss, local, &width))
        return ss->position;
    bc_vec3_t right = bc_vec3_cross(ss->forward, ss->up);
    return bc_vec3_add(ss->arc_centre,
        bc_vec3_add(bc_vec3_scale(ss->forward, cosf(width) * ss->length),
                    bc_vec3_scale(right, sinf(width) * ss->width)));
}

/* What is left of a bank's damage this far out. */
static f32 falloff(const bc_subsystem_def_t *ss, f32 dist)
{
    return dist > ss->max_damage_distance ? ss->max_damage_distance / dist : 1.0f;
}

/* Damage a bank does in seconds of fire at a point in the ship's frame. */
static f32 beam_damage(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                       int ss_idx, bc_vec3_t local, f32 met_at, f32 seconds)
{
    const bc_subsystem_def_t *ss = &cls->subsystems[ss_idx];
    /* The original measures to the bubble or the hull the beam meets. */
    f32 dist = met_at > 0.0f ? met_at : bc_vec3_dist(local, beam_from(ss, local));
    f32 reach = falloff(ss, dist);
    f32 level = ship->phaser_level == 0 ? 0.25f : 0.5f;
    return ss->max_damage * weapon_condition(ship, cls, ss_idx) * reach *
           level * seconds;
}

/* The point aimed at, seen from the shooter's own frame. Banks are chosen by it: a
 * ship's hull may lie out of an arc that its centre is in. */
static bc_vec3_t aim_from(const bc_ship_state_t *ship, const bc_ship_state_t *target)
{
    bc_vec3_t at = bc_combat_ship_to_world(target, ship->phaser_aim);
    return world_to_ship(ship, bc_vec3_sub(at, ship->pos));
}

bool bc_combat_weapon_bears(const bc_ship_state_t *ship, const bc_ship_class_t *cls, int hp,
                            bc_vec3_t at)
{
    return hp >= 0 && hp < cls->subsystem_count &&
           phaser_bears(&cls->subsystems[hp], world_to_ship(ship, bc_vec3_sub(at, ship->pos)), NULL);
}

void bc_combat_release_past_shields(const bc_ship_state_t *ship, bool past[BC_MAX_PHASER_BANKS])
{
    bool taken = false;
    for (int bank = 0; bank < BC_MAX_PHASER_BANKS; bank++) {
        past[bank] = false;
        /* Still charging up, a beam has no target yet and does no damage step. */
        if (!ship->phaser_firing[bank] ||
            ship->phaser_lit[bank] <= BC_BEAM_CHARGE_SEC) continue;
        past[bank] = taken;
        taken = true;
    }
}

f32 bc_combat_phaser_release(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                             const bc_ship_state_t *target, f32 *hits)
{
    f32 total = 0.0f;
    if (hits) memset(hits, 0, BC_MAX_PHASER_BANKS * sizeof(*hits));
    if (cls && target) {
        bc_vec3_t local = aim_from(ship, target);
        for (int bank = 0; bank < BC_MAX_PHASER_BANKS; bank++) {
            if (ship->phaser_held[bank] <= 0.0f) continue;
            f32 damage = beam_damage(ship, cls, find_phaser_subsys(cls, bank),
                                     local, ship->phaser_reach[bank],
                                     ship->phaser_held[bank]);
            if (hits) hits[bank] = damage;
            total += damage;
        }
    }
    ship->phaser_target_id = -1;
    memset(ship->phaser_firing, 0, sizeof(ship->phaser_firing));
    memset(ship->phaser_lit, 0, sizeof(ship->phaser_lit));
    memset(ship->phaser_held, 0, sizeof(ship->phaser_held));
    return total;
}

bool bc_combat_beam_reaches(bc_vec3_t from, bc_vec3_t point)
{
    return bc_vec3_dist(from, point) <= BC_PHASER_MAX_RANGE;
}

/* The output of the power plant has to cover what a bank discharges a second: 1 at
 * normal and high power, DISCHARGE at low. Only a plant all but gone falls short. */
static bool plant_feeds(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    int entry = cls->ser_list.reactor_entry_idx;
    if (entry < 0) return true;
    const bc_ss_entry_t *reactor = &cls->ser_list.entries[entry];
    f32 condition = reactor->max_condition > 0.0f
                  ? ship->subsystem_hp[reactor->hp_index] / reactor->max_condition : 1.0f;
    return cls->power_output * condition >= (ship->phaser_level == 0 ? 0.35f : 1.0f);
}

/* Why this bank may not fire at a point in the ship's frame, or go on firing; NULL if it
 * may. */
static const char *bank_refuses(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                                int ss_idx, int bank, bc_vec3_t local)
{
    const bc_subsystem_def_t *ss = &cls->subsystems[ss_idx];
    f32 needed = ship->phaser_firing[bank] ? 0.0f : ss->min_firing_charge;
    if (strcmp(ss->type, "phaser") != 0) return "not a beam";
    if (!(ship->phaser_charge[bank] > 0.0f)) return "empty";
    if (!(ship->phaser_charge[bank] >= needed)) return "charging";
    if (ship->phaser_hidden[bank]) return "hidden";
    if (!phaser_works(ship, cls, ss_idx)) return "weapon down";
    if (!phaser_bears(ss, local, NULL)) return "outside arc";
    if (!plant_feeds(ship, cls)) return "no power";
    if (!(ship->phaser_firing[bank] ||
          bc_vec3_dist(local, beam_from(ss, local)) <= BC_PHASER_MAX_RANGE))
        return "out of range";
    return NULL;
}

/* A decision is told when its answer changes, with what it was made from and held to. */
static void tell_bank(const bc_ship_state_t *ship, const bc_ship_class_t *cls, int ss_idx,
                      int bank, bc_vec3_t local, const char *why)
{
    static struct { u32 ship; const char *why; } last[32][BC_MAX_PHASER_BANKS];
    int slot = ship->owner_slot < 32 ? ship->owner_slot : 0;
    if (last[slot][bank].ship == ship->instance && last[slot][bank].why == why) return;
    last[slot][bank].ship = ship->instance;
    last[slot][bank].why = why;

    const bc_subsystem_def_t *ss = &cls->subsystems[ss_idx];
    TEL("fire.decision", slot, TEL_SHIP(ship->instance), TEL_N("bank", bank),
        TEL_N("may", !why), TEL_S("why", why ? why : "may"), TEL_DATA("weapon", ss->name),
        TEL_N("target_x", local.x), TEL_N("target_y", local.y), TEL_N("target_z", local.z),
        TEL_N("range", bc_vec3_dist(local, ss->position)),
        TEL_N("max_range", BC_PHASER_MAX_RANGE),
        TEL_N("arc_width_min", ss->arc_width[0]), TEL_N("arc_width_max", ss->arc_width[1]),
        TEL_N("arc_height_min", ss->arc_height[0]), TEL_N("arc_height_max", ss->arc_height[1]),
        TEL_N("forward_x", ss->forward.x), TEL_N("forward_y", ss->forward.y),
        TEL_N("forward_z", ss->forward.z),
        TEL_N("charge", ship->phaser_charge[bank]), TEL_N("least_charge", ss->min_firing_charge),
        TEL_N("max_charge", ss->max_charge), TEL_N("firing", ship->phaser_firing[bank]),
        TEL_N("level", ship->phaser_level), TEL_N("cloak", ship->cloak_state));
}

/* Can this bank fire at a point in the ship's frame, or go on firing? */
static bool bank_fires(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                       int ss_idx, int bank, bc_vec3_t local)
{
    const char *why = bank_refuses(ship, cls, ss_idx, bank, local);
    if (bc_tel_on && strcmp(cls->subsystems[ss_idx].type, "phaser") == 0)
        tell_bank(ship, cls, ss_idx, bank, local, why);
    return !why;
}

/* The first bank that can fire, starting with the one that did last; -1 = none. */
static int next_bank(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                     bc_vec3_t local)
{
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) {
        int bank = (ship->phaser_last + i) % BC_MAX_PHASER_BANKS;
        int ss_idx = find_phaser_subsys(cls, bank);
        if (ss_idx >= 0 && bank_fires(ship, cls, ss_idx, bank, local)) return bank;
    }
    return -1;
}

bool bc_combat_phasers_ready(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                             const bc_ship_state_t *target)
{
    return next_bank(ship, cls, aim_from(ship, target)) >= 0;
}

void bc_combat_phaser_idle_tick(bc_ship_state_t *ship, f32 dt)
{
    for (int i = 0; i < BC_MAX_PHASER_BANKS; i++) {
        f32 now = ship->phaser_drain[i] + dt;
        ship->phaser_drain[i] = fmodf(now, BC_BEAM_STEP_SEC);
        ship->phaser_rested[i] += now - ship->phaser_drain[i];
    }
}

/* A bank that fires goes on while it can. One that does not looks only once in a
 * step of its clock whether it can open fire. */
static bool bank_opens(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                       int bank, bc_vec3_t local, f32 dt)
{
    int ss_idx = find_phaser_subsys(cls, bank);
    if (ss_idx < 0) return false;

    f32 *look = &ship->phaser_look[bank];
    *look += dt;
    bool due = *look >= BC_BEAM_STEP_SEC;
    if (due) *look = fmodf(*look, BC_BEAM_STEP_SEC);
    else if (ship->phaser_firing[bank]) *look = 0.0f;
    return (due || ship->phaser_firing[bank]) &&
           bank_fires(ship, cls, ss_idx, bank, local);
}

/* Of a ship that fires one bank at a time: the one that does, or -1. They are asked
 * in turn, from the one that fired last round to that one again: asked twice, its
 * clock runs twice as fast. */
static int bank_in_turn(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                        bc_vec3_t local, f32 dt)
{
    int last = ship->phaser_last;
    for (int i = 0; i <= BC_MAX_PHASER_BANKS; i++) {
        int bank = (last + i) % BC_MAX_PHASER_BANKS;
        if (bank_opens(ship, cls, bank, local, dt)) return bank;
    }
    return -1;
}

/* One turn of the original host's loop for a ship that holds its phasers. */
static f32 phaser_hold_frame(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                      bc_vec3_t local, f32 dt, f32 *hits)
{
    f32 total = 0.0f;
    int bank = -1;
    int only = cls->phasers_single ? bank_in_turn(ship, cls, local, dt) : -1;
    if (only >= 0) ship->phaser_last = (u8)only;

    for (int i = 0; i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *ss = &cls->subsystems[i];
        bool pulse = strcmp(ss->type, "pulse_weapon") == 0;
        if (!pulse && strcmp(ss->type, "phaser") != 0) continue;
        if (++bank >= BC_MAX_PHASER_BANKS) break;
        if (pulse) continue; /* these fire projectiles */

        bool *firing = &ship->phaser_firing[bank];
        f32 *charge = &ship->phaser_charge[bank];
        f32 *held = &ship->phaser_held[bank];
        *firing = cls->phasers_single ? bank == only
                                      : bank_opens(ship, cls, bank, local, dt);

        bool fired = *firing;
        f32 *drain = &ship->phaser_drain[bank];
        f32 was = ship->phaser_lit[bank], now = was + dt;
        *drain += dt;
        while (*drain > BC_BEAM_STEP_SEC) {
            *drain -= BC_BEAM_STEP_SEC;
            f32 at = was + dt - *drain;         /* when, in this beam's time */
            if (!*firing) ship->phaser_rested[bank] += BC_BEAM_STEP_SEC;
            if (!*firing || at <= BC_BEAM_CHARGE_SEC) continue;
            /* Not by the bank's own discharge rate, which the original never asks for */
            *charge -= BC_BEAM_STEP_SEC * (ship->phaser_level == 0 ? 0.35f : 1.0f);
            if (*charge <= 0.0f) {              /* that was the end of it */
                *charge = 0.0f;
                *firing = false;
                now = at;
            }
        }

        if (fired) {        /* of this step, the part on the target */
            f32 full = BC_BEAM_CHARGE_SEC + BC_BEAM_GROW_SEC;
            f32 from = was > full ? was : full;
            if (now > from) *held += now - from;
            ship->phaser_lit[bank] = now;
        }
        if (!*firing) ship->phaser_lit[bank] = 0.0f;

        /* Damage is done in lumps of half a second; the rest when the beam stops. */
        if (*held > 0.0f && (!*firing || *held > BC_BEAM_DAMAGE_SEC)) {
            f32 done = *held;
            if (*firing) done = BC_BEAM_DAMAGE_SEC * floorf(done / BC_BEAM_DAMAGE_SEC);
            f32 damage = beam_damage(ship, cls, i, local, ship->phaser_reach[bank], done);
            *held -= done;
            if (hits) hits[bank] += damage;
            total += damage;
        }
    }
    return total;
}

/* The original steps its guns once a turn of its loop. A bank's look and its charge are two
 * clocks of 0.33 s that stand almost together after a beam has run out, so a bank
 * that fills in the turn of its look waits one look more, about every other
 * time. A step of which ten are exactly 0.33 s never does that: the clocks go in
 * turns of 1/64 s, as on the measured original hosts, whatever our tick. */
static f32 phaser_hold(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                       const bc_ship_state_t *target, f32 dt, f32 *hits, bool charge)
{
    bc_vec3_t local = aim_from(ship, target);
    f32 total = 0.0f;
    if (hits) memset(hits, 0, BC_MAX_PHASER_BANKS * sizeof(*hits));
    ship->phaser_frame += dt;
    while (ship->phaser_frame >= BC_GUN_FRAME_SEC) {
        ship->phaser_frame -= BC_GUN_FRAME_SEC;
        total += phaser_hold_frame(ship, cls, local, BC_GUN_FRAME_SEC, hits);
        /* A bank full by now fires in the next picture. The last picture's charge
         * comes with the caller's charge step. */
        if (charge && ship->phaser_frame >= BC_GUN_FRAME_SEC)
            bc_combat_charge_step(ship, cls, 1.0f, 0.0f);
    }
    return total;
}

f32 bc_combat_phaser_hold_tick(bc_ship_state_t *ship,
                               const bc_ship_class_t *cls,
                               const bc_ship_state_t *target,
                               f32 dt, f32 *hits)
{
    return phaser_hold(ship, cls, target, dt, hits, true);
}

f32 bc_combat_phaser_hold_own_tick(bc_ship_state_t *ship,
                                   const bc_ship_class_t *cls,
                                   const bc_ship_state_t *target, f32 dt)
{
    return phaser_hold(ship, cls, target, dt, NULL, false);
}

int bc_combat_shield_facing(const bc_ship_state_t *target,
                            bc_vec3_t impact_dir)
{
    return bc_shield_side(world_to_ship(target, impact_dir));
}

/* Is the system in an HP slot within damage_radius of an impact? Systems that
 * cannot be targeted are never hit, and in the stock game a weapon group ("Phasers")
 * is one of them. A mod's can have a place of its own and be hit there.
 * search_radius scales the system's own size. */
static bool in_reach(const bc_ship_class_t *cls, int slot, bc_vec3_t impact,
                     f32 damage_radius, f32 search_radius)
{
    const bc_subsystem_def_t *ss = bc_ship_own_part(cls, slot);
    return ss && ss->is_targetable && ss->radius > 0.0f &&
           bc_vec3_dist(impact, ss->damage_point) <
           ss->radius * search_radius + damage_radius;
}

int bc_combat_find_hit_subsystems(const bc_ship_class_t *cls,
                                  bc_vec3_t local_impact, f32 damage_radius,
                                  f32 search_radius,
                                  int *out_indices, int max_out)
{
    /* By index: the bridge has the type "hull" as well. */
    int hull = bc_ship_hull_index(cls);
    int count = 0;

    for (int i = 0; i < BC_MAX_SUBSYSTEMS && count < max_out; i++) {
        if (i != hull && in_reach(cls, i, local_impact, damage_radius, search_radius))
            out_indices[count++] = i;
    }
    return count;
}

/* Take damage off a system, and return what it had no health left for. */
static f32 lose_health(f32 *hp, f32 damage)
{
    f32 left = damage - *hp;
    if (left < 0.0f) {
        *hp -= damage;
        return 0.0f;
    }
    *hp = 0.0f;
    return left;
}

/* A ship is lost with its hull or its first critical system. Its weapon groups
 * go with it: that is why stock showed all of them at zero after every kill. */
void bc_combat_check_lost(bc_ship_state_t *target, const bc_ship_class_t *cls)
{
    if (!target->alive) return;

    /* An invincible ship keeps its hull and every critical system at a hundredth. The
     * original's is invincible from the warp effect's start until the arrival is over. */
    if (target->arriving > 0.0f ||
        (target->place == BC_PLACE_WARPING &&
         target->warp_for >= BC_WARP_INVINCIBLE_AFTER)) {
        const int hull = bc_ship_hull_index(cls);
        for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
            if (target->subsystem_hp[i] > 0.0f) continue;
            if (i == hull)
                bc_ship_set_hull_hp(target, cls, cls->subsystems[i].max_condition * 0.01f);
            else if (cls->subsystems[i].is_critical)
                target->subsystem_hp[i] = cls->subsystems[i].max_condition * 0.01f;
        }
        return;
    }

    bool lost = target->hull_hp <= 0.0f;
    for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
        if (cls->subsystems[i].is_critical && target->subsystem_hp[i] <= 0.0f)
            lost = true;
    }
    if (!lost) return;

    target->alive = false;
    for (int i = 0; i < cls->ser_list.count; i++) {
        int slot = cls->ser_list.entries[i].hp_index;     /* past the systems: a weapon group */
        f32 max;
        if (slot >= cls->subsystem_count && bc_ship_part(cls, slot, &max))
            target->subsystem_hp[slot] = 0.0f;
    }
}

/* Is the shield generator too damaged to work? */
static bool generator_disabled(const bc_ship_state_t *ship,
                               const bc_ship_class_t *cls)
{
    int ss = find_subsys_by_type(cls, "shield");
    if (ss < 0) return false;
    f32 health = condition(ship, cls, ss);
    return health <= 0.0f || health < cls->subsystems[ss].disabled_pct;
}

static bool generator_on(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    int ss = find_subsys_by_type(cls, "shield");
    /* subsys_enabled[] goes by serialization entry, not by HP slot. */
    int entry = ss >= 0 ? find_ser_entry_by_hp_index(cls, ss) : -1;
    return entry < 0 || entry >= BC_SS_MAX_ENTRIES || ship->subsys_enabled[entry];
}

bool bc_shields_switched_on(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    return generator_on(ship, cls);
}

static bool shields_up(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    return bc_cloak_shields_active(ship) && generator_on(ship, cls) &&
           !generator_disabled(ship, cls);
}

/* Whether a weapon meets the shields. The original's weapons test a share worked out at
 * the last charge, so shields just switched off, by a cloak too, hold until the next one,
 * and shields just switched on stop nothing until then. Blasts and collisions ask whether
 * they are on. */
static bool weapons_meet_shields(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    return ship->shields_seen && !generator_disabled(ship, cls);
}

/* How full a facing is when a hit is judged: as of the last charge. The original works
 * the strength out only then, so hits between two charges all bleed alike. */
static f32 shield_level(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                        int facing)
{
    f32 max = cls->shield_hp[facing];
    return max > 0.0f ? (ship->shield_hp[facing] + ship->shield_drained[facing]) / max
                      : 0.0f;
}

/* Take a weapon's damage off one shield facing and return what gets through.
 * A facing below a tenth stops nothing. Up to six tenths it lets part of every
 * hit through, more the weaker it is; above that, nothing until it is gone. */
static f32 shield_weapon(bc_ship_state_t *target, const bc_ship_class_t *cls,
                         f32 damage, int facing)
{
    if (damage > 0.0f) target->hits++;
    f32 max = cls->shield_hp[facing];
    if (max <= 0.0f || !weapons_meet_shields(target, cls)) return damage;

    f32 level = shield_level(target, cls, facing);
    if (level < 0.1f) return damage;
    f32 bleed = level < 0.6f ? (1.0f - (level - 0.1f) * 2.0f) * 0.6f : 0.0f;

    f32 through = bleed * damage;
    f32 left = target->shield_hp[facing] - (damage - through);
    if (left < 0.0f) {
        through -= left;
        left = 0.0f;
    }
    target->shield_drained[facing] += target->shield_hp[facing] - left;
    target->shield_hp[facing] = left;
    return through;
}

/* Take damage off the shields and return what gets through. area_effect spreads
 * it over all six facings. */
static f32 absorb_shields(bc_ship_state_t *target, const bc_ship_class_t *cls,
                          f32 damage,
                          int facing, bool area_effect)
{
    if (damage > 0.0f) target->hits++;
    if (!shields_up(target, cls)) return damage;

    int first = area_effect ? 0 : facing;
    int last = area_effect ? BC_MAX_SHIELD_FACINGS - 1 : facing;
    f32 share = damage / (f32)(last - first + 1);
    f32 through = 0.0f;
    for (int i = first; i <= last; i++) {
        f32 absorbed = share < target->shield_hp[i] ? share : target->shield_hp[i];
        if (absorbed < 0.0f) absorbed = 0.0f;
        target->shield_hp[i] -= absorbed;
        target->shield_drained[i] += absorbed;
        through += share - absorbed;
        TEL("shield.absorb", target->owner_slot, TEL_N("facing", i), TEL_N("share", share),
            TEL_N("absorbed", absorbed), TEL_N("left", target->shield_hp[i]),
            TEL_N("area", area_effect));
    }
    return through;
}

/* Hurt the hull and every working system in reach, each by the full damage: a
 * system does not shield the hull. Returns the damage they had no health left
 * for, added up.
 *
 * The original can spare the hull for phasers at low power, but only where the
 * banks were set so by their own game: its host stores a remote player's level
 * and leaves the banks as they were (PhaserSystem::SetPhaserLevelHandler), so a
 * dedicated server never does. */
static f32 hurt_ship(bc_ship_state_t *target, const bc_ship_class_t *cls,
                     f32 damage, f32 damage_radius, bc_vec3_t local_impact,
                     f32 search_radius)
{
    if (damage > 0.0f) target->hits++;
    if (damage <= 0.0f) return 0.0f;

    int hull = bc_ship_hull_index(cls);
    f32 radius = damage_radius * cls->damage_radius_multiplier;
    f32 left = 0.0f;
    for (int i = 0; radius > 0.0f && i < BC_MAX_SUBSYSTEMS; i++) {
        if (i == hull || target->subsystem_hp[i] <= 0.0f) continue;
        if (in_reach(cls, i, local_impact, radius, search_radius))
            left += lose_health(&target->subsystem_hp[i], damage);
    }

    f32 hull_hp = target->hull_hp;
    left += lose_health(&hull_hp, damage);
    bc_ship_set_hull_hp(target, cls, hull_hp);
    bc_combat_check_lost(target, cls);
    return left;
}

/* A ship that is burning down is still damaged, as the original's host damages it. */
static bool hurtable(const bc_ship_state_t *ship)
{
    return ship->alive || ship->dying_time > 0.0f;
}

bool bc_combat_apply_burn(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                          f32 shields, f32 hull)
{
    if (shields > 0.0f || hull > 0.0f) ship->hits++;
    bool open = !shields_up(ship, cls);
    for (int i = 0; !open && i < BC_MAX_SHIELD_FACINGS; i++)
        lose_health(&ship->shield_hp[i], shields);
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++)
        if (ship->shield_hp[i] <= 0.0f) open = true;
    if (!open || hull <= 0.0f || !ship->alive) return false;

    bc_ship_set_hull_hp(ship, cls, ship->hull_hp - hull);
    bc_combat_check_lost(ship, cls);
    return true;
}

void bc_combat_apply_damage(bc_ship_state_t *target,
                            const bc_ship_class_t *cls,
                            f32 damage, f32 damage_radius,
                            bc_vec3_t impact,
                            bool area_effect,
                            f32 search_radius)
{
    bc_combat_apply_damage_local(target, cls, damage, damage_radius,
                                 world_to_ship(target, impact),
                                 area_effect, search_radius);
}

void bc_combat_apply_damage_local(bc_ship_state_t *target,
                                  const bc_ship_class_t *cls,
                                  f32 damage, f32 damage_radius,
                                  bc_vec3_t local_impact,
                                  bool area_effect,
                                  f32 search_radius)
{
    if (!hurtable(target) || damage <= 0.0f) return;

    f32 through = absorb_shields(target, cls, damage,
                                 bc_shield_side(local_impact), area_effect);
    hurt_ship(target, cls, through, damage_radius, local_impact, search_radius);
}

bc_vec3_t bc_combat_rough_hit(const bc_ship_state_t *target, const bc_ship_class_t *cls,
                              bc_vec3_t from, bc_vec3_t aim)
{
    bc_vec3_t start = world_to_ship(target, bc_vec3_sub(from, target->pos));
    const f32 a[3] = { start.x, start.y, start.z }, b[3] = { aim.x, aim.y, aim.z };
    f32 low[3] = {0}, high[3] = {0}, in = 0.0f, out = 1.0f;
    bool any = false;
    for (int i = 0; i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *ss = &cls->subsystems[i];
        if (!(ss->radius > 0.0f)) continue;
        const f32 at[3] = { ss->position.x, ss->position.y, ss->position.z };
        for (int n = 0; n < 3; n++) {
            if (!any || at[n] < low[n]) low[n] = at[n];
            if (!any || at[n] > high[n]) high[n] = at[n];
        }
        any = true;
    }
    if (!any) return aim;
    for (int n = 0; n < 3; n++) {
        f32 way = b[n] - a[n];
        if (fabsf(way) < 1e-6f) {
            if (a[n] < low[n] || a[n] > high[n]) return aim;    /* past the box */
            continue;
        }
        f32 t1 = (low[n] - a[n]) / way, t2 = (high[n] - a[n]) / way;
        in = fmaxf(in, fminf(t1, t2));
        out = fminf(out, fmaxf(t1, t2));
    }
    if (in > out) return aim;
    return (bc_vec3_t){ a[0] + (b[0] - a[0]) * in, a[1] + (b[1] - a[1]) * in,
                        a[2] + (b[2] - a[2]) * in };
}

/* What got through to a ship without a hull shape. As with one, a hit no shield was in the
 * way of is spent on lost systems only once: what they had no health for hits again. */
static f32 hurt_shapeless(bc_ship_state_t *target, const bc_ship_class_t *cls, f32 damage,
                          f32 through, f32 radius, bool shrinks, bc_vec3_t local_hit)
{
    f32 left = hurt_ship(target, cls, through, radius, local_hit, 1.0f);
    if (through < damage || left <= 0.0f) return 0.0f;
    if (shrinks) radius *= left / damage;
    hurt_ship(target, cls, left, radius, local_hit, 1.0f);
    return left;
}

f32 bc_combat_apply_weapon(bc_ship_state_t *target,
                           const bc_ship_class_t *cls,
                           f32 damage, f32 damage_radius,
                           bc_vec3_t from_dir, bc_vec3_t local_hit)
{
    if (!hurtable(target) || damage <= 0.0f) return 0.0f;

    f32 through = shield_weapon(target, cls, damage,
                                bc_combat_shield_facing(target, from_dir));
    return hurt_shapeless(target, cls, damage, through, damage_radius, false, local_hit);
}

f32 bc_combat_apply_torpedo(bc_ship_state_t *target,
                            const bc_ship_class_t *cls,
                            f32 damage, f32 damage_radius,
                            bc_vec3_t from_dir, bc_vec3_t local_hit)
{
    if (!hurtable(target) || damage <= 0.0f) return 0.0f;

    f32 through = shield_weapon(target, cls, damage,
                                bc_combat_shield_facing(target, from_dir));
    return hurt_shapeless(target, cls, damage, through, damage_radius * through / damage,
                          true, local_hit);
}

void bc_combat_count_hit(bc_hits_t *hits, f32 damage, f32 shields_lost, bool hurt, f32 again)
{
    hits->shields = shields_lost > 0.0f ? damage : 0.0f;
    hits->hull = hurt ? fmaxf(damage - fmaxf(shields_lost, 0.0f), 0.0f) + again : 0.0f;
}

/* Does this facing stop shots at all? Coming in, it does from a tenth on; going out
 * from within the bubble, only above a tenth. */
static bool facing_holds(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                         int facing, bool going_out)
{
    if (!weapons_meet_shields(ship, cls)) return false;
    /* Both as stored floats: 32-bit Windows holds a bare 0.1f to more digits, and there
     * a facing at exactly a tenth would count as above it. */
    const volatile f32 level = shield_level(ship, cls, facing), tenth = 0.1f;
    return going_out ? level > tenth : level >= tenth;
}

bc_strike_t bc_combat_strike(const bc_ship_state_t *target, const bc_ship_class_t *cls,
                             bc_vec3_t from, bc_vec3_t to, int *facing,
                             bc_vec3_t *local)
{
    bc_vec3_t a = world_to_ship(target, bc_vec3_sub(from, target->pos));
    bc_vec3_t b = world_to_ship(target, bc_vec3_sub(to, target->pos));

    /* From within the bubble, the hull comes first. */
    bool within = bc_shield_encloses(cls, a);
    if (within && bc_hull_trace(cls, a, b, local)) return BC_STRIKE_HULL;
    *facing = bc_shield_trace(cls, a, b, local);
    if (*facing >= 0 && facing_holds(target, cls, *facing, within)) return BC_STRIKE_SHIELD;
    if (!within && bc_hull_trace(cls, a, b, local)) return BC_STRIKE_HULL;
    return BC_STRIKE_NONE;
}

void bc_combat_phaser_reaches(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                              const bc_ship_state_t *target,
                              const bc_ship_class_t *target_cls)
{
    memset(ship->phaser_reach, 0, sizeof(ship->phaser_reach));
    if (!cls || !target || !target_cls || !target_cls->hull.known) return;
    bc_vec3_t aim = bc_combat_ship_to_world(target, ship->phaser_aim);
    for (int bank = 0; bank < BC_MAX_PHASER_BANKS; bank++) {
        if (find_phaser_subsys(cls, bank) < 0) continue;
        bc_vec3_t from = bc_combat_beam_start(ship, cls, bank, aim);
        /* A little past the aim, so one aimed at the surface itself still meets it. */
        bc_vec3_t to = bc_vec3_add(aim, bc_vec3_normalize(bc_vec3_sub(aim, from)));
        int facing = -1;
        bc_vec3_t local;
        if (bc_combat_strike(target, target_cls, from, to, &facing, &local) != BC_STRIKE_NONE)
            ship->phaser_reach[bank] =
                bc_vec3_dist(from, bc_combat_ship_to_world(target, local));
    }
}

f32 bc_combat_phaser_carried(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                             int bank, f32 damage, f32 aimed, f32 met)
{
    int ss = cls ? find_phaser_subsys(cls, bank) : -1;
    if (ss < 0) return damage;
    if (ship->phaser_reach[bank] > 0.0f) aimed = ship->phaser_reach[bank];
    return damage * falloff(&cls->subsystems[ss], met) /
           falloff(&cls->subsystems[ss], aimed);
}

bool bc_combat_apply_shot(bc_ship_state_t *target, const bc_ship_class_t *cls,
                          const bc_shot_t *shot, bc_hits_t *hits)
{
    memset(hits, 0, sizeof(*hits));
    int facing = -1;
    bc_vec3_t at;
    f32 damage = shot->damage, radius = shot->damage_radius;
    if (!hurtable(target) || damage <= 0.0f) return false;

    bc_strike_t strike = bc_combat_strike(target, cls, shot->from, shot->to, &facing, &at);
    /* Gone past the shields, it is a hull hit at the point the beam ends: where it
     * meets the bubble, out in front of the hull, as a rule near no system; on the
     * hull itself where the facing is down or the beam starts inside the bubble. */
    if (shot->past_shields && strike == BC_STRIKE_SHIELD) strike = BC_STRIKE_HULL;
    if (strike == BC_STRIKE_NONE) return false;
    hits->at = at;
    hits->facing = strike == BC_STRIKE_SHIELD ? facing : -1;
    if (strike == BC_STRIKE_SHIELD) {
        /* What gets through goes on to the hull, if that is in its way. */
        hits->shields = damage;
        f32 through = shield_weapon(target, cls, damage, facing);
        if (shot->shrinks) radius *= through / damage;
        damage = through;
        bc_vec3_t a = world_to_ship(target, bc_vec3_sub(shot->from, target->pos));
        bc_vec3_t b = world_to_ship(target, bc_vec3_sub(shot->to, target->pos));
        if (damage <= 0.0f) return true;
        if (!bc_hull_trace(cls, a, b, &at)) {
            if (shot->shrinks) hits->flies_on = damage;
            return true;
        }
        hits->at = at;
    }
    hits->hull = damage;
    hits->radius = radius;
    f32 left = hurt_ship(target, cls, damage, radius, at, 1.0f);

    /* What lost systems had no health for hits once more, and counts for the points,
     * even if the ship is lost by then. A shot has two hits, and one that got through
     * a shield and on to the hull has spent them. A torpedo that reaches the hull a
     * moment later than the shield has two there again. */
    if (strike == BC_STRIKE_HULL && left > 0.0f) {
        hits->hull += left;
        if (shot->shrinks) radius *= left / damage;
        hits->again = left;
        hits->again_radius = radius;
        hurt_ship(target, cls, left, radius, at, 1.0f);
    }
    return true;
}

f32 bc_combat_bank_hit_radius(const bc_ship_class_t *cls, int bank)
{
    int ss = find_phaser_subsys(cls, bank);
    return ss < 0 ? BC_PHASER_HIT_RADIUS : cls->subsystems[ss].damage_radius_factor;
}

bc_vec3_t bc_combat_bank_position(const bc_ship_state_t *ship,
                                  const bc_ship_class_t *cls, int bank)
{
    int ss = find_phaser_subsys(cls, bank);
    if (ss < 0) return ship->pos;
    const bc_subsystem_def_t *def = &cls->subsystems[ss];
    return bc_combat_ship_to_world(ship, strcmp(def->type, "phaser") == 0
                                             ? def->arc_centre : def->position);
}

bc_vec3_t bc_combat_beam_start(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                               int bank, bc_vec3_t aim)
{
    int ss = find_phaser_subsys(cls, bank);
    if (ss < 0) return ship->pos;
    bc_vec3_t local = world_to_ship(ship, bc_vec3_sub(aim, ship->pos));
    return bc_combat_ship_to_world(ship, beam_from(&cls->subsystems[ss], local));
}

bc_vec3_t bc_combat_ship_to_world(const bc_ship_state_t *ship, bc_vec3_t local)
{
    bc_vec3_t right = bc_vec3_cross(ship->fwd, ship->up);
    bc_vec3_t v = bc_vec3_scale(right, local.x);
    v = bc_vec3_add(v, bc_vec3_scale(ship->fwd, local.y));
    v = bc_vec3_add(v, bc_vec3_scale(ship->up, local.z));
    return bc_vec3_add(v, ship->pos);
}

void bc_combat_torpedo_launch(const bc_ship_state_t *ship,
                              const bc_ship_class_t *cls, i32 tube_id,
                              f32 launch_speed,
                              bc_vec3_t *out_pos, f32 *out_speed)
{
    bc_vec3_t tube_pos = { 0.0f, 0.0f, 0.0f };
    bc_vec3_t out = { 0.0f, 1.0f, 0.0f };
    for (int i = 0; i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *ss = &cls->subsystems[i];
        if (ship->subsys_obj_id[i] != tube_id ||
            strcmp(ss->type, "torpedo_tube") != 0) continue;
        tube_pos = ss->damage_point;
        if (bc_vec3_len(ss->direction) > 0.5f)
            out = bc_vec3_normalize(ss->direction);
        break;
    }
    /* In the ship's own frame it moves along +Y. */
    bc_vec3_t vel = bc_vec3_scale(out, launch_speed);
    vel.y += ship->speed;
    *out_pos = bc_combat_ship_to_world(ship, tube_pos);
    *out_speed = bc_vec3_len(vel);
}

f32 bc_combat_apply_collision(bc_ship_state_t *target,
                              const bc_ship_class_t *cls,
                              f32 collision_force,
                              const bc_vec3_t *local_points, int point_count)
{
    if (!hurtable(target)) return 0.0f;

    f32 strength = bc_combat_collision_damage_path2(collision_force, cls->mass,
                                                    point_count);
    f32 damage = strength;
    for (int p = 0; p < point_count; p++) {
        damage = hurt_ship(target, cls, damage, BC_COLLISION_CONTACT_RADIUS,
                           local_points[p], 1.0f);
    }
    return strength;
}

/* Path 1 — Direct collision (multi-contact, fractional).
 * Output: 0.1 to 0.5 (fraction of radius). */
f32 bc_combat_collision_damage_path1(f32 collision_energy, f32 ship_mass,
                                      int contact_count)
{
    if (ship_mass <= 0.0f || contact_count <= 0) return 0.0f;
    f32 raw = (collision_energy / ship_mass) / (f32)contact_count;
    f32 scaled = raw * 0.1f + 0.1f;
    if (scaled > 0.5f) scaled = 0.5f;
    if (scaled < 0.0f) scaled = 0.0f;
    return scaled;
}

/* Path 2 — Collision effect handler (absolute HP). */
f32 bc_combat_collision_damage_path2(f32 collision_energy, f32 ship_mass,
                                      int contact_count)
{
    if (ship_mass <= 0.0f || contact_count <= 0) return 0.0f;
    f32 raw = (collision_energy / ship_mass) / (f32)contact_count;
    if (raw <= 0.01f) return raw > 0.0f ? raw : 0.0f;
    return raw * 900.0f + 500.0f;
}

/* --- Shield recharge --- */

/* Shields that are off fill as well, though they stop nothing. Each facing takes its
 * share of a second's normal power, wherever the slider is, turns it into a second's
 * charge without loss, and gives back what it has no room for. Shields that a player
 * lowered are paid for by the generator's own draw (see ship_power.c), unless it is
 * set to 0: those take nothing more here. */
static void charge_lowered_shields(bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    int entry = find_ser_entry_by_hp_index(cls, find_subsys_by_type(cls, "shield"));
    if (entry < 0) return;
    f32 share = cls->ser_list.entries[entry].normal_power / (f32)BC_MAX_SHIELD_FACINGS;
    if (share <= 0.0f) return;

    bool paid = bc_cloak_shields_active(ship) && ship->power_pct[entry] > 0;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) {
        if (!paid) bc_ship_take_power(ship, share);
        f32 charge = cls->shield_recharge[i];
        if (charge <= 0.0f) continue;
        f32 room = fmaxf(cls->shield_hp[i] - ship->shield_hp[i], 0.0f);
        f32 gain = fminf(charge, room);
        ship->shield_hp[i] += gain;
        if (!paid) bc_ship_return_power(ship, cls, share * (charge - gain) / charge);
    }
}

void bc_combat_shield_tick(bc_ship_state_t *ship,
                           const bc_ship_class_t *cls,
                           f32 power_level, f32 dt)
{
    if (!ship->alive || dt <= 0.0f) return;
    if (generator_disabled(ship, cls)) {
        memset(ship->shield_hp, 0, sizeof(ship->shield_hp));
        memset(ship->shield_drained, 0, sizeof(ship->shield_drained));
        return;
    }

    ship->shield_step_accum += dt;
    bool step = ship->shield_step_accum >= BC_SHIELD_STEP;
    if (step) ship->shield_step_accum = fmodf(ship->shield_step_accum, BC_SHIELD_STEP);

    /* The power is gathered all the time, and charges the facings in one go. */
    ship->shield_gathered +=
        dt * power_level * bc_ship_power_to(ship, cls, find_subsys_by_type(cls, "shield"));
    if (!step) return;
    memset(ship->shield_drained, 0, sizeof(ship->shield_drained));
    f32 gathered = ship->shield_gathered;
    ship->shield_gathered = 0.0f;
    ship->shields_seen = bc_cloak_shields_active(ship) && generator_on(ship, cls);

    /* A cloak switches the shields off from its start until a second after its end. */
    if (!generator_on(ship, cls) || ship->cloak_state != BC_CLOAK_DECLOAKED ||
        !bc_cloak_shields_active(ship)) {
        charge_lowered_shields(ship, cls);
        return;
    }

    /* Each facing charges by itself, and what a full one has no use for is lost. */
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) {
        f32 room = cls->shield_hp[i] - ship->shield_hp[i];
        f32 gain = cls->shield_recharge[i] * gathered * BC_SHIELD_CHARGE_EFFICIENCY;
        if (gain > room) gain = room;
        if (gain > 0.0f) ship->shield_hp[i] += gain;
    }
}

/* --- Cloaking device --- */

/* The stock game's, unless the data has another. */
static f32 cloak_time(const bc_ship_state_t *ship)
{
    return ship->cloak_time > 0.0f ? ship->cloak_time : BC_CLOAK_TRANSITION_TIME;
}

/* Find the cloaking subsystem index, or -1 */
static int find_cloak_subsys(const bc_ship_class_t *cls)
{
    return find_subsys_by_type(cls, "cloak");
}

bool bc_cloak_disabled(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    int ss = find_cloak_subsys(cls);
    if (ss < 0) return false;
    f32 health = condition(ship, cls, ss);
    return health <= 0.0f || health < cls->subsystems[ss].disabled_pct;
}

bool bc_cloak_resume(bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    if (!ship->cloak_waiting || !bc_cloak_start(ship, cls)) return false;
    ship->cloak_waiting = false;
    return true;
}

/* Bug 9: cloak preserves shield HP (does NOT zero them) */
bool bc_cloak_start(bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    if (!ship->alive) return false;
    if (!cls->can_cloak) return false;
    if (ship->cloak_state != BC_CLOAK_DECLOAKED &&
        ship->cloak_state != BC_CLOAK_DECLOAKING) return false;

    /* A destroyed or disabled device does not cloak (CloakingSubsystem::StartTransition) */
    if (bc_cloak_disabled(ship, cls)) return false;

    /* One that is still coming down goes up again from where it got to. */
    ship->cloak_timer = ship->cloak_state == BC_CLOAK_DECLOAKING
                      ? cloak_time(ship) - ship->cloak_timer
                      : cloak_time(ship);
    ship->cloak_state = BC_CLOAK_CLOAKING;
    ship->cloak_began = true;

    /* The shields stop at once: the original switches them off as the cloak starts.
     * Its ShieldDelay holds back only telling the ship that the cloak has begun.
     * They keep their charge. */
    ship->shield_delay_timer = 0.0f;
    ship->shield_delay_pending = 0;
    ship->shield_active_now = 0;

    TEL("cloak.state", ship->owner_slot, TEL_N("state", ship->cloak_state),
        TEL_N("timer", ship->cloak_timer), TEL_S("why", "start"));
    return true;
}

bool bc_cloak_ask(bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    ship->cloak_began = false;
    if (ship->cloak_state != BC_CLOAK_DECLOAKED) return bc_cloak_start(ship, cls);
    if (!ship->alive || !cls->can_cloak || bc_cloak_disabled(ship, cls)) return false;
    ship->cloak_pending = true;
    return true;
}

bool bc_cloak_stop(bc_ship_state_t *ship)
{
    /* Switched off before the device looked: nothing has happened. */
    ship->cloak_pending = false;
    if (ship->cloak_state == BC_CLOAK_DECLOAKED) return false;
    if (ship->cloak_state == BC_CLOAK_DECLOAKING) return false;

    /* One that is still going up comes down from where it got to. */
    ship->cloak_timer = ship->cloak_state == BC_CLOAK_CLOAKING
                      ? cloak_time(ship) - ship->cloak_timer
                      : cloak_time(ship);
    ship->cloak_state = BC_CLOAK_DECLOAKING;
    TEL("cloak.state", ship->owner_slot, TEL_N("state", ship->cloak_state),
        TEL_N("timer", ship->cloak_timer), TEL_S("why", "stop"));
    return true;
}

bool bc_cloak_cancel(bc_ship_state_t *ship)
{
    bc_cloak_stop(ship);
    ship->cloak_waiting = false;
    return ship->cloak_began;
}

/* Bug 9: on DECLOAKING->DECLOAKED, reset any 0 HP facing to 1.0 */
void bc_cloak_tick(bc_ship_state_t *ship, f32 cloak_efficiency, f32 dt)
{
    if (dt <= 0.0f) { return; }

    /* Sanitize efficiency: NaN/inf → 0, then clamp to [0,1] */
    if (!isfinite(cloak_efficiency) || cloak_efficiency < 0.0f) {
        cloak_efficiency = 0.0f;
    } else if (cloak_efficiency > 1.0f) {
        cloak_efficiency = 1.0f;
    }

    /* Issue #192: snapshot whether the deferred shield-state timer was already
     * running BEFORE this tick. A timer (re)armed by a transition below must NOT
     * be counted down by the same dt that produced the transition — otherwise a
     * single oversized dt could skip the entire ShieldDelay window. */
    bool shield_timer_was_running = (ship->shield_delay_timer > 0.0f);

    const u8 state_before = ship->cloak_state;

    switch (ship->cloak_state) {
    case BC_CLOAK_CLOAKING:
        ship->cloak_timer -= dt;
        if (ship->cloak_timer <= 0.0f) {
            ship->cloak_timer = 0.0f;
            ship->cloak_state = BC_CLOAK_CLOAKED;
        }
        break;
    case BC_CLOAK_CLOAKED:
        /* Energy failure: if cloak can't get enough power, force decloak */
        if (cloak_efficiency < BC_CLOAK_ENERGY_THRESHOLD) {
            ship->cloak_state = BC_CLOAK_DECLOAKING;
            ship->cloak_timer = cloak_time(ship);
        }
        break;
    case BC_CLOAK_DECLOAKING:
        ship->cloak_timer -= dt;
        if (ship->cloak_timer <= 0.0f) {
            ship->cloak_timer = 0.0f;
            ship->cloak_state = BC_CLOAK_DECLOAKED;
            /* Issue #192: defer the shield re-enable by ShieldDelay (1.0s).
             * The ship is now fully visible but shields stay down for the first
             * ~1.0s of visibility (grace window). */
            ship->shield_delay_timer = ship->cloak_shield_delay > 0.0f
                                     ? ship->cloak_shield_delay : BC_CLOAK_SHIELD_DELAY;
            ship->shield_delay_pending = 1;  /* shields go ON after the delay */
        }
        break;
    default:
        break;
    }

    /* Issue #192: advance the deferred shield-state timer. While it is running
     * the effective shield-active state stays frozen at shield_active_now;
     * when it expires the pending state takes effect. Only advance a timer that
     * was already running before this tick (see shield_timer_was_running). */
    if (shield_timer_was_running && ship->shield_delay_timer > 0.0f) {
        ship->shield_delay_timer -= dt;
        if (ship->shield_delay_timer <= 0.0f) {
            ship->shield_delay_timer = 0.0f;
            ship->shield_active_now = ship->shield_delay_pending;
            TEL("cloak.shields", ship->owner_slot, TEL_N("active", ship->shield_active_now));
        }
    }
    if (ship->cloak_state != state_before)
        TEL("cloak.state", ship->owner_slot, TEL_N("state", ship->cloak_state),
            TEL_N("efficiency", cloak_efficiency), TEL_S("why", "tick"));
}

bool bc_cloak_device_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 dt)
{
    /* A cloak or decloak under way is stepped every frame, and leaves nothing
     * gathered toward the slow tick. */
    if (ship->cloak_state == BC_CLOAK_CLOAKING ||
        ship->cloak_state == BC_CLOAK_DECLOAKING) {
        ship->cloak_clock = 0.0f;
        return false;
    }
    ship->cloak_clock += dt;
    if (ship->cloak_clock < BC_CLOAK_TICK) return false;
    ship->cloak_clock = fmodf(ship->cloak_clock, BC_CLOAK_TICK);
    if (!ship->cloak_pending) return false;
    ship->cloak_pending = false;
    if (bc_cloak_start(ship, cls)) return true;
    /* Disabled in the meantime: it cloaks once repaired. */
    ship->cloak_waiting = bc_cloak_disabled(ship, cls);
    return false;
}

int bc_cloak_step(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 efficiency,
                  f32 dt)
{
    bool shielded = bc_cloak_shields_active(ship);
    int shields = bc_cloak_device_tick(ship, cls, dt) ? -1 : 0;
    bc_cloak_tick(ship, efficiency, dt);
    if (bc_cloak_resume(ship, cls)) shields = -1;

    /* A decloak's delay is over. Not under a ship whose owner still says it is cloaked,
     * unless that is a cloak yet to start: it may be given up before it does, and would
     * leave the generator off for good. When it starts, it switches them off itself. */
    if (!shielded && bc_cloak_shields_active(ship) &&
        (!ship->cloak_said || ship->cloak_pending || ship->cloak_waiting))
        shields = 1;
    return shields;
}

bool bc_cloak_can_fire(const bc_ship_state_t *ship)
{
    return ship->cloak_state != BC_CLOAK_CLOAKED;
}

bool bc_cloak_shields_active(const bc_ship_state_t *ship)
{
    /* Not told by cloak_state alone: bc_cloak_start() stops the shields at once, and
     * after a decloak bc_cloak_tick() brings them back only when ShieldDelay is
     * over. */
    return ship->shield_active_now != 0;
}

/* --- Repair system --- */

bool bc_repair_listed(const bc_ship_state_t *ship, u8 subsys_idx)
{
    for (int i = 0; i < ship->repair_count; i++)
        if (ship->repair_queue[i] == subsys_idx) return true;
    return false;
}

bool bc_repair_add(bc_ship_state_t *ship, u8 subsys_idx)
{
    /* Bug 4: queue size is BC_MAX_SUBSYSTEMS, not 8 */
    if (ship->repair_count >= BC_MAX_SUBSYSTEMS) return false;

    if (bc_repair_listed(ship, subsys_idx)) return false;

    ship->repair_queue[ship->repair_count++] = subsys_idx;
    return true;
}

void bc_repair_remove(bc_ship_state_t *ship, u8 subsys_idx)
{
    for (int i = 0; i < ship->repair_count; i++) {
        if (ship->repair_queue[i] == subsys_idx) {
            /* Shift remaining items */
            for (int j = i; j < ship->repair_count - 1; j++)
                ship->repair_queue[j] = ship->repair_queue[j + 1];
            ship->repair_count--;
            return;
        }
    }
}

void bc_repair_toggle(bc_ship_state_t *ship, const bc_ship_class_t *cls, u8 subsys_idx)
{
    int at = 0, last = ship->repair_count - 1;
    while (at <= last && ship->repair_queue[at] != subsys_idx) at++;
    if (at > last) return;
    if (at < cls->num_repair_teams) {
        for (; at < last; at++) ship->repair_queue[at] = ship->repair_queue[at + 1];
    } else {
        for (; at > 0; at--) ship->repair_queue[at] = ship->repair_queue[at - 1];
    }
    ship->repair_queue[at] = subsys_idx;
}

/* Append a repair-queue transition to the caller's output array (if any). */
static void push_repair_event(bc_repair_event_t *out_events, int out_cap,
                              int *out_count, u8 ss_idx, u8 kind)
{
    if (!out_events || !out_count) return;
    if (*out_count >= out_cap) return;
    out_events[*out_count].subsys_index = ss_idx;
    out_events[*out_count].kind = kind;
    (*out_count)++;
}

void bc_repair_drop_destroyed(bc_ship_state_t *ship, bc_repair_event_t *out_events,
                              int out_cap, int *out_count)
{
    int kept = 0;
    for (int q = 0; q < ship->repair_count; q++) {
        u8 idx = ship->repair_queue[q];
        if (ship->subsystem_hp[idx] > 0.0f)
            ship->repair_queue[kept++] = idx;
        else
            push_repair_event(out_events, out_cap, out_count, idx, BC_REPAIR_EVT_CANNOT);
    }
    ship->repair_count = kept;
}

/* The repair system's health, 1 where a class has none. */
static f32 repair_health(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    for (int i = 0; i < cls->subsystem_count; i++) {
        if (strcmp(cls->subsystems[i].type, "repair") != 0) continue;
        const f32 most = cls->subsystems[i].max_condition;
        return most > 0.0f ? ship->subsystem_hp[i] / most : 1.0f;
    }
    return 1.0f;
}

bool bc_repair_working(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    if (!ship->alive || cls->max_repair_points <= 0.0f || cls->num_repair_teams <= 0)
        return false;
    /* Switched off, the teams rest and the list stays as it is. */
    const int entry = find_ser_entry_by_hp_index(cls, find_subsys_by_type(cls, "repair"));
    if (entry >= 0 && entry < BC_SS_MAX_ENTRIES && !ship->subsys_enabled[entry]) return false;
    return repair_health(ship, cls) > 0.0f;     /* 0: destroyed */
}

void bc_repair_tick(bc_ship_state_t *ship,
                    const bc_ship_class_t *cls,
                    f32 dt,
                    bc_repair_event_t *out_events, int out_cap,
                    int *out_count)
{
    if (out_count) *out_count = 0;

    if (dt <= 0.0f || ship->repair_count == 0 || !bc_repair_working(ship, cls)) return;
    const f32 repair_sys_hp_pct = repair_health(ship, cls);

    f32 raw_repair = cls->max_repair_points * repair_sys_hp_pct * dt;

    /* Repair up to num_repair_teams subsystems simultaneously */
    int active = ship->repair_count;
    if (active > cls->num_repair_teams)
        active = cls->num_repair_teams;

    f32 per_sub = raw_repair / (f32)active;

    bc_repair_drop_destroyed(ship, out_events, out_cap, out_count);

    /* One team to a system. */
    int dequeued = 0;
    int teams = cls->num_repair_teams;
    for (int q = 0; q < ship->repair_count && teams > 0; q++) {
        u8 ss_idx = ship->repair_queue[q];
        f32 max_hp = 0.0f;
        const bc_subsystem_def_t *part = bc_ship_part(cls, ss_idx, &max_hp);
        if (!part) continue;

        teams--;

        f32 complexity = part->repair_complexity;
        if (complexity <= 0.0f) complexity = 1.0f;
        f32 gain = per_sub / complexity;

        ship->subsystem_hp[ss_idx] += gain;
        if (ship->subsystem_hp[ss_idx] > max_hp)
            ship->subsystem_hp[ss_idx] = max_hp;
        if (ss_idx == bc_ship_hull_index(cls))
            ship->hull_hp = ship->subsystem_hp[ss_idx];
        if (ship->subsystem_hp[ss_idx] >= max_hp) {
            push_repair_event(out_events, out_cap, out_count,
                              ss_idx, BC_REPAIR_EVT_COMPLETED);
            /* Mark for removal (defer to avoid modifying while iterating) */
            ship->repair_queue[q] = 0xFF; /* sentinel */
            dequeued++;
        }
    }

    /* Remove completed / abandoned entries (marked 0xFF) */
    if (dequeued > 0) {
        int w = 0;
        for (int r = 0; r < ship->repair_count; r++) {
            if (ship->repair_queue[r] != 0xFF) {
                ship->repair_queue[w++] = ship->repair_queue[r];
            }
        }
        ship->repair_count = w;
    }
}

void bc_repair_auto_queue(bc_ship_state_t *ship,
                           const bc_ship_class_t *cls)
{
    u8 order[BC_MAX_SUBSYSTEMS];
    int count = bc_ship_hit_order(cls, order);
    for (int n = 0; n < count; n++) {
        int i = order[n];
        f32 max_hp = 0.0f;
        if (!bc_ship_part(cls, i, &max_hp)) continue;
        if (ship->subsystem_hp[i] > 0.0f && ship->subsystem_hp[i] < max_hp)
            bc_repair_add(ship, (u8)i);
    }
}

/* --- Friendly-fire tracking (Issue #203) ---
 * Pure accumulation/decision step. Wire-protocol trace analysis of a stock
 * dedicated server session shows the server maintains a cumulative friendly-
 * fire damage accumulator with a warning threshold (typically 100 points) and
 * an optional tolerance ceiling that ends the game (strict variants). This
 * mirrors that three-value model with no I/O so it can be tested in isolation. */
bc_ff_outcome_t bc_ff_step(bc_friendly_fire_t *ff, f32 damage_amount)
{
    bc_ff_outcome_t out = { false, false };
    if (!ff) return out;
    if (ff->mode == BC_FF_MODE_PERMISSIVE) return out;
    if (!(damage_amount > 0.0f)) return out;  /* also rejects NaN */

    ff->current += damage_amount;

    /* One-shot warning when the accumulator first crosses warning_points. */
    if (!ff->warned && ff->warning_points > 0.0f &&
        ff->current >= ff->warning_points) {
        ff->warned = true;
        out.warned = true;
    }

    /* Tolerance ceiling ends the game only when the policy opts in. */
    if (ff->game_over_on_threshold && ff->tolerance > 0.0f &&
        ff->current >= ff->tolerance) {
        out.game_over = true;
    }

    return out;
}
