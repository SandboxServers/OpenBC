#include "server_updates.h"

#include "openbc/server_dock.h"
#include "openbc/collision.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/telemetry.h"
#include "openbc/viewer_update.h"

#include <string.h>

static bc_viewer_record_t g_told[BC_MAX_PLAYERS][BC_SHIP_SLOTS];   /* [viewer][ship] */
static bool g_on_modem[BC_MAX_PLAYERS];
static bool g_touching[BC_MAX_PLAYERS][BC_MAX_PLAYERS];            /* lower slot first */

/* Ships of players who have left, still burning. As on a stock server the others go on
 * getting their place and health. Kept apart from the seat, which may be taken again. */
#define LEFT_WRECKS BC_MAX_PLAYERS
static struct {
    bc_ship_state_t    ship;            /* dying_time 0: free */
    int                class_index;
    int                seat;            /* it was flown from */
    u8                 star[64];        /* the star system it is in */
    int                star_len;
    u32                viewers;         /* bit per seat: who had it */
    bc_viewer_record_t told[BC_MAX_PLAYERS];
} g_left[LEFT_WRECKS];
static int g_left_next;                 /* the one given up when all are taken */

void bc_updates_new_ship(int slot)
{
    if (slot < 0 || slot >= bc_ship_slots()) return;
    g_holes[slot] = (bc_holes_t){0};
    for (int i = 0; i < BC_MAX_PLAYERS; i++)
        memset(&g_told[i][slot], 0, sizeof(g_told[i][slot]));
    if (slot >= BC_MAX_PLAYERS) return;     /* the server's ship: it watches nothing */
    memset(g_told[slot], 0, sizeof(g_told[slot]));
    for (int i = 0; i < BC_MAX_PLAYERS; i++)
        g_touching[i][slot] = g_touching[slot][i] = false;
}

void bc_updates_player_ready(int slot)
{
    if (slot < 0 || slot >= BC_MAX_PLAYERS) return;
    for (int w = 0; w < LEFT_WRECKS; w++)       /* a newcomer never had it */
        g_left[w].viewers &= ~(1u << slot);
    bc_updates_new_ship(slot);
}

void bc_updates_player_modem(int slot, bool on_modem)
{
    if (slot >= 0 && slot < BC_MAX_PLAYERS) g_on_modem[slot] = on_modem;
}

/* A ship stays in space until it has burned down. */
static bool in_space(const bc_peer_t *p)
{
    if (p->state < PEER_IN_GAME) return false;
    return p->has_ship ? p->ship.alive : p->ship.dying_time > 0.0f;
}

/* The region the ship's create message names, NULL if it names none. */
static const u8 *made_in(const bc_peer_t *p, int *len)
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

/* The star system the ship is in now, NULL if its client did not say one. A warp never
 * rewrites the create message, so the ship's place names it; the message's name stands
 * only where the map has no such place. */
const u8 *bc_star_system_of(const bc_peer_t *p, int *len)
{
    const u8 *made = made_in(p, len);
    if (!made || (!p->ship.place && bc_world_place(&g_world, (const char *)made, *len) < 0))
        return made;
    const char *now = bc_world_place_name(&g_world, p->ship.place);
    if (!*now) return made;
    *len = (int)strlen(now);
    return (const u8 *)now;
}

static bool same_names(const u8 *a_name, int a_len, const u8 *b_name, int b_len)
{
    if (!a_name || !b_name) return true;
    return a_len == b_len && memcmp(a_name, b_name, (size_t)a_len) == 0;
}

static bool same_star_system(const bc_peer_t *a, const bc_peer_t *b)
{
    /* Whoever has no ship in space is nowhere yet, and is told of all. */
    if (in_space(a) && in_space(b) && !bc_same_place(&a->ship, &b->ship)) return false;
    int a_len = 0, b_len = 0;
    const u8 *a_name = bc_star_system_of(a, &a_len), *b_name = bc_star_system_of(b, &b_len);
    return same_names(a_name, a_len, b_name, b_len);
}

void bc_updates_keep_wreck(int slot)
{
    if (slot < 1 || slot >= BC_MAX_PLAYERS) return;
    const bc_peer_t *p = &g_peers.peers[slot];
    if (p->state < PEER_IN_GAME || p->has_ship || p->ship.dying_time <= 0.0f) return;

    int w = 0;
    while (w < LEFT_WRECKS && g_left[w].ship.dying_time > 0.0f) w++;
    if (w == LEFT_WRECKS) w = g_left_next++ % LEFT_WRECKS;

    g_left[w].ship = p->ship;
    g_left[w].class_index = p->class_index;
    g_left[w].seat = slot;
    int len = 0;
    const u8 *star = bc_star_system_of(p, &len);
    g_left[w].star_len = star && len <= (int)sizeof(g_left[w].star) ? len : 0;
    if (g_left[w].star_len) memcpy(g_left[w].star, star, (size_t)g_left[w].star_len);
    g_left[w].viewers = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (i != slot && g_peers.peers[i].state >= PEER_IN_GAME)
            g_left[w].viewers |= 1u << i;
        g_left[w].told[i] = g_told[i][slot];
    }
}

