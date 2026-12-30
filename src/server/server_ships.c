#include "server_ships.h"
#include "server_tel.h"
#include "server_gunnery.h"
#include "server_updates.h"

#include "openbc/telemetry.h"
#include "openbc/tractor.h"
#include "openbc/game_builders.h"
#include "openbc/log.h"
#include "openbc/movement.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_mode.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"
#include "openbc/ship_state.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STARBASE_TEAM    1      /* the defenders */

/* How often the starbase has been made again: each time it has a new id, as on the
 * original, where its host takes the next of its own. They are in the first player's range:
 * that player's client numbers its ships and torpedoes after the starbase it is told of. */
#define NEW_STARBASE_STEP 0x1000
static int g_made;

/* The starbase's AI (Mission5's StarbaseAI and AI.Compound.StarbaseAttack): it waits,
 * then looks every few seconds for attackers and fires on each; blind, it does nothing. */
#define STARBASE_WAITS_SEC  7.0f
#define STARBASE_LOOKS_SEC  3.0f
#define STARBASE_CLEAR 381.0f

static bc_gunnery_t g_guns;
static f32 g_wait;          /* until it looks again */
static bool g_end_said;     /* of the starbase's loss */

static f32 between(f32 low, f32 high)
{
    return low + (high - low) * ((f32)rand() / (f32)RAND_MAX);
}

/* The original's GetRandomNumber: its rand() has 15 bits, so a limit that does not
 * divide 32768 makes the low numbers come up more often. Drawn the same everywhere,
 * whatever RAND_MAX is here. */
static u32 drawn(u32 limit)
{
    return (u32)(rand() & 0x7fff) % limit;
}

/* Mission5.CreateStarbase looks for a free place while the new starbase still sits in
 * the middle, so it takes itself for in the way: its tries within 150 of the middle all
 * fail, and it walks out, up to 20 a step on each axis, until it is clear. The lean of
 * drawn(10001) takes each step about 1.2 towards the negative end of every axis, and
 * that is where the original's starbase mostly stands. Clear is past 381, as measured. */
bc_vec3_t bc_server_starbase_place(void)
{
    bc_vec3_t at = { 0.0f, 0.0f, 0.0f };
    do {
        at.x += ((f32)drawn(10001) - 5000.0f) / 5000.0f * 20.0f;
        at.y += ((f32)drawn(10001) - 5000.0f) / 5000.0f * 20.0f;
        at.z += ((f32)drawn(10001) - 5000.0f) / 5000.0f * 20.0f;
    } while (bc_vec3_len(at) <= STARBASE_CLEAR);
    return at;
}

/* The original's RandomOrientation: a turn by any angle about an axis drawn in three
 * parts from -1000 to 999. It converts each as unsigned, so a part below zero comes out
 * near 2^32 and outweighs the others; we draw the same. */
static f32 axis_part(void)
{
    return (f32)(u32)((i32)drawn(2000) - 1000);
}

static bc_vec3_t turned(bc_vec3_t v, bc_vec3_t axis, f32 angle)
{
    f32 c = cosf(angle), s = sinf(angle);
    return bc_vec3_add(bc_vec3_add(bc_vec3_scale(v, c),
                                   bc_vec3_scale(bc_vec3_cross(axis, v), s)),
                       bc_vec3_scale(axis, bc_vec3_dot(axis, v) * (1.0f - c)));
}

void bc_server_ships_start(void)
{
    g_end_said = false;
    const int species = bc_mode()->starbase;
    if (!g_registry_loaded || !species) return;
    int idx = bc_registry_find_ship_index(&g_registry, (u16)species);
    if (idx < 0 || g_system_index < 1 || g_system_index >= SYSTEM_TABLE_SIZE) {
        LOG_WARN("game", "No starbase in this mission: the data has no ship %d", species);
        return;
    }
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);
    bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];

    /* The original's host gives it the first id of all, and player number 0. */
    i32 id = bc_make_ship_id(0) + (g_made++ % 32) * NEW_STARBASE_STEP;
    bc_ship_init(&p->ship, cls, idx, id, 0, STARBASE_TEAM);
    bc_tel_ship(BC_BASE_SLOT, p->ship.instance);      /* its seat is not its owner */
    bc_ship_assign_subsystem_ids(&p->ship, cls);
    bc_ship_shuffle_clocks(&p->ship);
    bc_vec3_t at = bc_server_starbase_place();
    bc_vec3_t axis = { axis_part(), axis_part(), axis_part() };
    if (axis.x + axis.y + axis.z <= 0.0f) axis.z = 1.0f;     /* no part is below zero */
    axis = bc_vec3_normalize(axis);
    f32 angle = between(0.0f, 6.2831853f);      /* and any way up */
    p->ship.fwd = turned((bc_vec3_t){ 0.0f, 1.0f, 0.0f }, axis, angle);
    p->ship.up = turned((bc_vec3_t){ 0.0f, 0.0f, 1.0f }, axis, angle);
    bc_ship_place(&p->ship, at.x, at.y, at.z);      /* turned already */

    p->class_index = idx;
    p->has_ship = true;
    p->object_id = p->ship.object_id;
    p->state = PEER_IN_GAME;
    snprintf(p->name, sizeof(p->name), "Starbase");
    bc_updates_new_ship(BC_BASE_SLOT);
    memset(&g_guns, 0, sizeof(g_guns));
    g_wait = STARBASE_WAITS_SEC;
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
        {
            bc_stel_why("server's own ship");
            bc_send_ship_as_it_is(i, BC_BASE_SLOT);
            bc_stel_why(NULL);
        }
}

