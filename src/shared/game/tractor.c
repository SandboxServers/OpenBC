#include "openbc/tractor.h"
#include "openbc/combat.h"
#include "openbc/movement.h"
#include <math.h>
#include <string.h>

/* The ship's list entry of its tractor beam system, or -1 */
static int find_system(const bc_ship_class_t *cls)
{
    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        if (e->child_count <= 0) continue;
        f32 max;
        const bc_subsystem_def_t *part = bc_ship_part(cls, e->child_hp_index[0], &max);
        if (part && strcmp(part->type, "tractor_beam") == 0) return i;
    }
    return -1;
}

/* Health of the system in an HP slot, 0 to 1 */
static f32 condition(const bc_ship_state_t *ship, const bc_ship_class_t *cls, int slot)
{
    f32 max = 0.0f;
    if (!bc_ship_part(cls, slot, &max) || max <= 0.0f) return 0.0f;
    return ship->subsystem_hp[slot] / max;
}

i32 bc_tractor_system_id(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    int system = find_system(cls);
    return system < 0 ? -1
                      : ship->subsys_obj_id[cls->ser_list.entries[system].hp_index];
}

bool bc_tractor_works(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    int system = find_system(cls);
    if (!ship->alive || system < 0 || !ship->subsys_enabled[system]) return false;
    const bc_ss_entry_t *e = &cls->ser_list.entries[system];
    const bc_subsystem_def_t *any = &cls->subsystems[e->child_hp_index[0]];
    if (condition(ship, cls, e->hp_index) < any->disabled_pct) return false;
    for (int i = 0; i < e->child_count; i++) {
        int slot = e->child_hp_index[i];
        if (condition(ship, cls, slot) >= cls->subsystems[slot].disabled_pct) return true;
    }
    return false;       /* with every projector gone the system is as well */
}

bool bc_tractor_hold(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                     i32 target_id, bc_vec3_t aim)
{
    if (!bc_tractor_works(ship, cls)) return false;
    ship->tractor_target_id = target_id;
    ship->tractor_aim = aim;
    return true;
}

void bc_tractor_release(bc_ship_state_t *ship)
{
    ship->tractor_target_id = -1;
    ship->tractor_beam = -1;
}

/* The sensors' place among the systems that are switched, or -1. */
static int find_sensors(const bc_ship_class_t *cls)
{
    for (int i = 0; i < cls->ser_list.count; i++) {
        f32 max;
        const bc_subsystem_def_t *part =
            bc_ship_part(cls, cls->ser_list.entries[i].hp_index, &max);
        if (part && strcmp(part->type, "sensor") == 0) return i;
    }
    return -1;
}

f32 bc_ship_sensor_range(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    int i = find_sensors(cls);
    if (i < 0 || !bc_ship_sees(ship, cls)) return 0.0f;
    return cls->sensor_range * (f32)ship->power_pct[i] / 100.0f *
           condition(ship, cls, cls->ser_list.entries[i].hp_index);
}

bool bc_ship_sees_target(const bc_ship_state_t *observer, const bc_ship_class_t *cls,
                         const bc_ship_state_t *target, bool in_nebula,
                         f32 nebula_sensors)
{
    if (!bc_ship_sees(observer, cls) || target->cloak_state == BC_CLOAK_CLOAKED)
        return false;
    int i = find_sensors(cls);
    if (observer->power_pct[i] > 120 && !in_nebula) return true;
    if (cls->sensor_range <= 0.0f) return true;
    f32 range = bc_ship_sensor_range(observer, cls);
    if (in_nebula && nebula_sensors < 1.0f) {
        if (observer->power_pct[i] > 100) range *= 100.0f / (f32)observer->power_pct[i];
        range *= nebula_sensors;
    }
    return bc_vec3_len(bc_vec3_sub(target->pos, observer->pos)) <= range;
}

bool bc_ship_sees(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    for (int i = 0; i < cls->ser_list.count; i++) {
        int slot = cls->ser_list.entries[i].hp_index;
        f32 max;
        const bc_subsystem_def_t *part = bc_ship_part(cls, slot, &max);
        if (!part || strcmp(part->type, "sensor") != 0) continue;
        return ship->subsys_enabled[i] && ship->power_pct[i] > 0 &&
               condition(ship, cls, slot) >= part->disabled_pct;
    }
    return false;
}

