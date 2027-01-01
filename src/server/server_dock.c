#include "openbc/server_dock.h"

#include <math.h>
#include <string.h>

#include "openbc/combat.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "server_admin.h"

typedef struct {
    i32  object;            /* the ship all this is about; another: begin anew */
    f32  quiet;             /* seconds neither hit nor firing */
    bool refused;           /* told, this visit, that it is under fire */
    bool told;              /* told, this visit, that it is repaired */
    f32  hp[BC_MAX_SUBSYSTEMS];             /* as last seen: less is a hit */
    f32  shields[BC_MAX_SHIELD_FACINGS];
    u32  hits;              /* the ship's, as last seen: a shield may recharge in between */
    bool inside;            /* at the dock a tick ago */
    bool held;              /* the captains are not to choose it */
    f32  held_sec;          /* so long held, over visits close together */
    f32  away_sec;          /* so long away from the dock */
} dock_t;

static dock_t g_dock[BC_MAX_PLAYERS];
static i32 g_told[BC_MAX_PLAYERS][BC_MAX_PLAYERS];  /* [captain][slot]: the ship it holds */

void bc_dock_reset(void)
{
    memset(g_dock, 0, sizeof(g_dock));
    memset(g_told, 0, sizeof(g_told));
}

static bool say_hold(int captain, i32 object, bool on)
{
    u8 msg[6] = { BC_MSG_CAPTAIN_HOLD };
    memcpy(msg + 1, &object, 4);
    msg[5] = on ? 1 : 0;
    return bc_queue_reliable(captain, msg, (int)sizeof(msg));
}

/* Bring every captain to what holds for this slot's ship now. What the queue refused is
 * tried again at the next tick, and a captain who comes later hears it too. */
static void tell(int slot)
{
    const dock_t *d = &g_dock[slot];
    const i32 want = d->held ? d->object : 0;
    for (int c = 1; c < BC_MAX_PLAYERS; c++) {
        const bc_peer_t *p = &g_peers.peers[c];
        i32 *told = &g_told[c][slot];
        if (p->state < PEER_IN_GAME || !p->captain) {
            *told = 0;                          /* a captain who comes back knows nothing */
            continue;
        }
        if (*told && *told != want && say_hold(c, *told, false)) *told = 0;
        if (want && !*told && say_hold(c, want, true)) *told = want;
    }
}

/* Tell every captain to leave that ship alone, or no longer. */
static void hold(int slot, bool on)
{
    g_dock[slot].held = on;
    tell(slot);
}

/* Another ship than the one all this was about: begin anew. */
static void track(int slot, const bc_ship_state_t *ship)
{
    dock_t *d = &g_dock[slot];
    if (d->object == ship->object_id) return;
    hold(slot, false);
    *d = (dock_t){ .object = ship->object_id, .quiet = BC_DOCK_QUIET_SEC };
    memcpy(d->hp, ship->subsystem_hp, sizeof(d->hp));
    memcpy(d->shields, ship->shield_hp, sizeof(d->shields));
}

void bc_dock_shot(int slot)
{
    if (slot <= 0 || slot >= BC_MAX_PLAYERS) return;
    if (g_peers.peers[slot].has_ship) track(slot, &g_peers.peers[slot].ship);
    g_dock[slot].quiet = 0.0f;
    hold(slot, false);
}

static const bc_ship_state_t *station(void)
{
    for (int s = BC_BASE_SLOT; s < BC_SHIP_SLOTS; s++) {
        const bc_peer_t *p = &g_peers.peers[s];
        if (p->has_ship && p->ship.alive && strcmp(p->name, BC_DOCK_STATION) == 0)
            return &p->ship;
    }
    return NULL;
}

bool bc_dock_point(bc_vec3_t *at, u8 *place)
{
    const bc_ship_state_t *base = station();
    if (!base) return false;
    const bc_vec3_t f = base->fwd, u = base->up;
    const bc_vec3_t r = { f.y * u.z - f.z * u.y, f.z * u.x - f.x * u.z,
                          f.x * u.y - f.y * u.x };
    *at = (bc_vec3_t){
        base->pos.x + r.x * BC_DOCK_RIGHT + f.x * BC_DOCK_FORWARD + u.x * BC_DOCK_UP,
        base->pos.y + r.y * BC_DOCK_RIGHT + f.y * BC_DOCK_FORWARD + u.y * BC_DOCK_UP,
        base->pos.z + r.z * BC_DOCK_RIGHT + f.z * BC_DOCK_FORWARD + u.z * BC_DOCK_UP };
    *place = base->place;
    return true;
}

bool bc_dock_inside(int slot)
{
    bc_vec3_t at;
    u8 place;
    if (!g_stations || slot <= 0 || slot >= BC_MAX_PLAYERS) return false;
    const bc_peer_t *p = &g_peers.peers[slot];
    return p->has_ship && p->ship.alive && bc_dock_point(&at, &place) &&
           p->ship.place == place &&
           bc_vec3_len(bc_vec3_sub(p->ship.pos, at)) <= BC_DOCK_REACH;
}