/* The attackers are team 0's ships. One already fired at stays a target whatever team its
 * player chooses then: the original's script takes a ship off its list only when it dies.
 * A cloaked one is told of as a new target at every look, as the original's host does:
 * its weapons drop it and its AI takes it again. */
static void defend(bc_peer_t *p, f32 dt)
{
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    if (cls && !bc_ship_sees(&p->ship, cls)) {
        bc_gunnery_stop(&g_guns, BC_BASE_SLOT);
        g_wait = 0.0f;      /* it looks again as soon as it sees, as the original's AI does */
        return;
    }
    g_wait -= dt;
    if (g_wait <= 0.0f) {
        g_wait += STARBASE_LOOKS_SEC;
        for (int i = 1; i < BC_MAX_PLAYERS; i++) {
            const bc_peer_t *t = &g_peers.peers[i];
            if (t->state >= PEER_IN_GAME && t->has_ship && t->ship.alive &&
                g_player_teams[i] == 0)
                bc_gunnery_add(&g_guns, BC_BASE_SLOT, t->ship.object_id);
        }
    }
    bc_gunnery_tick(&g_guns, BC_BASE_SLOT, dt);
}

void bc_server_ships_tick(f32 dt)
{
    bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];
    if (p->state != PEER_IN_GAME) return;
    if (p->has_ship) {
        if (!g_game_ended) defend(p, dt);
        return;
    }
    bc_gunnery_stop(&g_guns, BC_BASE_SLOT);
    /* Its script says so also when the round is over by then: the clock ran out before
     * the starbase died, or it died of a torpedo still in the air. */
    /* Among captains it ends nothing: the first person gets a new round. */
    if (bc_captains_alone()) return;
    if (p->ship.dying_time <= 0.0f && (!g_game_ended || (g_base_lost && !g_end_said))) {
        g_end_said = true;
        bc_end_round(BC_END_REASON_STARBASE_DEAD, "starbase_dead");
    }
}

i32 bc_server_ships_object(void)
{
    const bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];
    if (p->state != PEER_IN_GAME) return 0;
    return p->has_ship || p->ship.dying_time > 0.0f ? p->ship.object_id : 0;
}

bool bc_server_ships_dying(void)
{
    return bc_server_ships_object() != 0 && !g_peers.peers[BC_BASE_SLOT].has_ship;
}

bool bc_server_ships_owns(i32 id)
{
    const bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];
    if (p->state != PEER_IN_GAME || id == 0) return false;
    if (p->ship.object_id == id) return true;
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++)
        if (p->ship.subsys_obj_id[i] == id) return true;
    return false;
}

bool bc_server_ships_spoken_for(const u8 *payload, int len)
{
    int at;                     /* where the message names whose it is */
    switch (len > 0 ? payload[0] : 0) {
    case BC_OP_START_FIRING: case BC_OP_STOP_FIRING: case BC_OP_STOP_FIRING_AT:
    case BC_OP_SUBSYS_STATUS: case BC_OP_ADD_REPAIR_LIST: case BC_OP_CLIENT_EVENT:
    case BC_OP_START_CLOAK: case BC_OP_STOP_CLOAK: case BC_OP_START_WARP:
    case BC_OP_REPAIR_PRIORITY: case BC_OP_SET_PHASER_LEVEL:
    case BC_OP_TORP_TYPE_CHANGE:
        at = 13;                /* what the event is addressed to */
        break;
    case BC_OP_TORPEDO_FIRE: case BC_OP_PULSE_FIRE:      /* who fires */
    case BC_OP_EXPLOSION: case BC_OP_DESTROY_OBJ:        /* what it happens to */
        at = 1;
        break;
    default:
        return false;
    }
    if (len < at + 4) return false;
    u32 id = (u32)payload[at] | (u32)payload[at + 1] << 8 |
             (u32)payload[at + 2] << 16 | (u32)payload[at + 3] << 24;
    return bc_server_ships_owns((i32)id);
}

int bc_server_ship_slot(i32 object_id)
{
    const bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];
    return p->has_ship && p->ship.object_id == object_id ? BC_BASE_SLOT : -1;
}
