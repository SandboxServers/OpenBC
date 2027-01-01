#include "server_gunnery.h"
#include "server_script_inside.h"

#include "openbc/combat.h"
#include "openbc/telemetry.h"
#include "openbc/game_builders.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/ship_state.h"
#include "openbc/tractor.h"
#include "openbc/world.h"

#include <math.h>
#include <string.h>

/* A bank looks for its target every third of a second: two looks, then the next one. */
#define GIVE_UP_SEC 0.67f
#define SAY_AGAIN_SEC 2.0f
/* The original steps its weapons about this often, and a cannon fires once in a step. */
#define CANNON_LOOKS_SEC 0.33f
/* How long a pulse lives where its script says nothing else. */
#define PULSE_LIVES_SEC 8.0f

/* The object id of the group the ship's phasers belong to, or -1. */
static i32 phaser_system(int slot)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    for (int i = 0; cls && i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *ss = &cls->subsystems[i];
        if (strcmp(ss->type, "phaser") == 0 && ss->parent_idx >= 0 &&
            ss->parent_idx < BC_MAX_SUBSYSTEMS)
            return p->ship.subsys_obj_id[ss->parent_idx];
    }
    return -1;
}

static bool has_cannons(int slot)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    for (int i = 0; cls && i < cls->subsystem_count; i++)
        if (strcmp(cls->subsystems[i].type, "pulse_weapon") == 0) return true;
    return false;
}

static bool shows(int slot, i32 target_id);

/* Could a pulse from this cannon hit the target now, and which way would it go? As the
 * original's PulseWeapon::CanHitTarget: the target's place when the pulse gets there, in
 * reach of its life and within the cannon's arc. */
static bool can_hit(const bc_ship_state_t *ship, const bc_subsystem_def_t *ss,
                    const bc_projectile_def_t *kind, i32 target_id, bc_vec3_t *dir)
{
    const f32 speed = kind->launch_speed;
    const f32 lives = kind->lifetime > 0.0f ? kind->lifetime : PULSE_LIVES_SEC;
    const bc_vec3_t centre = { 0.0f, 0.0f, 0.0f };
    bc_torpedo_target_t t;
    if (!bc_torpedo_target(target_id, centre, &t, NULL) || t.cloaked ||
        t.place != ship->place)
        return false;
    const bc_vec3_t from = bc_combat_ship_to_world(ship, ss->damage_point);
    const bc_vec3_t towards = bc_vec3_normalize(bc_vec3_sub(t.point, from));
    const f32 closing = speed - bc_vec3_dot(t.vel, towards) +
                        bc_vec3_dot(ship->vel, towards);
    if (closing <= 0.0f) return false;
    const f32 time = bc_vec3_dist(t.point, from) / closing;
    if (time <= 0.0f || time > lives) return false;
    bc_vec3_t there = bc_vec3_add(t.point, bc_vec3_scale(t.vel, time));
    there = bc_vec3_add(there, bc_vec3_scale(t.accel, 0.5f * time * time));
    there = bc_vec3_sub(there, bc_vec3_scale(ship->vel, time));
    const bc_vec3_t off = bc_vec3_sub(there, from);
    if (bc_vec3_len(off) > closing * 30.0f) return false;

    /* The arc is in the ship's frame. */
    const bc_vec3_t right = bc_vec3_cross(ship->fwd, ship->up);
    const bc_vec3_t local = { bc_vec3_dot(off, right), bc_vec3_dot(off, ship->fwd),
                              bc_vec3_dot(off, ship->up) };
    const bc_vec3_t side = bc_vec3_cross(ss->forward, ss->up);
    const f32 ahead = bc_vec3_dot(local, ss->forward);
    if (ahead <= 0.0f) return false;
    const f32 width = atan2f(bc_vec3_dot(local, side), ahead);
    const f32 height = atan2f(bc_vec3_dot(local, ss->up), ahead);
    if (width < ss->arc_width[0] || width > ss->arc_width[1] ||
        height < ss->arc_height[0] || height > ss->arc_height[1])
        return false;
    *dir = bc_vec3_normalize(off);
    return true;
}

/* Each cannon that has the charge fires at the first of the list it can hit, the one the
 * beams go to first. One that has begun keeps firing: from then on it needs no more
 * than a shot's charge. From a full charge that is three shots a step apart, then one
 * each time the charge of a shot is back. */
