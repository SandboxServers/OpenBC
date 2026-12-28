#include "server_ships.h"
#include "server_updates.h"

#include "openbc/game_builders.h"
#include "openbc/log.h"
#include "openbc/movement.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"
#include "openbc/ship_state.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STARBASE_SPECIES 30
#define STARBASE_TEAM    1      /* the defenders */

/* How often the starbase has been made again: each time it has a new id, as on the
 * original, where its host takes the next of its own. These stay clear of what the first
 * player's ships and torpedoes use up in a round. */
#define NEW_STARBASE_STEP 0x1000
static int g_made;

static f32 between(f32 low, f32 high)
{
    return low + (high - low) * ((f32)rand() / (f32)RAND_MAX);
}

static bc_vec3_t any_direction(void)
{
    f32 turn = between(0.0f, 6.2831853f), z = between(-1.0f, 1.0f);
    f32 flat = sqrtf(1.0f - z * z);
    return (bc_vec3_t){ flat * cosf(turn), flat * sinf(turn), z };
}

void bc_server_ships_start(void)
{
    if (!g_registry_loaded || !g_map_name || !strstr(g_map_name, "Mission5")) return;
    int idx = bc_registry_find_ship_index(&g_registry, STARBASE_SPECIES);
    if (idx < 0 || g_system_index < 1 || g_system_index >= SYSTEM_TABLE_SIZE) {
        LOG_WARN("game", "Mission5 without a starbase: the data has none");
        return;
    }
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];

    /* The original's host gives it the first id of all, and player number 0. */
    i32 id = bc_make_ship_id(0) + (g_made++ % 32) * NEW_STARBASE_STEP;
    bc_ship_init(&p->ship, cls, idx, id, 0, STARBASE_TEAM);
    bc_ship_assign_subsystem_ids(&p->ship, cls);
    bc_ship_shuffle_clocks(&p->ship);
    /* Mission5.CreateStarbase looks for a free place while the new starbase still sits in
     * the middle, so it takes itself for in the way and walks out until it is clear: the
     * original's came to rest 382 to 391 from the middle, in any direction. */
    bc_vec3_t out = any_direction();
    f32 off = between(381.0f, 392.0f);
    bc_ship_place(&p->ship, out.x * off, out.y * off, out.z * off);
    bc_vec3_t up = any_direction();             /* and any way up */
    bc_vec3_t side = fabsf(up.z) < 0.9f ? (bc_vec3_t){ 0.0f, 0.0f, 1.0f }
                                        : (bc_vec3_t){ 1.0f, 0.0f, 0.0f };
    p->ship.up = up;
    p->ship.fwd = bc_vec3_normalize(bc_vec3_cross(up, side));

    p->class_index = idx;
    p->has_ship = true;
    p->object_id = p->ship.object_id;
    p->state = PEER_IN_GAME;
    snprintf(p->name, sizeof(p->name), "Starbase");
    bc_updates_new_ship(BC_BASE_SLOT);
    int len = bc_ship_build_create(&p->ship, cls, &p->ship, false, p->name,
                                   g_system_table[g_system_index].key,
                                   p->spawn_payload, (int)sizeof(p->spawn_payload));
    p->spawn_len = len > 0 ? len : 0;
    LOG_INFO("game", "Starbase at %.0f %.0f %.0f", (double)p->ship.pos.x,
             (double)p->ship.pos.y, (double)p->ship.pos.z);
}

void bc_server_ships_tell_all(void)
{
    if (!g_peers.peers[BC_BASE_SLOT].has_ship) return;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state >= PEER_IN_GAME)
            bc_send_ship_as_it_is(i, BC_BASE_SLOT);
}

void bc_server_ships_tick(void)
{
    const bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];
    if (g_game_ended || p->state != PEER_IN_GAME || p->has_ship ||
        p->ship.dying_time > 0.0f) return;
    bc_end_round(BC_END_REASON_STARBASE_DEAD, "starbase_dead");
}

int bc_server_ship_slot(i32 object_id)
{
    const bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];
    return p->has_ship && p->ship.object_id == object_id ? BC_BASE_SLOT : -1;
}
