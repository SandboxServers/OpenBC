#include "openbc/server_dock.h"

#include <math.h>
#include <string.h>

#include "openbc/combat.h"
#include "openbc/log.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_state.h"
#include "server_admin.h"

typedef struct {
    i32  object;            /* the ship all this is about; another: begin anew */
    f32  still;             /* seconds stopped at the station */
    f32  quiet;             /* seconds neither hit nor firing */
    bool repairing;
    f32  hp[BC_MAX_SUBSYSTEMS];             /* as last seen: less is a hit */
    f32  shields[BC_MAX_SHIELD_FACINGS];
} dock_t;

static dock_t g_dock[BC_MAX_PLAYERS];

void bc_dock_reset(void) { memset(g_dock, 0, sizeof(g_dock)); }

void bc_dock_shot(int slot)
{
    if (slot > 0 && slot < BC_MAX_PLAYERS) g_dock[slot].quiet = 0.0f;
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

/* Whether this ship stands where it can be repaired. A rule about who else is near
 * (an enemy at the same station) would go here; there is none. */
static bool may_be_repaired(const bc_ship_state_t *ship, const bc_ship_state_t *base)
{
    return base && bc_same_place(ship, base) &&
           bc_vec3_len(bc_vec3_sub(ship->pos, base->pos)) <= BC_DOCK_REACH &&
           fabsf(ship->speed) <= BC_DOCK_STILL &&
           !ship->cloak_requested && ship->cloak_state == BC_CLOAK_DECLOAKED;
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
    return ship->main_battery < cls->main_battery_limit ||
           ship->backup_battery < cls->backup_battery_limit;
}

static f32 more(f32 now, f32 max, f32 share)
{
    const f32 to = now + max * share;
    return to < max ? to : max;
}

/* One tick's worth. A system that gets full leaves the repair list, and its game is
 * told as when its own crew finished it. */
static void repair(int slot, bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 share)
{
    bc_repair_event_t done[BC_MAX_SUBSYSTEMS];
    int count = 0;
    const int hull = bc_ship_hull_index(cls);
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
        f32 max = 0.0f;
        if (!bc_ship_part(cls, i, &max) || ship->subsystem_hp[i] >= max) continue;
        ship->subsystem_hp[i] = more(ship->subsystem_hp[i], max, share);
        if (i == hull) ship->hull_hp = ship->subsystem_hp[i];
        if (ship->subsystem_hp[i] < max) continue;
        done[count++] = (bc_repair_event_t){ .subsys_index = (u8)i,
                                             .kind = BC_REPAIR_EVT_COMPLETED };
        bc_repair_remove(ship, (u8)i);
    }
    for (int f = 0; f < BC_MAX_SHIELD_FACINGS; f++)
        ship->shield_hp[f] = more(ship->shield_hp[f], cls->shield_hp[f], share);
    ship->main_battery = more(ship->main_battery, cls->main_battery_limit, share);
    ship->backup_battery = more(ship->backup_battery, cls->backup_battery_limit, share);
    bc_send_repair_events(slot, done, count);
}

static void stop(int slot, const char *why)
{
    g_dock[slot].repairing = false;
    bc_server_say(slot, BC_DOCK_STATION ": repairs stopped");
    LOG_INFO("dock", "slot=%d repairs stopped: %s", slot, why);
}

void bc_dock_tick(f32 dt)
{
    if (!g_dock_repair || !g_registry_loaded) return;
    const bc_ship_state_t *base = station();

    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        bc_peer_t *p = &g_peers.peers[i];
        dock_t *d = &g_dock[i];
        bc_ship_state_t *ship = &p->ship;
        const bc_ship_class_t *cls =
            p->state >= PEER_IN_GAME && p->has_ship && ship->alive && !g_game_ended
                ? bc_registry_get_ship(&g_registry, p->class_index) : NULL;
        if (!cls) {                             /* lost, gone or the round over: no word */
            d->object = 0;
            continue;
        }
        if (d->object != ship->object_id) {
            *d = (dock_t){ .object = ship->object_id, .quiet = BC_DOCK_QUIET_SEC };
        } else {
            d->quiet += dt;
            bool firing = false;
            for (int b = 0; b < BC_MAX_PHASER_BANKS; b++) firing |= ship->phaser_firing[b];
            if (firing || was_hurt(d, ship)) d->quiet = 0.0f;
        }

        const bool there = may_be_repaired(ship, base);
        d->still = there ? d->still + dt : 0.0f;
        const bool may = there && d->still >= BC_DOCK_WAIT_SEC && d->quiet >= BC_DOCK_QUIET_SEC;
        if (d->repairing && !may)
            stop(i, !base ? "no station" : d->quiet < BC_DOCK_QUIET_SEC ? "hit or firing"
                                                                        : "moved away");
        if (may && !d->repairing && damaged(ship, cls)) {
            d->repairing = true;
            bc_server_say(i, BC_DOCK_STATION ": repairs started, hold your position");
            LOG_INFO("dock", "slot=%d repairs started", i);
        }
        if (d->repairing) {
            repair(i, ship, cls, dt / BC_DOCK_FULL_SEC);
            if (!damaged(ship, cls)) {
                d->repairing = false;
                bc_server_say(i, BC_DOCK_STATION ": repairs complete");
                LOG_INFO("dock", "slot=%d repairs complete", i);
            }
        }
        memcpy(d->hp, ship->subsystem_hp, sizeof(d->hp));
        memcpy(d->shields, ship->shield_hp, sizeof(d->shields));
    }
}
