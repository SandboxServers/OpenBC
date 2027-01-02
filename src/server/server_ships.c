#include "server_ships.h"
#include "server_script_mission.h"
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
#include "openbc/server_scripts.h"
#include "openbc/server_send.h"
#include "openbc/server_state.h"
#include "openbc/ship_power.h"
#include "openbc/ship_state.h"
#include "openbc/world.h"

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
static bool g_base_dead_told;       /* this starbase's death, to the telemetry */
/* Copies of map ships that games built themselves, not yet told, by seat. */
static struct { u32 count; int ship; } g_twice[BC_MAX_PLAYERS];

/* The map's ships, each in the slot after the one before, from the starbase's on. */
static struct {
    bc_gunnery_t guns;
    f32 wait;               /* until it looks again */
    bool untold;            /* nobody has been told of it */
    bool burning;           /* lost, its blast still to come */
} g_map_ship[BC_MORE_SHIPS];

/* Their numbers are from the far end of the seats' own, which no game counts up to: a player
 * takes some hundred with each ship and one with each torpedo. A client gives a ship's parts
 * the numbers after the ship's, unless that is past those of the seat the message names. So
 * it names the last seat, and the numbers are of the seats up to the 14th; the last two have
 * late torpedoes there (bc_late_torpedo_ids). Whose seat is named goes on counting after the
 * ship, so for the player of the last one it is the one before (bc_send_ship_as_it_is). */
#define MAP_SHIPS_SEATS (BC_CLIENT_SEATS - 2)
#define MAP_SHIPS_STEP  0x100           /* BC_MAX_SUBSYSTEMS parts and more */
#define MAP_SHIPS_EACH  ((0x40000 - BC_SHIP_NUMBERS_END) / MAP_SHIPS_STEP)
static int g_map_ships_made;

/* Those a mission's script calls for, in the slots after the map's. */
static bc_map_ship_t g_called[BC_MORE_SHIPS];
static int g_called_count;
static bool g_base_untold;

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

/* Its create message, as it is now */
/* The starbase, or a ship of the map's or of a script's, comes into the game. */
static void tell_made(int slot, const bc_ship_state_t *s, const char *name, int species,
                      int team)
{
    TEL("mapship.made", slot, TEL_SHIP(s->instance), TEL_DATA("name", name),
        TEL_N("species", species), TEL_N("team", team), TEL_N("object", s->object_id),
        TEL_N("x", s->pos.x), TEL_N("y", s->pos.y), TEL_N("z", s->pos.z),
        TEL_N("hull", s->hull_hp));
}

/* The side a script gave it, or 0: the original then sends it as it sends a player's ship, with
 * that in the place of the player's number. A mod's menus go by it. */
static i8 g_side[BC_SHIP_SLOTS];

static void write_create(bc_peer_t *p, const char *region)
{
    const i8 side = g_side[p - g_peers.peers];
    const int len = bc_ship_build_create(&p->ship, bc_registry_get_ship(&g_registry, p->class_index),
                                         &p->ship, side != 0, p->name, region, p->spawn_payload,
                                         (int)sizeof(p->spawn_payload));
    p->spawn_len = len > 0 ? len : 0;
    if (side && p->spawn_len) p->spawn_payload[2] = (u8)side;
}