/* Less health or less shield than a tick ago: something hit, whatever it was. */
static bool was_hurt(const dock_t *d, const bc_ship_state_t *ship)
{
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++)
        if (ship->subsystem_hp[i] < d->hp[i] - 0.001f) return true;
    for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++)
        if (ship->shield_hp[f] < d->shields[f] - 0.001f) return true;
    return false;
}

static bool damaged(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
        f32 max = 0.0f;
        if (bc_ship_part(cls, i, &max) && ship->subsystem_hp[i] < max) return true;
    }
    for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++)
        if (ship->shield_hp[f] < cls->shield_hp[f]) return true;
    return false;
}

/* The batteries are filled by a docking too, as single player's does. A ship in use never
 * has them full, so they count only until it has been served. */
static bool drained(const bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    return ship->main_battery < cls->main_battery_limit ||
           ship->backup_battery < cls->backup_battery_limit;
}

/* All of it. What was on the repair list leaves it, and its game is told as when its own
 * crew finished. */
static void repair(int slot, bc_ship_state_t *ship, const bc_ship_class_t *cls)
{
    bc_repair_event_t done[BC_MAX_SUBSYSTEMS];
    int count = 0;
    const int hull = bc_ship_hull_index(cls);
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
        f32 max = 0.0f;
        if (!bc_ship_part(cls, i, &max) || ship->subsystem_hp[i] >= max) continue;
        ship->subsystem_hp[i] = max;
        if (i == hull) ship->hull_hp = max;
        done[count++] = (bc_repair_event_t){ .subsys_index = (u8)i,
                                             .kind = BC_REPAIR_EVT_COMPLETED };
        bc_repair_remove(ship, (u8)i);
    }
    for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++) ship->shield_hp[f] = cls->shield_hp[f];
    ship->main_battery = cls->main_battery_limit;
    ship->backup_battery = cls->backup_battery_limit;
    memset(&g_holes[slot], 0, sizeof(g_holes[slot]));   /* none for who joins from now on */
    bc_send_repair_events(slot, done, count);
}

void bc_dock_tick(f32 dt)
{
    if (!g_stations || !g_registry_loaded) return;

    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        bc_peer_t *p = &g_peers.peers[i];
        dock_t *d = &g_dock[i];
        bc_ship_state_t *ship = &p->ship;
        const bc_ship_class_t *cls =
            p->state >= PEER_IN_GAME && p->has_ship && ship->alive && !g_game_ended
                ? bc_registry_get_ship(&g_registry, p->class_index) : NULL;
        if (!cls) {                             /* lost, gone or the round over */
            hold(i, false);
            d->inside = false;
            d->object = 0;
            continue;
        }
        if (d->object != ship->object_id) track(i, ship);
        else d->quiet += dt;
        bool firing = false;
        for (int b = 0; b < BC_MAX_PHASER_BANKS; b++) firing |= ship->phaser_firing[b];
        const bool hurt = ship->hits != d->hits || was_hurt(d, ship);
        d->hits = ship->hits;
        if (firing || hurt) d->quiet = 0.0f;
        /* Hit after it was served: what follows is told anew. */
        if (hurt && d->told) d->told = d->refused = false;
        if (firing) hold(i, false);

        /* Docking begins with coming to the dock: hits from others on the way do not
         * end it, its own fire does. */
        const bool inside = bc_dock_inside(i) && !p->captain;
        if (inside && !d->inside)
            hold(i, d->quiet >= BC_DOCK_QUIET_SEC && d->held_sec < BC_DOCK_HELD_SEC);
        /* The arriving tick counts too, or a ship rocking at the edge spends none. */
        if (!inside || (d->held && (d->held_sec += dt) >= BC_DOCK_HELD_SEC)) d->held = false;
        tell(i);
        d->inside = inside;
        d->away_sec = inside ? 0.0f : d->away_sec + dt;
        if (d->away_sec >= BC_DOCK_AWAY_SEC) d->held_sec = 0.0f;

        if (!bc_dock_inside(i)) {
            d->refused = d->told = false;
        } else if (fabsf(ship->speed) <= BC_DOCK_STILL && !ship->cloak_requested &&
                   (damaged(ship, cls) || (!d->told && drained(ship, cls)))) {
            if (d->quiet >= BC_DOCK_QUIET_SEC) {
                repair(i, ship, cls);
                if (!d->told) {
                    d->told = true;
                    bc_server_say(i, BC_DOCK_STATION ": your ship is repaired");
                    LOG_INFO("dock", "slot=%d repaired", i);
                }
            } else if (!d->refused) {
                d->refused = true;
                bc_server_say(i, BC_DOCK_STATION ": no repairs while you are under fire");
                LOG_INFO("dock", "slot=%d not repaired: hit or firing", i);
            }
        }
        memcpy(d->hp, ship->subsystem_hp, sizeof(d->hp));
        memcpy(d->shields, ship->shield_hp, sizeof(d->shields));
    }
}