bc_ship_state_t *bc_updates_left_wreck(int w, int *class_index)
{
    if (w < 0 || w >= LEFT_WRECKS || g_left[w].ship.dying_time <= 0.0f) return NULL;
    *class_index = g_left[w].class_index;
    return &g_left[w].ship;
}

void bc_updates_wrecks_tick(f32 dt)
{
    for (int w = 0; w < LEFT_WRECKS; w++) {
        if (g_left[w].ship.dying_time <= 0.0f) continue;
        const bc_ship_class_t *cls =
            bc_registry_get_ship(&g_registry, g_left[w].class_index);
        if (!cls) {
            g_left[w].ship.dying_time = 0.0f;
            continue;
        }
        bc_ship_follow_tick(&g_left[w].ship, cls, 0.0f, dt);
        bc_ship_dying_tick(&g_left[w].ship, cls, dt);
    }
}

void bc_updates_drop_wreck(i32 object_id)
{
    for (int w = 0; w < LEFT_WRECKS; w++)
        if (object_id == -1 || g_left[w].ship.object_id == object_id)
            g_left[w].ship.dying_time = 0.0f;
}

void bc_updates_drop_seat_wrecks(int slot)
{
    for (int w = 0; w < LEFT_WRECKS; w++)
        if (g_left[w].seat == slot) g_left[w].ship.dying_time = 0.0f;
}

/* msg.out carries the bytes but, without --telemetry-personal, not which ship they are
 * of: this says that, and why it went now. */
static void tell_update(int viewer, int owner, const u8 *msg, int len, f32 interval,
                        bc_vec3_t from, bc_vec3_t at, bool wreck)
{
    TEL("view.update", viewer, TEL_OTHER(owner), TEL_N("flags", len > 9 ? msg[9] : 0),
        TEL_N("len", len), TEL_N("interval", interval),
        TEL_N("distance", bc_vec3_len(bc_vec3_sub(from, at))), TEL_N("wreck", wreck));
}

static void send_wreck_if_due(int viewer, int w, f32 base)
{
    const bc_peer_t *v = &g_peers.peers[viewer];
    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, g_left[w].class_index);
    if (!cls || g_left[w].ship.dying_time <= 0.0f ||
        !(g_left[w].viewers >> viewer & 1u)) return;

    int len = 0;
    const u8 *star = bc_star_system_of(v, &len);
    if (in_space(v) && !bc_same_place(&v->ship, &g_left[w].ship)) return;
    if (!same_names(star, len, g_left[w].star_len ? g_left[w].star : NULL,
                    g_left[w].star_len)) return;

    bc_viewer_record_t *rec = &g_left[w].told[viewer];
    f32 interval = bc_viewer_interval(
        base, bc_vec3_len(bc_vec3_sub(v->ship.pos, g_left[w].ship.pos)));
    if (!bc_viewer_due(rec, g_game_time, base, interval)) return;
    u8 msg[256];
    int n = bc_viewer_build_update(rec, &g_left[w].ship, cls, false, g_game_time,
                                   msg, (int)sizeof(msg));
    if (n > 0) {
        bc_queue_unreliable(viewer, msg, n);
        tell_update(viewer, g_left[w].seat, msg, n, interval, v->ship.pos, g_left[w].ship.pos, true);
    }
}

void bc_updates_bounce(f32 dt)
{
    if (!g_collision_dmg) return;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        bc_peer_t *a = &g_peers.peers[i];
        const bc_ship_class_t *a_cls = bc_registry_get_ship(&g_registry, a->class_index);
        /* Not skipped here: its pairs with higher slots are to be forgotten too. */
        const bool a_out = !a_cls || !in_space(a) || bc_dock_inside(i);
        for (int j = i + 1; j < BC_MAX_PLAYERS; j++) {
            bc_peer_t *b = &g_peers.peers[j];
            const bc_ship_class_t *b_cls = bc_registry_get_ship(&g_registry, b->class_index);
            if (a_out || !b_cls || !in_space(b) || bc_dock_inside(j) ||
                !same_star_system(a, b) ||
                !bc_same_place(&a->ship, &b->ship)) {
                g_touching[i][j] = false;   /* whoever meets again runs into each other anew */
                continue;
            }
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
        if (!same_star_system(v, p)) {
            /* Told all afresh when the two meet again: nothing was sent meanwhile. */
            if (in_space(v) && !bc_same_place(&v->ship, &p->ship)) {
                if (rec->told) TEL("view.lost", viewer, TEL_OTHER(owner));
                memset(rec, 0, sizeof(*rec));
            }
            return;
        }
        interval = bc_viewer_interval(
            base, bc_vec3_len(bc_vec3_sub(v->ship.pos, p->ship.pos)));
    }
    if (!bc_viewer_due(rec, g_game_time, base, interval)) return;
    int len = bc_viewer_build_update(rec, &p->ship, cls, viewer == owner, g_game_time,
                                     msg, (int)sizeof(msg));
    if (len > 0) {
        bc_queue_unreliable(viewer, msg, len);
        tell_update(viewer, owner, msg, len, interval, v->ship.pos, p->ship.pos, false);
    }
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
        for (int owner = 1; owner < bc_ship_slots(); owner++)
            send_if_due(viewer, owner, base);
        for (int w = 0; w < LEFT_WRECKS; w++)
            send_wreck_if_due(viewer, w, base);
    }
}