/* Anywhere, and any way up; or, for a script that has its own idea of that, in the middle. */
static void start_starbase(bool drawn_place)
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
    bc_vec3_t at = { 0.0f, 0.0f, 0.0f };
    if (drawn_place) {
        at = bc_server_starbase_place();
        u32 parts[3];
        for (int i = 0; i < 3; i++) parts[i] = drawn(2000);      /* and any way up */
        bc_random_orientation(parts, between(0.0f, 6.2831853f), &p->ship.fwd, &p->ship.up);
    } else {
        p->ship.fwd = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };
        p->ship.up = (bc_vec3_t){ 0.0f, 0.0f, 1.0f };
    }
    bc_ship_place(&p->ship, at.x, at.y, at.z);      /* turned already */

    p->class_index = idx;
    p->has_ship = true;
    p->object_id = p->ship.object_id;
    p->state = PEER_IN_GAME;
    snprintf(p->name, sizeof(p->name), "Starbase");
    bc_updates_new_ship(BC_BASE_SLOT);
    memset(&g_guns, 0, sizeof(g_guns));
    g_wait = STARBASE_WAITS_SEC;
    g_base_untold = true;
    g_side[BC_BASE_SLOT] = 0;
    write_create(p, g_system_table[g_system_index].key);
    g_base_dead_told = false;
    tell_made(BC_BASE_SLOT, &p->ship, p->name, species, STARBASE_TEAM);
    if (drawn_place) LOG_INFO("game", "Starbase at %.0f %.0f %.0f", (double)p->ship.pos.x,
             (double)p->ship.pos.y, (double)p->ship.pos.z);
}

static const bc_map_ship_t *map_ship(int slot)
{
    const int k = slot - BC_BASE_SLOT - 1;
    if (k < 0 || slot >= bc_ship_slots()) return NULL;
    if (k < g_world.ship_count) return &g_world.ships[k];
    return k - g_world.ship_count < g_called_count ? &g_called[k - g_world.ship_count] : NULL;
}

static void make_map_ship(int slot)
{
    const bc_map_ship_t *def = map_ship(slot);
    bc_peer_t *p = &g_peers.peers[slot];
    const int idx = bc_registry_find_ship_index(&g_registry, def->species);
    if (idx < 0) {
        LOG_WARN("game", "%s is not in this game: the data has no ship %d", def->name,
                 def->species);
        return;
    }
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, idx);

    const int n = g_map_ships_made++ % (MAP_SHIPS_SEATS * MAP_SHIPS_EACH);
    const i32 id = bc_make_ship_id(n / MAP_SHIPS_EACH) + BC_SHIP_NUMBERS_END +
                   n % MAP_SHIPS_EACH * MAP_SHIPS_STEP;
    bc_ship_init(&p->ship, cls, idx, id, 0, def->team);
    bc_tel_ship(slot, p->ship.instance);
    p->ship.owner_slot = BC_CLIENT_SEATS - 1;
    bc_ship_assign_subsystem_ids(&p->ship, cls);
    bc_ship_shuffle_clocks(&p->ship);
    bc_ship_set_hull_hp(&p->ship, cls, cls->hull_hp * def->hull);
    p->ship.fwd = def->fwd;
    p->ship.up = def->up;
    p->ship.place = def->place;
    bc_ship_place(&p->ship, def->pos.x, def->pos.y, def->pos.z);

    p->class_index = idx;
    p->has_ship = true;
    p->object_id = p->ship.object_id;
    p->state = PEER_IN_GAME;
    snprintf(p->name, sizeof(p->name), "%s", def->name);
    bc_updates_new_ship(slot);
    memset(&g_map_ship[slot - BC_BASE_SLOT - 1], 0, sizeof(g_map_ship[0]));
    g_map_ship[slot - BC_BASE_SLOT - 1].wait = def->fires_after;
    g_map_ship[slot - BC_BASE_SLOT - 1].untold = true;
    g_side[slot] = 0;
    /* Named after the place the players start in: bc_send_ship_as_it_is() puts its own. */
    write_create(p, g_world.name);
    tell_made(slot, &p->ship, p->name, def->species, def->team);
    if (slot - BC_BASE_SLOT - 1 >= g_world.ship_count) return;     /* a script's: put somewhere yet */
    LOG_INFO("game", "%s in %s at %.0f %.0f %.0f", p->name, g_world.places[def->place],
             (double)def->pos.x, (double)def->pos.y, (double)def->pos.z);
}

