#include "server_updates.h"

#include "openbc/collision.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/viewer_update.h"

#include <string.h>

static bc_viewer_record_t g_told[BC_MAX_PLAYERS][BC_SHIP_SLOTS];   /* [viewer][ship] */
static bool g_on_modem[BC_MAX_PLAYERS];
static bool g_touching[BC_MAX_PLAYERS][BC_MAX_PLAYERS];            /* lower slot first */

void bc_updates_new_ship(int slot)
{
    if (slot < 0 || slot >= BC_SHIP_SLOTS) return;
    g_holes[slot] = (bc_holes_t){0};
    for (int i = 0; i < BC_MAX_PLAYERS; i++)
        memset(&g_told[i][slot], 0, sizeof(g_told[i][slot]));
    if (slot >= BC_MAX_PLAYERS) return;     /* the server's ship: it watches nothing */
    memset(g_told[slot], 0, sizeof(g_told[slot]));
    for (int i = 0; i < BC_MAX_PLAYERS; i++)
        g_touching[i][slot] = g_touching[slot][i] = false;
}

void bc_updates_player_ready(int slot, bool on_modem)
{
    if (slot < 0 || slot >= BC_MAX_PLAYERS) return;
    bc_updates_new_ship(slot);
    g_on_modem[slot] = on_modem;
}

/* A ship stays in space until it has burned down. */
static bool in_space(const bc_peer_t *p)
{
    if (p->state < PEER_IN_GAME) return false;
    return p->has_ship ? p->ship.alive : p->ship.dying_time > 0.0f;
}

/* The star system the player's client put its ship in, NULL if it did not say. */
const u8 *bc_star_system_of(const bc_peer_t *p, int *len)
{
    /* see bc_send_ship_as_it_is */
    const int NAME = p->spawn_payload[0] == BC_OP_OBJ_CREATE ? 46 : 47;
    if (p->spawn_len <= NAME) return NULL;
    int at = NAME + 1 + p->spawn_payload[NAME];
    if (at >= p->spawn_len) return NULL;
    *len = p->spawn_payload[at];
    if (*len == 0 || at + 1 + *len > p->spawn_len) return NULL;
    return p->spawn_payload + at + 1;
}

static bool same_star_system(const bc_peer_t *a, const bc_peer_t *b)
{
    int a_len = 0, b_len = 0;
    const u8 *a_name = bc_star_system_of(a, &a_len), *b_name = bc_star_system_of(b, &b_len);
    if (!a_name || !b_name) return true;
    return a_len == b_len && memcmp(a_name, b_name, (size_t)a_len) == 0;
}

void bc_updates_bounce(f32 dt)
{
    if (!g_collision_dmg) return;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        bc_peer_t *a = &g_peers.peers[i];
        const bc_ship_class_t *a_cls = bc_registry_get_ship(&g_registry, a->class_index);
        if (!a_cls || !in_space(a)) continue;
        for (int j = i + 1; j < BC_MAX_PLAYERS; j++) {
            bc_peer_t *b = &g_peers.peers[j];
            const bc_ship_class_t *b_cls = bc_registry_get_ship(&g_registry, b->class_index);
            if (!b_cls || !in_space(b) || !same_star_system(a, b)) continue;
            bc_ships_bounce(&a->ship, a_cls, &b->ship, b_cls, &g_touching[i][j], dt);
        }
    }
}

static void send_if_due(int viewer, int owner, f32 base)
{
    const bc_peer_t *v = &g_peers.peers[viewer], *p = &g_peers.peers[owner];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    bc_viewer_record_t *rec = &g_told[viewer][owner];
    f32 interval = base;
    u8 msg[256];

    if (!cls || !in_space(p)) return;
    if (viewer != owner) {
        if (!same_star_system(v, p)) return;
        interval = bc_viewer_interval(
            base, bc_vec3_len(bc_vec3_sub(v->ship.pos, p->ship.pos)));
    }
    if (!bc_viewer_due(rec, g_game_time, base, interval)) return;
    int len = bc_viewer_build_update(rec, &p->ship, cls, viewer == owner, g_game_time,
                                     msg, (int)sizeof(msg));
    if (len > 0) bc_queue_unreliable(viewer, msg, len);
}

/* The original also means to keep a player's target at the full rate, but its host
 * never learns the target: clients name only the one they had before. In a recorded
 * battle ships under fire from afar came as rarely as all others. */
void bc_updates_tick(void)
{
    int players = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        peer_state_t state = g_peers.peers[i].state;
        if (state != PEER_EMPTY && state != PEER_REFUSED && state != PEER_WAITING) players++;
    }

    for (int viewer = 1; viewer < BC_MAX_PLAYERS; viewer++) {
        /* Somebody without a ship is nowhere, and is told nothing. */
        if (!in_space(&g_peers.peers[viewer])) continue;
        f32 base = bc_viewer_base_interval(players, g_on_modem[viewer]);
        for (int owner = 1; owner < BC_SHIP_SLOTS; owner++)
            send_if_due(viewer, owner, base);
    }
}