static void fire_cannons(bc_gunnery_t *g, int slot, f32 dt)
{
    bc_peer_t *p = &g_peers.peers[slot];
    bc_ship_state_t *ship = &p->ship;
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    g->look -= dt;
    const bool looks = g->look <= 0.0f;
    if (looks) g->look = CANNON_LOOKS_SEC;

    int bank = -1;
    for (int i = 0; cls && i < cls->subsystem_count; i++) {
        const bc_subsystem_def_t *ss = &cls->subsystems[i];
        const bool pulse = strcmp(ss->type, "pulse_weapon") == 0;
        if (!pulse && strcmp(ss->type, "phaser") != 0) continue;
        if (++bank >= BC_MAX_PHASER_BANKS) break;
        if (!pulse) continue;
        if (!looks) continue;
        if (g->cool[bank] > 0.0f) continue;

        const bc_projectile_def_t *kind =
            bc_registry_find_projectile(&g_registry, ss->projectile);
        const bool works = kind && bc_cloak_can_fire(ship) &&
                           !bc_combat_weapon_disabled(ship, cls, i);
        const f32 cost = ss->discharge_rate;
        bool fired = false;
        if (works && ship->phaser_charge[bank] >=
                         (g->burst[bank] ? cost : ss->min_firing_charge)) {
            for (int k = 0; k < g->count && !fired; k++) {
                const i32 target = g->targets[(g->at + k) % g->count];
                bc_vec3_t dir;
                if (!shows(slot, target) ||
                    !can_hit(ship, ss, kind, target, &dir))
                    continue;
                fired = bc_server_fire_pulse(slot, ship->subsys_obj_id[i], target, dir);
            }
        }
        if (fired) {
            ship->phaser_charge[bank] -= cost;
            g->cool[bank] = ss->cooldown_time;
        }
        if (fired) g->burst[bank] = true;
    }
}

static bool can_be_aimed_at(i32 target_id)
{
    for (int i = 1; i < bc_ship_slots(); i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (p->ship.object_id != target_id) continue;
        /* A dying ship is still aimed at: the original lets go of what is gone. */
        if (p->has_ship ? p->ship.alive : p->ship.dying_time > 0.0f)
            return bc_cloak_can_fire(&p->ship);
    }
    return false;
}

/* A ship the server flies picks only what its own sensors show: the original's
 * weapons keep a list of the targets their ship can see, and only a player's sensors
 * also remember what they have identified. */
static bool shows(int slot, i32 target_id)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    for (int i = 1; cls && i < bc_ship_slots(); i++) {
        const bc_peer_t *t = &g_peers.peers[i];
        if ((!t->has_ship && t->ship.dying_time <= 0.0f) || t->ship.object_id != target_id)
            continue;
        if (!bc_same_place(&p->ship, &t->ship)) return false;
        const bc_ship_class_t *other = bc_registry_get_ship(&g_registry, t->class_index);
        bool nebula = bc_world_in_nebula(&g_world, p->ship.place, p->ship.pos, cls->radius) ||
            (other && bc_world_in_nebula(&g_world, t->ship.place, t->ship.pos,
                                         other->radius));
        return bc_ship_sees_target(&p->ship, cls, &t->ship, nebula,
            bc_world_seen_distance(&g_world, p->ship.place, p->ship.pos, t->ship.pos));
    }
    return false;
}

/* A ship of the server's takes a target on, or lets go of some. */
static void tell_targets(int slot, const char *why, i32 target_id, int targets)
{
    TEL("gunnery.targets", slot, TEL_DATA("why", why), TEL_N("target", target_id),
        TEL_N("targets", targets));
}

/* In a campaign mission computer ships warp: no game may be told of a beam from or at one. */
static bool may_beam(int slot, i32 system, i32 target_id)
{
    return !bc_script_story_on() || bc_server_beam(slot, system, target_id);
}

void bc_gunnery_add(bc_gunnery_t *g, int slot, i32 target_id)
{
    for (int i = 0; i < g->count; i++)
        if (g->targets[i] == target_id) return;
    i32 system = phaser_system(slot);
    if ((system < 0 && !has_cannons(slot)) || g->count >= BC_MAX_PLAYERS) return;
    g->points[g->count] = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    g->told[g->count] = g_game_time;
    g->targets[g->count++] = target_id;
    tell_targets(slot, "added", target_id, g->count);

    u8 msg[32];
    int len = system < 0 ? 0
            : bc_build_start_firing(msg, sizeof(msg), system, target_id);
    if (len > 0 && may_beam(slot, system, target_id)) bc_send_to_all(msg, len, true);
}