void bc_server_ships_start(void)
{
    const bool scripted = bc_script_mission_on();
    if (scripted) g_peers.peers[BC_BASE_SLOT].state = PEER_EMPTY;       /* its to call for */
    else start_starbase(true);
    g_called_count = 0;
    g_peers.more_ships = g_registry_loaded ? g_world.ship_count : 0;
    /* One that does not come with the round stays as it was: damaged, or gone. */
    for (int s = BC_BASE_SLOT + 1; s < bc_ship_slots(); s++)
        if (g_peers.peers[s].state != PEER_IN_GAME) make_map_ship(s);
    if (scripted) bc_script_mission_begin();
}

int bc_server_ships_call(u16 species, const char *name)
{
    if (!g_registry_loaded) return -1;
    if (species == bc_mode()->starbase && g_peers.peers[BC_BASE_SLOT].state != PEER_IN_GAME) {
        start_starbase(false);
        return g_peers.peers[BC_BASE_SLOT].has_ship ? BC_BASE_SLOT : -1;
    }
    int k = 0;
    const int first = BC_BASE_SLOT + 1 + g_world.ship_count;
    for (; k < g_called_count; k++) {           /* where one has burned out, or was taken away */
        const bc_peer_t *p = &g_peers.peers[first + k];
        if (p->state != PEER_IN_GAME || (!p->has_ship && p->ship.dying_time <= 0.0f &&
                                         !g_map_ship[g_world.ship_count + k].burning))
            break;
    }
    if (first + k >= BC_SHIP_SLOTS) return -1;
    if (k == g_called_count) {
        g_called_count++;
        g_peers.more_ships = g_world.ship_count + g_called_count;
    }
    bc_map_ship_t *def = &g_called[k];
    memset(def, 0, sizeof(*def));
    snprintf(def->name, sizeof(def->name), "%s", name);
    def->species = species;
    def->fwd.y = def->up.z = def->hull = 1.0f;
    def->team = BC_NO_TEAM;
    def->fires = BC_FIRES_NEVER;
    def->new_round = true;
    g_peers.peers[first + k].state = PEER_EMPTY;
    g_peers.peers[first + k].has_ship = false;
    make_map_ship(first + k);
    return g_peers.peers[first + k].has_ship ? first + k : -1;
}

static void write_again(int slot)
{
    write_create(&g_peers.peers[slot], slot == BC_BASE_SLOT ? g_system_table[g_system_index].key : g_world.name);
}

void bc_server_ships_side(int slot, int side)
{
    if (slot < BC_BASE_SLOT || slot >= bc_ship_slots() || !g_peers.peers[slot].has_ship) return;
    g_side[slot] = (i8)side;
    write_again(slot);
}

void bc_server_ships_put(int slot, bc_vec3_t at)
{
    bc_peer_t *p = &g_peers.peers[slot];
    if (slot < BC_BASE_SLOT || slot >= bc_ship_slots() || !p->has_ship) return;
    /* A place must be a real number inside the world's bounds. The rest of the engine
     * counts on a ship's stored position being finite (the movement tick only recovers
     * from a bad step by holding the last place); a place that is not a number or lies
     * beyond the limit is refused, and the ship stays where it was. */
    if (!isfinite(at.x) || !isfinite(at.y) || !isfinite(at.z) ||
        fabsf(at.x) >= BC_POS_LIMIT || fabsf(at.y) >= BC_POS_LIMIT || fabsf(at.z) >= BC_POS_LIMIT) {
        /* Said once, so a broken script that repeats it does not fill the log: the author
         * of the mission gets a hint that a place was turned away. */
        static bool warned;
        if (!warned) {
            warned = true;
            LOG_WARN("game", "a script gave %s a place that is not a real number or is beyond the "
                             "limit; it was refused and the ship kept its place (said once)", p->name);
        }
        return;
    }
    bc_ship_place(&p->ship, at.x, at.y, at.z);
    write_again(slot);
    LOG_INFO("game", "%s at %.0f %.0f %.0f", p->name, (double)at.x, (double)at.y, (double)at.z);
}

