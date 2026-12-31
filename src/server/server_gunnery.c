#include "server_gunnery.h"

#include "openbc/game_builders.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/ship_state.h"
#include "openbc/tractor.h"
#include "openbc/world.h"

#include <string.h>

/* A bank looks for its target every third of a second: two looks, then the next one. */
#define GIVE_UP_SEC 0.67f
#define SAY_AGAIN_SEC 2.0f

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

void bc_gunnery_add(bc_gunnery_t *g, int slot, i32 target_id)
{
    for (int i = 0; i < g->count; i++)
        if (g->targets[i] == target_id) return;
    i32 system = phaser_system(slot);
    if (system < 0 || g->count >= BC_MAX_PLAYERS) return;
    g->points[g->count] = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
    g->told[g->count] = g_game_time;
    g->targets[g->count++] = target_id;

    u8 msg[32];
    int len = bc_build_start_firing(msg, sizeof(msg), system, target_id);
    if (len > 0) bc_send_to_all(msg, len, true);
}

void bc_gunnery_aim(bc_gunnery_t *g, int slot, i32 target_id, bc_vec3_t at)
{
    const i32 system = phaser_system(slot);
    int i = 0;
    while (i < g->count && g->targets[i] != target_id) i++;
    if (system < 0 || i >= BC_MAX_PLAYERS) return;
    const bool same = i < g->count && bc_vec3_dist(g->points[i], at) < 0.001f;
    if (i == g->count) g->count++;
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
    if (len > 0) bc_send_to_all(msg, len, true);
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
    if (g->at >= kept) g->at = 0;
    if (g_peers.peers[slot].ship.phaser_target_id == target_id) bc_phaser_aim_at(slot, -1);
}

void bc_gunnery_stop(bc_gunnery_t *g, int slot)
{
    if (g->count == 0) return;
    memset(g, 0, sizeof(*g));
    bc_phaser_aim_at(slot, -1);

    u8 msg[24];
    i32 system = phaser_system(slot);
    int len = system < 0 ? 0 : bc_build_stop_firing(msg, sizeof(msg), system);
    if (len > 0) bc_send_to_all(msg, len, true);
}

void bc_gunnery_tick(bc_gunnery_t *g, int slot, f32 dt)
{
    int kept = 0;
    for (int i = 0; i < g->count; i++)
        if (can_be_aimed_at(g->targets[i])) {
            g->targets[kept] = g->targets[i];
            g->points[kept] = g->points[i];
            g->told[kept++] = g->told[i];
        }
    g->count = kept;
    if (kept == 0) {
        bc_phaser_aim_at(slot, -1);
        return;
    }
    if (g->at >= kept) g->at = 0;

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