void bc_gunnery_aim(bc_gunnery_t *g, int slot, i32 target_id, bc_vec3_t at)
{
    const i32 system = phaser_system(slot);
    int i = 0;
    while (i < g->count && g->targets[i] != target_id) i++;
    if (system < 0 || i >= BC_MAX_PLAYERS || !isfinite(bc_vec3_len(at)) || !can_be_aimed_at(target_id)) return;
    g->beams_only = true;
    const bool same = i < g->count && bc_vec3_dist(g->points[i], at) < 0.001f;
    if (i == g->count) tell_targets(slot, "added", target_id, ++g->count);
    g->targets[i] = target_id;
    g->points[i] = at;
    if (same && g_game_time >= g->told[i] && g_game_time - g->told[i] < SAY_AGAIN_SEC) return;
    g->told[i] = g_game_time;

    const bc_ship_class_t *cls = NULL;
    for (int k = 1; k < bc_ship_slots() && !cls; k++)
        if (g_peers.peers[k].ship.object_id == target_id)
            cls = bc_registry_get_ship(&g_registry, g_peers.peers[k].class_index);
    if (!cls) return;
    u8 msg[32];
    const int len = bc_build_start_firing_at(msg, sizeof(msg), system, target_id,
                                             bc_hull_point_of(cls, at));
    if (len > 0 && may_beam(slot, system, target_id)) bc_send_to_all(msg, len, true);
}

void bc_gunnery_drop(bc_gunnery_t *g, int slot, i32 target_id)
{
    int kept = 0;
    for (int i = 0; i < g->count; i++) {
        if (g->targets[i] == target_id) continue;
        g->targets[kept] = g->targets[i];
        g->points[kept] = g->points[i];
        g->told[kept++] = g->told[i];
    }
    if (kept == g->count) return;
    g->count = kept;
    tell_targets(slot, "dropped", target_id, kept);
    if (g->at >= kept) g->at = 0;
    if (g_peers.peers[slot].ship.phaser_target_id == target_id) bc_phaser_aim_at(slot, -1);
}

void bc_gunnery_stop(bc_gunnery_t *g, int slot)
{
    if (g->count == 0) return;
    memset(g, 0, sizeof(*g));
    tell_targets(slot, "stopped", 0, 0);
    bc_phaser_aim_at(slot, -1);

    u8 msg[24];
    i32 system = phaser_system(slot);
    int len = system < 0 ? 0 : bc_build_stop_firing(msg, sizeof(msg), system);
    if (len > 0) bc_send_to_all(msg, len, true);
}

/* In a campaign mission a computer ship's beam ends where one of the two warps away; forgotten
 * here, so that the order which comes again starts it again. */
static bool left_behind(int slot, i32 target_id)
{
    for (int i = 1; bc_script_story_on() && i < bc_ship_slots(); i++)
        if (g_peers.peers[i].has_ship && g_peers.peers[i].ship.object_id == target_id)
            return !bc_same_place(&g_peers.peers[slot].ship, &g_peers.peers[i].ship);
    return false;
}

void bc_gunnery_tick(bc_gunnery_t *g, int slot, f32 dt)
{
    /* A cannon cools down whether there is anybody to fire at or not. */
    for (int bank = 0; bank < BC_MAX_PHASER_BANKS; bank++) g->cool[bank] -= dt;
    int kept = 0;
    for (int i = 0; i < g->count; i++)
        if (can_be_aimed_at(g->targets[i]) && !left_behind(slot, g->targets[i])) {
            g->targets[kept] = g->targets[i];
            g->points[kept] = g->points[i];
            g->told[kept++] = g->told[i];
        }
    if (kept != g->count) tell_targets(slot, "gone", 0, kept);
    g->count = kept;
    if (kept == 0) {
        memset(g->burst, 0, sizeof(g->burst));
        bc_phaser_aim_at(slot, -1);
        return;
    }
    if (g->at >= kept) g->at = 0;
    if (!g->beams_only) fire_cannons(g, slot, dt);

    const bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    bool reaches = false;
    for (int bank = 0; bank < BC_MAX_PHASER_BANKS; bank++)
        reaches = reaches || ship->phaser_firing[bank];
    g->idle = reaches ? 0.0f : g->idle + dt;
    if (g->idle >= GIVE_UP_SEC) {
        g->idle = 0.0f;
        g->at = (g->at + 1) % kept;
    }

    int unseen = 0;                 /* go on to one that shows */
    while (unseen < kept && !shows(slot, g->targets[g->at])) {
        g->at = (g->at + 1) % kept;
        unseen++;
    }
    if (unseen == kept) {
        g->idle = 0.0f;
        bc_phaser_aim_at(slot, -1);
        return;
    }
    bc_phaser_aim_at(slot, g->targets[g->at]);
    g_peers.peers[slot].ship.phaser_aim = g->points[g->at];
}