static void take_away(int slot)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    if (p->state != PEER_IN_GAME || (!p->has_ship && p->ship.dying_time <= 0.0f)) return;
    u8 msg[8];
    const int len = bc_build_destroy_obj(msg, sizeof(msg), p->ship.object_id);
    if (len > 0) bc_send_to_all(msg, len, true);
}

void bc_server_ships_drop(int slot)
{
    if (slot < BC_BASE_SLOT || slot >= bc_ship_slots()) return;
    bc_peer_t *p = &g_peers.peers[slot];
    take_away(slot);
    if (p->state == PEER_IN_GAME)
        TEL("mapship.removed", slot, TEL_SHIP(p->ship.instance), TEL_N("alive", p->has_ship));
    p->state = PEER_EMPTY;
    p->has_ship = false;
    p->ship.dying_time = 0.0f;
    if (slot > BC_BASE_SLOT) g_map_ship[slot - BC_BASE_SLOT - 1].burning = false;
    p->spawn_len = 0;
}

void bc_server_ships_leave(bool map_changed)
{
    take_away(BC_BASE_SLOT);
    for (int s = BC_BASE_SLOT + 1; s < bc_ship_slots(); s++) {
        const bc_map_ship_t *def = map_ship(s);
        if (!map_changed && def && !def->new_round) continue;
        bc_server_ships_drop(s);
    }
}

static void tell_of(int slot)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state >= PEER_IN_GAME)
        {
            bc_stel_why("server's own ship");
            bc_send_ship_as_it_is(i, slot);
            bc_stel_why(NULL);
        }
}

void bc_server_ships_tell_all(void)
{
    if (!bc_script_mission_on()) g_base_untold = true;      /* else it was told of when it was made */
    bc_server_ships_tell_new();
}

void bc_server_ships_tell_new(void)
{
    if (g_base_untold && g_peers.peers[BC_BASE_SLOT].has_ship) tell_of(BC_BASE_SLOT);
    g_base_untold = false;
    for (int s = BC_BASE_SLOT + 1; s < bc_ship_slots(); s++) {
        if (g_map_ship[s - BC_BASE_SLOT - 1].untold && g_peers.peers[s].has_ship) tell_of(s);
        g_map_ship[s - BC_BASE_SLOT - 1].untold = false;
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
    if (!g_base_dead_told) {
        g_base_dead_told = true;
        TEL("mapship.dead", BC_BASE_SLOT, TEL_SHIP(p->ship.instance),
            TEL_N("burns", p->ship.dying_time), TEL_N("ends_round", 1));
    }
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

/* The same for a station whose script says whom it is to fire at. */
static void defend_as_told(int slot, bc_gunnery_t *guns, f32 *wait, f32 dt)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    i32 enemy[BC_SHIP_SLOTS];
    if (!p->has_ship || (cls && !bc_ship_sees(&p->ship, cls))) {
        bc_gunnery_stop(guns, slot);
        if (p->has_ship) *wait = 0.0f;
        return;
    }
    *wait -= dt;
    if (*wait <= 0.0f) {
        *wait += STARBASE_LOOKS_SEC;
        const int count = bc_script_mission_enemies(p->ship.object_id, enemy, BC_SHIP_SLOTS);
        for (int i = 0; i < count; i++) bc_gunnery_add(guns, slot, enemy[i]);
    }
    bc_gunnery_tick(guns, slot, dt);
}

/* A map's ship fires as the starbase does, on whom its map says. Whoever shot at it is known
 * by the damage done, and forgotten with the ship that did it. */
static void defend_map_ship(int slot, const bc_map_ship_t *def, f32 dt)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
    bc_gunnery_t *guns = &g_map_ship[slot - BC_BASE_SLOT - 1].guns;
    f32 *wait = &g_map_ship[slot - BC_BASE_SLOT - 1].wait;
    *wait -= dt;
    if (cls && !bc_ship_sees(&p->ship, cls)) {
        bc_gunnery_stop(guns, slot);
        if (*wait < 0.0f) *wait = 0.0f;
        return;
    }
    if (*wait <= 0.0f) {
        *wait += STARBASE_LOOKS_SEC;
        for (int i = 1; i < BC_MAX_PLAYERS; i++) {
            const bc_peer_t *t = &g_peers.peers[i];
            bc_damage_ledger_entry_t *did = &g_damage_ledger[slot][i];
            if (t->state < PEER_IN_GAME || !t->has_ship || !t->ship.alive) {
                if (!def->scores) memset(did, 0, sizeof(*did));
                continue;
            }
            if (!bc_same_place(&p->ship, &t->ship)) continue;
            if (def->fires == BC_FIRES_WHEN_SHOT_AT) {
                if (did->shield_damage + did->hull_damage <= 0.0f) continue;
            } else if ((def->team != BC_NO_TEAM && g_player_teams[i] == def->team) ||
                       (def->fires_within > 0.0f &&
                        bc_vec3_len(bc_vec3_sub(t->ship.pos, p->ship.pos)) > def->fires_within))
                continue;
            bc_gunnery_add(guns, slot, t->ship.object_id);
        }
    }
    bc_gunnery_tick(guns, slot, dt);
}