/* Can this projector hold a point in the world, or go on holding it? */
static bool bears(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                  const bc_ss_entry_t *system, int beam, bc_vec3_t at)
{
    int slot = system->child_hp_index[beam];
    const bc_subsystem_def_t *ss = &cls->subsystems[slot];
    f32 health = condition(ship, cls, slot) * condition(ship, cls, system->hp_index);
    if (health < ss->disabled_pct) return false;

    /* Only the main battery counts, though the beam draws on both. */
    f32 needed = ship->tractor_beam == beam ? BC_TRACTOR_KEEP : BC_TRACTOR_START;
    if (ship->main_battery < cls->main_battery_limit * needed) return false;

    bc_vec3_t off = bc_vec3_sub(at, ship->pos);
    bc_vec3_t local = { bc_vec3_dot(off, bc_vec3_cross(ship->fwd, ship->up)),
                        bc_vec3_dot(off, ship->fwd), bc_vec3_dot(off, ship->up) };
    bc_vec3_t d = bc_vec3_sub(local, ss->position);
    /* The original keeps a projector's charge at its maximum and lets the beam reach as
     * far as that allows, and no further than the projector's own distance. */
    f32 charge = ss->max_charge > 0.0f ? ss->max_charge : 1.0f;
    if (bc_vec3_len(d) > fminf(BC_TRACTOR_REACH * charge, ss->max_damage_distance))
        return false;

    f32 ahead = bc_vec3_dot(d, ss->forward);
    if (ahead <= 0.0f) return false;
    f32 width = atan2f(bc_vec3_dot(d, bc_vec3_cross(ss->forward, ss->up)), ahead);
    f32 height = atan2f(bc_vec3_dot(d, ss->up), ahead);
    return width >= ss->arc_width[0] && width <= ss->arc_width[1] &&
           height >= ss->arc_height[0] && height <= ss->arc_height[1];
}

/* A beam is as good as its projector, its system and the impulse engines together: the
 * average engine, as the engines' own system cannot be hit. */
static f32 strength(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                    const bc_ss_entry_t *system, int beam)
{
    int slot = system->child_hp_index[beam];
    f32 force = cls->subsystems[slot].max_damage * condition(ship, cls, slot) *
                condition(ship, cls, system->hp_index);
    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        f32 max;
        const bc_subsystem_def_t *part = bc_ship_part(cls, e->hp_index, &max);
        if (!part || strcmp(part->type, "impulse_engine") != 0) continue;
        if (e->child_count <= 0) return force * condition(ship, cls, e->hp_index);
        f32 sum = 0.0f;
        for (int c = 0; c < e->child_count; c++)
            if (e->child_max_condition[c] > 0.0f)
                sum += ship->subsystem_hp[e->child_hp_index[c]] / e->child_max_condition[c];
        return force * sum / (f32)e->child_count;
    }
    return force;
}

/* The force first takes the target's way off it, and its turn with it. Only what is left
 * once it has stopped draws it in. */
static void tow(const bc_ship_state_t *ship, const bc_subsystem_def_t *from, f32 force,
                bc_ship_state_t *target, const bc_ship_class_t *target_cls, f32 dt)
{
    f32 mass = target_cls->mass;
    f32 left = force * dt;
    f32 momentum = bc_vec3_len(target->vel) * mass;
    if (mass <= 0.0f || left <= 0.0f) return;
    if (momentum > left) {
        f32 keep = 1.0f - left / momentum;
        target->vel = bc_vec3_scale(target->vel, keep);
        target->spin = bc_vec3_scale(target->spin, keep);
    } else {
        left -= momentum;
        target->spin = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
        bc_vec3_t point = bc_combat_ship_to_world(ship, bc_vec3_add(
            from->position, bc_vec3_scale(from->forward, BC_TRACTOR_TOW_POINT)));
        bc_vec3_t way = bc_vec3_sub(point, target->pos);
        f32 dist = fminf(fminf(bc_vec3_len(way), BC_TRACTOR_TOW_SPEED * dt), left / mass);
        bc_vec3_t step = bc_vec3_scale(bc_vec3_normalize(way), dist);
        target->pos = bc_vec3_add(target->pos, step);
        target->vel = step;     /* as in the original: the step, not the step a second */
    }
    f32 speed = bc_vec3_len(target->vel);
    target->speed = target->told.speed < 0.0f ? -speed : speed;
}

bool bc_tractor_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                     bc_ship_state_t *target, const bc_ship_class_t *target_cls,
                     f32 dt, bc_tractor_blocked_fn blocked, void *user_data)
{
    int index = find_system(cls), beam = -1;
    if (index < 0 || dt <= 0.0f) return ship->tractor_beam >= 0;
    const bc_ss_entry_t *system = &cls->ser_list.entries[index];

    if (bc_cloak_can_fire(ship) && bc_ship_sees(ship, cls)) {
        bc_vec3_t at = bc_combat_ship_to_world(target, ship->tractor_aim);
        for (int i = 0; i < system->child_count && beam < 0; i++) {
            int next = (ship->tractor_last + i) % system->child_count;
            if (!bears(ship, cls, system, next, at)) continue;
            bc_vec3_t from = bc_combat_ship_to_world(
                ship, cls->subsystems[system->child_hp_index[next]].position);
            if (!blocked || !blocked(from, at, user_data)) beam = next;
        }
    }
    ship->tractor_beam = (i8)beam;
    if (beam < 0) return false;
    ship->tractor_last = (u8)beam;
    tow(ship, &cls->subsystems[system->child_hp_index[beam]],
        strength(ship, cls, system, beam), target, target_cls, dt);
    return true;
}