static void map_ships_tick(f32 dt)
{
    for (int s = BC_BASE_SLOT + 1; s < bc_ship_slots(); s++) {
        const bc_map_ship_t *def = map_ship(s);
        const bc_peer_t *p = &g_peers.peers[s];
        if (!def || p->state != PEER_IN_GAME) continue;
        if (p->has_ship) {
            if (def->fires != BC_FIRES_NEVER && !g_game_ended) defend_map_ship(s, def, dt);
            continue;
        }
        bc_gunnery_stop(&g_map_ship[s - BC_BASE_SLOT - 1].guns, s);
        /* Where its end ends the round, the original takes every ship away in the same
         * instant, so no screen there shows its blast. */
        if (p->ship.dying_time > 0.0f) {
            if (!g_map_ship[s - BC_BASE_SLOT - 1].burning)
                TEL("mapship.dead", s, TEL_SHIP(p->ship.instance),
                    TEL_N("burns", p->ship.dying_time), TEL_N("ends_round", def->ends_round));
            g_map_ship[s - BC_BASE_SLOT - 1].burning = true;
        } else if (g_map_ship[s - BC_BASE_SLOT - 1].burning) {
            g_map_ship[s - BC_BASE_SLOT - 1].burning = false;
            if (!def->ends_round && !g_game_ended) bc_server_blast(s);
        }
        if (def->ends_round && p->ship.dying_time <= 0.0f && !g_game_ended &&
            !bc_round_waits_for_people())
            bc_end_round(BC_END_REASON_OVER, "map_ship_dead");
    }
}

/* Whether a player's game calls its copy by this name: as the map's script does, or, once
 * the server's ship of that name has come in, with " - D" and a number after it. */
static bool copy_of(const char *name, const char *said, int len)
{
    static const char MARK[] = " - D";
    const int own = (int)strlen(name), mark = (int)sizeof(MARK) - 1;
    if (len < own || memcmp(said, name, (size_t)own) != 0) return false;
    if (len == own) return true;
    if (len <= own + mark || memcmp(said + own, MARK, (size_t)mark) != 0) return false;
    for (int i = own + mark; i < len; i++)
        if (said[i] < '0' || said[i] > '9') return false;
    return true;
}

/* Counted, and told once a second: a sender can repeat it as fast as it likes. */
static void tell_built_twice(void)
{
    static u32 told_at;
    const u32 now = bc_ms_now();
    if (now - told_at < 1000u) return;
    told_at = now;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (!g_twice[i].count) continue;
        const bc_map_ship_t *def = map_ship(g_twice[i].ship);
        TEL("mapship.built_twice", i, TEL_OTHER(g_twice[i].ship), TEL_N("count", g_twice[i].count),
            TEL_DATA("name", def ? def->name : ""));
        g_twice[i].count = 0;
    }
}

bool bc_server_ships_built_twice(int from, const u8 *payload, int len)
{
    /* [02][seat][class:4][number:4][species][33 bytes][speed:f][name][region], as in
     * bc_ship_build_create(), each text with its length first */
    const int NUMBER = 6, SPECIES = 10, NAME = 46;
    if (len <= NAME || payload[0] != BC_OP_OBJ_CREATE) return false;
    const int name_len = payload[NAME], region = NAME + 1 + name_len;
    if (region >= len || region + 1 + payload[region] > len) return false;
    const int place = bc_world_place(&g_world, (const char *)payload + region + 1,
                                     payload[region]);
    for (int s = BC_BASE_SLOT + 1; s < bc_ship_slots(); s++) {
        const bc_map_ship_t *def = map_ship(s);
        if (!def || def->place != place || def->species != payload[SPECIES] ||
            !copy_of(def->name, (const char *)payload + NAME + 1, name_len)) continue;
        i32 id;
        memcpy(&id, payload + NUMBER, sizeof(id));
        u8 msg[8];
        const int n = id == g_peers.peers[s].ship.object_id
            ? 0 : bc_build_destroy_obj(msg, sizeof(msg), id);
        if (n > 0) bc_queue_reliable(from, msg, n);
        g_twice[from].count++;
        g_twice[from].ship = s;
        LOG_DEBUG("game", "slot=%d built %s itself, told to drop it", from, def->name);
        return true;
    }
    return false;
}

bool bc_server_ship_scores(int slot)
{
    const bc_map_ship_t *def = map_ship(slot);
    return slot == BC_BASE_SLOT || (def && def->scores);
}

void bc_server_ships_tick(f32 dt)
{
    tell_built_twice();
    map_ships_tick(dt);
    bc_scripts_tick();
    bc_peer_t *p = &g_peers.peers[BC_BASE_SLOT];
    if (bc_script_mission_on()) {               /* the round is the script's to end */
        bc_script_mission_tick();
        if (p->state == PEER_IN_GAME && (!g_game_ended || !p->has_ship))
            defend_as_told(BC_BASE_SLOT, &g_guns, &g_wait, dt);
        for (int s = BC_BASE_SLOT + 1; s < bc_ship_slots() && !g_game_ended; s++)
            if (bc_script_mission_station(s))
                defend_as_told(s, &g_map_ship[s - BC_BASE_SLOT - 1].guns, &g_map_ship[s - BC_BASE_SLOT - 1].wait, dt);
        return;
    }
    if (p->state != PEER_IN_GAME) return;
    if (p->has_ship) {
        if (!g_game_ended) defend(p, dt);
        return;
    }
    bc_gunnery_stop(&g_guns, BC_BASE_SLOT);
    /* Its script says so also when the round is over by then: the clock ran out before
     * the starbase died, or it died of a torpedo still in the air. */
    /* Where the round waits for people it ends nothing: the first one gets a new round. */
    if (bc_round_waits_for_people()) return;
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
    if (id == 0) return false;
    for (int s = BC_BASE_SLOT; s < bc_ship_slots(); s++) {
        const bc_peer_t *p = &g_peers.peers[s];
        if (p->state != PEER_IN_GAME) continue;
        if (p->ship.object_id == id) return true;
        for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++)
            if (p->ship.subsys_obj_id[i] == id) return true;
    }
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
    case BC_OP_HULL_HOLE: case BC_OP_DESTROY_OBJ:        /* what it happens to */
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
    for (int s = BC_BASE_SLOT; s < bc_ship_slots(); s++)
        if (g_peers.peers[s].has_ship && g_peers.peers[s].ship.object_id == object_id) return s;
    return -1;
}
