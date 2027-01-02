#include "openbc/server_state.h"
#include "server_rebind.h"
#include "server_admin.h"
#include "server_captains.h"
#include "server_rotation.h"
#include "openbc/server_send.h"
#include "openbc/access.h"
#include "openbc/server_handshake.h"
#include "openbc/client_fix.h"
#include "openbc/server_door.h"
#include "openbc/server_dispatch.h"
#include "openbc/server_dock.h"
#include "openbc/server_mode.h"
#include "openbc/server_scripts.h"
#include "openbc/script_order.h"
#include "server_script_mission.h"
#include "server_ships.h"
#include "openbc/transport.h"
#include "openbc/cipher.h"
#include "openbc/opcodes.h"
#include "openbc/handshake.h"
#include "openbc/gamespy.h"
#include "openbc/game_events.h"
#include "openbc/buffer.h"
#include "openbc/game_builders.h"
#include "openbc/player_ids.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/ship_power.h"
#include "openbc/combat.h"
#include "openbc/tractor.h"
#include "openbc/movement.h"
#include "openbc/torpedo_tracker.h"
#include "openbc/reliable.h"
#include "openbc/master.h"
#include "openbc/log.h"
#include "openbc/track.h"
#include "server_track.h"
#include "server_updates.h"
#include "server_tel.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

/* The shortest time between two sendings of the game's state to one player */
#define STATE_AGAIN_MS 5000u

#ifdef _WIN32
#  include <windows.h>
#endif

/* --- GameSpy query handler --- */

typedef struct {
    bc_socket_t     *sock;
    const bc_addr_t *to;
    bool             failed;     /* a datagram did not go out */
} gs_to_t;

static void send_answer(void *ctx, const u8 *data, int len)
{
    gs_to_t *to = ctx;
    if (bc_socket_send(to->sock, to->to, data, len) != len) to->failed = true;
}

/* What the server says of itself as things stand. People only are counted and named:
 * the original's list reads one name more than the count, and showed a captain. */
void bc_refresh_query_info(void)
{
    g_info.numplayers = g_peers.count > 0 ? g_peers.count - 1 : 0; /* exclude dedi slot */
    /* Who waits for the next round is neither counted nor named, as on the original. */
    /* People only: the captains take no seat anybody could have had. */
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state == PEER_WAITING ||
            (g_peers.peers[i].state != PEER_EMPTY && g_peers.peers[i].captain))
            g_info.numplayers--;
    snprintf(g_info.gamemode, sizeof(g_info.gamemode), "%s",
             g_accept_new_players ? "openplaying" : "debriefing");

    /* The map of now, for list sites */
    snprintf(g_info.maptitle, sizeof(g_info.maptitle), "%s",
             g_all_maps ? "All maps" :
             g_system_index >= 1 && g_system_index < SYSTEM_TABLE_SIZE &&
             g_system_table[g_system_index].name ? g_system_table[g_system_index].name : "");

    /* The players by number, which is the order they came in. The server's own
     * entry is listed only until the first of them has got in, as by the original. */
    g_info.player_count = 0;
    if (g_dedi_listed) {
        snprintf(g_info.player_names[g_info.player_count++],
                 sizeof(g_info.player_names[0]), "Dedicated Server");
    }
    for (i32 above = 0;;) {
        int next = -1;
        i32 id = 0;
        for (int i = 1; i < BC_MAX_PLAYERS; i++) {
            i32 its = bc_player_id_of(&g_player_ids, i);
            if (g_peers.peers[i].state == PEER_EMPTY ||
                g_peers.peers[i].state == PEER_WAITING || g_peers.peers[i].captain ||
                its <= above) continue;
            if (next < 0 || its < id) { next = i; id = its; }
        }
        if (next < 0 || g_info.player_count >= BC_MAX_PLAYERS) break;
        above = id;
        snprintf(g_info.player_names[g_info.player_count++],
                 sizeof(g_info.player_names[0]), "%s", g_peers.peers[next].name);
    }
}

void bc_handle_gamespy(bc_socket_t *sock, const bc_addr_t *from,
                       const u8 *data, int len)
{
    char addr_str[32];
    bc_addr_to_string(from, addr_str, sizeof(addr_str));
    LOG_DEBUG("gamespy", "Query from %s: %.*s", addr_str, len, (const char *)data);

    bc_refresh_query_info();

    gs_to_t to = { sock, from, false };
    g_stats.gamespy_queries++;
    /* The large server-list reply is rate limited so the server cannot be used to
     * reflect or amplify traffic at a spoofed address. The secure master handshake
     * (a tiny, trusted reply) is never throttled. */
    static bc_gamespy_rate_t g_gs_rate;
    /* Only a bare secure challenge (tiny, the trusted master handshake) skips the limit.
     * A query that also asks for the big status/players report must pass the budget, or
     * `\status\\secure\` would slip the whole report past it. */
    if ((bc_gamespy_is_secure(data, len) && !bc_gamespy_asks_report(data, len)) ||
        bc_gamespy_rate_allow(&g_gs_rate, from->ip, bc_ms_now()))
        bc_gamespy_answer(&g_info, data, len, send_answer, &to);

    if (bc_gamespy_is_secure(data, len)) {
        bool answered = !to.failed && bc_gamespy_validates(data, len);
        const char *master = bc_master_mark_verified(&g_masters, from, answered);
        if (master)
            LOG_INFO("master", "Registered with %s", master);
        else if (!answered)
            LOG_DEBUG("gamespy", "No validate for %s", addr_str);
        else
            LOG_DEBUG("gamespy", "Sent validate to %s", addr_str);
        return;
    }
    /* Check if this is a master server status-checking us */
    const char *listed = bc_master_record_status_check(&g_masters, from);
    if (listed)
        LOG_INFO("master", "Listed on %s (status check)", listed);
    else if (bc_master_is_from_master(&g_masters, from))
        LOG_DEBUG("master", "Status check from known master %s", addr_str);
}

/* --- Static combat/utility helpers --- */

/* The player limit MissionInit tells: the server's own, as the original's host sends the
 * one it has set. The captains count: a client only shows it, beside a list that has them
 * on it. */
static int bc_mission_init_total_slots(void)
{
    return g_info.maxplayers + bc_captains_seats();
}

/* Return a player's name for log output. Falls back to "slot N" if unnamed. */
static const char *peer_name(int slot)
{
    static char fallback[24];
    if (slot >= BC_SHIP_SLOTS) return "a wreck left behind";
    if (slot < 0 || slot >= bc_ship_slots()) return "???";
    if (g_peers.peers[slot].name[0] != '\0')
        return g_peers.peers[slot].name;
    snprintf(fallback, sizeof(fallback), "slot %d", slot);
    return fallback;
}

/* Resolve an object ID to its owning player's name.
 * bc_object_id_to_slot() returns game_slot (0-based), but peers[]
 * uses peer_slot (1-based for humans).  game_slot 0 = peer_slot 1. */
static const char *object_owner_name(i32 object_id)
{
    /* Its id would read as the first player's. */
    const int own = bc_server_ship_slot(object_id);
    if (own >= 0) return peer_name(own);
    int game_slot = bc_object_id_to_slot(object_id);
    if (game_slot < 0) return "???";
    int peer_slot = game_slot + 1;
    if (peer_slot >= BC_MAX_PLAYERS) return "???";
    return peer_name(peer_slot);
}

/* The seat, the base's among them, whose ship in play has this very number, or -1. The
 * original looks every number up as it is: a lost ship's names nothing, never the seat's
 * next one. */
int find_peer_by_object(i32 object_id)
{
    for (int i = 1; i < bc_ship_slots(); i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (p->has_ship && p->ship.object_id == object_id) return i;
    }
    return -1;
}

/* A lost ship while it burns down. */
static bool is_wreck(const bc_peer_t *p)
{
    return !p->has_ship && p->ship.dying_time > 0.0f;
}

/* What a shot can meet: a seat's ship or, numbered past the seats, a wreck somebody left
 * behind. It stays in the way of shots, as on the original, and is hurt; nobody gets
 * anything for that. NULL if there is no such ship. */
static bc_ship_state_t *shot_ship(int slot, int *class_index)
{
    if (slot >= BC_SHIP_SLOTS) return bc_updates_left_wreck(slot - BC_SHIP_SLOTS, class_index);
    if (slot < 0) return NULL;
    *class_index = g_peers.peers[slot].class_index;
    return &g_peers.peers[slot].ship;
}

static int find_shot_ship(i32 object_id)
{
    const int seat = find_hit_ship(object_id);
    if (seat >= 0) return seat;
    for (int w = 0; w < BC_MAX_PLAYERS; w++) {
        int class_index;
        const bc_ship_state_t *s = bc_updates_left_wreck(w, &class_index);
        if (s && s->object_id == object_id) return BC_SHIP_SLOTS + w;
    }
    return -1;
}

/* The number must be the very ship's: a seat's next ship has another from the same
 * range, and what was meant for the old one is not the new one's. */
int find_hit_ship(i32 object_id)
{
    for (int i = 1; i < bc_ship_slots(); i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (p->ship.object_id == object_id && (p->has_ship || is_wreck(p))) return i;
    }
    return -1;
}

f32 bc_powered_efficiency(const bc_ship_state_t *ship,
                          const bc_ship_class_t *cls,
                          const char *child_type)
{
    /* Return the lowest efficiency among the powered systems that feed a
     * subsystem type: either the system IS that type, or one of its children
     * is (children record parent_idx == the system's hp_index). */
    const bc_ss_list_t *sl = &cls->ser_list;
    f32 min_eff = 1.0f;
    bool found = false;
    for (int i = 0; i < sl->count; i++) {
        const bc_ss_entry_t *e = &sl->entries[i];
        if (e->format != BC_SS_FORMAT_POWERED) continue;

        bool powers_type = false;

        /* (a) The powered entry itself is the typed subsystem. */
        if (e->hp_index >= 0 && e->hp_index < cls->subsystem_count &&
            strcmp(cls->subsystems[e->hp_index].type, child_type) == 0) {
            powers_type = true;
        }

        /* (b) A child of this powered system matches the type. */
        if (!powers_type) {
            for (int j = 0; j < cls->subsystem_count; j++) {
                if (cls->subsystems[j].parent_idx == e->hp_index &&
                    strcmp(cls->subsystems[j].type, child_type) == 0) {
                    powers_type = true;
                    break;
                }
            }
        }

        if (powers_type) {
            if (!found || ship->efficiency[i] < min_eff)
                min_eff = ship->efficiency[i];
            found = true;
        }
    }
    return min_eff;
}

/* Tell everyone a system went on a ship's repair list. Health updates
 * alone colour the damage display but leave the engineering menu (F5) empty. */
static void send_repair_added(const bc_ship_state_t *ship, int hp_index)
{
    u8 evt[17];
    int len = bc_build_python_subsystem_event(
        evt, sizeof(evt),
        BC_EVENT_ADD_TO_REPAIR,
        ship->subsys_obj_id[hp_index],
        ship->repair_subsys_obj_id);
    if (len > 0) bc_send_to_all(evt, len, true);
}

void bc_queue_repairs(int slot)
{
    bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, g_peers.peers[slot].class_index);
    if (!cls) return;

    int first_new = ship->repair_count;
    bc_repair_auto_queue(ship, cls);
    for (int i = first_new; i < ship->repair_count; i++)
        send_repair_added(ship, ship->repair_queue[i]);
}

/* A system was damaged: unless it is on the repair list already, it is announced and put
 * there. A destroyed one is announced all the same, but there is nothing to repair. */
static void announce_damage(bc_ship_state_t *ship, int i)
{
    if (bc_repair_listed(ship, (u8)i)) return;
    if (ship->subsystem_hp[i] > 0.0f) bc_repair_add(ship, (u8)i);
    send_repair_added(ship, i);
}

void bc_announce_damage(int slot, int hp_index)
{
    bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    if (ship->alive) announce_damage(ship, hp_index);
}

/* Announce every system that lost health since hp_before, the hull too. The hull comes last.
 * Of a ship that was lost only the destroyed ones are: the original announced none of the
 * systems that were merely damaged.
 *
 * The case that rule was made on is not written down (commit c483f140, from recordings).
 * It is not the whole truth: after a torpedo volley kills a ship the original also
 * announces systems the same hit only damaged (warp core, sensors, warp engines), as
 * its damage reaches them before the hull. Seen only in the repair queue of the ship
 * while it explodes, and left so (1 January 2027). Before touching this, compare both
 * kinds of death: by a volley, and by a collision with a ship it appears on. */
static void generate_damage_events(int target_slot, const f32 *hp_before,
                                   const bc_ship_class_t *cls)
{
    bc_ship_state_t *ship = &g_peers.peers[target_slot].ship;

    u8 order[BC_MAX_SUBSYSTEMS];
    int count = bc_ship_hit_order(cls, order);
    for (int n = 0; n < count; n++) {
        int i = order[n];
        f32 max = 0.0f;
        if (!bc_ship_part(cls, i, &max) || max <= 0.0f) continue;
        if (ship->subsystem_hp[i] >= hp_before[i]) continue;
        if (!ship->alive && ship->subsystem_hp[i] > 0.0f) continue;
        announce_damage(ship, i);
    }
}

void bc_send_repair_events(int slot, const bc_repair_event_t *events, int count)
{
    const bc_ship_state_t *ship = &g_peers.peers[slot].ship;

    for (int i = 0; i < count; i++) {
        if (events[i].subsys_index >= BC_MAX_SUBSYSTEMS) continue;
        TEL("repair.event", slot, TEL_N("system", events[i].subsys_index),
            TEL_N("completed", events[i].kind == BC_REPAIR_EVT_COMPLETED),
            TEL_N("health", ship->subsystem_hp[events[i].subsys_index]));
        u8 evt[21];
        int len = bc_build_python_obj_ptr_event(
            evt, sizeof(evt),
            events[i].kind == BC_REPAIR_EVT_COMPLETED ? BC_EVENT_REPAIR_COMPLETED
                                                      : BC_EVENT_REPAIR_CANNOT,
            ship->repair_subsys_obj_id, ship->object_id,
            ship->subsys_obj_id[events[i].subsys_index]);
        if (len > 0) bc_send_to_all(evt, len, true);
    }
}

static f32 total_shields(const bc_ship_state_t *ship)
{
    f32 sum = 0.0f;
    for (int i = 0; i < BC_MAX_SHIELD_FACINGS; i++) sum += ship->shield_hp[i];
    return sum;
}

static bool same_team_slots(int a_slot, int b_slot)
{
    if (a_slot <= 0 || b_slot <= 0) return false;
    if (a_slot >= BC_MAX_PLAYERS || b_slot >= BC_MAX_PLAYERS) return false;
    u8 a = g_player_teams[a_slot];
    u8 b = g_player_teams[b_slot];
    if (a == BC_TEAM_NONE || b == BC_TEAM_NONE) return false;
    return a == b;
}

/* Whether a team is the one of the ship in a seat. Nobody shares no team, and the
 * starbase's seat, past the players', is on none: whoever hurts it scores. */
static bool on_ships_team(u8 team, int slot)
{
    return slot > 0 && slot < BC_MAX_PLAYERS && team != BC_TEAM_NONE &&
           g_player_teams[slot] == team;
}

static f32 class_damage_modifier(const bc_ship_class_t *attacker_cls,
                                 const bc_ship_class_t *target_cls)
{
    (void)attacker_cls;
    (void)target_cls;
    /* Stock flyable ships are all class 1 (modifier 1.0). */
    return 1.0f;
}

static void sync_peer_score_slot(int slot)
{
    if (slot < 0 || slot >= BC_MAX_PLAYERS) return;
    if (g_peers.peers[slot].state == PEER_EMPTY) return;
    g_peers.peers[slot].score = g_player_scores[slot];
    g_peers.peers[slot].kills = g_player_kills[slot];
    g_peers.peers[slot].deaths = g_player_deaths[slot];
}

static bool owes_end(int slot);       /* who plays on, not yet told that the round ended */

static void clear_target_damage_ledger(int target_slot)
{
    if (target_slot < 0 || target_slot >= bc_ship_slots()) return;
    memset(g_damage_ledger[target_slot], 0, sizeof(g_damage_ledger[target_slot]));
    memset(g_gone_damage[target_slot], 0, sizeof(g_gone_damage[target_slot]));
}

static void record_damage_ledger(int attacker_slot, int target_slot,
                                 const bc_ship_class_t *attacker_cls,
                                 const bc_ship_class_t *target_cls,
                                 f32 shield_damage, f32 hull_damage)
{
    if (attacker_slot <= 0 || attacker_slot >= bc_ship_slots()) return;
    if (target_slot <= 0 || target_slot >= bc_ship_slots()) return;
    if (shield_damage <= 0.0f && hull_damage <= 0.0f) return;
    if (attacker_slot < BC_MAX_PLAYERS && owes_end(attacker_slot)) return;
    bc_script_mission_hurt(bc_player_id_of(&g_player_ids, attacker_slot), attacker_slot, target_slot,
                           shield_damage, hull_damage);
    if (attacker_slot >= BC_MAX_PLAYERS) return;    /* the server's own ships have no score */

    f32 mod = class_damage_modifier(attacker_cls, target_cls);
    shield_damage *= mod;
    hull_damage *= mod;

    if (g_team_mode && same_team_slots(attacker_slot, target_slot)) {
        /* Issue #203: track cumulative friendly-fire (pre-negation magnitude)
         * and emit warnings / end-game per the configured FF mode. */
        bc_ff_record(shield_damage + hull_damage);
        shield_damage = -shield_damage;
        hull_damage = -hull_damage;
    }

    g_damage_ledger[target_slot][attacker_slot].shield_damage += shield_damage;
    g_damage_ledger[target_slot][attacker_slot].hull_damage += hull_damage;
    if (target_slot < BC_MAX_PLAYERS && attacker_slot != target_slot)
        g_last_hit_time[target_slot] = g_game_time;
}

/* What a torpedo does whose player has left, kept under their number as what they did
 * before is (bc_door's leaving). */
static void record_gone_damage(i32 number, int target_slot, f32 shields, f32 hull)
{
    if (target_slot <= 0 || target_slot >= bc_ship_slots()) return;
    bc_script_mission_hurt(number, 0, target_slot, shields, hull);
    if (g_team_mode && on_ships_team(g_gone_scores[number].team_id, target_slot)) {
        bc_ff_record(shields + hull);
        shields = -shields;
        hull = -hull;
    }
    g_gone_damage[target_slot][number] += shields + hull;
    if (target_slot < BC_MAX_PLAYERS) g_last_hit_time[target_slot] = g_game_time;
}

static bool end_held_back(int slot, i32 reason);

static i32 g_end_reason;               /* of the round that is over */

static void send_end_game_to(int slot, i32 reason)
{
    u8 eg[8];
    int eglen = bc_build_end_game(eg, sizeof(eg), reason);
    if (eglen > 0) bc_queue_reliable(slot, eg, eglen);
}

/* The end of a round, to everybody in the game; to who is in warp once that is over. */
static void send_end_game(i32 reason)
{
    g_end_reason = reason;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state >= PEER_IN_GAME && !end_held_back(i, reason))
            send_end_game_to(i, reason);
}

static void end_game_locked(i32 reason, const char *why)
{
    if (g_game_ended) return;
    send_end_game(reason);
    g_game_ended = true;
    g_accept_new_players = false;
    TEL("round.end", -1, TEL_N("reason", reason), TEL_S("why", why ? why : "?"),
        TEL_N("game_time", g_game_time));
    LOG_INFO("game", "EndGame: reason=%d (%s)", (int)reason, why ? why : "?");
}

/* The end, as the original's scripts say it: every time they find reason to, after the
 * end too (a limit a later kill still finds reached, measured in three runs; the
 * starbase's loss after the clock ran out, read from Mission5's script). The round stays
 * over, and the clock to the next round goes on. */
static void end_or_say_again(i32 reason, const char *why)
{
    if (!g_game_ended) {
        end_game_locked(reason, why);
        return;
    }
    send_end_game(reason);
    LOG_INFO("game", "EndGame again: reason=%d (%s)", (int)reason, why);
}

/* In the game, the server's captains not counted: an hour of them alone would otherwise
 * hand the next person a game time of days. */
int bc_people_present(void)
{
    int n = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state > PEER_WAITING && !g_peers.peers[i].captain) n++;
    return n;
}

bool bc_captains_alone(void)
{
    if (bc_captains_seats() <= 0) return false;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state != PEER_EMPTY && !g_peers.peers[i].captain) return false;
    return true;
}

bool bc_rounds_run_alone(void)
{
    return bc_captains_seats() > 0 && (bc_rotation_listed() || g_all_maps) &&
           g_restart_after > 0;
}

bool bc_round_waits_for_people(void)
{
    return bc_captains_alone() && !bc_rounds_run_alone();
}

/* People who have left during this round, by address: it is still theirs when they are
 * back, as their score is. */
#define LEFT_KEPT 32
static u32 g_left_people[LEFT_KEPT];
static int g_left_count;

void bc_note_person_left(u32 ip)
{
    g_left_people[g_left_count++ % LEFT_KEPT] = ip;
}

static bool left_this_round(u32 ip)
{
    for (int i = 0; i < g_left_count && i < LEFT_KEPT; i++)
        if (g_left_people[i] == ip) return true;
    return false;
}

#define SEATS_NUMBERED 16
static i32 g_seat_next[SEATS_NUMBERED];                    /* offset in the seat's range */

void bc_note_ship_number(int seat, i32 object_id, bool captain)
{
    if (seat < 0 || seat >= SEATS_NUMBERED) return;
    const i32 at = object_id - bc_make_ship_id(seat);
    if (at < 0 || at >= BC_SHIP_NUMBERS_END) return;
    i32 next = at + (captain ? BC_SHIP_NUMBER_STEP : BC_PERSON_NUMBER_ROOM);
    /* The furthest there has been: a game that comes back counts from the start again,
     * and that says nothing of what its seat had before. At the range's end, round. */
    if (next >= BC_SHIP_NUMBERS_END) g_seat_next[seat] = BC_SHIP_NUMBER_STEP;
    else if (next > g_seat_next[seat]) g_seat_next[seat] = next;
}

i32 bc_next_ship_number(int seat)
{
    return bc_make_ship_id(seat) +
           (seat >= 0 && seat < SEATS_NUMBERED ? g_seat_next[seat] : 0);
}

/* Where rounds do not run on without people, the round's time stands still while the
 * captains are alone in it. */
void bc_hold_round_clock(f32 before, f32 now, f32 dropped)
{
    if (bc_round_waits_for_people() && !g_game_ended && g_round_end_time >= 0.0f)
        g_round_end_time += now - before + dropped;     /* the time that went by */
}

f32 bc_tick_game_clock(bc_match_clock_t *clock, u32 elapsed_ms)
{
    const f32 dropped = bc_match_clock_restart_if_idle(clock, bc_people_present());
    bc_game_clock_restarted(dropped);
    const f32 before = g_game_time;
    g_game_time = bc_match_clock_advance(clock, elapsed_ms);
    bc_hold_round_clock(before, g_game_time, dropped);
    return dropped;
}

/* Only once the clock reads anew: leaving, a captain's ship becomes a wreck with a
 * time to burn out by. */
void bc_restart_captains(void)
{
    const int seats = bc_captains_seats();
    if (seats <= 0) return;
    bc_captains_change(seats);
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state != PEER_EMPTY && g_peers.peers[i].captain)
            bc_handle_peer_disconnect(i, false);
}

void bc_check_time_limit(void)
{
    if (bc_round_waits_for_people()) return;
    if (g_game_ended || g_round_end_time < 0.0f || g_game_time < g_round_end_time) return;
    if (bc_server_ships_dying()) return;
    end_game_locked(BC_END_REASON_TIME_UP, "time_limit");
    LOG_INFO("game", "Time limit reached (%.0f sec)", g_game_time);
}

void bc_end_round(i32 reason, const char *why)
{
    end_or_say_again(reason, why);
}

/* --- Friendly-fire tracking (Issue #203) --- */

void bc_ff_reset_round(void)
{
    g_ff.current = 0.0f;
    g_ff.warned = false;
}

void bc_ff_configure(bc_ff_mode_t mode, f32 tolerance, f32 warning_points)
{
    g_ff.mode = mode;
    g_ff.tolerance = tolerance;
    g_ff.warning_points = warning_points;
    /* Stock default: warnings only, never end game. STRICT mode opts in to
     * ending the game once tolerance is exceeded. */
    g_ff.game_over_on_threshold = (mode == BC_FF_MODE_STRICT);
    bc_ff_reset_round();
}

bool bc_ff_record(f32 damage_amount)
{
    if (g_game_ended) return false;

    /* Pure accumulation/decision in combat.c; emits are performed here. */
    bc_ff_outcome_t out = bc_ff_step(&g_ff, damage_amount);

    if (out.warned) {
        u8 chat[160];
        int clen = bc_build_chat(
            chat, sizeof(chat), bc_player_id_of(&g_player_ids, 0), false,
            "WARNING: friendly-fire threshold reached. Cease fire on teammates.");
        if (clen > 0) bc_send_to_all(chat, clen, true);
        LOG_INFO("ff", "friendly-fire warning at %.1f (threshold %.1f)",
                 (double)g_ff.current, (double)g_ff.warning_points);
    }

    if (out.game_over) {
        end_game_locked(BC_END_REASON_OVER, "friendly-fire tolerance exceeded");
    }

    return out.warned;
}

/* In the order the original's script walks its teams, which is not 0, 1. */
static void broadcast_team_scores(void)
{
    if (!g_team_mode) return;
    i32 teams[2] = { 0, 1 };
    bc_script_score_order(teams, 2);
    for (int i = 0; i < 2; i++) {
        const int t = teams[i];
        u8 pkt[16];
        int len = bc_build_team_score(pkt, sizeof(pkt), (u8)t,
                                       g_team_kills[t], g_team_scores[t]);
        if (len > 0) bc_send_to_all(pkt, len, true);
    }
}

bool bc_mission_limit_rules(void)
{
    if (!bc_mode()->starbase || !g_use_score_limit) return false;
    g_use_score_limit = false;
    return true;
}

static void check_limit_after_kill(void)
{
    if (g_frag_limit <= 0 || bc_server_ships_dying() || bc_round_waits_for_people())
        return;

    /* Each mission's script has its own rule. Mission5's ends on the defenders' kills
     * only: it has no score limit, and nothing of the attackers counts. */
    if (bc_mode()->starbase) {
        if (g_team_kills[1] >= g_frag_limit)
            end_or_say_again(BC_END_REASON_FRAG_LIMIT, "frag_limit");
        return;
    }

    i32 threshold = g_use_score_limit
                  ? (i32)(g_frag_limit * 10000)
                  : (i32)g_frag_limit;
    bool reached = false;

    if (g_team_mode) {
        for (int t = 0; t < 2; t++) {
            i32 value = g_use_score_limit ? g_team_scores[t] : g_team_kills[t];
            if (value >= threshold) {
                reached = true;
                break;
            }
        }
    } else {
        for (int i = 1; i < BC_MAX_PLAYERS; i++) {
            i32 value = g_use_score_limit ? g_player_scores[i] : g_player_kills[i];
            if (value >= threshold) {
                reached = true;
                break;
            }
        }
        /* The original never takes a player off its list, so one who has left can
         * still be the one who reaches the limit. */
        for (i32 id = BC_FIRST_PLAYER_ID; id <= BC_LAST_PLAYER_ID; id++) {
            const bc_gone_score_t *gone = &g_gone_scores[id];
            if (gone->listed &&
                (g_use_score_limit ? gone->score : gone->kills) >= threshold)
                reached = true;
        }
    }

    if (reached) {
        /* The other missions say "score limit reached" for a limit of kills too. */
        end_or_say_again(BC_END_REASON_SCORE_LIMIT,
                     g_use_score_limit ? "score_limit" : "frag_limit");
    }
}

void bc_check_score_limit(void) { check_limit_after_kill(); }

static i32 g_base_deaths;      /* how often the starbase has died this round */

/* Entries the kill message takes. The original writes it into 256 bytes, which is what
 * 29 fill; further players are told of one by one. */
#define SCORE_CHANGE_ENTRIES 29

/* The slot of a player of this name, or -1. */
static int seat_of_name(const char *name)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state != PEER_EMPTY && name[0] != '\0' &&
            strcmp(g_peers.peers[i].name, name) == 0)
            return i;
    return -1;
}

/* Points for what was done by players who have left since. The original gives them to
 * the player number that did it. Ours keeps a score by name (JOIN-22), so whoever is
 * back gets them on the number they have now, marked in late[], and whoever is not has
 * them kept for when they are. Adds to extra[] those who are told under an old number. */
static void credit_the_gone(int victim_slot, bool late[BC_MAX_PLAYERS],
                            bc_score_entry_t *extra, int *extra_count)
{
    for (i32 id = BC_FIRST_PLAYER_ID; id <= BC_LAST_PLAYER_ID; id++) {
        i32 delta = (i32)(g_gone_damage[victim_slot][id] / 10.0f);
        if (delta == 0) continue;

        bc_gone_score_t *gone = &g_gone_scores[id];
        const int back = seat_of_name(gone->name);
        u8 team = gone->team_id;
        if (back > 0) {
            g_player_scores[back] += delta;
            late[back] = true;
            if (g_player_teams[back] < 2) team = g_player_teams[back];
            sync_peer_score_slot(back);
        } else {
            gone->score += delta;
            for (int i = 0; i < BC_MAX_PLAYERS; i++) {
                bc_reconnect_score_t *saved = &g_reconnect_scores[i];
                if (saved->valid && strcmp(saved->name, gone->name) == 0)
                    saved->score += delta;
            }
            extra[*extra_count].player_id = id;
            extra[(*extra_count)++].score = gone->score;
        }
        if (g_team_mode && team < 2) g_team_scores[team] += delta;
    }
}

/* The score of one player that the kill message had no room for. */
static void tell_score(i32 player_id)
{
    const int slot = bc_player_slot_of(&g_player_ids, player_id);
    const bc_gone_score_t *gone = &g_gone_scores[player_id];
    const i32 kills = slot >= 0 ? g_player_kills[slot] : gone->kills;
    const i32 deaths = slot >= 0 ? g_player_deaths[slot] : gone->deaths;
    const i32 score = slot >= 0 ? g_player_scores[slot] : gone->score;
    u8 msg[32];
    int len = g_team_mode
        ? bc_build_score_init(msg, sizeof(msg), player_id, kills, deaths, score,
                              slot >= 0 ? g_player_teams[slot] : gone->team_id)
        : bc_build_score(msg, sizeof(msg), player_id, kills, deaths, score);
    if (len > 0) bc_send_to_all(msg, len, true);
}

/* While the ship of who has just left is being lost, see bc_lose_leaving_ship(). */
static bool g_losing_a_leaver;
/* While a ship nobody has hit is taken from a player whose game lost its place:
 * it is nobody's loss, see lost_its_place(). */
static bool g_uncounted_loss;
/* Whose game has lost its ship's place, and since when. */
static struct {
    i32  object_id;
    int  count;                 /* positions in a row that were no number */
    f32  since;                 /* the first of them, or when the player was told */
    f32  lost;                  /* the first of them: where the place went */
    bool told;
} g_no_place[BC_MAX_PLAYERS];

/* killer_gone: the player number of a killer who has left, whose torpedo arrived
 * afterwards; 0 otherwise. The original names that number and counts the kill. */
static void process_ship_kill(int killer_slot, i32 killer_gone, int victim_slot)
{
    /* A kill after the end of the round counts, and everybody is told. The original's
     * scripts stop scoring once they are sent the end, which its dedicated host is not
     * sent: measured of who leaves with a ship (three pairs) and of a torpedo still in
     * the air. Mission5's script is the exception: when the starbase dies it marks the game
     * over itself, whether or not the round had ended before, and from then on counts no
     * loss at all, of who leaves with a ship neither. */
    if (g_base_lost) return;
    if (victim_slot <= 0 || victim_slot >= bc_ship_slots()) return;
    /* Who was in warp at the end plays on only because we hold "game over" back from
     * them: what they do or suffer meanwhile is no part of the result. */
    if (owes_end(victim_slot) || owes_end(killer_slot)) {
        clear_target_damage_ledger(victim_slot);
        return;
    }

    if (bc_script_mission_on()) {               /* it counts, and tells the players */
        i32 by = killer_gone ? killer_gone
               : killer_slot > 0 ? bc_player_id_of(&g_player_ids, killer_slot) : 0;
        if (!bc_is_valid_player_id(by)) by = 0;
        bc_script_mission_lost(by, killer_gone ? 0 : killer_slot, victim_slot, g_peers.peers[victim_slot].ship.dying_time);
        bc_note_kill(bc_ms_now());
        TEL("kill", by && !killer_gone ? killer_slot : -1, TEL_OTHER(victim_slot),
            TEL_N("team0_score", g_team_scores[0]), TEL_N("team1_score", g_team_scores[1]),
            TEL_N("team0_kills", g_team_kills[0]), TEL_N("team1_kills", g_team_kills[1]));
        clear_target_damage_ledger(victim_slot);
        return;
    }

    /* The original's scripts count players' ships only (IsPlayerShip), and the starbase. */
    if (victim_slot >= BC_BASE_SLOT && !bc_server_ship_scores(victim_slot)) {
        clear_target_damage_ledger(victim_slot);
        return;
    }

    /* Mission5's starbase is nobody's: player 0, on no team, to the original's script. So
     * whoever hurts it scores, a defender too, and whoever finishes it has a kill. */
    const bool base = victim_slot >= BC_BASE_SLOT;      /* or a ship of the map that scores */
    if (victim_slot != BC_BASE_SLOT && bc_server_ships_dying()) return;
    i32 victim_player_id = base ? 0 : bc_player_id_of(&g_player_ids, victim_slot);
    if (!base && !bc_is_valid_player_id(victim_player_id)) return;

    bool has_killer = (killer_slot > 0 && killer_slot < BC_MAX_PLAYERS);
    i32 killer_player_id = 0;
    if (has_killer) {
        killer_player_id = bc_player_id_of(&g_player_ids, killer_slot);
        if (!bc_is_valid_player_id(killer_player_id)) {
            has_killer = false;
            killer_player_id = 0;
        }
    }

    bc_gone_score_t *gone = killer_gone ? &g_gone_scores[killer_gone] : NULL;
    if (gone) {
        has_killer = true;
        killer_player_id = killer_gone;
    }

    i32 victim_deaths = base ? ++g_base_deaths : ++g_player_deaths[victim_slot];
    if (victim_slot == BC_BASE_SLOT) g_base_lost = true;
    sync_peer_score_slot(victim_slot);

    if (gone) {
        if (!g_team_mode || !on_ships_team(gone->team_id, victim_slot)) {
            gone->kills++;
            if (g_team_mode && gone->team_id < 2) g_team_kills[gone->team_id]++;
            for (int i = 0; i < BC_MAX_PLAYERS; i++) {
                bc_reconnect_score_t *saved = &g_reconnect_scores[i];
                if (saved->valid && strcmp(saved->name, gone->name) == 0) saved->kills++;
            }
        }
    } else if (has_killer) {
        bool award_frag = true;
        if (g_team_mode && same_team_slots(killer_slot, victim_slot))
            award_frag = false;
        if (award_frag) {
            g_player_kills[killer_slot]++;
            u8 team = g_player_teams[killer_slot];
            if (g_team_mode && team < 2) g_team_kills[team]++;
        }
    } else if (!base && bc_mode()->starbase && g_player_teams[victim_slot] == 0) {
        /* Only where team 1 defends the starbase: an attacker lost to nobody, by its own
         * hand or a collision, counts for the defenders. Elsewhere it counts for nobody. */
        g_team_kills[1]++;
    }

    /* Everybody who can have a part: who is here and every number that has been. */
    bc_score_entry_t extra[BC_MAX_PLAYERS + BC_LAST_PLAYER_ID + 1];
    int extra_count = 0;
    bool late[BC_MAX_PLAYERS] = { false };
    credit_the_gone(victim_slot, late, extra, &extra_count);
    for (int i = 0; gone && i < extra_count; i++)    /* told as the killer */
        if (extra[i].player_id == killer_gone) extra[i--] = extra[--extra_count];

    for (int attacker = 1; attacker < BC_MAX_PLAYERS; attacker++) {
        f32 total_damage = g_damage_ledger[victim_slot][attacker].shield_damage +
                           g_damage_ledger[victim_slot][attacker].hull_damage;
        i32 delta = fabsf(total_damage) < 0.001f ? 0 : (i32)(total_damage / 10.0f);
        if (delta == 0 && !late[attacker]) continue;

        g_player_scores[attacker] += delta;
        sync_peer_score_slot(attacker);

        if (g_team_mode) {
            u8 team = g_player_teams[attacker];
            if (team < 2) g_team_scores[team] += delta;
        }

        if (!has_killer || attacker != killer_slot) {
            i32 player_id = bc_player_id_of(&g_player_ids, attacker);
            if (bc_is_valid_player_id(player_id)) {
                extra[extra_count].player_id = player_id;
                extra[extra_count].score = g_player_scores[attacker];
                extra_count++;
            }
        }
    }

    for (int attacker = 1; bc_tel_on && attacker < BC_MAX_PLAYERS; attacker++) {
        const bc_damage_ledger_entry_t *did = &g_damage_ledger[victim_slot][attacker];
        if (did->shield_damage == 0.0f && did->hull_damage == 0.0f && !late[attacker]) continue;
        TEL("score.part", attacker, TEL_OTHER(victim_slot),
            TEL_N("shield_damage", did->shield_damage), TEL_N("hull_damage", did->hull_damage),
            TEL_N("score", g_player_scores[attacker]), TEL_N("late", late[attacker]));
    }

    i32 killer_kills = gone ? gone->kills : has_killer ? g_player_kills[killer_slot] : 0;
    i32 killer_score = gone ? gone->score : has_killer ? g_player_scores[killer_slot] : 0;

    if (has_killer && !gone) sync_peer_score_slot(killer_slot);
    sync_peer_score_slot(victim_slot);

    /* killer_id=0 is valid for environmental/self-destruct kills. */
    u8 sc[256];
    int slen = bc_build_score_change(sc, sizeof(sc),
                                      has_killer ? killer_player_id : 0,
                                      killer_kills, killer_score,
                                      victim_player_id, victim_deaths,
                                      extra, extra_count < SCORE_CHANGE_ENTRIES
                                                 ? extra_count : SCORE_CHANGE_ENTRIES);
    if (slen > 0) bc_send_to_all(sc, slen, true);
    bc_note_kill(bc_ms_now());
    for (int i = SCORE_CHANGE_ENTRIES; i < extra_count; i++)
        tell_score(extra[i].player_id);

    TEL("kill", has_killer && !gone ? killer_slot : -1, TEL_OTHER(victim_slot),
        TEL_N("killer_kills", killer_kills), TEL_N("killer_score", killer_score),
        TEL_N("victim_deaths", victim_deaths), TEL_N("team0_score", g_team_scores[0]),
        TEL_N("team1_score", g_team_scores[1]), TEL_N("team0_kills", g_team_kills[0]),
        TEL_N("team1_kills", g_team_kills[1]));
    if (g_team_mode) broadcast_team_scores();
    clear_target_damage_ledger(victim_slot);
    check_limit_after_kill();
}

/* Team chat reaches the players who have a ship on the sender's side. Without teams,
 * or from somebody without a ship, that is everybody with a ship. */
static void send_team_chat(int sender_slot, const u8 *payload, int len)
{
    const bc_peer_t *sender = &g_peers.peers[sender_slot];
    bool one_side = g_team_mode && (sender->has_ship || sender->ship.dying_time > 0.0f);

    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (p->state < PEER_IN_GAME) continue;
        if (!p->has_ship && p->ship.dying_time <= 0.0f) continue;
        if (one_side && i != sender_slot && !same_team_slots(sender_slot, i)) continue;
        bc_queue_reliable(i, payload, len);
    }
}

/* A new ship can meet its seat's last wreck still burning on another's screen
 * (docs/validation/world-consistency.md), on the original too:
 * - under the same number (a newcomer counts its ships afresh) its creation is ignored
 *   there, and the ship is never seen. A client destroys a deleted object only some
 *   time after the message, so this wreck goes once the newcomer passed the checks;
 * - appearing where the wreck is, it is pushed off and stays wrong for minutes. The
 *   others are told to delete the wreck before they hear of the new ship.
 * The original does neither; --keep-wrecks is its way. */
#define WRECK_LATE 3.0f         /* seconds; a viewer may hear of the death that late */

static struct {
    i32       object_id;
    bc_vec3_t pos;
    f32       radius;
    f32       gone;             /* game time by which no screen burns it */
    u32       told;             /* bit per seat: who had the ship when it was lost */
} g_wrecks[BC_SHIP_SLOTS];

/* Removals begun and not yet queued for everybody. They are kept apart from the wrecks:
 * the seat's next loss must not overwrite them. */
#define WRECKS_OWED (2 * BC_SHIP_SLOTS)
static int wrecks_owed(void) { return 2 * bc_ship_slots(); }
static struct { i32 object_id; u32 told; } g_owed[WRECKS_OWED];
static int g_owed_next;         /* the one given up when all are taken */

/* What a burning wreck puts on the repair list when its explosion ends, kept apart
 * too: the seat's next ship can be lost while this one still burns. */
static struct {
    i32 object_id;              /* the wreck */
    f32 burns;                  /* seconds of the explosion left */
    i32 repair_obj;             /* its Repair System */
    i32 late[2];                /* what goes on the list */
    int late_count;             /* 0: free */
    bool ended;                 /* burned out, being told */
    u32 owed[2];                /* of each of them: bit per seat still to get it */
} g_late[WRECKS_OWED];
static int g_late_next;         /* the one given up when all are taken */

/* The wreck that was still burning when a seat was given out. */
static i32 g_due[BC_MAX_PLAYERS];

/* A removal must never take the room a ship's creation needs: it waits for plenty. */
#define ROOM_ENTRIES 16
#define ROOM_BYTES   4096

/* Queue the removals for whoever is still owed them. A player with little room is left
 * for the next tick, without the warning that queueing would give. */
/* A stock client does not always drop a ship it has been told of: seen still listed
 * minutes and a round later, on the original's server too. A new connection numbers its
 * ships from the start again, and one that meets such a leftover is ignored, its parts'
 * numbers naming the leftover's: a torpedo from it then crashes that client. Leftovers are
 * born at round restarts. So when a seat is given out, whoever was given one of its ships
 * is told to delete it, which does nothing where it is gone already. Not at the restart
 * itself (see start_new_round). */
#define SEAT_SHIPS 64           /* past that the highest numbers are let go: a new
                                 * connection comes to the lowest ones first */
static struct { i32 id[SEAT_SHIPS]; int count; } g_used[BC_SHIP_SLOTS];
static u32 g_held[BC_SHIP_SLOTS][SEAT_SHIPS];       /* who was given it, a bit a player */
static u64 g_old[BC_MAX_PLAYERS][BC_SHIP_SLOTS];    /* viewer, seat: entries to send */

static void send_old_removals(void)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        for (int s = 0; s < bc_ship_slots(); s++)
            for (int k = 0; k < SEAT_SHIPS && g_old[i][s]; k++) {
                if (!(g_old[i][s] >> k & 1u)) continue;
                if (p->state >= PEER_IN_GAME) {
                    u8 msg[8];
                    int len = bc_build_destroy_obj(msg, sizeof(msg), g_used[s].id[k]);
                    if (p->reliable_out.count + ROOM_ENTRIES > BC_RELIABLE_MAX_ENTRIES ||
                        p->reliable_out.bytes + ROOM_BYTES > BC_RELIABLE_MAX_BYTES ||
                        len <= 0 || !bc_queue_reliable(i, msg, len))
                        break;
                }
                g_old[i][s] &= ~((u64)1 << k);
            }
    }
}

/* Whoever was given one of the seat's ships is to delete it, but for one number. */
static void remove_old_ships(int slot, i32 but)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (i == slot || g_peers.peers[i].state < PEER_IN_GAME) continue;
        for (int k = 0; k < g_used[slot].count; k++) {
            if (g_used[slot].id[k] == but || !(g_held[slot][k] >> i & 1u)) continue;
            g_held[slot][k] &= ~(1u << i);
            g_old[i][slot] |= (u64)1 << k;
        }
    }
    send_old_removals();
}

/* A ship of this number is about to be announced from the seat. */
static void note_ship_number(int slot, i32 object_id)
{
    int k = 0;
    while (k < g_used[slot].count && g_used[slot].id[k] != object_id) k++;
    if (k == g_used[slot].count) {
        if (g_used[slot].count < SEAT_SHIPS) {
            g_used[slot].count++;
        } else {
            k = 0;                                  /* the highest of those kept */
            for (int h = 1; h < SEAT_SHIPS; h++)
                if (g_used[slot].id[h] > g_used[slot].id[k]) k = h;
            if (g_used[slot].id[k] < object_id) return;
        }
        g_used[slot].id[k] = object_id;
        g_held[slot][k] = 0;
    }
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        g_old[i][slot] &= ~((u64)1 << k);
        if (g_peers.peers[i].state >= PEER_IN_GAME) g_held[slot][k] |= 1u << i;
    }
}

/* A player has been sent the ship the seat flies now, on joining or on asking. */
void bc_note_ship_held(int viewer, int slot)
{
    for (int k = 0; k < g_used[slot].count; k++)
        if (g_used[slot].id[k] == g_peers.peers[slot].ship.object_id)
            g_held[slot][k] |= 1u << viewer;
}

void bc_forget_ship_numbers(void)
{
    memset(g_used, 0, sizeof(g_used));
    memset(g_old, 0, sizeof(g_old));
    memset(g_held, 0, sizeof(g_held));
}

static void send_owed_removals(void)
{
    for (int w = 0; w < wrecks_owed(); w++) {
        if (!g_owed[w].told) continue;
        u8 msg[8];
        int len = bc_build_destroy_obj(msg, sizeof(msg), g_owed[w].object_id);
        if (len <= 0) continue;
        for (int i = 1; i < BC_MAX_PLAYERS; i++) {
            const bc_peer_t *p = &g_peers.peers[i];
            if ((g_owed[w].told >> i & 1u) &&
                (p->state < PEER_IN_GAME ||
                 (p->reliable_out.count + ROOM_ENTRIES <= BC_RELIABLE_MAX_ENTRIES &&
                  p->reliable_out.bytes + ROOM_BYTES <= BC_RELIABLE_MAX_BYTES &&
                  bc_queue_reliable(i, msg, len))))
                g_owed[w].told &= ~(1u << i);
        }
    }
}

/* Nothing more is said of a wreck's repairs. */
static void forget_late_repairs(i32 object_id)
{
    for (int l = 0; l < wrecks_owed(); l++)
        if (g_late[l].object_id == object_id) g_late[l].late_count = 0;
}

static void delete_wreck(int slot, const char *why)
{
    bc_updates_drop_wreck(g_wrecks[slot].object_id);
    LOG_INFO("game", "slot=%d wreck 0x%X removed for the others (%s), %.1f s early",
             slot, (unsigned)g_wrecks[slot].object_id, why,
             g_wrecks[slot].gone - WRECK_LATE - g_game_time);
    int w = 0;
    while (w < wrecks_owed() && g_owed[w].told) w++;
    if (w == wrecks_owed()) w = g_owed_next++ % wrecks_owed();
    g_owed[w].object_id = g_wrecks[slot].object_id;
    g_owed[w].told = g_wrecks[slot].told;
    forget_late_repairs(g_wrecks[slot].object_id);
    g_wrecks[slot].object_id = 0;
    send_owed_removals();
}

void bc_wrecks_tick(void)
{
    send_owed_removals();
    send_old_removals();
}

void bc_forget_seat_wrecks(int slot)
{
    for (int w = 0; w < bc_ship_slots(); w++) g_wrecks[w].told &= ~(1u << slot);
    for (int w = 0; w < wrecks_owed(); w++) {
        g_owed[w].told &= ~(1u << slot);
        g_late[w].owed[0] &= ~(1u << slot);
        g_late[w].owed[1] &= ~(1u << slot);
    }
    g_no_place[slot].count = 0;     /* or the next player is not told beforehand */
    memset(g_old[slot], 0, sizeof(g_old[slot]));
    for (int s = 0; s < bc_ship_slots(); s++)             /* a new player has been given none */
        for (int k = 0; k < SEAT_SHIPS; k++) g_held[s][k] &= ~(1u << slot);
    g_due[slot] = g_wrecks[slot].gone > g_game_time ? g_wrecks[slot].object_id : 0;
}

f32 bc_seat_wreck_seconds(int slot)
{
    if (!g_clear_wrecks || !g_wrecks[slot].object_id) return 0.0f;
    f32 left = g_wrecks[slot].gone - g_game_time;
    return left > 0.0f ? left : 0.0f;
}

/* An empty server's clock starts over (bc_match_clock_restart_if_idle): the times
 * kept on it go back with it, or a wreck still burning holds its seat for an hour. */
void bc_game_clock_restarted(f32 dropped)
{
    if (dropped <= 0.0f) return;
    if (g_round_end_time >= 0.0f && !g_game_ended) {
        g_round_end_time -= dropped;
        if (g_round_end_time < 0.0f) g_round_end_time = 0.0f;   /* past already; below 0 is no limit */
    }
    for (int s = 0; s < bc_ship_slots(); s++)
        if (g_wrecks[s].object_id) g_wrecks[s].gone -= dropped;
}

void bc_clear_seat_wreck(int slot)
{
    /* Due if it burns now, or did when the seat was given out: a screen that lags may
     * still have it after the checks. */
    i32 wreck = 0;
    if (g_clear_wrecks && g_wrecks[slot].object_id &&
        (g_wrecks[slot].gone > g_game_time || g_wrecks[slot].object_id == g_due[slot])) {
        wreck = g_wrecks[slot].object_id;
        delete_wreck(slot, "seat given out");
    }
    if (g_clear_wrecks) {
        bc_updates_drop_seat_wrecks(slot);  /* its numbers are being deleted */
        remove_old_ships(slot, wreck);
    }
    g_due[slot] = 0;
}

/* A removal still owed under a ship's number would delete the ship itself. */
static void forget_owed(i32 object_id)
{
    for (int w = 0; w < wrecks_owed(); w++)
        if (g_owed[w].object_id == object_id) g_owed[w].told = 0;
}

/* Before a ship is announced. */
static void clear_wreck_under(int slot, i32 object_id, bc_vec3_t pos,
                              const bc_ship_class_t *cls)
{
    if (!g_clear_wrecks) return;
    forget_owed(object_id);
    send_owed_removals();
    send_old_removals();
    note_ship_number(slot, object_id);

    if (!g_wrecks[slot].object_id || g_wrecks[slot].gone <= g_game_time) return;
    if (bc_vec3_len(bc_vec3_sub(pos, g_wrecks[slot].pos)) <
        (g_wrecks[slot].radius + cls->radius) * 1.25f)
        delete_wreck(slot, "in the new ship's place");
    forget_owed(object_id);     /* whoever had no room for it just now goes without */
}

/* When a wreck's explosion ends the original puts its Warp Core and then its Shield
 * Generator on the repair list, unless they are on it: in recordings of deaths of
 * three ship types, also of a player who has left by then. Kept with the wreck, as
 * the player's slot may be empty by that time. */
static void note_late_repairs(int slot, const bc_ship_class_t *cls, f32 burns)
{
    static const char *const types[2] = { "power", "shield" };
    const bc_ship_state_t *ship = &g_peers.peers[slot].ship;

    int l = 0;
    while (l < wrecks_owed() && g_late[l].late_count) l++;
    if (l == wrecks_owed()) l = g_late_next++ % wrecks_owed();
    g_late[l].object_id = ship->object_id;
    g_late[l].burns = burns;
    g_late[l].ended = false;
    g_late[l].repair_obj = ship->repair_subsys_obj_id;
    g_late[l].late_count = 0;
    for (int t = 0; t < 2; t++)
        for (int i = 0; i < cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
            if (strcmp(cls->subsystems[i].type, types[t]) != 0) continue;
            if (!bc_repair_listed(ship, (u8)i))
                g_late[l].late[g_late[l].late_count++] = ship->subsys_obj_id[i];
            break;
        }
}

/* Who has no room for one is sent it on a later tick, the others only once. */
static void send_late_repairs(int l)
{
    u32 still = 0;
    for (int i = 0; i < g_late[l].late_count; i++) {
        u8 evt[17];
        int len = bc_build_python_subsystem_event(
            evt, sizeof(evt), BC_EVENT_ADD_TO_REPAIR,
            g_late[l].late[i], g_late[l].repair_obj);
        for (int v = 1; v < BC_MAX_PLAYERS; v++) {
            const bc_peer_t *p = &g_peers.peers[v];
            if (!(g_late[l].owed[i] >> v & 1u)) continue;
            if (len <= 0 || p->state < PEER_IN_GAME ||
                (p->reliable_out.count + ROOM_ENTRIES <= BC_RELIABLE_MAX_ENTRIES &&
                 p->reliable_out.bytes + ROOM_BYTES <= BC_RELIABLE_MAX_BYTES &&
                 bc_queue_reliable(v, evt, len)))
                g_late[l].owed[i] &= ~(1u << v);
        }
        still |= g_late[l].owed[i];
    }
    if (!still) g_late[l].late_count = 0;
}

void bc_wrecks_burn_out(f32 dt)
{
    for (int l = 0; l < wrecks_owed(); l++) {
        if (!g_late[l].late_count) continue;
        if (!g_late[l].ended) {
            g_late[l].burns -= dt;
            if (g_late[l].burns > 0.0f) continue;
            g_late[l].ended = true;
            u32 in_game = 0;
            for (int v = 1; v < BC_MAX_PLAYERS; v++)
                if (g_peers.peers[v].state >= PEER_IN_GAME) in_game |= 1u << v;
            g_late[l].owed[0] = g_late[l].owed[1] = in_game;
        }
        send_late_repairs(l);
    }
}

/* A ship was destroyed, by the ship of killer_slot or, with -1, by nobody. As on a
 * stock server everyone is told of the explosion, the score and then of the systems
 * lost since hp_before that were not on the repair list. No Explosion (0x29) and no DestroyObject (0x14): the event shows the
 * explosion, and the next ship replaces this one. Its client brings that (no server
 * respawn). Until it has burned down, clients keep getting its health. */
/* The phaser and tractor system each ship's game last said it fires with, and what we
 * have told to stop at its loss. A dying ship of the original stops its weapon systems
 * before its explosion is announced, and its host tells everybody, the owner included,
 * for those two kinds (ShipClass::StartDying, PhaserSystem::StopFiring). */
static struct { i32 phaser, tractor, stopped[2]; } g_trying[BC_SHIP_SLOTS];

static void stop_fire_of_lost(int slot)
{
    const i32 systems[2] = { g_trying[slot].phaser, g_trying[slot].tractor };
    for (int k = 0; k < 2; k++) {
        u8 msg[32];
        const int n = systems[k] ? bc_build_stop_firing(msg, sizeof(msg), systems[k]) : 0;
        if (n > 0) bc_send_to_all(msg, n, true);
        g_trying[slot].stopped[k] = systems[k];
    }
    g_trying[slot].phaser = g_trying[slot].tractor = 0;
}

/* Keeps what a ship fires with; false where a StopFiring is not to be passed on, because
 * the dying game's own crossed the one we sent for it. */
static bool note_trying(int slot, const u8 *payload, int len, bool starts)
{
    const bc_peer_t *peer = &g_peers.peers[slot];
    bc_firing_event_t ev;
    if (starts ? !bc_parse_start_firing(payload, len, &ev)
               : !bc_parse_stop_firing(payload, len, &ev)) return true;
    if (!starts) {
        for (int k = 0; k < 2; k++)
            if (ev.weapon_id && g_trying[slot].stopped[k] == ev.weapon_id) {
                g_trying[slot].stopped[k] = 0;
                return false;
            }
        if (g_trying[slot].phaser == ev.weapon_id) g_trying[slot].phaser = 0;
        if (g_trying[slot].tractor == ev.weapon_id) g_trying[slot].tractor = 0;
        return true;
    }
    const bc_ship_class_t *cls = g_registry_loaded && peer->has_ship
        ? bc_registry_get_ship(&g_registry, peer->class_index) : NULL;
    if (!cls) return true;
    if (ev.weapon_id == bc_tractor_system_id(&peer->ship, cls))
        g_trying[slot].tractor = ev.weapon_id;
    else if (bc_combat_is_phaser_group(&peer->ship, cls, ev.weapon_id))
        g_trying[slot].phaser = ev.weapon_id;
    return true;
}

static void lose_ship(int slot, const bc_ship_class_t *cls, const f32 *hp_before,
                      int killer_slot, i32 killer_gone, const char *why)
{
    bc_peer_t *peer = &g_peers.peers[slot];

    /* The game's own explosion script burns a ship for 5 to 14.9 seconds. */
    f32 seconds = g_registry.burn_least + (f32)(rand() % 100) * g_registry.burn_more / 100.0f;

    stop_fire_of_lost(slot);

    u8 expl[25];
    int len = bc_build_python_exploding_event(
        expl, sizeof(expl), 0, peer->ship.object_id,
        killer_gone ? killer_gone
        : killer_slot > 0 ? bc_player_id_of(&g_player_ids, killer_slot) : 0, seconds);
    if (len > 0) bc_send_to_all(expl, len, true);

    g_wrecks[slot].object_id = peer->ship.object_id;
    g_wrecks[slot].pos = peer->ship.pos;
    g_wrecks[slot].radius = cls->radius;
    g_wrecks[slot].gone = g_game_time + seconds + WRECK_LATE;
    g_wrecks[slot].told = 0;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (i != slot && g_peers.peers[i].state >= PEER_IN_GAME)
            g_wrecks[slot].told |= 1u << i;

    TEL("ship.lost", slot, TEL_OTHER(killer_slot), TEL_S("class", cls->name), TEL_S("why", why),
        TEL_N("species", cls->species_id),
        TEL_N("object", peer->ship.object_id), TEL_N("burns_s", seconds),
        TEL_N("x", peer->ship.pos.x), TEL_N("y", peer->ship.pos.y), TEL_N("z", peer->ship.pos.z));
    peer->has_ship = false;
    peer->respawn_timer = 0.0f;
    peer->respawn_class = -1;
    bc_ship_start_dying(&peer->ship, cls, seconds);
    g_ship_losses[slot]++;
    if (!g_uncounted_loss) process_ship_kill(killer_slot, killer_gone, slot);
    else bc_script_mission_took_away(slot);
    generate_damage_events(slot, hp_before, cls);

    bc_repair_event_t gone[BC_MAX_SUBSYSTEMS];
    int count = 0;
    bc_repair_drop_destroyed(&peer->ship, gone, BC_MAX_SUBSYSTEMS, &count);
    bc_send_repair_events(slot, gone, count);

    note_late_repairs(slot, cls, seconds);
}

/* What stands in the score list of a round that is over, before it is emptied: the last
 * word, kills after the end included. tools/scoreboard_check.py holds the players' lists
 * against it. */
static void log_scoreboard(void)
{
    const unsigned long long at = (unsigned long long)bc_wall_ms();
    for (i32 id = BC_FIRST_PLAYER_ID; id <= BC_LAST_PLAYER_ID; id++) {
        const int slot = bc_player_slot_of(&g_player_ids, id);
        const bc_gone_score_t *gone = &g_gone_scores[id];
        const bool here = slot > 0 && g_peers.peers[slot].state >= PEER_LOBBY;
        if (!here && !gone->listed) continue;
        LOG_INFO("score", "at=%llu player=%d kills=%d deaths=%d points=%d", at, (int)id,
                 (int)(here ? g_player_kills[slot] : gone->kills),
                 (int)(here ? g_player_deaths[slot] : gone->deaths),
                 (int)(here ? g_player_scores[slot] : gone->score));
    }
    for (int team = 0; g_team_mode && team < 2; team++)
        LOG_INFO("score", "at=%llu team=%d kills=%d points=%d", at, team,
                 (int)g_team_kills[team], (int)g_team_scores[team]);
}

static void reset_round_for_restart(void)
{
    if (g_game_ended) log_scoreboard();
    memset(g_player_scores, 0, sizeof(g_player_scores));
    memset(g_player_kills, 0, sizeof(g_player_kills));
    memset(g_player_deaths, 0, sizeof(g_player_deaths));
    memset(g_team_scores, 0, sizeof(g_team_scores));
    memset(g_team_kills, 0, sizeof(g_team_kills));
    memset(g_damage_ledger, 0, sizeof(g_damage_ledger));
    memset(g_gone_damage, 0, sizeof(g_gone_damage));
    memset(g_wrecks, 0, sizeof(g_wrecks));
    memset(g_late, 0, sizeof(g_late));
    memset(g_no_place, 0, sizeof(g_no_place));  /* the clock starts over */
    bc_updates_drop_wreck(-1);
    memset(g_owed, 0, sizeof(g_owed));
    memset(g_due, 0, sizeof(g_due));
    /* g_used stays: a new connection meets its numbers again */
    g_base_deaths = 0;
    memset(g_reconnect_scores, 0, sizeof(g_reconnect_scores));
    g_left_count = 0;
    for (int i = 0; i <= BC_LAST_PLAYER_ID; i++) {
        g_gone_scores[i].kills = g_gone_scores[i].deaths = 0;
        g_gone_scores[i].score = 0;
        g_gone_scores[i].team_id = 0;       /* as the original's RestartGame does */
    }
    bc_ff_reset_round();  /* Issue #203: clear FF accumulator on round restart */
    memset(g_peers.vacated, 0, sizeof(g_peers.vacated));    /* no wrecks are left */
    for (int i = 0; i < BC_MAX_PLAYERS; i++) g_player_teams[i] = BC_TEAM_NONE;

    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        g_peers.peers[i].score = 0;
        g_peers.peers[i].kills = 0;
        g_peers.peers[i].deaths = 0;
        g_peers.peers[i].respawn_timer = 0.0f;
        g_peers.peers[i].respawn_class = -1;
        g_peers.peers[i].has_ship = false;
        g_peers.peers[i].ship.dying_time = 0.0f;
        g_peers.peers[i].spawn_len = 0;
        g_peers.peers[i].class_index = -1;
    }

    bc_torpedo_mgr_init(&g_torpedoes);
    memset(g_holes, 0, (BC_BASE_SLOT + 1) * sizeof(g_holes[0]));    /* the map's ships stay */
    g_base_lost = false;
    g_peers.peers[BC_BASE_SLOT].has_ship = false;
    bc_server_ships_start();

    g_game_ended = false;
    g_accept_new_players = true;
    g_round_end_time = (g_time_limit > 0)
                     ? (g_game_time + (f32)g_time_limit * 60.0f)
                     : -1.0f;
}

/* A player's game whose ship is taken while it is between two places stops for good
 * about 10 s later, after a change of map and after a restart on the same map (3 of 3
 * each, the latter on the original's server as well). So every new round waits until
 * nobody has been in warp for a while. A change of map 3.2 s after a ship arrived still
 * froze its game, 3.4 s did not (undrawn games, 8 flights). */
#define WARP_SETTLED_SEC 10.0f      /* without a warp, after the last has arrived */
#define WARP_ASK_SEC     45.0f      /* of waiting: who is there is asked not to warp */
#define WARP_HEEDED_SEC  10.0f      /* a warp begun this long after that goes against it */
#define WARP_REMOVE_SEC  90.0f      /* who has gone against it is removed */

static bool g_round_waits;                      /* a new round is waiting */
static bool g_round_may_change;                 /* and may be on another map */
static f32  g_round_waited;
static struct {
    bool warping;                   /* at the last tick */
    bool warped;                    /* since the last new round */
    f32  since;                     /* seconds since it was last between places */
    bool told;                      /* was asked not to warp, at this wait: */
    f32  told_at;
    bool went_on;                   /* began a warp after that all the same */
    bool owed_end;                  /* the end of the round is still to be sent */
    i32  owed_to;                   /* that player's number: the seat may change hands */
    i32  end_reason;
} g_warper[BC_MAX_PLAYERS];

static bool in_the_game(int slot)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    return slot != BC_BASE_SLOT && p->state >= PEER_IN_GAME && !p->captain;
}

static bool somebody_warping(int slot)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    return in_the_game(slot) && p->has_ship && p->ship.alive &&
           p->ship.place == BC_PLACE_WARPING;
}

static bool warp_settled(int slot, f32 seconds)
{
    if (!in_the_game(slot)) return true;
    return !somebody_warping(slot) &&
           !(g_warper[slot].warped && g_warper[slot].since < seconds);
}

static bool nobody_in_warp(void)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (!warp_settled(i, WARP_SETTLED_SEC)) return false;
    return true;
}

/* "Game over" in mid-warp stops a player's game as a restart does. */
static bool end_held_back(int slot, i32 reason)
{
    if (somebody_warping(slot)) {           /* begun since the last tick, perhaps */
        g_warper[slot].warped = true;
        g_warper[slot].since = 0.0f;
    }
    g_warper[slot].owed_end = !warp_settled(slot, WARP_SETTLED_SEC);
    g_warper[slot].owed_to = bc_player_id_of(&g_player_ids, slot);
    g_warper[slot].end_reason = reason;
    return g_warper[slot].owed_end;
}

static bool owes_end(int slot)
{
    return slot > 0 && slot < BC_MAX_PLAYERS && g_warper[slot].owed_end && in_the_game(slot) &&
           g_warper[slot].owed_to == bc_player_id_of(&g_player_ids, slot);
}

static void send_owed_end(int slot)
{
    const bool owed = owes_end(slot);
    g_warper[slot].owed_end = false;
    if (!owed) return;
    send_end_game_to(slot, g_warper[slot].end_reason);
}

static void watch_warps(f32 dt)
{
    if (g_round_waits) g_round_waited += dt;
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        if (!in_the_game(i)) {
            memset(&g_warper[i], 0, sizeof(g_warper[i]));
            continue;
        }
        const bool warping = somebody_warping(i);
        if (warping) {
            if (!g_warper[i].warping && g_round_waits && g_warper[i].told &&
                g_round_waited >= g_warper[i].told_at + WARP_HEEDED_SEC)
                g_warper[i].went_on = true;
            g_warper[i].warped = true;
            g_warper[i].since = 0.0f;
        } else {
            g_warper[i].since += dt;
        }
        g_warper[i].warping = warping;
        if (warp_settled(i, WARP_SETTLED_SEC)) send_owed_end(i);
    }
}

/* With nobody there, a round that is over makes way for a new one, and the clock of
 * the next waits for its first player. The original does neither: once its time is
 * up nobody can join until its operator starts another round. */
void bc_keep_empty_server_open(void)
{
    if (g_game_ended) {
        LOG_INFO("game", "Everybody has left: ready for a new round");
        g_round_waits = false;
        bc_rotation_advance();
        reset_round_for_restart();
    } else if (g_time_limit > 0 && bc_captains_seats() <= 0) {
        /* With captains the clock is held while nobody is here: what is left stays. */
        g_round_end_time = g_game_time + (f32)g_time_limit * 60.0f;
    }
}

/* What map is played and by what rules. A client that gets it again builds that map
 * and its menus anew, and stays in the game. Returns what bc_queue_reliable does. */
static int send_one_mission_init(int peer_slot, int system, bool limit)
{
    u8 mi[32];
    i32 end_time = (g_round_end_time >= 0.0f) ? (i32)g_round_end_time : 0;
    int total_slots = bc_mission_init_total_slots();
    int time_limit = limit ? g_time_limit : -1;    /* see bc_rotation_clock() */
    if (bc_script_mission_on())
        return bc_script_mission_tell(peer_slot, system, total_slots, time_limit, end_time);
    int mi_len = bc_mission_init_build(mi, sizeof(mi), system, total_slots,
                                        time_limit, end_time, g_frag_limit);
    if (mi_len <= 0) return 0;
    if (bc_mode()->spectators) mi[mi_len++] = 0;     /* nobody just watches */
    LOG_DEBUG("handshake", "slot=%d sending MissionInit (system=%d totalSlots=%d)",
              peer_slot, system, total_slots);
    return bc_queue_reliable(peer_slot, mi, mi_len);
}

/* A game with our clock part has one countdown and one clock, whatever it is sent. */
static bool has_clock(int slot)
{
    return bc_client_has_part(slot, BC_FIX_CLOCK);
}

/* With every map at once, a client gets them all and keeps each in its warp menu; the
 * last is where it starts. */
static int send_mission_init(int peer_slot, bool clock)
{
    bc_rotation_clock(peer_slot, clock);
    /* The number is nothing to a game by itself; our file in it loads the single-player
     * systems on it. A captain goes by it too. */
    if (g_all_systems &&
        (g_peers.peers[peer_slot].captain ||
         bc_client_has_part(peer_slot, BC_FIX_SYSTEMS)) &&
        !send_one_mission_init(peer_slot, BC_SINGLE_SYSTEMS, false))
        return 0;
    if ((g_required_parts & BC_FIX_STATIONS) &&
        (g_peers.peers[peer_slot].captain ||
         bc_client_has_part(peer_slot, BC_FIX_STATIONS)) &&
        !send_one_mission_init(peer_slot, BC_STATIONS_SYSTEM, false))
        return 0;
    for (int system = 1; g_all_maps && system <= BC_STOCK_MAPS; system++)
        if (system != g_system_index && !bc_rotation_leaves_out(system) &&
            !send_one_mission_init(peer_slot, system, false)) return 0;
    return send_one_mission_init(peer_slot, g_system_index, clock);
}

/* Take every ship away and send the players back to the choice of ships. */
static void start_new_round(bool may_change_map)
{
    if (!nobody_in_warp()) {
        if (!g_round_waits) {
            g_round_waits = true;
            g_round_may_change = false;
            g_round_waited = 0.0f;
            for (int i = 1; i < BC_MAX_PLAYERS; i++) {
                g_warper[i].warping = somebody_warping(i);
                g_warper[i].went_on = false;
                g_warper[i].told = false;
                if (g_warper[i].warping) {
                    g_warper[i].warped = true;
                    g_warper[i].since = 0.0f;
                }
            }
            LOG_INFO("game", "A player is in warp: the new round waits");
            bc_server_say(0, "New round when nobody is in warp.");
        }
        g_round_may_change = g_round_may_change || may_change_map;
        return;
    }
    g_round_waits = false;
    bool map_changed = false;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (in_the_game(i)) send_owed_end(i);       /* ahead of the restart */
    memset(g_warper, 0, sizeof(g_warper));

    /* On another map: the players hear of it first, so that the restart takes them
     * to a choice of ships whose menus and start are the new map's. The same where a
     * script has the rules: its limits have been counted down in the players' games, and
     * the restart alone does not put them back. */
    map_changed = may_change_map && bc_rotation_advance();
    bc_script_mission_renew();
    if (map_changed || bc_script_mission_on()) {
        g_round_end_time = (g_time_limit > 0)
                         ? g_game_time + (f32)g_time_limit * 60.0f : -1.0f;
        for (int i = 1; i < BC_MAX_PLAYERS; i++) {
            if (i == BC_BASE_SLOT || g_peers.peers[i].state < PEER_IN_GAME) continue;
            if (!send_mission_init(i, has_clock(i))) {
                /* It would stay on the old map: better gone, and in again. */
                LOG_WARN("game", "slot=%d cannot be told of the new map: dropped", i);
                bc_throw_out(i);
            } else if (bc_mission_init_missing(i)) {
                bc_mission_init_queued(i, true);        /* its first */
            }
        }
    }

    /* Restart game, and then the original takes away its own starbase, burning or not.
     * It says nothing of the players' ships: each client clears those itself. */
    u8 rpkt[4];
    int rlen = bc_build_restart_game(rpkt, sizeof(rpkt));
    if (rlen > 0) bc_send_to_all(rpkt, rlen, true);
    bc_server_ships_leave(map_changed);
    reset_round_for_restart();
    /* No player's ship is deleted here. Each client clears its own at the restart
     * message and can keep one anyway, as on the original's server; deleting it after
     * that message crashed stock clients in their ship display. */
    bc_server_ships_tell_all();
    TEL("round.start", -1, TEL_N("game_time", g_game_time));
}

bool bc_restart_round(const char *why)
{
    end_or_say_again(BC_END_REASON_OVER, why);
    start_new_round(true);
    return g_round_waits;
}

/* Nobody is on the server, and the ships its host picked have had a battle of their own. They
 * don't wait for anybody, as the clock does, and what is lost of them comes again with a new
 * round only. Whoever was here before has nobody to go on against either. Who is still
 * showing their files does not count: they may be turned away. */
static bool ships_fought_alone(void)
{
    if (!bc_script_mission_has_picked() || bc_script_mission_rests() || bc_captains_seats() > 0) return false;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (i != BC_BASE_SLOT && g_peers.peers[i].state >= PEER_LOBBY) return false;
    return true;
}

void bc_round_for_accepted_person(void)
{
    if (!ships_fought_alone()) return;
    LOG_INFO("game", "Somebody comes to an empty server: a new round, with all its ships");
    start_new_round(false);
}

/* Where the round waited for people, the first one finds a whole round, not what the
 * captains have used up of one; one who was in this round finds it as it is. Where
 * rounds run on by themselves, everybody finds them as they are. Called before that
 * person has a seat. */
void bc_round_for_first_person(u32 ip)
{
    if (!bc_round_waits_for_people()) return;
    /* A round that has ended, or lost its starbase, is over for a person, whoever was
     * in it before. */
    if (g_game_ended || g_base_lost ||
        ((g_time_limit > 0 || g_frag_limit > 0) && !left_this_round(ip)))
        /* A server nobody is at does not move on with each one who comes: only a round
         * that was over makes way for the next map. */
        start_new_round(g_game_ended);
}

/* Who comes in later, or whose queue had no room, is asked then; who never was is
 * never removed. */
static void ask_not_to_warp(void)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (in_the_game(i) && !g_warper[i].told &&
            bc_server_say(i, "New round waiting: please don't warp until it starts.")) {
            g_warper[i].told = true;
            g_warper[i].told_at = g_round_waited;
        }
}

/* While a new round waits for the warps to be over. Somebody who warps a second time
 * meanwhile does no wrong, so everybody is asked first; who warps all the same and keeps
 * the round waiting to the end is removed, and can join again. Others are waited for. */
static void tick_waiting_round(void)
{
    if (!nobody_in_warp() && g_round_waited >= WARP_ASK_SEC) ask_not_to_warp();
    if (!nobody_in_warp() && g_round_waited >= WARP_REMOVE_SEC) {
        for (int i = 1; i < BC_MAX_PLAYERS; i++) {
            if (!g_warper[i].went_on || !in_the_game(i)) continue;
            char line[96];
            snprintf(line, sizeof(line), "%s is removed, so the new round can start.",
                     peer_name(i));
            bc_server_say(0, line);
            LOG_WARN("game", "slot=%d warped on while a new round waited: removed", i);
            bc_throw_out(i);
        }
    }
    if (nobody_in_warp()) start_new_round(g_round_may_change);
}

/* Original clients have no button for the next round, so it comes by itself some time
 * after the end of the last. Not in the original. */
void bc_next_round_tick(f32 dt)
{
    static f32 waited;
    watch_warps(dt);
    if (bc_script_mission_deserted()) {
        LOG_INFO("game", "Nobody is left in the story: it waits for the next captain");
        start_new_round(false);
        return;
    }
    if (g_round_waits) {
        waited = 0.0f;
        tick_waiting_round();
        return;
    }
    if (!g_game_ended || g_restart_after <= 0 || bc_script_mission_is_story()) {
        waited = 0.0f;
        return;
    }
    waited += dt;
    if (waited < (f32)g_restart_after) return;
    waited = 0.0f;
    LOG_INFO("game", "Next round, %d seconds after the last", g_restart_after);
    start_new_round(true);
}

/* The player who may start a new round: the one here in the lowest slot. */
static int host_slot(void)
{
    int first = -1;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (g_peers.peers[i].state > PEER_WAITING && !g_peers.peers[i].captain &&
            (first < 0 || g_peers.peers[i].arrived < g_peers.peers[first].arrived))
            first = i;
    return first;
}

static void square_axes(bc_vec3_t *ahead, bc_vec3_t *above)
{
    bc_vec3_t fwd = bc_vec3_normalize(*ahead);
    f32 lean = bc_vec3_dot(*above, fwd);
    bc_vec3_t up = bc_vec3_sub(*above, bc_vec3_scale(fwd, lean));
    if (bc_vec3_len(fwd) < 0.5f || bc_vec3_len(up) < 0.1f) return;
    *ahead = fwd;
    *above = bc_vec3_normalize(up);
}

/* A point a client gave on a ship's hull, in game units. */
static bc_vec3_t hull_point(const bc_ship_class_t *cls, const bc_hull_point_t *p)
{
    bc_vec3_t way;
    bc_expand_direction((i8)p->dir_x, (i8)p->dir_y, (i8)p->dir_z, &way.x, &way.y, &way.z);
    return bc_vec3_scale(way, cls->radius * ((f32)p->distance / 255.0f));
}

/* The same point as it is told. */
bc_hull_point_t bc_hull_point_of(const bc_ship_class_t *cls, bc_vec3_t at)
{
    const f32 len = bc_vec3_len(at);
    if (len <= 0.0f || cls->radius <= 0.0f) return (bc_hull_point_t){ 0, 0, 0, 0 };
    return (bc_hull_point_t){ (i8)(at.x / len * 127.0f), (i8)(at.y / len * 127.0f),
                              (i8)(at.z / len * 127.0f),
                              (u8)(fminf(len / cls->radius, 1.0f) * 255.0f) };
}

/* What a player's torpedo tubes are loaded with. */
static const bc_projectile_def_t *peer_torpedo(const bc_peer_t *peer)
{
    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, peer->class_index);
    return cls ? bc_registry_get_torpedo(&g_registry, cls,
                                         peer->ship.torpedo_type) : NULL;
}

/* Hurt a ship with a weapon and tell everyone what came of it. from is where
 * the shot came from: the shields that face it take it. local_hit is the point
 * hit, in the target's own frame.
 * WEAPON_PHASERS is one lump of the damage of phasers that are being held. The
 * regular updates carry its health, and it is not logged. */
#define SHOT_GOES_ON 10.0f        /* past the point aimed at */

typedef enum { WEAPON_PHASERS, WEAPON_TORPEDO } weapon_kind_t;

/* What one hit does to a ship's shields, hull and systems. False if a shot traced to the
 * ship's shape misses it after all. local_hit: where it was aimed, in the ship's frame. */
static bool strike(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 damage,
                   f32 damage_radius, bc_vec3_t from, bc_vec3_t *local_hit,
                   weapon_kind_t kind, bool past_shields, const bc_vec3_t *step_end,
                   bc_hits_t *hits, f32 *again)
{
    const bc_vec3_t from_dir = bc_vec3_sub(from, ship->pos);
    if (cls->hull.known) {
        const bc_vec3_t aim = bc_combat_ship_to_world(ship, *local_hit);
        const bc_vec3_t way = bc_vec3_normalize(bc_vec3_sub(aim, from));
        const bc_shot_t shot = {
            from, step_end ? *step_end : bc_vec3_add(aim, bc_vec3_scale(way, SHOT_GOES_ON)),
            damage,
            damage_radius, kind == WEAPON_TORPEDO, past_shields,
        };
        return bc_combat_apply_shot(ship, cls, &shot, hits);
    }
    *local_hit = bc_combat_rough_hit(ship, cls, from, *local_hit);
    if (kind == WEAPON_TORPEDO)
        *again = bc_combat_apply_torpedo(ship, cls, damage, damage_radius, from_dir, *local_hit);
    else
        *again = bc_combat_apply_weapon(ship, cls, damage, damage_radius, from_dir, *local_hit);
    return true;
}

/* step_end, for a torpedo: where its step from `from` ended. Returns the damage it
 * flies on with. */
static f32 apply_weapon_damage(int shooter_slot, int target_slot,
                               f32 damage, f32 damage_radius,
                               bc_vec3_t from, bc_vec3_t local_hit,
                               weapon_kind_t kind, bool past_shields,
                               const bc_vec3_t *step_end, i32 gone_number)
{
    const char *weapon = kind == WEAPON_TORPEDO ? "torpedo" : "phasers";
    bool steady = kind == WEAPON_PHASERS;
    bc_peer_t *shooter = &g_peers.peers[shooter_slot];
    if (target_slot >= BC_SHIP_SLOTS) {     /* hurt, and nothing else: nobody's ship */
        int class_index;
        bc_ship_state_t *wreck_ship = shot_ship(target_slot, &class_index);
        const bc_ship_class_t *cls =
            wreck_ship ? bc_registry_get_ship(&g_registry, class_index) : NULL;
        bc_hits_t met = {0};
        f32 twice = 0.0f;
        if (!cls || damage <= 0.0f) return 0.0f;
        if (!strike(wreck_ship, cls, damage, damage_radius, from, &local_hit, kind,
                    past_shields, step_end, &met, &twice))
            return step_end ? damage : 0.0f;
        LOG_DEBUG("combat", "%s met a wreck left behind, through %.1f",
                  weapon, met.hull);
        return met.flies_on;
    }
    bc_peer_t *target = &g_peers.peers[target_slot];
    /* Who hit: a player who has left has no seat, and seat 0 is the server's own. */
    const int hitter_slot = gone_number ? -1 : shooter_slot;
    char hitter[sizeof(g_gone_scores[0].name)];
    snprintf(hitter, sizeof(hitter), "%s",
             gone_number ? g_gone_scores[gone_number].name : peer_name(shooter_slot));
    /* A burning ship is still hit, and only that: no points, events or second death. */
    bool wreck = is_wreck(target);
    if ((!wreck && (!target->has_ship || !target->ship.alive)) || damage <= 0.0f)
        return 0.0f;

    const bc_ship_class_t *shooter_cls =
        bc_registry_get_ship(&g_registry, shooter->class_index);
    const bc_ship_class_t *target_cls =
        bc_registry_get_ship(&g_registry, target->class_index);
    if (!target_cls) return 0.0f;

    /* Snapshot HP before damage for PythonEvent generation + score ledger */
    f32 hp_snap[BC_MAX_SUBSYSTEMS];
    memcpy(hp_snap, target->ship.subsystem_hp, sizeof(hp_snap));
    f32 shield_before = total_shields(&target->ship);
    f32 hull_before = target->ship.hull_hp;

    f32 again = 0.0f;
    bc_hits_t hits = {0};
    if (!strike(&target->ship, target_cls, damage, damage_radius, from, &local_hit, kind,
                past_shields, step_end, &hits, &again))
        return step_end ? damage : 0.0f;    /* a torpedo that met nothing flies on as it was */
    if (target_cls->hull.known) {
        /* As a client marks a hit on the hull: twice the blast, half the damage. */
        if (hits.hull > 0.0f)
            bc_holes_add(target_slot, hits.at, hits.radius * 2.0f,
                         (hits.hull - hits.again) * 0.5f);
        /* and the second hit of a lost system's share is a hole of its own */
        if (hits.again > 0.0f)
            bc_holes_add(target_slot, hits.at, hits.again_radius * 2.0f, hits.again * 0.5f);
    }

    /* Points are for the full strength of every hit, not for the health it cost: what
     * gets through a shield counts there and again at the hull, and so does what only
     * hurts a system or is more than the ship had left. */
    if (!target_cls->hull.known)
        bc_combat_count_hit(&hits, damage, shield_before - total_shields(&target->ship),
                            memcmp(hp_snap, target->ship.subsystem_hp, sizeof(hp_snap)) != 0 ||
                            target->ship.hull_hp < hull_before, again);

    if (bc_tel_on) {
        TEL("hit", hitter_slot, TEL_OTHER(target_slot), TEL_DATA("weapon", weapon),
            TEL_N("damage", damage), TEL_N("radius", damage_radius),
            TEL_N("from_x", from.x), TEL_N("from_y", from.y), TEL_N("from_z", from.z),
            TEL_N("local_x", local_hit.x), TEL_N("local_y", local_hit.y),
            TEL_N("local_z", local_hit.z), TEL_N("at_x", hits.at.x),
            TEL_N("at_y", hits.at.y), TEL_N("at_z", hits.at.z), TEL_N("facing", hits.facing),
            TEL_N("counts_shields", hits.shields), TEL_N("counts_hull", hits.hull),
            TEL_N("shields_before", shield_before),
            TEL_N("shields_after", total_shields(&target->ship)),
            TEL_N("hull_before", hull_before), TEL_N("hull_after", target->ship.hull_hp),
            TEL_N("hull_shape", target_cls->hull.known), TEL_N("killed", !target->ship.alive),
            TEL_N("past_shields", past_shields),
            TEL_S("surface", !target_cls->hull.known ? "no hull shape"
                             : hits.facing >= 0 ? "shield" : "hull"));
        for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
            if (hp_snap[i] == target->ship.subsystem_hp[i]) continue;
            const bc_subsystem_def_t *part = bc_ship_own_part(target_cls, i);
            TEL("damage.system", target_slot, TEL_OTHER(hitter_slot), TEL_N("index", i),
                TEL_DATA("system", part ? part->name : "group"), TEL_N("before", hp_snap[i]),
                TEL_N("after", target->ship.subsystem_hp[i]));
        }
    }

    LOG_DEBUG("combat", "%s counts: %s -> %s, shields %.1f, hull %.1f", weapon,
              hitter, peer_name(target_slot), hits.shields, hits.hull);
    if (target_cls->hull.known)     /* as the original's pilot writes a hit down */
        LOG_DEBUG("combat", "%s at %.3f %.3f %.3f radius %.3f damage %.1f facing %d "
                  "through %.1f", weapon, hits.at.x, hits.at.y, hits.at.z, damage_radius,
                  damage, hits.facing, hits.hull);
    if (wreck) return hits.flies_on;

    /* Whose torpedo comes in just after they rejoined has no ship yet. */
    if (!gone_number)
        record_damage_ledger(shooter_slot, target_slot,
                             shooter_cls, target_cls,
                             hits.shields, hits.hull);
    else if (gone_number)
        record_gone_damage(gone_number, target_slot, hits.shields, hits.hull);

    /* A lost ship gets its events below, after the explosion and the score. */
    if (target->ship.alive)
        generate_damage_events(target_slot, hp_snap, target_cls);

    /* The mod's own script for a hit, as the game calls it: nothing without --scripts */
    if (kind == WEAPON_TORPEDO)
        bc_scripts_torpedo_hit(target_slot, damage, damage_radius,
                               target_cls->hull.known ? hits.facing < 0 : hits.shields <= 0.0f);

    if (!steady) {
        /* The health updates show it, each system when its turn comes.
         * No server-generated Explosion: clients detect weapon hits themselves
         * and show their own. One from here would hurt the target twice. */
        LOG_INFO("combat", "%s hit: %s -> %s, %.1f dmg (hull=%.1f)", weapon,
                 hitter, peer_name(target_slot),
                 damage, target->ship.hull_hp);
    }

    if (target->ship.alive) return hits.flies_on;

    LOG_INFO("combat", "%s destroyed by %s from %s",
             peer_name(target_slot), weapon, hitter);

    lose_ship(target_slot, target_cls, hp_snap, shooter_slot, gone_number, weapon);
    return hits.flies_on;
}

/* The pulse cannon a message names, or NULL if the ship has none such in one piece. */
static const bc_subsystem_def_t *pulse_weapon(const bc_peer_t *shooter, i32 id)
{
    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, shooter->class_index);
    const bc_subsystem_def_t *weapon = NULL;
    for (int i = 0; cls && i < cls->subsystem_count; i++)
        if (shooter->ship.subsys_obj_id[i] == id && shooter->ship.subsystem_hp[i] > 0.0f &&
            strcmp(cls->subsystems[i].type, "pulse_weapon") == 0)
            weapon = &cls->subsystems[i];
    return weapon;
}

/* Let a pulse fly: a projectile like a torpedo, but one that cannot steer, so it is sent
 * to where its target will be, as the original does on receiving it (CreateNetPulse): the
 * direction in the message only counts without a target. Says false if the ship cannot
 * have fired it. */
static bool launch_pulse(int shooter_slot, const bc_pulse_event_t *ev)
{
    bc_peer_t *shooter = &g_peers.peers[shooter_slot];
    const bc_ship_state_t *ship = &shooter->ship;
    const bc_subsystem_def_t *weapon = pulse_weapon(shooter, ev->shooter_id);
    const bc_projectile_def_t *kind =
        weapon ? bc_registry_find_projectile(&g_registry, weapon->projectile) : NULL;
    if (!kind) return false;

    const bc_vec3_t centre = { 0.0f, 0.0f, 0.0f };
    bc_torpedo_target_t target;
    bool aimed = ev->has_target && bc_torpedo_target(ev->target_id, centre, &target, NULL);
    bc_vec3_t dir = bc_vec3_normalize((bc_vec3_t){ ev->dir_x, ev->dir_y, ev->dir_z });
    bc_vec3_t vel = bc_vec3_add(bc_vec3_scale(dir, kind->launch_speed),
                                ship->vel);
    bc_projectile_def_t pulse = *kind;
    pulse.damage *= BC_PULSE_DAMAGE;
    const int bolt = bc_torpedo_spawn(&g_torpedoes, &pulse, shooter_slot,
                                      aimed ? ev->target_id : -1, centre,
                                      aimed ? &target : NULL,
                                      bc_combat_ship_to_world(ship, weapon->damage_point),
                                      bc_vec3_normalize(vel), bc_vec3_len(vel));
    if (bolt >= 0) g_torpedoes.torpedoes[bolt].pulse = true;
    bc_torpedo_launched(bolt, shooter_slot);
    return true;
}

/* Let a torpedo fly, which its launch has been told of. */
static void launch_torpedo(int shooter_slot, const bc_torpedo_event_t *ev)
{
    const bc_peer_t *shooter = &g_peers.peers[shooter_slot];
    const bc_projectile_def_t *kind = peer_torpedo(shooter);
    if (!kind) return;
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, shooter->class_index);
    const int target_slot = ev->has_target ? find_shot_ship(ev->target_id) : -1;
    int target_class = 0;
    const bc_ship_class_t *target_cls = shot_ship(target_slot, &target_class)
        ? bc_registry_get_ship(&g_registry, target_class) : NULL;
    bc_vec3_t aim = { 0.0f, 0.0f, 0.0f }, pos;
    if (target_cls) aim = hull_point(target_cls, &ev->aim);

    bc_torpedo_target_t target;
    const bool aimed = target_cls && bc_torpedo_target(ev->target_id, aim, &target, NULL);
    f32 speed;
    bc_combat_torpedo_launch(&shooter->ship, cls, ev->shooter_id, kind->launch_speed, &pos,
                             &speed);
    bc_torpedo_launched(
        bc_torpedo_spawn(&g_torpedoes, kind, shooter_slot, aimed ? ev->target_id : -1, aim,
                         aimed ? &target : NULL, pos,
                         bc_vec3_normalize((bc_vec3_t){ ev->vel_x, ev->vel_y, ev->vel_z }), speed),
        shooter_slot);
}

/* --- What a ship of the server's fires: told as the original's host tells it, and then on
 * the way a player's shot goes --- */

bool bc_ship_fires_torpedo(int slot, int part, i32 target_id, bc_vec3_t aim)
{
    const bc_peer_t *peer = &g_peers.peers[slot];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, peer->class_index);
    const bc_projectile_def_t *kind = peer_torpedo(peer);
    if (!cls || !kind || part < 0 || part >= cls->subsystem_count || !bc_torpedo_has_room(&g_torpedoes)) return false;
    const int target_slot = target_id ? find_shot_ship(target_id) : -1;
    int target_class = 0;
    const bc_ship_class_t *target_cls = shot_ship(target_slot, &target_class)
        ? bc_registry_get_ship(&g_registry, target_class) : NULL;
    /* The ship's own speed adds to the shot's, and turns it. */
    const bc_vec3_t out = cls->subsystems[part].direction;
    const bc_vec3_t ahead = bc_vec3_sub(        /* the bow, where the data names none */
        bc_combat_ship_to_world(&peer->ship, bc_vec3_len(out) > 0.5f ? out : (bc_vec3_t){ 0.0f, 1.0f, 0.0f }),
        peer->ship.pos);
    const bc_vec3_t way = bc_vec3_normalize(bc_vec3_add(
        bc_vec3_scale(bc_vec3_normalize(ahead), kind->launch_speed), peer->ship.vel));

    u8 msg[48];
    bc_torpedo_event_t ev;
    const int len = bc_build_torpedo_fire(msg, sizeof(msg), peer->ship.subsys_obj_id[part], 0,
        way.x, way.y, way.z, target_cls != NULL, target_id,
        target_cls ? bc_hull_point_of(target_cls, aim) : (bc_hull_point_t){ 0, 0, 0, 0 });
    if (len <= 0 || !bc_parse_torpedo_fire(msg, len, &ev)) return false;
    /* Not heard, by the swapped flags: it is not one of a group. */
    const bc_fired_t shot = { .bolt = false, .sounds = false, .weapon = ev.shooter_id,
                             .target = ev.has_target ? ev.target_id : 0, .at_ms = bc_ms_now() };
    bc_shot_fired(slot, &shot, msg, len);
    launch_torpedo(slot, &ev);
    bc_shot_over(msg, len);
    return true;
}

void bc_ship_tells_torpedo_type(int slot, int system, u8 kind)
{
    u8 msg[24];
    if (system < 0 || system >= BC_MAX_SUBSYSTEMS) return;
    const int len = bc_build_torpedo_type(msg, sizeof(msg),
                                          g_peers.peers[slot].ship.subsys_obj_id[system], kind);
    if (len > 0) bc_send_to_all(msg, len, true);
}

static bool nearest_ship(int shooter_slot, i32 shooter_ship, u8 place, bc_vec3_t from,
                         bc_vec3_t to, bool shot, i32 *out_id, bc_vec3_t *out_point);

/* A point in the ship's own frame */
static bc_vec3_t seen_from_ship(const bc_ship_state_t *ship, bc_vec3_t point)
{
    bc_vec3_t off = bc_vec3_sub(point, ship->pos);
    return (bc_vec3_t){ bc_vec3_dot(off, bc_vec3_cross(ship->fwd, ship->up)),
                        bc_vec3_dot(off, ship->fwd), bc_vec3_dot(off, ship->up) };
}

/* --- Phasers held on a target ---
 * A stock client sends StartFiring when it opens fire and StopFiring when it
 * lets go, and nothing in between, so the server works out the damage. */

/* Telemetry: what the last beam_meets() came to. */
static const char *g_beam_missed;

/* A beam hurts whatever it meets first: the target, another ship or, with -1, a rock.
 * aim becomes the point on that ship. */
static int beam_meets(int shooter_slot, int target_slot, bc_vec3_t from, bc_vec3_t *aim)
{
    int class_index;
    const bc_ship_state_t *target = shot_ship(target_slot, &class_index);
    bc_vec3_t to = bc_combat_ship_to_world(target, *aim);
    bc_vec3_t point = to, rock;
    i32 id;
    int slot = target_slot;
    const bc_ship_state_t *shooter = &g_peers.peers[shooter_slot].ship;
    if (!bc_same_place(shooter, target)) {
        g_beam_missed = "in another place";
        return -1;
    }
    if (nearest_ship(shooter_slot, shooter->object_id, shooter->place, from, to, false,
                     &id, &point))
        slot = find_shot_ship(id);
    g_beam_missed = "reached";
    if (bc_world_stops(&g_world, shooter->place, from, point, true, &rock)) {
        g_beam_missed = "a body is in the way";
        return -1;
    }
    if (!bc_combat_beam_reaches(from, point)) {
        g_beam_missed = "out of reach";
        return -1;
    }
    if (slot >= 0 && slot != target_slot)
        *aim = seen_from_ship(shot_ship(slot, &class_index), point);
    return slot;
}

static const bool NONE_PAST[BC_MAX_PHASER_BANKS];

/* One hit for each bank whose beam did damage. */
static void apply_phaser_hits(int shooter_slot, int target_slot,
                              const f32 hits[BC_MAX_PHASER_BANKS],
                              const bool past_shields[BC_MAX_PHASER_BANKS])
{
    const bc_ship_state_t *shooter = &g_peers.peers[shooter_slot].ship;
    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, g_peers.peers[shooter_slot].class_index);
    if (!cls) return;
    for (int bank = 0; bank < BC_MAX_PHASER_BANKS; bank++) {
        if (hits[bank] <= 0.0f) continue;
        bc_vec3_t aim = shooter->phaser_aim;
        int class_index;
        const bc_ship_state_t *target = shot_ship(target_slot, &class_index);
        if (!target) break;
        bc_vec3_t from = bc_combat_beam_start(shooter, cls, bank,
                                              bc_combat_ship_to_world(target, aim));
        f32 aimed = bc_vec3_dist(from, bc_combat_ship_to_world(target, aim));
        int slot = beam_meets(shooter_slot, target_slot, from, &aim);
        /* The distance is that to the ship the beam really hurts. */
        f32 damage = hits[bank];
        const bc_ship_state_t *met = slot < 0 ? target : shot_ship(slot, &class_index);
        if (slot >= 0 && slot != target_slot)
            damage = bc_combat_phaser_carried(shooter, cls, bank, damage, aimed,
                bc_vec3_dist(from, bc_combat_ship_to_world(met, aim)));
        TEL("phaser.damage", shooter_slot, TEL_OTHER(slot), TEL_N("bank", bank),
            TEL_N("wanted", target_slot), TEL_N("damage", damage),
            TEL_N("from_x", from.x), TEL_N("from_y", from.y), TEL_N("from_z", from.z),
            TEL_N("aim_x", aim.x), TEL_N("aim_y", aim.y), TEL_N("aim_z", aim.z),
            TEL_N("missed", slot < 0), TEL_S("why", g_beam_missed),
            TEL_N("range", bc_vec3_dist(from, bc_combat_ship_to_world(met, aim))),
            TEL_N("max_range", BC_PHASER_MAX_RANGE),
            TEL_N("charge", shooter->phaser_charge[bank]), TEL_N("level", shooter->phaser_level));
        if (slot < 0) continue;
        apply_weapon_damage(shooter_slot, slot, damage,
                            bc_combat_bank_hit_radius(cls, bank), from, aim, WEAPON_PHASERS,
                            past_shields[bank], NULL, 0);
    }
}

/* Let go of the phasers, and do the damage still due. */
static void release_phasers(int shooter_slot)
{
    bc_peer_t *shooter = &g_peers.peers[shooter_slot];
    i32 target_id = shooter->ship.phaser_target_id;
    int target_slot = target_id >= 0 ? find_shot_ship(target_id) : -1;
    int target_class = 0;
    const bc_ship_state_t *target = shot_ship(target_slot, &target_class);
    if (target && target->object_id != target_id) target = NULL;

    f32 hits[BC_MAX_PHASER_BANKS];
    bool past[BC_MAX_PHASER_BANKS];
    bc_combat_release_past_shields(&shooter->ship, past);
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, shooter->class_index);
    if (target)
        bc_combat_phaser_reaches(&shooter->ship, cls, target,
            bc_registry_get_ship(&g_registry, target_class));
    bc_combat_phaser_release(&shooter->ship, cls, target, hits);
    if (target) apply_phaser_hits(shooter_slot, target_slot, hits, past);
}

void bc_phaser_aim_at(int slot, i32 target_id)
{
    bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    if (ship->phaser_target_id == target_id) return;
    release_phasers(slot);
    ship->phaser_target_id = target_id;
    ship->phaser_aim = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
}

/* --- Tractor beams held on a target --- */

static void note_tractor_start(int peer_slot, const bc_ship_class_t *cls,
                               const bc_firing_event_t *ev)
{
    bc_ship_state_t *ship = &g_peers.peers[peer_slot].ship;
    int target_slot = find_peer_by_object(ev->target_id);
    if (target_slot < 0 || target_slot == peer_slot) return;
    if (!bc_same_place(ship, &g_peers.peers[target_slot].ship)) return;
    const bc_ship_class_t *target_cls =
        bc_registry_get_ship(&g_registry, g_peers.peers[target_slot].class_index);
    bool known = ship->tractor_target_id == ev->target_id;
    if (!target_cls || !bc_tractor_hold(ship, cls, ev->target_id,
                                        hull_point(target_cls, &ev->aim))) return;
    if (!known)
        LOG_INFO("combat", "%s holds a tractor beam on %s",
                 peer_name(peer_slot), peer_name(target_slot));
}

static void note_tractor_stop(int peer_slot)
{
    bc_ship_state_t *ship = &g_peers.peers[peer_slot].ship;
    if (ship->tractor_target_id < 0) return;
    bc_tractor_release(ship);
    LOG_INFO("combat", "%s releases the tractor beam", peer_name(peer_slot));
}

void bc_let_go_beams(int slot)
{
    if (!g_peers.peers[slot].has_ship) return;
    bc_phaser_aim_at(slot, -1);
    note_tractor_stop(slot);
}

typedef struct { int holder_slot; i32 target_id; } tractor_line_t;

/* Another ship in the way ends a beam for as long as it is there. */
static bool tractor_blocked(bc_vec3_t from, bc_vec3_t to, void *user_data)
{
    static i32 in_the_way[BC_SHIP_SLOTS];       /* to say it once */
    const tractor_line_t *line = user_data;
    i32 met = 0;
    bc_vec3_t point;
    bool other = bc_torpedo_meet(line->holder_slot,
                                 g_peers.peers[line->holder_slot].ship.object_id,
                                 g_peers.peers[line->holder_slot].ship.place,
                                 from, to, &met, &point, NULL) &&
                 met != line->target_id;
    if (!other) met = 0;
    if (in_the_way[line->holder_slot] != met) {
        in_the_way[line->holder_slot] = met;
        if (other)
            LOG_INFO("combat", "%s's tractor beam meets %s first",
                     peer_name(line->holder_slot), peer_name(find_shot_ship(met)));
    }
    return other;
}

void bc_tractor_hold_step(int slot, f32 dt)
{
    bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    if (ship->tractor_target_id < 0) return;

    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, g_peers.peers[slot].class_index);
    if (!cls) return;

    /* The original's host tells everyone when a beam ends this way. */
    if (!bc_tractor_works(ship, cls)) {
        u8 msg[24];
        int len = bc_build_stop_firing(msg, sizeof(msg), bc_tractor_system_id(ship, cls));
        if (len > 0) bc_send_to_all(msg, len, true);
        note_tractor_stop(slot);
        return;
    }

    tractor_line_t line = { slot, ship->tractor_target_id };
    int target_slot = find_peer_by_object(line.target_id);
    bc_peer_t *target = target_slot >= 0 ? &g_peers.peers[target_slot] : NULL;
    const bc_ship_class_t *target_cls =
        target ? bc_registry_get_ship(&g_registry, target->class_index) : NULL;
    /* A target that cloaks is forgotten: the beam does not come back with it. */
    /* One that warps away is forgotten the same way. */
    if (!target_cls || !target->ship.alive ||
        target->ship.object_id != line.target_id || !bc_cloak_can_fire(&target->ship) ||
        !bc_same_place(ship, &target->ship)) {
        note_tractor_stop(slot);
        return;
    }
    bc_tractor_tick(ship, cls, &target->ship, target_cls, dt, tractor_blocked, &line);
    TEL("tractor.hold", slot, TEL_OTHER(target_slot), TEL_N("beam", ship->tractor_beam),
        TEL_N("target_speed", target->ship.speed), TEL_N("x", target->ship.pos.x),
        TEL_N("y", target->ship.pos.y), TEL_N("z", target->ship.pos.z));
}

/* Note who a client holds its phasers on. StartFiring comes twice, and is also
 * used for the tractor beam. */
/* How fast one player's torpedo and pulse bolts are passed on. The refill is just above
 * the fastest a stock ship fires with every tube and pulse bank held down (the
 * Bird-of-Prey's two disruptors, about 10 bolts a second), so a real player never loses a
 * shot, and the deep burst lets the first volley and what a stalled line catches up with
 * through whole. A bolt over the limit is dropped before it is parsed. Each spends a token
 * of PATIENCE, which refills: the odd one over a long evening is forgiven, and a player who
 * goes on is thrown out. */
#define FIRE_BURST       512
#define FIRE_REFILL      12
#define PATIENCE_DEPTH   128
#define PATIENCE_REFILL  2

static bool fire_flood_drops(int peer_slot)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    const u32 now = bc_ms_now();
    u32 held = 0, spent = 0;
    if (bc_token_take(&peer->fire_bucket, FIRE_BURST, FIRE_REFILL, now, &held)) {
        if (held)
            LOG_INFO("combat", "%s: %u shots held back", peer_name(peer_slot), held);
        return false;
    }
    if (!bc_token_take(&peer->patience, PATIENCE_DEPTH, PATIENCE_REFILL, now, &spent)) {
        LOG_WARN("combat", "%s: too many shots too fast, thrown out", peer_name(peer_slot));
        bc_throw_out(peer_slot);
    }
    return true;
}

/* A limit per player on the chat a client has passed on to everyone, in the manner of the
 * one on weapon fire: a bucket CHAT_BURST deep that refills g_chat_limit a second. A quick
 * back-and-forth passes untouched; a sender who keeps on well past that simply has the extra
 * lines left unsent -- for that one sender, with no throwing-out. g_chat_limit <= 0 is off. */
#define CHAT_BURST       96
static bool chat_flood_drops(int peer_slot)
{
    if (g_chat_limit <= 0) return false;
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    u32 held = 0;
    if (bc_token_take(&peer->chat_bucket, CHAT_BURST, g_chat_limit, bc_ms_now(), &held)) {
        if (held)
            LOG_INFO("chat", "%s: %u lines held back", peer_name(peer_slot), held);
        return false;
    }
    return true;
}

static void note_start_firing(int peer_slot, const u8 *payload, int len)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    bc_firing_event_t ev;
    if (!g_registry_loaded || !peer->has_ship) return;
    if (!bc_parse_start_firing(payload, len, &ev)) return;

    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, peer->class_index);
    if (cls && ev.weapon_id == bc_tractor_system_id(&peer->ship, cls)) {
        note_tractor_start(peer_slot, cls, &ev);
        return;
    }
    if (!cls || !bc_combat_is_phaser_group(&peer->ship, cls, ev.weapon_id))
        return;

    int target_slot = find_shot_ship(ev.target_id);
    if (target_slot < 0 || target_slot == peer_slot) {
        release_phasers(peer_slot);
        return;
    }
    int target_class = 0;
    shot_ship(target_slot, &target_class);
    const bc_ship_class_t *target_cls = bc_registry_get_ship(&g_registry, target_class);
    if (!target_cls) return;

    /* A new aim at the same ship comes as another StartFiring. */
    if (peer->ship.phaser_target_id != ev.target_id) release_phasers(peer_slot);
    peer->ship.phaser_aim = hull_point(target_cls, &ev.aim);
    if (peer->ship.phaser_target_id == ev.target_id) return;
    peer->ship.phaser_target_id = ev.target_id;
    LOG_INFO("combat", "%s holds phasers on %s",
             peer_name(peer_slot), peer_name(target_slot));
}

static void note_stop_firing(int peer_slot, const u8 *payload, int len)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    bc_firing_event_t ev;
    if (!g_registry_loaded || !peer->has_ship) return;
    if (!bc_parse_stop_firing(payload, len, &ev)) return;

    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, peer->class_index);
    if (cls && ev.weapon_id == bc_tractor_system_id(&peer->ship, cls)) {
        note_tractor_stop(peer_slot);
        return;
    }
    if (peer->ship.phaser_target_id < 0) return;
    if (!cls || !bc_combat_is_phaser_group(&peer->ship, cls, ev.weapon_id))
        return;
    release_phasers(peer_slot);
    LOG_INFO("combat", "%s releases phasers", peer_name(peer_slot));
}

/* A player lowered or raised the shields, by hand or with the alert level, or
 * switched another system. */
static void note_system_switch(int peer_slot, const u8 *payload, int len)
{
    bc_peer_t *peer = &g_peers.peers[peer_slot];
    i32 id;
    bool on;
    if (!g_registry_loaded || !peer->has_ship ||
        !bc_parse_system_switch(payload, len, &id, &on)) return;

    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, peer->class_index);
    int entry = cls ? bc_ship_switch_system(&peer->ship, cls, id, on) : -1;
    if (entry < 0) return;
    if (!on && peer->ship.phaser_target_id >= 0 &&
        bc_combat_is_phaser_group(&peer->ship, cls, id))
        release_phasers(peer_slot);
    /* A weapon group has no name of its own: use its first weapon's. */
    const bc_ss_entry_t *e = &cls->ser_list.entries[entry];
    const bc_subsystem_def_t *named = bc_ship_own_part(cls, e->hp_index);
    if (!named && e->child_count > 0)
        named = bc_ship_own_part(cls, e->child_hp_index[0]);
    LOG_INFO("combat", "%s switches %s %s", peer_name(peer_slot),
             named ? named->name : "a system", on ? "on" : "off");
}

void bc_phaser_hold_step(int shooter_slot, f32 dt)
{
    bc_peer_t *shooter = &g_peers.peers[shooter_slot];
    if (shooter->ship.phaser_target_id < 0) {
        bc_combat_phaser_idle_tick(&shooter->ship, dt);
        return;
    }

    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, shooter->class_index);
    int target_slot = find_shot_ship(shooter->ship.phaser_target_id);
    int target_class = 0;
    const bc_ship_state_t *target = shot_ship(target_slot, &target_class);
    /* A dying ship is still held: the original's banks let go of what is gone, not dead. */
    if (!cls || !target || (!target->alive && target->dying_time <= 0.0f) ||
        target->object_id != shooter->ship.phaser_target_id ||
        !bc_cloak_can_fire(&shooter->ship)) {
        bc_combat_phaser_release(&shooter->ship, NULL, NULL, NULL);
        return;
    }
    /* A beam cannot follow a ship that cloaks, or one in another place. */
    if (!bc_cloak_can_fire(target) || !bc_same_place(&shooter->ship, target)) {
        release_phasers(shooter_slot);
        return;
    }

    bc_vec3_t aim = bc_combat_ship_to_world(target, shooter->ship.phaser_aim);
    /* A bank is also held back while the own sensors show nothing. */
    bool blind = !bc_ship_sees(&shooter->ship, cls);
    for (int bank = 0; bank < BC_MAX_PHASER_BANKS; bank++)
        shooter->ship.phaser_hidden[bank] = blind || bc_world_hides(
            &g_world, shooter->ship.place,
            bc_combat_bank_position(&shooter->ship, cls, bank), aim);

    bc_combat_phaser_reaches(&shooter->ship, cls, target,
        bc_registry_get_ship(&g_registry, target_class));
    f32 hits[BC_MAX_PHASER_BANKS];
    if (bc_combat_phaser_hold_tick(&shooter->ship, cls, target, dt, hits) > 0.0f)
        apply_phaser_hits(shooter_slot, target_slot, hits, NONE_PAST);
}

/* --- Torpedo callbacks, called from bc_torpedo_tick() --- */

f32 bc_torpedo_hit(const bc_torpedo_t *torpedo, i32 ship_id, bc_vec3_t point,
                   void *user_data)
{
    (void)user_data;
    int slot = find_shot_ship(ship_id);
    int class_index = 0;
    const bc_ship_state_t *ship = shot_ship(slot, &class_index);
    if (!ship) return 0.0f;

    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, class_index);
    bool traced = cls && cls->hull.known;

    /* With a hull shape the hit is judged along the step that made it, so what gets
     * through the shields reaches the hull when the torpedo does. Without one, a ship
     * that was not aimed at is hit where the torpedo met it, and one that was, where
     * it was aimed. */
    bc_vec3_t local = torpedo->aim;
    if (traced || ship_id != torpedo->target_id) local = seen_from_ship(ship, point);
    /* Whose it is when they have left: the player number, never the seat, which may be
     * somebody else's by now. Who is back under the same name has it (JOIN-22). */
    int shooter = torpedo->shooter_slot;
    i32 gone = 0;
    const i32 number = torpedo->shooter_number;
    if (shooter == 0 && bc_is_valid_player_id(number) && g_gone_scores[number].listed) {
        const int back = seat_of_name(g_gone_scores[number].name);
        if (back > 0) shooter = back;
        else gone = number;
    }
    return apply_weapon_damage(shooter, slot, torpedo->damage,
                               torpedo->damage_radius, traced ? torpedo->from : point,
                               local, WEAPON_TORPEDO, false,
                               traced ? &torpedo->pos : NULL, gone);
}

bool bc_torpedo_target(i32 target_id, bc_vec3_t aim, bc_torpedo_target_t *out,
                       void *user_data)
{
    (void)user_data;
    int slot = find_shot_ship(target_id);
    int class_index;
    const bc_ship_state_t *ship = shot_ship(slot, &class_index);
    if (!ship) return false;
    /* A respawned ship is not the one that was fired at. A dying one is homed on. */
    bool there = slot >= BC_SHIP_SLOTS || is_wreck(&g_peers.peers[slot]) ||
                 (g_peers.peers[slot].has_ship && ship->alive);
    if (!there || ship->object_id != target_id)
        return false;
    out->point = bc_combat_ship_to_world(ship, aim);
    out->vel = ship->vel;
    out->accel = ship->accel;
    out->cloaked = ship->cloak_state == BC_CLOAK_CLOAKED;
    out->place = bc_shot_place(ship);
    return true;
}

/* A planet, a sun or a rock uses a torpedo up: it hits no ship then (id -1). */
bool bc_torpedo_meet(int shooter_slot, i32 shooter_ship, u8 place, bc_vec3_t from, bc_vec3_t to,
                     i32 *out_id, bc_vec3_t *out_point, void *user_data)
{
    (void)user_data;
    bool met = nearest_ship(shooter_slot, shooter_ship, place, from, to, true, out_id, out_point);
    if (!bc_world_stops(&g_world, place, from, met ? *out_point : to, false, out_point))
        return met;
    *out_id = -1;
    return true;
}

/* The first ship on the way of a shot. It meets a ship at its shields, or at its hull
 * where they are down. A ship whose shape is not in the data is met as a ball. */
static bool nearest_ship(int shooter_slot, i32 shooter_ship, u8 place, bc_vec3_t from,
                         bc_vec3_t to, bool shot, i32 *out_id, bc_vec3_t *out_point)
{
    bc_vec3_t step = bc_vec3_sub(to, from);
    f32 len = bc_vec3_len(step);
    bc_vec3_t dir = bc_vec3_normalize(step);
    f32 nearest = len;
    bool met = false;

    for (int i = 1; i < bc_ship_slots() + BC_MAX_PLAYERS; i++) {
        const bc_ship_state_t *s;
        int class_index;
        if (i < bc_ship_slots()) {
            const bc_peer_t *p = &g_peers.peers[i];
            if (i == shooter_slot || (!is_wreck(p) && (!p->has_ship || !p->ship.alive))) continue;
            s = &p->ship;
            class_index = p->class_index;
        } else {                            /* the wrecks somebody left behind */
            s = bc_updates_left_wreck(i - bc_ship_slots(), &class_index);
            if (!s) continue;
        }
        if (s->object_id == shooter_ship ||
            !bc_places_meet(place, shot ? bc_shot_place(s) : s->place)) continue;
        const bc_ship_class_t *cls =
            bc_registry_get_ship(&g_registry, class_index);
        if (!cls) continue;

        if (cls->hull.known) {
            int facing;
            bc_vec3_t local;
            if (bc_combat_strike(s, cls, from, to, &facing, &local) ==
                BC_STRIKE_NONE) continue;
            bc_vec3_t point = bc_combat_ship_to_world(s, local);
            f32 away = bc_vec3_dist(point, from);
            if (away > nearest) continue;
            nearest = away;
            met = true;
            *out_id = s->object_id;
            *out_point = point;
            continue;
        }

        bc_vec3_t off = bc_vec3_sub(s->pos, from);
        f32 r2 = cls->bounding_extent * cls->bounding_extent;
        f32 along = bc_vec3_dot(off, dir);
        f32 miss2 = bc_vec3_dot(off, off) - along * along;
        f32 at = 0.0f;                          /* already inside */
        if (bc_vec3_dot(off, off) > r2) {
            if (along <= 0.0f || miss2 > r2) continue;
            at = along - sqrtf(r2 - miss2);
        }
        if (at > nearest) continue;
        nearest = at;
        met = true;
        *out_id = s->object_id;
        *out_point = bc_vec3_add(from, bc_vec3_scale(dir, at));
    }
    return met;
}

/* --- Collision damage --- */

/* Damage one ship in a collision. points are contact points in that ship's own
 * frame. Nobody is credited: a client never says what its ship ran into, so a
 * stock server cannot tell either. Returns false if the ship cannot be hurt. again: the
 * same contact as a tick ago, which is not worth a line each time. */
static bool apply_collision_to_ship(int victim_slot, f32 force, const bc_vec3_t *points,
                                    int point_count, bool again)
{
    bc_peer_t *victim = &g_peers.peers[victim_slot];
    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, victim->class_index);
    if (!cls) return false;
    bool wreck = is_wreck(victim);
    if (!wreck && (!victim->has_ship || !victim->ship.alive)) return false;
    if (cls->server_only) return false;     /* the starbase takes none, as in Mission5 */

    f32 hp_snap[BC_MAX_SUBSYSTEMS];
    memcpy(hp_snap, victim->ship.subsystem_hp, sizeof(hp_snap));

    f32 dmg = bc_combat_apply_collision(&victim->ship, cls, force,
                                        points, point_count);
    if (!again)
        TEL("collision.damage", victim_slot, TEL_N("force", force),
            TEL_N("contacts", point_count), TEL_N("damage", dmg),
            TEL_N("hull", victim->ship.hull_hp));
    if (dmg <= 0.0f) return false;

    /* A hole at each point of contact: the harder per point, the wider, 0.1 to 0.5. */
    f32 hard = cls->mass > 0.0f ? force / cls->mass / (f32)point_count : 0.0f;
    f32 wide = 0.1f + 0.4f * fminf(hard / 4.0f, 1.0f);
    for (int p = 0; p < point_count && !again; p++)
        bc_holes_add(victim_slot, points[p], wide, 6000.0f);

    /* Health is shown through flag 0x20. 0x29 only draws the hole, which a client
     * that saw the collision has made for itself. */
    if (victim->ship.alive)
        generate_damage_events(victim_slot, hp_snap, cls);

    if (!again)
        LOG_INFO("combat", "Collision: %s took %.1f damage, %d contact(s) (hull=%.1f)",
                 peer_name(victim_slot), dmg, point_count, victim->ship.hull_hp);

    if (wreck || victim->ship.alive) return true;

    lose_ship(victim_slot, cls, hp_snap, -1, 0, "collision");
    LOG_INFO("combat", "%s destroyed in collision", peer_name(victim_slot));
    return true;
}

void bc_ship_collided(int slot, f32 force, bc_vec3_t at, bool again)
{
    const bc_peer_t *peer = &g_peers.peers[slot];
    if (!isfinite(force) || !isfinite(bc_vec3_len(at))) return;
    const bc_vec3_t point = seen_from_ship(&peer->ship, at);
    apply_collision_to_ship(slot, force, &point, 1, again);
}

/* The hull goes, and with it the ship, to nobody: by its own player's wish, or because
 * the player has left. The rest goes as with any lost ship. */
static void scuttle(int slot)
{
    bc_peer_t *peer = &g_peers.peers[slot];
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, peer->class_index);
    if (!cls || !peer->has_ship || !peer->ship.alive) return;

    f32 hp_snap[BC_MAX_SUBSYSTEMS];
    memcpy(hp_snap, peer->ship.subsystem_hp, sizeof(hp_snap));
    bc_ship_set_hull_hp(&peer->ship, cls, 0.0f);
    peer->ship.alive = false;
    lose_ship(slot, cls, hp_snap, -1, 0,
              g_losing_a_leaver ? "player left"
              : g_uncounted_loss ? "position lost" : "self-destruct");
}

/* The original's game can end a warp with its own ship nowhere: coming out, it divides
 * the way left by the time left, and a picture that falls exactly on the end of the
 * 2 s makes that 0/0 (read from the rebuilt source and timed in two recordings, not
 * reproduced at will). It does not get the place back by itself. Another warp, another
 * ship or a new round gives it back, so the player is told first, and the ship is taken
 * only if nothing has (DIFF-32). */
#define NO_PLACE_SEC    3.0f    /* without one whole position that is a number */
#define NO_PLACE_COUNT  3       /* and so many that were not; one comes each second */
#define NO_PLACE_WAIT   20.0f   /* from the telling to the taking */
#define NO_PLACE_FIGHT_SEC 30.0f  /* a hit this shortly before it counts */

/* Whether anybody else has hurt this ship, who has left included. */
static bool anybody_hit(int slot)
{
    for (int i = 0; i < BC_MAX_PLAYERS; i++)
        if (i != slot && (g_damage_ledger[slot][i].shield_damage != 0.0f ||
                          g_damage_ledger[slot][i].hull_damage != 0.0f)) return true;
    for (int i = 0; i <= BC_LAST_PLAYER_ID; i++)
        if (g_gone_damage[slot][i] != 0.0f) return true;
    return false;
}

static bool tell_no_place(int slot)
{
    u8 chat[160];
    int len = bc_build_chat(chat, sizeof(chat), bc_player_id_of(&g_player_ids, 0), false,
                            g_world.place_count > 1
        ? "Your game lost your ship's position. Warp again, or you get a new ship in "
          "20 seconds."
        : "Your game lost your ship's position. You get a new ship in 20 seconds.");
    return len > 0 && bc_queue_reliable(slot, chat, len);
}

/* How far from where it said it would arrive a game's first position out of warp can
 * be. Its fly-in starts 700 short of there; 30 recorded arrivals stayed within 695. */
#define FLY_IN_NEAR 1000.0f

/* A game's ship out of warp is still coming in: behind where it is to arrive, on the line
 * there. Ours has flown in already and rests there meanwhile, so that the others see it
 * arrive once; one that turns off the line is taken where it is. */
static bool still_coming_in(const bc_ship_state_t *ship, bc_vec3_t pos)
{
    const bc_vec3_t to = bc_vec3_sub(pos, ship->warp_exit);
    const f32 along = bc_vec3_dot(to, ship->fwd);
    return along < -30.0f &&
           bc_vec3_len(bc_vec3_sub(to, bc_vec3_scale(ship->fwd, along))) < 100.0f;
}

/* Called for every whole position a player's game sends of its ship. */
static void lost_its_place(int slot, bool is_number)
{
    const bc_peer_t *peer = &g_peers.peers[slot];
    if (is_number || !peer->has_ship || !peer->ship.alive ||
        peer->ship.place == BC_PLACE_WARPING) {
        g_no_place[slot].count = 0;
        return;
    }
    if (!g_no_place[slot].count || g_no_place[slot].object_id != peer->ship.object_id) {
        g_no_place[slot].object_id = peer->ship.object_id;
        g_no_place[slot].count = 0;
        g_no_place[slot].since = g_game_time;
        g_no_place[slot].lost = g_game_time;
        g_no_place[slot].told = false;
    }
    g_no_place[slot].count++;

    if (!g_no_place[slot].told) {
        if (g_no_place[slot].count < NO_PLACE_COUNT ||
            g_game_time - g_no_place[slot].since < NO_PLACE_SEC) return;
        if (!tell_no_place(slot)) return;       /* again with the next position */
        g_no_place[slot].told = true;
        g_no_place[slot].since = g_game_time;
        LOG_WARN("game", "slot=%d %s: its game has lost the ship's place, told", slot,
                 peer_name(slot));
        return;
    }
    if (g_game_time - g_no_place[slot].since < NO_PLACE_WAIT) return;
    g_no_place[slot].count = 0;

    /* Who was in a fight is beaten as by the usual rule, so this dodges no loss. A hit
     * long before the warp is no fight left: the warp's end loses the place by itself. */
    const bool hit = anybody_hit(slot) &&
                     g_no_place[slot].lost - g_last_hit_time[slot] <= NO_PLACE_FIGHT_SEC;
    LOG_WARN("game", "slot=%d %s: the ship is still nowhere and is taken (%s)", slot,
             peer_name(slot), hit ? "counts, it had just been hit" : "counts for nobody");
    g_uncounted_loss = !hit;
    scuttle(slot);
    g_uncounted_loss = false;
}

/* The torpedoes of who leaves fly on, and are taken off the seat, which may have
 * somebody else in it when they arrive: each keeps its player's number, and what it
 * does is that number's (bc_torpedo_hit). */
void bc_lose_leaving_ship(int slot)
{
    for (int i = 0; i < BC_MAX_TORPEDOES; i++)
        if (g_torpedoes.torpedoes[i].shooter_slot == slot)
            g_torpedoes.torpedoes[i].shooter_slot = 0;
    g_losing_a_leaver = true;
    scuttle(slot);
    g_losing_a_leaver = false;
}

/* --- Planets, suns and nebulae --- */

/* 0x1F, as the original's host sends it to everybody when a ship comes out of warp:
 * [1f][ship:4][length:4][name of the region, its end counted]. */
static void tell_arrival(i32 ship_id, const char *region)
{
    if (!region[0]) return;         /* past the table of other maps' regions */
    u8 msg[10 + BC_MAP_NAME];
    const int len = bc_build_enter_set(msg, sizeof(msg), ship_id, region);
    if (len > 0) bc_send_to_all(msg, len, true);
}

/* With every map at once a warp often comes in through a planet: 44% of arrivals in
 * Multi2, computed for a ship coming in northward, as 861 of 866 recorded ones did. So
 * bodies take no ship while its player's own game is still flying it in, which the
 * recordings have done 4.0 to 5.0 s after it was let out, once 5.7 s; then no longer
 * than it is still inside one, and never past the limit. DIFF-30 */
#define ARRIVAL_FLOWN 8.0f
#define ARRIVAL_LIMIT 20.0f

/* False: the ship is gone. A script's ships are harmed as the players' are; stations of a
 * game without one are left out: of them only Mission5's starbase can stand in something
 * that harms it, Multi6's nebula (CONTACT-06, open). */
bool bc_world_step(int slot, f32 dt)
{
    bc_peer_t *peer = &g_peers.peers[slot];
    bc_ship_state_t *ship = &peer->ship;
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, peer->class_index);
    if (!cls || !peer->has_ship || !ship->alive) return false;
    if (slot >= BC_BASE_SLOT && !bc_script_mission_on()) return true;
    if (bc_ship_warp_tick(ship, dt)) {
        const char *region = bc_world_place_name(&g_world, ship->place);
        LOG_DEBUG("game", "slot=%d out of warp in %s", slot, region);
        tell_arrival(ship->object_id, region);
        bc_show_unseen(slot);
        if (g_all_maps) ship->bodies_spare = ARRIVAL_LIMIT;
    } else if (ship->bodies_spare > 0.0f) {
        ship->bodies_spare -= dt;
    }

    f32 hp_snap[BC_MAX_SUBSYSTEMS];
    memcpy(hp_snap, ship->subsystem_hp, sizeof(hp_snap));

    /* Nobody gets points for this, and it does not matter whether collisions hurt. */
    const bc_body_t *body = bc_world_touched(&g_world, ship, cls);
    if (!body && ship->bodies_spare <= ARRIVAL_LIMIT - ARRIVAL_FLOWN)
        ship->bodies_spare = 0.0f;      /* flown in, and clear */
    const bool spared = ship->bodies_spare > 0.0f;
    if (body && !spared && ship->arriving <= 0.0f) {
        LOG_INFO("combat", "%s flew into %s", peer_name(slot), body->name);
        bc_ship_set_hull_hp(ship, cls, 0.0f);
        ship->alive = false;
        lose_ship(slot, cls, hp_snap, -1, 0, "flew into a body");
        return false;
    }

    bool hurt = false;
    for (int i = 0; i < bc_world_sources(&g_world); i++) {
        f32 shields, hull;
        const bool burns = bc_world_burn(&g_world, i, ship, cls, &shields, &hull);
        if (spared && i < g_world.body_count) hull = 0.0f;     /* shields only */
        if (burns &&
            bc_combat_apply_burn(ship, cls, shields * dt, hull * dt)) hurt = true;
    }
    if (ship->alive) {
        if (hurt) generate_damage_events(slot, hp_snap, cls);
        return true;
    }
    LOG_INFO("combat", "%s burned up", peer_name(slot));
    lose_ship(slot, cls, hp_snap, -1, 0, "burned up");
    return false;
}

/* Farthest apart two hulls may be for a collision report naming both ships */
#define COLLISION_MAX_GAP 26.0f

/* Damage the ship a collision report is about, its target. The other ship is
 * hurt by its own client's report. A client grinding along something reports
 * again and again, and every report counts, as on a stock server.
 * Returns NULL when it did damage, otherwise why not. */
static const char *apply_collision_report(int peer_slot, bc_peer_t *peer,
                                          const bc_collision_event_t *cev)
{
    if (!isfinite(cev->collision_force)) {
        LOG_WARN("combat", "slot=%d non-finite collision force dropped", peer_slot);
        return "ignored: bad force";
    }

    /* Ownership: sender must control source or target */
    i32 sender_oid = peer->has_ship ? peer->ship.object_id : peer->object_id;
    bool sender_is_target = (sender_oid == cev->target_object_id);
    if (!sender_is_target && sender_oid != cev->source_object_id) {
        LOG_WARN("combat", "slot=%d collision ownership fail "
                 "(sender=%d src=%d tgt=%d)",
                 peer_slot, sender_oid,
                 cev->source_object_id, cev->target_object_id);
        return "ignored: not the sender's ship";
    }
    if (!sender_is_target) return "ignored: the other ship reports this one";

    int target_slot = find_hit_ship(cev->target_object_id);
    int source_slot = cev->source_object_id != 0
                    ? find_hit_ship(cev->source_object_id) : -1;
    if (target_slot < 0) return "ignored: unknown ship";

    const bc_ship_state_t *ship = &g_peers.peers[target_slot].ship;
    const bc_ship_class_t *cls =
        bc_registry_get_ship(&g_registry, g_peers.peers[target_slot].class_index);
    if (!cls) return "ignored: unknown ship";

    if (bc_dock_inside(target_slot) || (source_slot >= 0 && bc_dock_inside(source_slot)))
        return "ignored: at the dock";

    /* Nothing rams across places, or on the way between them. */
    if (!bc_same_place(ship, source_slot >= 0 ? &g_peers.peers[source_slot].ship : ship))
        return "ignored: in another place";

    if (source_slot >= 0) {
        const bc_peer_t *source = &g_peers.peers[source_slot];
        const bc_ship_class_t *other =
            bc_registry_get_ship(&g_registry, source->class_index);
        f32 gap = bc_vec3_dist(source->ship.told.pos, ship->told.pos) - cls->radius -
                  (other ? other->radius : 0.0f);
        if (gap >= COLLISION_MAX_GAP) {
            LOG_WARN("combat", "slot=%d collision proximity fail (gap=%.0f)",
                     peer_slot, gap);
            return "ignored: ships too far apart";
        }
    }

    /* Clamp to reject implausible client values. Largest ship masses are
     * hundreds; 100000 keeps real collisions and blocks exploit spikes. */
    f32 force = cev->collision_force;
    if (force < 0.0f) force = 0.0f;
    if (force > 100000.0f) force = 100000.0f;

    /* No contacts, or one without a direction: assume ahead. */
    int count = cev->contact_count;
    if (count > BC_COLLISION_MAX_CONTACTS) count = BC_COLLISION_MAX_CONTACTS;
    bc_vec3_t ahead = { 0.0f, cls->bounding_extent, 0.0f };
    bc_vec3_t points[BC_COLLISION_MAX_CONTACTS];
    points[0] = ahead;
    for (int i = 0; i < count; i++) {
        const bc_hull_point_t *c = &cev->contacts[i];
        bool no_direction = c->dir_x == 0 && c->dir_y == 0 && c->dir_z == 0;
        points[i] = no_direction ? ahead : hull_point(cls, c);
    }
    return apply_collision_to_ship(target_slot, force, points,
                                   count > 0 ? count : 1, false) ? NULL : "no damage";
}

/* A warp to another place of the map. The message names the region's script, as
 * "Systems.Albirea.Albirea1", and after it come the place to arrive and the warp time.
 * The event filter has seen that the length fits the name. */
/* A phaser beam on a ship in the warp set ends a stock game: that set has no proximity
 * manager, and the beam asks it what it hits without looking (PhaserBank::RetargetBeam).
 * The original passes fire orders on all through a warp; while the guard is on we don't,
 * and what is firing from or at a ship that warps is told to stop. DIFF-47. */
static struct { i32 system, at; } g_fired[BC_SHIP_SLOTS];

static bool ship_warping(int slot)
{
    const bc_peer_t *p = &g_peers.peers[slot];
    return p->has_ship && p->ship.alive && p->ship.place == BC_PLACE_WARPING;
}

/* Keeps what was ordered to fire; false where the order is not to be passed on. */
static bool beam_may_go_on(int shooter, const u8 *payload, int len)
{
    bc_firing_event_t ev;
    if (!g_warp_beam_guard || !bc_parse_start_firing(payload, len, &ev)) return true;
    g_fired[shooter].system = ev.weapon_id;
    g_fired[shooter].at = ev.target_id;
    const int target = find_hit_ship(ev.target_id);
    return !ship_warping(shooter) && !(target >= 0 && ship_warping(target));
}

static void stop_beams_of_warp(int warper)
{
    if (!g_warp_beam_guard) return;
    const i32 ship = g_peers.peers[warper].ship.object_id;
    for (int i = 0; i < BC_SHIP_SLOTS; i++) {
        if (!g_fired[i].system || (i != warper && g_fired[i].at != ship)) continue;
        u8 msg[32];
        const int n = bc_build_stop_firing(msg, sizeof(msg), g_fired[i].system);
        /* to its owner as well: their game draws the beam too */
        if (n > 0) bc_send_to_all(msg, n, true);
        g_fired[i].system = 0;
    }
}

bool bc_server_beam(int slot, i32 system, i32 target_id)
{
    if (!g_warp_beam_guard) return true;
    const int target = find_hit_ship(target_id);
    if (ship_warping(slot) || (target >= 0 && ship_warping(target))) return false;
    g_fired[slot].system = system;
    g_fired[slot].at = target_id;
    return true;
}

bool bc_server_warp_ship(int slot, const char *module, int to, bc_vec3_t at, bc_vec3_t fwd,
                         bc_vec3_t up, f32 seconds)
{
    bc_peer_t *p = &g_peers.peers[slot];
    if (slot < BC_BASE_SLOT || slot >= bc_ship_slots() || !p->has_ship || !p->ship.alive ||
        ship_warping(slot)) return false;
    const char *dot = strrchr(module, '.'), *region = dot ? dot + 1 : module;
    if (to < 0) to = bc_world_visit(&g_world, region, (int)strlen(region));
    u8 msg[192];
    const int len = to < 0 || to == BC_PLACE_WARPING ? 0 : bc_build_start_warp(msg, sizeof(msg), p->ship.object_id, module, at, seconds);
    if (len <= 0) return false;
    stop_beams_of_warp(slot);                   /* before any game puts it into warp */
    bc_ship_warp(&p->ship, (u8)to, seconds);
    p->ship.told.pos = at;
    p->ship.told.fwd = fwd;
    p->ship.told.up = up;
    p->ship.told.speed = 0.0f;
    p->ship.speed = 0.0f;
    bc_send_to_all(msg, len, true);
    LOG_DEBUG("game", "slot=%d warps to %s", slot, region);
    return true;
}

bool bc_server_warp_step(int slot, f32 dt)
{
    bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    if (!g_peers.peers[slot].has_ship || !ship->alive) return false;
    const bool on_the_way = ship->place == BC_PLACE_WARPING;
    if (bc_ship_warp_tick(ship, dt)) {
        LOG_DEBUG("game", "slot=%d out of warp in %s", slot,
                  bc_world_place_name(&g_world, ship->place));
        tell_arrival(ship->object_id, bc_world_place_name(&g_world, ship->place));
        bc_show_unseen(slot);
    }
    return on_the_way;
}

static void note_warp(int slot, bc_peer_t *peer, const u8 *payload, int len)
{
    if (len < 34 || !peer->has_ship || len != 34 + payload[17]) return;
    const char *name = (const char *)payload + 18;
    int from = payload[17];
    while (from > 0 && name[from - 1] != '.') from--;
    const int to = bc_world_visit(&g_world, name + from, payload[17] - from);
    if (to < 0) return;
    f32 warp_time;
    memcpy(&warp_time, payload + len - 4, sizeof(warp_time));
    const bool was_warping = ship_warping(slot);
    bc_ship_warp(&peer->ship, (u8)to, warp_time);
    if (!was_warping) stop_beams_of_warp(slot);       /* once per warp */
    /* Before the warp time, where to arrive: the exit point, three floats. */
    bc_vec3_t exit;
    memcpy(&exit.x, payload + len - 16, sizeof(exit.x));
    memcpy(&exit.y, payload + len - 12, sizeof(exit.y));
    memcpy(&exit.z, payload + len - 8, sizeof(exit.z));
    if (isfinite(exit.x) && isfinite(exit.y) && isfinite(exit.z) &&
        fabsf(exit.x) < BC_POS_LIMIT && fabsf(exit.y) < BC_POS_LIMIT &&
        fabsf(exit.z) < BC_POS_LIMIT) {
        peer->ship.warp_exit = exit;
        peer->ship.warp_exit_given = true;
    }
    LOG_DEBUG("game", "slot=%d warps to %s", slot, bc_world_place_name(&g_world, (u8)to));
}

/* The place a new ship starts in. Players' are all in the first; captains start where
 * people are, which with every map at once can be another. */
static u8 place_of_create(const u8 *payload, int len)
{
    int at = 47;                                    /* the ship's name, then the region */
    if (at < len) at += 1 + payload[at];
    if (at >= len || at + 1 + payload[at] > len) return 0;
    const int place = bc_world_place(&g_world, (const char *)payload + at + 1, payload[at]);
    return place > 0 ? (u8)place : 0;
}

static void handle_collision_effect(int peer_slot, bc_peer_t *peer,
                                    const u8 *payload, int payload_len)
{
    bc_collision_event_t cev;
    if (!bc_parse_collision_effect(payload, payload_len, &cev)) {
        LOG_WARN("game", "slot=%d failed to parse CollisionEffect", peer_slot);
        return;
    }
    TEL("collision.report", peer_slot, TEL_N("force", cev.collision_force),
        TEL_N("contacts", cev.contact_count), TEL_N("target_object", cev.target_object_id),
        TEL_N("source_object", cev.source_object_id));
    if (!bc_track_active()) {
        apply_collision_report(peer_slot, peer, &cev);
        return;
    }

    /* Slots first: a destroyed ship can no longer be found by object id. */
    i32 ids[2] = { cev.target_object_id, cev.source_object_id };
    int slots[2];
    f32 hull[2] = { 0.0f, 0.0f }, shields[2] = { 0.0f, 0.0f };
    for (int i = 0; i < 2; i++) {
        slots[i] = ids[i] != 0 ? find_hit_ship(ids[i]) : -1;
        if (slots[i] < 0) continue;
        hull[i] = g_peers.peers[slots[i]].ship.hull_hp;
        shields[i] = total_shields(&g_peers.peers[slots[i]].ship);
    }

    const char *problem = apply_collision_report(peer_slot, peer, &cev);

    char contacts[256] = "";
    size_t used = 0;
    for (int c = 0; c < (int)cev.contact_count && c < BC_COLLISION_MAX_CONTACTS; c++) {
        int n = snprintf(contacts + used, sizeof(contacts) - used, " %d,%d,%d/%d",
                         cev.contacts[c].dir_x, cev.contacts[c].dir_y,
                         cev.contacts[c].dir_z, cev.contacts[c].distance);
        if (n < 0 || (size_t)n >= sizeof(contacts) - used) break;
        used += (size_t)n;
    }

    char detail[512];
    for (int i = 0; i < 2; i++) {
        if (slots[i] < 0) continue;
        const bc_ship_state_t *ship = &g_peers.peers[slots[i]].ship;
        snprintf(detail, sizeof(detail),
                 "%s; from player %d; force %.2f; hull -%.1f; shields -%.1f; "
                 "other 0x%08X; %d contacts%s",
                 problem ? problem : "applied", peer_slot - 1,
                 (double)cev.collision_force, (double)(hull[i] - ship->hull_hp),
                 (double)(shields[i] - total_shields(ship)),
                 (unsigned)ids[1 - i], (int)cev.contact_count, contacts);
        bc_track_peer(slots[i], "hit", detail);
    }
}

static i32 system_of_type(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                          const char *type)
{
    for (int i = 0; i < cls->subsystem_count; i++)
        if (strcmp(cls->subsystems[i].type, type) == 0) return ship->subsys_obj_id[i];
    return 0;
}

/* The original's host switches its own copy of the cloaking device as the owner does,
 * and tells everybody at once. Without that the others learn of a cloak with the next
 * update of the ship, and their beams go on hitting it until then. */
static void announce_switch(i32 system_id, bool on)
{
    u8 msg[32];
    int len = system_id ? bc_build_system_switch(msg, sizeof(msg), system_id, on) : -1;
    if (len > 0) bc_send_to_all(msg, len, true);
}

/* A cloak takes the shields down and a decloak brings them back, whatever they were. */
void bc_cloak_switches_shields(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                               bool on)
{
    if (bc_shields_switched_on(ship, cls) == on) return;
    i32 id = system_of_type(ship, cls, "shield");
    if (bc_ship_switch_system(ship, cls, id, on) >= 0) announce_switch(id, on);
}

/* Cloaks and decloaks, one tick of it. A ship of the server's has no owner to say that it
 * came out of its cloak for want of power. */
void bc_cloak_run(int slot, const bc_ship_class_t *cls, f32 dt)
{
    bc_ship_state_t *ship = &g_peers.peers[slot].ship;
    int shields = bc_cloak_step(ship, cls, bc_powered_efficiency(ship, cls, "cloak"), dt);
    if (shields) bc_cloak_switches_shields(ship, cls, shields > 0);
    if (slot >= BC_BASE_SLOT && ship->cloak_state == BC_CLOAK_DECLOAKING && !ship->cloak_waiting)
        ship->cloak_requested = false;
}

/* Follow the owner's cloak bit. Stock clients report cloaking only this way. */
static void apply_owner_cloak(int peer_slot, bc_peer_t *peer,
                              const bc_ship_class_t *cls,
                              const bc_state_update_t *su)
{
    bc_ship_state_t *ship = &peer->ship;
    if (!cls->can_cloak || !ship->alive) return;

    if (su->cloaked != ship->cloak_said) {
        bool never_began = false;
        if (!su->cloaked) {
            never_began = !bc_cloak_cancel(ship);
        } else if (bc_cloak_disabled(ship, cls)) {
            /* The owner's bit is the device's switch, which goes on whatever its state.
             * As on the original: the others are told, the shields stay as they are,
             * and the ship cloaks once the device is repaired (bc_cloak_resume). */
            ship->cloak_requested = ship->cloak_said = ship->cloak_waiting = true;
            ship->cloak_began = false;
            announce_switch(system_of_type(ship, cls, "cloak"), true);
            return;
        } else if (!bc_cloak_ask(ship, cls)) {
            LOG_DEBUG("game", "slot=%d cloak refused (state=%d)",
                      peer_slot, ship->cloak_state);
            return;
        }
        ship->cloak_requested = ship->cloak_said = su->cloaked;
        announce_switch(system_of_type(ship, cls, "cloak"), su->cloaked);
        /* Back already if the server saw the cloak end before the owner said so. */
        /* A cloak still to start switches them off when it does (main loop). */
        if (su->cloaked ? !ship->cloak_pending
                        : !never_began && bc_cloak_shields_active(ship))
            bc_cloak_switches_shields(ship, cls, !su->cloaked);
        LOG_DEBUG("game", "slot=%d %s", peer_slot,
                  su->cloaked ? "cloaking" : "decloaking");
    }
}

/* A client fires only once it is decloaking, but the shot can get here ahead of the word
 * that it is. Then the shot is that word, for the other players too: who fires is seen,
 * until its owner has said that it is not cloaked and then that it is again. */
static void show_who_fires(bc_ship_state_t *ship)
{
    if (bc_cloak_can_fire(ship)) return;
    bc_cloak_stop(ship);
    ship->cloak_requested = false;
}

/* Handle inbound owner StateUpdate (0x1C) as server input only.
 * Downstream 0x1C stream is generated server-side in server_updates.c. */
/* Two players may not have the same name: as in the original, the later one gets a
 * number added, and is told so with the settings. */
static bool name_taken(int slot, const char *name)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        const bc_peer_t *other = &g_peers.peers[i];
        if (i == slot || other->state == PEER_EMPTY) continue;
        const char *a = name, *b = other->name;
        while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { a++; b++; }
        if (*a == *b) return true;
    }
    return false;
}

static void make_name_unique(int slot)
{
    bc_peer_t *peer = &g_peers.peers[slot];
    char asked[sizeof(peer->name)], number[8];
    snprintf(asked, sizeof(asked), "%s", peer->name);
    snprintf(peer->asked_name, sizeof(peer->asked_name), "%s", asked);
    for (int n = 1; name_taken(slot, peer->name); n++) {
        /* A name at its longest keeps all its letters and takes one digit more. */
        int digits = snprintf(number, sizeof(number), "%d", n % 1000);
        snprintf(peer->name, sizeof(peer->name), "%.*s%s", (int)sizeof(peer->name) - 1 - digits, asked, number);
        peer->renamed = true;
    }
    if (peer->renamed)
        LOG_INFO("net", "slot=%d the name %s is taken, now %s", slot, asked, peer->name);
}

/* How late a whole position may be before it counts as lost, seconds. */
#define WHOLE_POSITION_SLACK 0.05f

/* Whether a part of an update is news: updates may arrive out of order, and each part
 * has its own time. */
static bool newer(f32 *last, f32 time)
{
    if (time <= *last) return false;
    *last = time;
    return true;
}

static void handle_state_update_input(int peer_slot, bc_peer_t *peer,
                                      const u8 *payload, int payload_len)
{
    /* A burning ship still drifts, and its client still says where. */
    if (peer->state != PEER_REFUSED && g_registry_loaded &&
        (peer->has_ship || peer->ship.dying_time > 0.0f)) {
        const bc_ship_class_t *cls =
            bc_registry_get_ship(&g_registry, peer->class_index);
        bc_state_update_t su;
        if (bc_parse_state_update(payload, payload_len, &su)) {
            /* Validate before mutating authoritative ship state:
             *  1. The update must target the sender's *current* ship object
             *     (reject stale/pre-respawn packets or spoofs for another
             *     object), and
             *  2. all decoded floats indicated by the dirty flags must be
             *     finite (reject NaN/Inf that would corrupt the transform).
             * If any check fails, skip BOTH the mutation and the downstream
             * power-state apply so bad data is neither stored nor relayed. */
            if (su.object_id != peer->ship.object_id) {
                LOG_DEBUG("state",
                          "slot=%d StateUpdate object_id=0x%08x != ship 0x%08x dropped",
                          peer_slot, (unsigned)su.object_id,
                          (unsigned)peer->ship.object_id);
                return;
            }
            if (su.dirty & 0x01)
                lost_its_place(peer_slot, isfinite(su.pos_x) && isfinite(su.pos_y) &&
                                          isfinite(su.pos_z));
            if (((su.dirty & 0x01) &&
                    (!isfinite(su.pos_x) || !isfinite(su.pos_y) || !isfinite(su.pos_z) ||
                     fabsf(su.pos_x) >= BC_POS_LIMIT || fabsf(su.pos_y) >= BC_POS_LIMIT ||
                     fabsf(su.pos_z) >= BC_POS_LIMIT)) ||
                ((su.dirty & 0x02) &&
                    (!isfinite(su.delta_x) || !isfinite(su.delta_y) || !isfinite(su.delta_z))) ||
                ((su.dirty & 0x04) &&
                    (!isfinite(su.fwd_x) || !isfinite(su.fwd_y) || !isfinite(su.fwd_z))) ||
                ((su.dirty & 0x08) &&
                    (!isfinite(su.up_x) || !isfinite(su.up_y) || !isfinite(su.up_z))) ||
                ((su.dirty & 0x10) && !isfinite(su.speed))) {
                LOG_DEBUG("state",
                          "slot=%d StateUpdate non-finite float dropped",
                          peer_slot);
                return;
            }
            /* Every whole position a client sends carries a checksum of its ship's
             * figures, and the original's host throws out a player whose does not fit
             * its own. Ours knows the figure per class; a class without one, as of a
             * mod, is not checked. */
            if (su.has_data_checksum && cls) {
                if (su.data_checksum != peer->data_checksum_seen) {
                    peer->data_checksum_seen = su.data_checksum;
                    LOG_DEBUG("state", "slot=%d ship data checksum 0x%04x, species %u",
                              peer_slot, (unsigned)su.data_checksum,
                              (unsigned)cls->species_id);
                }
                if (cls->data_checksum && su.data_checksum != cls->data_checksum) {
                    LOG_WARN("state", "slot=%d flies a %s with changed figures "
                             "(0x%04x, not 0x%04x): thrown out", peer_slot, cls->name,
                             (unsigned)su.data_checksum, (unsigned)cls->data_checksum);
                    bc_throw_out(peer_slot);
                    return;
                }
            }
            /* The server's copy flies after this, see bc_ship_follow_tick() */
            f32 time = su.game_time;
            if (!isfinite(time)) return;
            /* Just out of warp its game says (0,0,0) for some seconds, or a slow one
             * still where it was: the server flies the ship in itself until the game
             * says a whole position where the fly-in can be, at its end or off its line.
             * Offsets wait for that. */
            const bool arriving = peer->ship.fly_left > 0.0f;
            const bool nowhere = arriving &&
                !((su.dirty & 0x01) &&
                  (su.pos_x != 0.0f || su.pos_y != 0.0f || su.pos_z != 0.0f) &&
                  bc_vec3_len(bc_vec3_sub((bc_vec3_t){ su.pos_x, su.pos_y, su.pos_z },
                                          peer->ship.warp_exit)) <= FLY_IN_NEAR &&
                  !still_coming_in(&peer->ship,
                                   (bc_vec3_t){ su.pos_x, su.pos_y, su.pos_z }));
            /* A whole position comes every second. If one is lost, the offsets that
             * follow start from about where the ship must have been. */
            if (peer->ship.fly_left <= 0.0f &&
                !(su.dirty & 0x01) && peer->ship.told.whole_time >= 0.0f &&
                time - peer->ship.told.whole_time > 1.0f + WHOLE_POSITION_SLACK &&
                time - peer->ship.told.guess_time > 1.0f + WHOLE_POSITION_SLACK) {
                peer->ship.pos_ref = peer->ship.told.pos;
                peer->ship.told.guess_time = time;
            }
            if (nowhere) {
                /* nothing to take over */
            } else if (su.dirty & 0x01) {
                if (newer(&peer->ship.told.whole_time, time)) {
                    peer->ship.told.pos_time = time;
                    peer->ship.told.pos = (bc_vec3_t){ su.pos_x, su.pos_y, su.pos_z };
                    peer->ship.pos_ref = peer->ship.told.pos;
                    /* Its game has it flying: from here on the copy is where it is. */
                    if (peer->ship.fly_left > 0.0f) {
                        peer->ship.fly_left = 0.0f;
                        peer->ship.pos = peer->ship.told.pos;
                        peer->ship.vel = (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
                    }
                }
            } else if ((su.dirty & 0x02) && newer(&peer->ship.told.pos_time, time)) {
                /* Offset from the last absolute position, not from the last
                 * update: adding them up would send the ship flying ahead. */
                bc_vec3_t offset = { su.delta_x, su.delta_y, su.delta_z };
                peer->ship.told.pos = bc_vec3_add(peer->ship.pos_ref, offset);
            }
            if ((su.dirty & 0x04) && newer(&peer->ship.told.fwd_time, time)) {
                peer->ship.told.fwd.x = su.fwd_x;
                peer->ship.told.fwd.y = su.fwd_y;
                peer->ship.told.fwd.z = su.fwd_z;
            }
            if ((su.dirty & 0x08) && newer(&peer->ship.told.up_time, time)) {
                peer->ship.told.up.x = su.up_x;
                peer->ship.told.up.y = su.up_y;
                peer->ship.told.up.z = su.up_z;
            }
            /* They came in one byte an axis, a little off a right angle and length 1. */
            if (su.dirty & 0x0C) 
                square_axes(&peer->ship.told.fwd, &peer->ship.told.up);
            if ((su.dirty & 0x10) && newer(&peer->ship.told.speed_time, time)) {
                peer->ship.told.speed = su.speed;
            }
            if (cls && su.has_cloak) apply_owner_cloak(peer_slot, peer, cls, &su);

            /* The owner's power sliders. The other players see them in the health
             * updates. */
            for (int n = 0; cls && n < su.power_count; n++) {
                int at = su.power[n].index;
                if (at >= 0 && at < BC_SS_MAX_ENTRIES &&
                    newer(&peer->ship.power_time[at], time) &&
                    bc_ship_set_power(&peer->ship, cls, su.power[n].index,
                                      su.power[n].percent))
                    LOG_DEBUG("power", "slot=%d system %d set to %d%%", peer_slot,
                              su.power[n].index, su.power[n].percent);
            }
        } else {
            LOG_DEBUG("state", "slot=%d malformed StateUpdate dropped",
                      peer_slot);
        }
    } else {
        /* Server is authoritative for downstream 0x1C shape/cadence.
         * Never forward owner payload bytes verbatim. */
        if (payload_len > 0 && payload[0] == BC_OP_STATE_UPDATE) {
            LOG_TRACE("state", "slot=%d StateUpdate absorbed (no registry/ship)",
                      peer_slot);
        }
    }
}

/* --- Game message dispatch --- */

/* True the first time a player is dropped for this kind of message, to say so once. */
static bool first_drop(int peer_slot, u8 opcode)
{
    static struct { i32 player; u64 told; } warned[BC_MAX_PLAYERS];
    i32 player = bc_player_id_of(&g_player_ids, peer_slot);
    if (warned[peer_slot].player != player) {
        warned[peer_slot].player = player;
        warned[peer_slot].told = 0;
    }
    bool first = !(warned[peer_slot].told & (u64)1 << (opcode & 63));
    warned[peer_slot].told |= (u64)1 << (opcode & 63);
    return first;
}

/* A client announces its ship, with a header that can be read, and creates nothing else:
 * no stock client sent 0x02 in 129 recorded games. Anything else would be kept as its
 * ship and passed on with none of the checks a ship gets. */
static bool creates_unreadably(int peer_slot, const u8 *payload, int len)
{
    bc_ship_blob_header_t ship;
    if (payload[0] != BC_OP_OBJ_CREATE && payload[0] != BC_OP_OBJ_CREATE_TEAM) return false;
    if (payload[0] == BC_OP_OBJ_CREATE_TEAM && len >= 3 &&
        bc_parse_ship_blob_header(payload + 3, len - 3, &ship))
        return false;
    if (first_drop(peer_slot, payload[0]))
        LOG_WARN("cheat", "slot=%d sent 0x%02X that announces no ship, dropped (said once)",
                 peer_slot, payload[0]);
    return true;
}

/* A player's ships, torpedoes and systems have numbers from the player's own range, the
 * seat's. Over 129 recorded games no stock client went outside it to create a ship or to
 * fire. It does to switch another ship's system (0x0A) or stop its beams (0x08), so those
 * are passed on as the original passes them. */
static bool names_anothers(int peer_slot, const u8 *payload, int len)
{
    int at;
    switch (payload[0]) {
    case BC_OP_OBJ_CREATE_TEAM: at = 7; break;          /* the new ship */
    case BC_OP_START_FIRING:    at = 13; break;         /* the weapon system */
    /* What the event is for: the original sends these for the player's own ship only */
    case BC_OP_STOP_FIRING_AT:
    case BC_OP_START_CLOAK:
    case BC_OP_STOP_CLOAK:
    case BC_OP_START_WARP:
    case BC_OP_REPAIR_PRIORITY:
    case BC_OP_SET_PHASER_LEVEL:
    case BC_OP_TORP_TYPE_CHANGE: at = 13; break;
    case BC_OP_TORPEDO_FIRE:
    case BC_OP_PULSE_FIRE:      at = 1; break;          /* the weapon */
    default: return false;
    }
    if (len < at + 4) return false;
    u32 id = (u32)payload[at] | (u32)payload[at + 1] << 8 |
             (u32)payload[at + 2] << 16 | (u32)payload[at + 3] << 24;
    if (bc_object_id_to_slot((i32)id) == peer_slot - 1) return false;

    if (first_drop(peer_slot, payload[0])) {
        LOG_WARN("cheat", "slot=%d sent 0x%02X with 0x%08X, not a number of its own, "
                 "dropped (said once)", peer_slot, payload[0], id);
    }
    return true;
}

/* The ship a player had before the present one: a late message may still name it. */
static u32 g_earlier_ship[BC_MAX_PLAYERS];

/* Every ship there is or was just now: players', the ones before, wrecks, the server's. */
static bool a_ships_number(u32 id)
{
    if (!id) return false;
    if (bc_server_ship_slot((i32)id) >= 0) return true;
    for (int i = 1; i < BC_MAX_PLAYERS; i++)
        if (id == (u32)g_peers.peers[i].object_id ||
            id == (u32)g_peers.peers[i].ship.object_id || id == g_earlier_ship[i])
            return true;
    for (int i = 0; i < bc_ship_slots(); i++)
        if (id == (u32)g_wrecks[i].object_id) return true;
    return false;
}

/* A ship's systems are numbered close above it. A range rather than the data's list, so
 * that a ship whose numbering the data does not say is not refused. */
static u32 system_numbers(void)
{
    int last = 0x3f;                            /* no stock ship needs more */
    for (int i = 0; g_registry_loaded && i < g_registry.ship_count; i++) {
        int one = bc_ship_last_part(&g_registry.ships[i]);
        if (one > last) last = one;
    }
    return (u32)last + 1;
}

/* A state message must name a system of a ship, the sender's or another's. */
static bool states_no_system(int peer_slot, const u8 *payload, int len)
{
    if (payload[0] != BC_OP_SUBSYS_STATUS || len < 17) return false;
    u32 id = (u32)payload[13] | (u32)payload[14] << 8 |
             (u32)payload[15] << 16 | (u32)payload[16] << 24;
    if (!a_ships_number(id)) {
        u32 range = system_numbers();
        for (u32 below = 1; below < range && below < id; below++)
            if (a_ships_number(id - below)) return false;
    }
    if (first_drop(peer_slot, payload[0]))
        LOG_WARN("cheat", "slot=%d sent 0x%02X naming no system of a ship, "
                 "dropped (said once)", peer_slot, payload[0]);
    return true;
}

/* A shot is passed on only if it names a weapon of its kind, on the sender's ship or on
 * the one before it. Where that cannot be known, the shot passes. */
typedef struct {
    u32 ship;                                   /* 0: nothing known */
    int count;
    u32 number[BC_MAX_SUBSYSTEMS];
    const char *type[BC_MAX_SUBSYSTEMS];
} numbered_ship_t;

static numbered_ship_t g_before[BC_MAX_PLAYERS];

/* Whether the data says how a client numbers this ship's systems. A mod's may not, and
 * then ours are a guess. */
static bool numbers_known(const bc_ship_class_t *cls)
{
    for (int i = 0; i < cls->ser_list.count; i++) {
        const bc_ss_entry_t *e = &cls->ser_list.entries[i];
        if (!e->part) return false;
        for (int c = 0; c < e->child_count; c++)
            if (!e->child_part[c]) return false;
    }
    return cls->ser_list.count > 0;
}

/* The original never gives "tell the others when I am switched" a first value for
 * shields, tractor beams, tubes, pulse weapons, sensors or cloak (PoweredSubsystem's
 * constructor): a new ship's game may keep its first switch to itself. Any 0x0A about a
 * system sets it, and switches nothing that already is as it says. So with
 * --mend-first-switch a new ship's owner is told back the state its own ship message
 * gave each system. Not the cloak: "off" arriving after its owner began to cloak would
 * decloak it on that one screen, and everybody learns of a cloak from the ship's
 * updates anyway. */
#define MEND_ECHO_MS 10000u
static struct { u32 ship, at_ms; } g_mended[BC_MAX_PLAYERS];

static bool tell_switch(int peer_slot, i32 system_id, bool on)
{
    u8 msg[32];
    int n = bc_build_system_switch(msg, sizeof(msg), system_id, on);
    return n > 0 && bc_queue_reliable(peer_slot, msg, n);
}

static void mend_first_switch(int peer_slot, const u8 *state, int len)
{
    const bc_peer_t *peer = &g_peers.peers[peer_slot];
    const bc_ship_class_t *cls;
    i8 on[BC_SS_MAX_ENTRIES];
    int told = 0, off = 0;

    g_mended[peer_slot].ship = 0;
    if (!g_mend_first_switch || peer->captain || !peer->has_ship) return;
    cls = bc_registry_get_ship(&g_registry, peer->class_index);
    /* With numbers that are a guess, another system could be switched */
    if (!cls || !numbers_known(cls) || !bc_ship_spawn_switches(cls, state, len, on)) return;
    for (int i = 0; i < cls->ser_list.count && i < BC_SS_MAX_ENTRIES; i++) {
        i32 id = peer->ship.subsys_obj_id[cls->ser_list.entries[i].hp_index];
        if (strcmp(cls->subsystems[cls->ser_list.entries[i].hp_index].type, "cloak") == 0)
            continue;
        if (on[i] < 0 || !id || !tell_switch(peer_slot, id, on[i] != 0)) continue;
        told++;
        off += !on[i];
    }
    g_mended[peer_slot].ship = (u32)peer->ship.object_id;
    g_mended[peer_slot].at_ms = bc_ms_now();
    LOG_DEBUG("game", "slot=%d told its new ship's %d switches, %d of them off", peer_slot,
              told, off);
}

/* A switch the owner made while ours were on their way may have been undone by them on
 * the owner's screen. Told back, it stands again; where nothing undid it, this changes
 * nothing. */
static void echo_early_switch(int peer_slot, const u8 *payload, int len)
{
    const bc_peer_t *peer = &g_peers.peers[peer_slot];
    const bc_ship_class_t *cls;
    i32 id;
    bool on;
    if (!g_mended[peer_slot].ship || !peer->has_ship ||
        g_mended[peer_slot].ship != (u32)peer->ship.object_id ||
        bc_ms_now() - g_mended[peer_slot].at_ms > MEND_ECHO_MS ||
        !bc_parse_system_switch(payload, len, &id, &on)) return;
    cls = bc_registry_get_ship(&g_registry, peer->class_index);
    if (!cls) return;
    for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++)
        if (id && peer->ship.subsys_obj_id[i] == id) {
            if (i < cls->subsystem_count && strcmp(cls->subsystems[i].type, "cloak") == 0)
                return;                              /* never told, so not undone */
            tell_switch(peer_slot, id, on);
            return;
        }
}

static void note_numbers(const bc_peer_t *peer, numbered_ship_t *out)
{
    const bc_ship_class_t *cls;
    memset(out, 0, sizeof(*out));
    if (!g_registry_loaded || !peer->ship.object_id || peer->class_index < 0) return;
    out->ship = (u32)peer->ship.object_id;
    cls = bc_registry_get_ship(&g_registry, peer->class_index);
    if (!cls || !numbers_known(cls)) return;
    out->count = cls->subsystem_count < BC_MAX_SUBSYSTEMS ? cls->subsystem_count
                                                          : BC_MAX_SUBSYSTEMS;
    for (int i = 0; i < out->count; i++) {
        out->number[i] = (u32)peer->ship.subsys_obj_id[i];
        out->type[i] = cls->subsystems[i].type;
    }
}

/* 1: that number is such a weapon; 0: it is something else of the ship; -1: not its. */
static int is_weapon(const numbered_ship_t *s, u32 id, const char *kind)
{
    if (id == s->ship) return 0;
    for (int i = 0; i < s->count; i++)
        if (s->number[i] == id) return strcmp(s->type[i], kind) == 0;
    return -1;
}

static bool names_no_weapon(int peer_slot, const u8 *payload, int len)
{
    const char *kind;
    numbered_ship_t now;
    switch (payload[0]) {
    case BC_OP_TORPEDO_FIRE: kind = "torpedo_tube"; break;
    case BC_OP_PULSE_FIRE:   kind = "pulse_weapon"; break;
    default: return false;
    }
    if (len < 5) return false;
    note_numbers(&g_peers.peers[peer_slot], &now);
    if (!now.count) return false;

    u32 id = (u32)payload[1] | (u32)payload[2] << 8 |
             (u32)payload[3] << 16 | (u32)payload[4] << 24;
    int is = is_weapon(&now, id, kind);
    if (is == 1) return false;
    if (is < 0 && g_before[peer_slot].count && is_weapon(&g_before[peer_slot], id, kind) == 1)
        return false;

    if (first_drop(peer_slot, payload[0])) {
        LOG_WARN("cheat", "slot=%d sent 0x%02X with 0x%08X, not a weapon of its ship, "
                 "dropped (said once)", peer_slot, payload[0], id);
    }
    return true;
}

static void handle_game_message(int peer_slot, const bc_transport_msg_t *msg);

static void do_game_message(int peer_slot, const bc_transport_msg_t *msg)
{
    if (msg->payload_len < 1) return;
    /* Always a player's seat: the packet's sender was found among them. Said here for
     * the compiler, gcc 12 else warns of the arrays that have one entry for each. */
    if (peer_slot < 0 || peer_slot >= BC_MAX_PLAYERS) return;

    bc_peer_t *peer = &g_peers.peers[peer_slot];

    const u8 *payload = msg->payload;
    int payload_len = msg->payload_len;
    bc_record_message(peer_slot, (msg->flags & 0x80) != 0, payload, payload_len);

    u8 opcode = payload[0];
    const char *name = bc_opcode_name(opcode);

    g_stats.opcodes_recv[opcode]++;

    LOG_DEBUG("game", "slot=%d dispatch opcode=0x%02X (%s) len=%d state=%d",
              peer_slot, opcode, name ? name : "?", payload_len, peer->state);

    /* A stock client says of its own accord that the starbase's beams stopped; the
     * server says what its ships do itself. */
    if (bc_server_ships_spoken_for(payload, payload_len)) {
        LOG_DEBUG("game", "slot=%d sent 0x%02X for a ship of the server's, dropped",
                  peer_slot, opcode);
        return;
    }
    if (bc_server_ships_built_twice(peer_slot, payload, payload_len)) return;
    if (creates_unreadably(peer_slot, payload, payload_len)) return;
    if (!bc_event_message_is_stock(payload, payload_len) ||
        !bc_message_is_whole(payload, payload_len)) {
        if (first_drop(peer_slot, opcode))
            LOG_WARN("cheat", "slot=%d sent 0x%02X (len=%d) as no stock game does, "
                     "dropped (said once)", peer_slot, opcode, payload_len);
        return;
    }
    if (names_anothers(peer_slot, payload, payload_len)) return;
    if (states_no_system(peer_slot, payload, payload_len)) return;
    if (names_no_weapon(peer_slot, payload, payload_len)) return;
    /* A shot names its firer's player, who is scored for it: the sender, as every
     * stock client says. */
    if ((opcode == BC_OP_TORPEDO_FIRE || opcode == BC_OP_PULSE_FIRE) && payload_len > 5)
        msg->payload[5] = (u8)bc_player_id_of(&g_player_ids, peer_slot);

    /* Dispatch checksum responses to the handshake handler */
    if (opcode == BC_OP_CHECKSUM_RESP) {
        bc_handle_checksum_response(peer_slot, msg);
        return;
    }

    if (opcode == BC_OP_FILE_TRANSFER_ACK) {
        bc_handle_file_received(peer_slot);
        return;
    }

    /* Below here, only accept messages from peers in LOBBY or IN_GAME state */
    if (peer->state < PEER_LOBBY) {
        g_stats.opcodes_rejected[opcode]++;
        LOG_WARN("game", "slot=%d opcode=0x%02X (%s) rejected (state=%d)",
                 peer_slot, opcode, name ? name : "?", peer->state);
        return;
    }

    switch (opcode) {

    /* --- Chat echo to all including sender (reliable) --- */
    case BC_MSG_CHAT:
    case BC_MSG_TEAM_CHAT: {
        bool team = opcode == BC_MSG_TEAM_CHAT;
        bc_chat_event_t ev;
        if (!bc_parse_chat_message(payload, payload_len, &ev)) {
            LOG_WARN("chat", "slot=%d malformed chat, len=%d", peer_slot, payload_len);
            break;
        }
        if (chat_flood_drops(peer_slot)) break;
        i32 sender_id = bc_player_id_of(&g_player_ids, peer_slot);
        if (ev.sender_id != sender_id) {
            LOG_WARN("cheat", "slot=%d spoofed chat sender=%d, correcting",
                     peer_slot, (int)ev.sender_id);
            for (int i = 0; i < 4; i++)
                msg->payload[1 + i] = (u8)((u32)sender_id >> (8 * i));
        }
        LOG_INFO("chat", "[%s] %s: %s", team ? "TEAM" : "ALL",
                 peer_name(peer_slot), ev.message);
        if (team)
            send_team_chat(peer_slot, payload, payload_len);
        else
            bc_send_to_all(payload, payload_len, true);
        break;
    }

    /* --- Python events (reliable) --- */
    case BC_OP_PYTHON_EVENT: {
        /* Inbound 0x06 is consumed locally and NOT relayed verbatim (#189).
         * Relaying inbound 0x06 produced duplicate events on bystander clients
         * (Engineering / repair-queue UI desync); the events bystanders need
         * (ADD_TO_REPAIR_LIST, OBJECT_EXPLODING, REPAIR_COMPLETED,
         * REPAIR_CANNOT_BE_COMPLETED) are emitted from the server's own
         * simulation, not relayed from client input.
         *
         * The inbound ObjectExplodingEvent (factory 0x8129) is still parsed
         * here as a FALLBACK kill detector (#188): weapon kills are sometimes
         * delivered to the victim purely via per-tick health replication
         * (StateUpdate), so the server-side combat paths
         * (beam/torpedo/collision/self-destruct) do not always observe the
         * killing blow.  We score the inbound event only when the server has
         * not already retired the victim's ship, so the two paths never
         * double-count; if the client never sends 0x06 this block simply does
         * not fire (no regression).
         *
         * A stock client never sends it: only the host raises the event and tells
         * the others (read from the original's source). The original's host takes
         * one that arrives as it is, and its script gives the named player the kill.
         * We do so only where our own record has a hit of theirs on that ship. */
        bc_exploding_event_t expl_ev;
        if (!g_game_ended &&
            bc_parse_python_exploding_event(payload, payload_len, &expl_ev)) {
            int victim_slot = -1;
            int vgs = bc_object_id_to_slot(expl_ev.dest_object_id);
            if (vgs >= 0 && vgs + 1 < BC_MAX_PLAYERS) victim_slot = vgs + 1;

            /* Anti-spoof: a client may only report the death of ITS OWN ship.
             * The victim's object id must map back to the sending peer. Without
             * this, any peer could send a 0x06 ObjectExplodingEvent naming an
             * arbitrary victim and instantly kill them / manufacture scoring. */
            if (victim_slot > 0 && victim_slot == peer_slot &&
                g_peers.peers[victim_slot].has_ship &&
                g_peers.peers[victim_slot].ship.alive) {
                /* Resolve the killer. killer_id is a player's number on the
                 * wire and stock leaves the source at 0; a source that is set
                 * is the killer's ship. Neither => self-destruct /
                 * environmental / AI (no kill credit). */
                bool self_destruct = expl_ev.killer_id == 0 &&
                                     expl_ev.source_object_id == 0;
                int killer_slot = -1;
                if (!self_destruct) {
                    int kgs = bc_object_id_to_slot(expl_ev.source_object_id);
                    if (bc_is_valid_player_id(expl_ev.killer_id))
                        killer_slot = bc_player_slot_of(&g_player_ids, expl_ev.killer_id);
                    else if (kgs >= 0 && kgs + 1 < BC_MAX_PLAYERS)
                        killer_slot = kgs + 1;
                    /* A killer slot that is not an active player ship yields
                     * no kill credit (e.g. AI / departed peer). */
                    if (killer_slot > 0 &&
                        g_peers.peers[killer_slot].state < PEER_LOBBY)
                        killer_slot = -1;
                    /* Nor to one who never touched it: two players could hand
                     * each other a round by saying they died. */
                    if (killer_slot > 0) {
                        const bc_damage_ledger_entry_t *did =
                            &g_damage_ledger[victim_slot][killer_slot];
                        if (did->shield_damage + did->hull_damage <= 0.0f)
                            killer_slot = -1;
                    }
                }

                /* Retire the victim ship before scoring so the server-side
                 * combat path cannot re-score the same death. */
                g_peers.peers[victim_slot].ship.alive = false;
                g_peers.peers[victim_slot].has_ship = false;
                g_peers.peers[victim_slot].respawn_timer = 0.0f;
                g_peers.peers[victim_slot].respawn_class = -1;

                LOG_INFO("combat",
                         "client-reported kill: victim=%s killer=%s%s",
                         peer_name(victim_slot),
                         self_destruct ? "(none)"
                                       : killer_slot > 0 ? peer_name(killer_slot)
                                                         : "someone gone",
                         self_destruct ? " [self-destruct]" : "");

                process_ship_kill(killer_slot, 0, victim_slot);
            }
        }
        break;
    }

    case BC_OP_TARGET_CHANGED:
        /* C->S only; server absorbs locally, does NOT relay (0 S->C in stock trace) */
        break;

    /* --- Weapon/combat events: relay to all others (reliable) --- */
    case BC_OP_START_FIRING:
        bc_dock_shot(peer_slot);
        if (beam_may_go_on(peer_slot, payload, payload_len))
            bc_relay_to_others(peer_slot, payload, payload_len, true);
        note_trying(peer_slot, payload, payload_len, true);
        note_start_firing(peer_slot, payload, payload_len);
        break;

    case BC_OP_STOP_FIRING:
        if (note_trying(peer_slot, payload, payload_len, false))
            bc_relay_to_others(peer_slot, payload, payload_len, true);
        note_stop_firing(peer_slot, payload, payload_len);
        break;

    case BC_OP_SUBSYS_STATUS:
        bc_relay_to_others(peer_slot, payload, payload_len, true);
        note_system_switch(peer_slot, payload, payload_len);
        echo_early_switch(peer_slot, payload, payload_len);
        break;

    case BC_OP_STOP_FIRING_AT:
        bc_relay_to_others(peer_slot, payload, payload_len, true);
        break;

    /* StartCloak/StopCloak: DEAD CODE in stock MP (zero instances across 54 min
     * of traces with active cloaking by BoP + Warbird).  Cloak state propagates
     * exclusively via StateUpdate CLK flag (0x40).  Handlers kept for potential
     * mod compatibility. */
    case BC_OP_START_CLOAK:
        if (g_registry_loaded && peer->has_ship) {
            const bc_ship_class_t *cls =
                bc_registry_get_ship(&g_registry, peer->class_index);
            if (cls && !bc_cloak_start(&peer->ship, cls)) {
                LOG_WARN("cheat", "slot=%d invalid cloak start (state=%d)",
                         peer_slot, peer->ship.cloak_state);
                break; /* Don't relay invalid cloak attempt */
            }
            LOG_DEBUG("game", "slot=%d starting cloak", peer_slot);
        }
        bc_relay_to_others(peer_slot, payload, payload_len, true);
        break;

    case BC_OP_STOP_CLOAK:
        if (g_registry_loaded && peer->has_ship) {
            bc_cloak_stop(&peer->ship);
            LOG_DEBUG("game", "slot=%d stopping cloak", peer_slot);
        }
        bc_relay_to_others(peer_slot, payload, payload_len, true);
        break;

    case BC_OP_START_WARP:
        /* As the original's host: passed on without a look at the drive. That it is
         * working is for the player's own helm to see to (HelmMenuHandlers.py). */
        note_warp(peer_slot, peer, payload, payload_len);
        bc_relay_to_others(peer_slot, payload, payload_len, true);
        break;

    case BC_OP_TORP_TYPE_CHANGE: {
        u8 slot;
        const bc_ship_class_t *cls = peer->has_ship
            ? bc_registry_get_ship(&g_registry, peer->class_index) : NULL;
        if (cls && bc_parse_torpedo_type_change(payload, payload_len, &slot) &&
            slot < BC_MAX_AMMO_TYPES) {
            /* Only a kind the ship carries. */
            if (cls->torpedo_types[slot] == 0) {
                if (first_drop(peer_slot, opcode))
                    LOG_WARN("cheat", "slot=%d chose a torpedo type its ship lacks, "
                             "dropped (said once)", peer_slot);
                break;
            }
            bc_combat_switch_torpedo_type(&peer->ship, cls, slot);
            LOG_INFO("combat", "%s loads torpedo type %d",
                     peer_name(peer_slot), slot);
        }
        bc_relay_to_others(peer_slot, payload, payload_len, true);
        break;
    }

    case BC_OP_REPAIR_PRIORITY: {
        /* A click in the engineering menu; the system's number comes last. */
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, peer->class_index);
        if (cls && peer->has_ship && payload_len == 21) {
            u32 id = (u32)payload[17] | (u32)payload[18] << 8 |
                     (u32)payload[19] << 16 | (u32)payload[20] << 24;
            for (int i = 0; i < BC_MAX_SUBSYSTEMS; i++) {
                if (peer->ship.subsys_obj_id[i] != (i32)id || id == 0) continue;
                bc_repair_toggle(&peer->ship, cls, (u8)i);
                break;
            }
        }
        bc_relay_to_others(peer_slot, payload, payload_len, true);
        break;
    }

    case BC_OP_SET_PHASER_LEVEL: {
        bc_phaser_level_event_t pl;
        if (bc_parse_set_phaser_level(payload, payload_len, &pl)) {
            /* A client only speaks for its own ship, whatever object it names. */
            if (peer->has_ship) {
                peer->ship.phaser_level = pl.phaser_level;
                LOG_INFO("combat", "%s set phaser level %d",
                         peer_name(peer_slot), pl.phaser_level);
            }
        }
        bc_relay_to_others(peer_slot, payload, payload_len, true);
        break;
    }

    case BC_OP_TORPEDO_FIRE: {
        if (fire_flood_drops(peer_slot)) break;
        bc_dock_shot(peer_slot);
        bc_torpedo_event_t ev;
        if (!bc_parse_torpedo_fire(payload, payload_len, &ev)) {
            LOG_WARN("combat", "slot=%d malformed TorpedoFire", peer_slot);
            break;
        }

        if (ev.has_target)
            LOG_INFO("combat", "%s fired torpedo -> %s (ammo %d)",
                     object_owner_name(ev.shooter_id),
                     object_owner_name(ev.target_id),
                     peer->ship.torpedo_type);
        else
            LOG_INFO("combat", "%s fired torpedo (no lock)",
                     object_owner_name(ev.shooter_id));

        /* Relay torpedo visual to all others (strict N-1:1 ratio, no filtering).
         * Stock BC relays all weapon fire unconditionally. Anti-cheat checks
         * only gate server-side damage computation, not the visual relay. */
        {
            /* The game swaps a torpedo's two flags on arrival: a launch is heard only
             * when the torpedo was fired as one of a group. */
            const bc_fired_t shot = { .bolt = false, .sounds = (ev.flags & 0x02) != 0,
                                     .weapon = ev.shooter_id,
                                     .target = ev.has_target ? ev.target_id : 0,
                                     .at_ms = bc_ms_now() };
            bc_shot_fired(peer_slot, &shot, payload, payload_len);
        }

        if (g_registry_loaded && peer->has_ship) {
            show_who_fires(&peer->ship);

            /* A ship may fire a torpedo every 0.3 s on average, or as fast as its
             * tubes load. Shots held up on the way arrive together, so up to eight,
             * or all its tubes hold, may come at once: the time is that up to which
             * the shots so far are paid for. */
            {
                const bc_ship_class_t *cls =
                    bc_registry_get_ship(&g_registry, peer->class_index);
                const u32 shot_ms = cls ? cls->torpedo_ms : 300;
                const u32 saved_ms = (cls ? (u32)cls->torpedo_burst : 8) * shot_ms;
                u32 now = bc_ms_now();
                u32 *paid = &peer->last_torpedo_time[0];
                if (now - peer->violation_window_start >= 60000u) {
                    peer->fire_violations        = 0;
                    peer->violation_window_start = now;
                }
                if (now - *paid > saved_ms) *paid = now - saved_ms;
                if (now - *paid < shot_ms) {
                    peer->fire_violations++;
                    if (peer->fire_violations > 10) {
                        LOG_WARN("cheat", "slot=%d excessive torpedo fire rate (%d violations)",
                                 peer_slot, peer->fire_violations);
                    }
                    break;  /* visual already relayed; skip damage */
                }
                *paid += shot_ms;
            }
        }

        if (g_registry_loaded && peer->has_ship) launch_torpedo(peer_slot, &ev);
        break;
    }

    case BC_OP_PULSE_FIRE: {
        if (fire_flood_drops(peer_slot)) break;
        bc_dock_shot(peer_slot);
        bc_pulse_event_t ev;
        if (!bc_parse_pulse_fire(payload, payload_len, &ev)) {
            LOG_WARN("combat", "slot=%d malformed PulseFire", peer_slot);
            break;
        }
        LOG_INFO("combat", "%s fired pulse%s%s", object_owner_name(ev.shooter_id),
                 ev.has_target ? " -> " : " (no target)",
                 ev.has_target ? object_owner_name(ev.target_id) : "");

        /* Everyone else is shown every shot; the checks are about its damage. */
        {
            const bc_fired_t shot = { .bolt = true, .sounds = (ev.more_flags & 0x01) != 0,
                                     .weapon = ev.shooter_id,
                                     .target = ev.has_target ? ev.target_id : 0,
                                     .at_ms = bc_ms_now() };
            bc_shot_fired(peer_slot, &shot, payload, payload_len);
        }
        if (!g_registry_loaded || !peer->has_ship) break;

        show_who_fires(&peer->ship);

        /* Each cannon may fire once in 0.25 s on average. The game looks at one that is
         * not ready again after 0.33 s, so nothing shorter counts, unless it is ready again
         * within a picture: some mods' are, stock's shortest takes 0.2 s. Shots held up
         * on the way arrive together: the time is that up to which they are paid for. */
        {
            const bc_subsystem_def_t *cannon = pulse_weapon(peer, ev.shooter_id);
            const f32 own_ms = cannon ? cannon->cooldown_time * 1000.0f : 250.0f;
            const u32 shot_ms = own_ms >= 200.0f ? 250 : own_ms > 10.0f ? (u32)own_ms : 10;
            const u32 saved_ms = 8 * shot_ms;
            u32 now = bc_ms_now();
            u32 *paid = &peer->last_fire_time[(u32)ev.shooter_id % BC_MAX_SUBSYSTEMS];
            if (now - *paid > saved_ms) *paid = now - saved_ms;
            if (now - *paid < shot_ms) {
                LOG_WARN("cheat", "slot=%d pulses fired too fast, damage skipped",
                         peer_slot);
                break;
            }
            *paid += shot_ms;
        }
        if (!launch_pulse(peer_slot, &ev))
            LOG_DEBUG("combat", "slot=%d has no such pulse weapon, damage skipped",
                      peer_slot);
        break;
    }

    /* --- StateUpdate: owner input only (server builds downstream stream) --- */
    case BC_OP_STATE_UPDATE:
        handle_state_update_input(peer_slot, peer, payload, payload_len);
        /* Always absorb incoming 0x1C; downstream is generated server-side. */
        break;

    /* --- Object creation: relay + cache + init server ship state --- */
    case BC_OP_OBJ_CREATE_TEAM:
    case BC_OP_OBJ_CREATE: {
        bc_object_create_header_t hdr;
        u8 auth_owner_slot = (u8)(peer_slot > 0 ? peer_slot - 1 : 0);
        bool header_ok = bc_parse_object_create_header(payload, payload_len, &hdr);
        bc_ship_blob_header_t bhdr;
        bool have_ship_blob = opcode == BC_OP_OBJ_CREATE_TEAM && payload_len >= 4 &&
            bc_parse_ship_blob_header(payload + 3, payload_len - 3, &bhdr);
        /* A place that is no number, or one so far out the follow step would overflow to
         * NaN, would stay with the ship, and nothing could hit it. */
        if (have_ship_blob && (!isfinite(bhdr.pos_x) || !isfinite(bhdr.pos_y) ||
                               !isfinite(bhdr.pos_z) ||
                               fabsf(bhdr.pos_x) >= BC_POS_LIMIT ||
                               fabsf(bhdr.pos_y) >= BC_POS_LIMIT ||
                               fabsf(bhdr.pos_z) >= BC_POS_LIMIT)) {
            LOG_WARN("cheat", "slot=%d ship created nowhere, rejecting", peer_slot);
            break;
        }
        if (have_ship_blob && bc_server_ships_owns(bhdr.object_id)) {
            LOG_WARN("cheat", "slot=%d ship created under the number of the server's, "
                     "rejecting", peer_slot);
            break;
        }
        /* The original builds no object a second time, and passes such a message on to
         * nobody (PhysicsObjectClass::CreateFromNetBuffer). A ship that has been lost
         * keeps its number while it burns. */
        if (have_ship_blob && (peer->has_ship || peer->ship.dying_time > 0.0f) &&
            bhdr.object_id == peer->object_id) {
            if (first_drop(peer_slot, opcode))
                LOG_WARN("cheat", "slot=%d created a ship it has, dropped (said once)",
                         peer_slot);
            break;
        }
        if (have_ship_blob) {
            const bc_ship_class_t *asked = g_registry_loaded
                ? bc_registry_find_ship(&g_registry, bhdr.species_id) : NULL;
            /* Only a ship the game has: with no data, one of the game's own numbers.
             * A mod's ship is in the server's data. */
            if (g_registry_loaded ? !asked
                                  : bhdr.species_id < 1 || bhdr.species_id > 45) {
                LOG_WARN("cheat", "slot=%d chose species %d, which the game lacks, "
                         "rejecting", peer_slot, bhdr.species_id);
                break;
            }
            if (asked && asked->server_only) {
                LOG_WARN("cheat", "slot=%d chose a %s, which no player flies, rejecting",
                         peer_slot, asked->name);
                break;
            }
            if (asked) {
                /* The two names, found whole above, and then the systems */
                int at = 3 + 44;
                at += 1 + payload[at];
                at += 1 + payload[at];
                if (!bc_ship_spawn_state_is_sound(asked, payload + at, payload_len - at)) {
                    LOG_WARN("cheat", "slot=%d ship created with systems a %s has not, "
                             "rejecting", peer_slot, asked->name);
                    break;
                }
            }
        }
        if (header_ok) {
            if (hdr.owner_slot != auth_owner_slot) {
                LOG_WARN("cheat",
                         "slot=%d spoofed ObjCreate owner=%d, rejecting",
                         peer_slot, hdr.owner_slot);
                break;
            }
            if (hdr.has_team)
                LOG_INFO("game", "%s spawned object (owner=%s, team=%d)",
                         peer_name(peer_slot),
                         peer_name(peer_slot), hdr.team_id);
            else
                LOG_INFO("game", "%s spawned object (owner=%s)",
                         peer_name(peer_slot),
                         peer_name(peer_slot));
        } else {
            LOG_INFO("game", "%s spawned object", peer_name(peer_slot));
        }
        /* The third byte of a ship's create is its sender's player number. Clients act on
         * it unchecked: a ship in the host's name (1) hangs a stock client, and the
         * original's host too. So it goes out as the sender's own, whatever was sent. */
        u8 owned[sizeof(peer->spawn_payload)];
        const u8 own_number = (u8)bc_player_id_of(&g_player_ids, peer_slot);
        if (header_ok && hdr.has_team && hdr.team_id != own_number) {
            if (payload_len > (int)sizeof(owned)) break;
            LOG_WARN("cheat", "slot=%d ship created for player %d, sent on as its own",
                     peer_slot, hdr.team_id);
            memcpy(owned, payload, (size_t)payload_len);
            owned[2] = own_number;
            payload = owned;
        }

        /* Cache the spawn payload so we can forward it to late joiners */
        if (payload_len <= (int)sizeof(peer->spawn_payload)) {
            memcpy(peer->spawn_payload, payload, (size_t)payload_len);
            peer->spawn_len = payload_len;
        } else {
            LOG_WARN("game", "slot=%d ship message of %d bytes is not kept: who joins later "
                     "will not see this ship", peer_slot, payload_len);
            peer->spawn_len = 0;
        }

        /* Track current ship object ownership.
         * ObjCreateTeam can introduce a new object_id on respawn, so use
         * the blob header ID when available (fallback: slot-derived ship ID). */
        if (have_ship_blob) {
            /* The original keeps damage by ship: what was done to one that was
             * replaced without dying counts for nobody. */
            if (peer->object_id != bhdr.object_id)
                clear_target_damage_ledger(peer_slot);
            peer->object_id = bhdr.object_id;
            bc_note_ship_number(peer_slot - 1, bhdr.object_id, peer->captain);
        } else {
            int game_slot = peer_slot > 0 ? peer_slot - 1 : 0;
            peer->object_id = bc_make_ship_id(game_slot);
        }
        forget_late_repairs(peer->object_id);   /* of a wreck that had the number */
        bc_forget_unseen_seat(peer_slot);       /* and of a ship still hidden in warp */

        /* Initialize server-side ship state from the ship blob */
        if (g_registry_loaded && opcode == BC_OP_OBJ_CREATE_TEAM &&
            have_ship_blob) {
            int cidx = bc_registry_find_ship_index(&g_registry,
                                                   bhdr.species_id);
            if (cidx >= 0) {
                const bc_ship_class_t *cls =
                    bc_registry_get_ship(&g_registry, cidx);
                /* Clients tell their team by a message of its own (0x41) before the
                 * ship; the byte in the create is their player number. */
                u8 team_id = own_number;
                g_earlier_ship[peer_slot] = (u32)peer->ship.object_id;
                note_numbers(peer, &g_before[peer_slot]);
                bc_ship_init(&peer->ship, cls, cidx,
                             bhdr.object_id,
                             (u8)peer_slot, team_id);
                bc_ship_shuffle_clocks(&peer->ship);
                bc_ship_place(&peer->ship, bhdr.pos_x, bhdr.pos_y, bhdr.pos_z);
                peer->ship.place = place_of_create(payload, payload_len);
                peer->class_index = cidx;
                peer->has_ship = true;
                memset(&g_trying[peer_slot], 0, sizeof(g_trying[0]));
                peer->data_checksum_seen = 0;
                bc_updates_new_ship(peer_slot);
                memset(peer->last_fire_time, 0, sizeof(peer->last_fire_time));
                memset(peer->last_torpedo_time, 0, sizeof(peer->last_torpedo_time));
                peer->fire_violations = 0;
                peer->violation_window_start = 0;
                bc_ship_assign_subsystem_ids(&peer->ship, cls);
                LOG_INFO("game", "slot=%d ship initialized: %s (species=%d, hull=%.0f, repair_obj=0x%X)",
                         peer_slot, cls->name, bhdr.species_id, cls->hull_hp,
                         peer->ship.repair_subsys_obj_id);
                bc_script_mission_ship(peer_slot);
            } else {
                LOG_WARN("game", "slot=%d unknown species_id %d, no ship state",
                         peer_slot, bhdr.species_id);
            }
        }

        const bc_ship_class_t *appearing = have_ship_blob && g_registry_loaded
            ? bc_registry_find_ship(&g_registry, bhdr.species_id) : NULL;
        if (appearing)      /* its number may be that of a ship still burning */
            bc_updates_drop_wreck(bhdr.object_id);
        if (appearing)
            clear_wreck_under(peer_slot, bhdr.object_id,
                              (bc_vec3_t){ bhdr.pos_x, bhdr.pos_y, bhdr.pos_z },
                              appearing);
        bc_relay_to_others(peer_slot, payload, payload_len, true);
        if (have_ship_blob) {
            /* The original names every new ship to everyone, its owner too; who
             * lacks it asks for it with a 0x1E. */
            u8 verify[8];
            int n = bc_build_verify_object(verify, sizeof(verify), peer->object_id);
            if (n > 0) bc_send_to_all(verify, n, true);
        }
        if (opcode == BC_OP_OBJ_CREATE_TEAM && have_ship_blob && appearing &&
            payload_len >= 3 + 44 + 2) {
            /* The two names, and then the systems, as above */
            int at = 3 + 44;
            at += 1 + payload[at];
            at += 1 + payload[at];
            mend_first_switch(peer_slot, payload + at, payload_len - at);
        }
        break;
    }

    /* --- Object destruction: LOCAL-ONLY per stock binary RE --- */
    case BC_OP_DESTROY_OBJ: {
        bc_destroy_event_t ev;
        if (bc_parse_destroy_obj(payload, payload_len, &ev)) {
            LOG_INFO("combat", "Client DestroyObj: %s's ship",
                     object_owner_name(ev.object_id));
        }
        /* 2026-05-29: relay removed per stock-parity binary RE.
         * Stock binary handles 0x14 LOCAL-ONLY (memo C1); OpenBC's own
         * death pipeline emits EXPLODING + Explosion downstream
         * (server_dispatch.c lines 682, 698, 784, 797), so removing the
         * relay does not break bystander visuals. */
        break;
    }

    /* --- NewPlayerInGame (C->S, triggers MissionInit) --- */
    case BC_OP_NEW_PLAYER_IN_GAME: {
        /* NewPlayerInGame (0x2A): client signals it is ready for gameplay.
         * Wire format: [0x2A][bitpacked bool: 0x20].
         * Not relayed: stock never sends a 0x2A to a client. */
        if (payload_len < 2) {
            LOG_WARN("handshake", "slot=%d NewPlayerInGame too short (%d bytes)",
                     peer_slot, payload_len);
            break;
        }
        LOG_INFO("handshake", "slot=%d sent NewPlayerInGame", peer_slot);
        bool first_join = peer->state < PEER_IN_GAME;
        peer->not_the_game = payload_len > 2 && payload[2] == 'B';
        /* The original sends two bytes. A third other than a bot's is somebody
         * playing with another program, which says so. */
        const bool other = payload_len > 2 && payload[2] != 'B';
        if (other && !peer->other_game) {
            LOG_INFO("handshake", "slot=%d plays with another program than the original "
                     "game (mark 0x%02X)", peer_slot, payload[2]);
        }
        peer->other_game = other;
        if (peer->state < PEER_IN_GAME) bc_shots_join(peer_slot);
        peer->state = PEER_IN_GAME;
        if (!peer->captain) g_dedi_listed = false;
        if (first_join) bc_updates_player_ready(peer_slot);
        /* As the original: every "ready" says again whether the game is on a modem */
        bc_updates_player_modem(peer_slot, (payload[1] & 1) != 0);
        /* The others must know this player before the 0x17 below names them */
        if (peer->keepalive_len == 0) bc_learn_identity(peer_slot, NULL, 0);
        /* Respond with MissionInit (0x35) -- tells client which star system
         * to load and what the match rules are.
         * Byte[1] is the player limit. */
        /* Where the map stays, one MissionInit of a connection starts the clock: the
         * first that could be queued, which after a full queue is a later "ready". A
         * game with our clock part is sent it every time. */
        static bool clock_sent[BC_MAX_PLAYERS];
        if (first_join) clock_sent[peer_slot] = false;
        const bool clock = has_clock(peer_slot) ||
                           (!bc_rotation_on() && !clock_sent[peer_slot]);
        /* A mission's script is run for it, once a map: for a repeated "ready" no oftener
         * than the state below. One that got no room before is made good at once, but that
         * once only. A "ready" held back leaves what was sent before as it is. */
        static bool owed[BC_MAX_PLAYERS];
        const bool again = first_join || bc_ms_now() - peer->state_sent_ms >= STATE_AGAIN_MS;
        const bool makes_good = !again && owed[peer_slot] &&
                                peer->reliable_out.count + 2 * BC_STOCK_MAPS <= BC_RELIABLE_MAX_ENTRIES;
        const bool missing = bc_mission_init_missing(peer_slot);
        if (again || makes_good || !bc_script_mission_on()) {
            const bool queued = bc_script_mission_may_ask(peer_slot) &&
                                send_mission_init(peer_slot, clock);
            if (queued && clock) clock_sent[peer_slot] = true;
            /* A clock once started runs on through a repeated "ready", which starts none. */
            bc_rotation_clock(peer_slot, clock_sent[peer_slot] &&
                                         (has_clock(peer_slot) || !bc_rotation_on()));
            bc_mission_init_queued(peer_slot, queued);
            owed[peer_slot] = !queued && again;
            /* The round ended while it loaded: it hears so now. Before its MissionInit
             * the end stops a stock game for good (flown, 12 of 12). */
            if (queued && (first_join || missing) && g_game_ended)
                send_end_game_to(peer_slot, g_end_reason);
        }
        if (first_join && !clock) bc_rotation_say_left(peer_slot);

        /* Scores and existing ships. A repeated "ready" gets them again, as from the
         * original, which sets no limit; ours does, so that one client cannot keep
         * the server sending them. They wait for the MissionInit of a game that got none:
         * its script would fail on a ship. */
        if (again) peer->state_sent_ms = bc_ms_now();
        if ((again || missing) && !bc_mission_init_missing(peer_slot))
            bc_send_late_join_state(peer_slot, !first_join);
        bc_script_mission_joined(bc_player_id_of(&g_player_ids, peer_slot));

        /* DeletePlayerUI (0x17) with new-player event code.
         * Adds the player to the engine's internal player list, which
         * the scoreboard UI reads from.  Must come after MissionInit, and as on
         * the original after what is already there: its host only queues this
         * event, so the scores and ships are sent first.
         *
         * It carries the player's number, as the scores do. */
        {
            u8 gs_join = (u8)(peer_slot > 0 ? peer_slot - 1 : 0);
            u8 wp_join = (u8)bc_player_id_of(&g_player_ids, peer_slot);
            i32 sid_join = bc_make_ship_id(gs_join);

            u8 dpkt[20];
            int dlen = bc_delete_player_ui_build(
                dpkt, sizeof(dpkt),
                BC_EVENT_NEW_PLAYER, 0, sid_join, wp_join);
            if (dlen > 0) {
                /* Send to the joining player themselves -- populates their
                 * own entry in the engine's internal player list so the
                 * scoreboard UI can display them via GetPlayerList(). */
                bc_announce_player(peer_slot, peer_slot, dpkt, dlen);
                /* Tell all other in-game peers about the joining player */
                for (int i = 1; i < BC_MAX_PLAYERS; i++)
                    if (i != peer_slot && g_peers.peers[i].state >= PEER_IN_GAME)
                        bc_announce_player(i, peer_slot, dpkt, dlen);
            }

            /* Nothing about players already here: stock sends one 0x17 per
             * join, to everyone.  The joiner knows them by introduction. */
        }

        bc_flush_peer(peer_slot);
        break;
    }

    /* --- Team assignment (team modes): [0x41][player_id:i32][team_id:u8] --- */
    case BC_MSG_TEAM_MESSAGE: {
        if (payload_len >= 6) {
            i32 player_id = (i32)((u32)payload[1] |
                                  ((u32)payload[2] << 8) |
                                  ((u32)payload[3] << 16) |
                                  ((u32)payload[4] << 24));
            u8 team_id = payload[5];
            int team_slot = bc_player_slot_of(&g_player_ids, player_id);
            /* A client chooses for its own player only. */
            if (team_slot != peer_slot) {
                LOG_WARN("cheat", "slot=%d chose a team for player %d, rejecting",
                         peer_slot, player_id);
                break;
            }
            if (team_slot > 0 && team_slot < BC_MAX_PLAYERS && team_id < 2) {
                g_player_teams[team_slot] = team_id;
                if (g_peers.peers[team_slot].has_ship)
                    g_peers.peers[team_slot].ship.team_id = team_id;
                LOG_INFO("game", "team assign: slot=%d team=%d",
                         team_slot, team_id);
            }
        }
        if (bc_script_mission_on())                     /* it sends it on */
            bc_script_mission_team(peer_slot, payload, payload_len);
        else bc_send_to_all(payload, payload_len, true);     /* the sender too */
        break;
    }

    /* --- Restart game: server-authoritative reset + broadcast --- */
    case BC_MSG_RESTART: {
        /* Only the host can restart: the earliest player still here, never a captain.
         * The original's scripts enable the Restart button for the host alone
         * (MissionMenusShared.py), so on a dedicated server no player's game offers
         * it; what a client sends anyway is checked here. */
        if (peer_slot != host_slot()) {
            LOG_WARN("game", "slot=%d non-host restart rejected", peer_slot);
            break;
        }
        if (bc_script_mission_rests()) {
            if (first_drop(peer_slot, opcode))
                LOG_WARN("game", "slot=%d restart so soon after the last, dropped (said once)", peer_slot);
            break;
        }

        LOG_INFO("game", "slot=%d requested restart", peer_slot);

        start_new_round(true);
        break;
    }

    /* --- Host message (0x13): self-destruct (C->S only, not relayed).
     * Single-byte wire message; sender identity from transport peer_slot.
     * Kills the sender's own ship with no killer player.
     * Gate: must have an alive ship and the game registry loaded.
     * Scoring: a death for the sender; see process_ship_kill for Mission5. */
    case BC_OP_SELF_DESTRUCT: {
        if (!bc_parse_host_msg(payload, payload_len)) {
            LOG_WARN("game", "slot=%d malformed HostMsg", peer_slot);
            break;
        }

        if (!g_registry_loaded || !peer->has_ship || !peer->ship.alive) {
            LOG_DEBUG("game", "slot=%d self-destruct ignored (no ship)", peer_slot);
            break;
        }

        /* While the original's ship is invincible for a warp this does not kill: before
         * the ship is in the warp set and on arrival it is left at a hundredth, and in
         * the set nothing happens. */
        const bool on_the_way = peer->ship.place == BC_PLACE_WARPING;
        if (peer->ship.arriving > 0.0f ||
            (on_the_way && peer->ship.warp_for >= BC_WARP_INVINCIBLE_AFTER)) {
            const bc_ship_class_t *cls =
                bc_registry_get_ship(&g_registry, peer->class_index);
            if (!cls || (on_the_way && peer->ship.warp_for >= BC_WARP_SET_AFTER)) {
                LOG_INFO("combat", "%s self-destructs in warp: nothing", peer_name(peer_slot));
                break;
            }
            f32 hp_snap[BC_MAX_SUBSYSTEMS];
            memcpy(hp_snap, peer->ship.subsystem_hp, sizeof(hp_snap));
            bc_ship_set_hull_hp(&peer->ship, cls, 0.0f);
            bc_combat_check_lost(&peer->ship, cls);
            generate_damage_events(peer_slot, hp_snap, cls);
            LOG_INFO("combat", "%s self-destructs in warp: hull a hundredth",
                     peer_name(peer_slot));
            break;
        }

        LOG_INFO("combat", "%s self-destructed", peer_name(peer_slot));
        scuttle(peer_slot);
        break;
    }

    /* --- Collision effect: the client detects the collision, the host works
     * out the damage. See docs/wire-formats/collision-effect-wire-format.md.
     * source = the other object (0 = environment), target = the reporting ship.
     * Not relayed: observers see the result in StateUpdate health. */
    case BC_OP_COLLISION_EFFECT:
        LOG_DEBUG("game", "slot=%d collision effect len=%d", peer_slot, payload_len);
        if (g_registry_loaded && g_collision_dmg)
            handle_collision_effect(peer_slot, peer, payload, payload_len);
        break;

    /* --- Request object (C->S, server responds with object data) --- */
    case BC_OP_REQUEST_OBJ: {
        i32 requested_id;
        if (!bc_parse_request_obj(payload, payload_len, &requested_id)) {
            LOG_WARN("game", "slot=%d malformed RequestObj", peer_slot);
            break;
        }

        int owner_slot = find_peer_by_object(requested_id);
        /* A slot outlives its ships: a lost one's number must not bring the next. */
        if (owner_slot > 0 && g_peers.peers[owner_slot].spawn_len > 0 &&
            g_peers.peers[owner_slot].ship.object_id == requested_id) {
            /* Object exists -- resend its cached ObjCreateTeam */
            bc_stel_why("asked for by number");
            const bool told = bc_send_ship_as_it_is(peer_slot, owner_slot);
            bc_stel_why(NULL);
            if (told) bc_note_ship_held(peer_slot, owner_slot);
            LOG_INFO("game", "slot=%d RequestObj 0x%08X -> resent spawn from slot %d",
                     peer_slot, (unsigned)requested_id, owner_slot);
        } else {
            /* No answer: a 0x1D would only make the client ask again. */
            LOG_INFO("game", "slot=%d RequestObj 0x%08X -> not found",
                     peer_slot, (unsigned)requested_id);
        }
        break;
    }

    case BC_OP_ENTER_SET:
        /* Only a host writes this; a client's would move a ship it names. */
        LOG_WARN("game", "slot=%d sent EnterSet (S->C only, dropped)", peer_slot);
        break;

    default:
        if (bc_script_mission_said(peer_slot, payload, payload_len)) break;
        g_stats.opcodes_rejected[opcode]++;
        LOG_WARN("game", "slot=%d opcode=0x%02X (%s) len=%d (unhandled)",
                 peer_slot, opcode, name ? name : "?", payload_len);
        break;
    }
    if (opcode == BC_OP_TORPEDO_FIRE || opcode == BC_OP_PULSE_FIRE)
        bc_shot_over(payload, payload_len);
}

/* --- Packet handler --- */

void bc_handle_payload(int peer_slot, u8 *payload, int len)
{
    bc_transport_msg_t msg = { .payload = payload, .payload_len = len };
    handle_game_message(peer_slot, &msg);
}

/* A banned address or a wrong password is turned away before anything else, as by the
 * original. asked: the connect message. */
static bool may_join(const bc_addr_t *from, const bc_transport_msg_t *asked, u32 key,
                     bool *captain, u32 *stated)
{
    u8 reason;

    /* [flags][number:u16][ip:4][key:4][password] */
    const int before = 11;
    /* The original looks up the address the client says it has, which behind a router
     * is not the one its packets come from; ours looks up both. */
    u32 said = from->ip;
    if (asked->payload_len >= 7) memcpy(&said, asked->payload + 3, sizeof(said));
    *stated = said;

    /* slot 0 is the server's own seat */
    bc_ban_refresh(g_banlist_path, g_peers.count <= 1);
    *captain = asked->payload_len > before &&
        bc_captains_knows(asked->payload + before, asked->payload_len - before,
                          from->ip, g_bound_ip);
    if (*captain) return true;           /* ours: no password of the players' */
    if (bc_ban_listed(from->ip) || bc_ban_listed(said))
        reason = BC_BOOT_BANNED;
    else if (!bc_password_matches(g_password,
                                  asked->payload_len > before ? asked->payload + before : NULL,
                                  asked->payload_len - before))
        reason = BC_BOOT_WRONG_PASSWORD;
    else
        return true;
    LOG_INFO("net", "Turning a connect away, reason %d", reason);
    bc_refuse_at_door(from, key, reason);
    return false;
}

/* A whole game message, put together if it came in parts. */
static void handle_game_message(int peer_slot, const bc_transport_msg_t *msg)
{
    if (!bc_tel_on) {
        do_game_message(peer_slot, msg);
        return;
    }
    int opcode = msg->payload_len > 0 ? msg->payload[0] : -1;
    const char *name = opcode >= 0 ? bc_opcode_name((u8)opcode) : NULL;
    int state = g_peers.peers[peer_slot].state;
    TEL("game.in", peer_slot, TEL_N("opcode", opcode), TEL_N("len", msg->payload_len),
        TEL_N("state", state), TEL_S("name", name ? name : ""),
        TEL_BYTES("bytes", msg->payload, msg->payload_len));
    u64 began = bc_us_now();
    do_game_message(peer_slot, msg);
    TEL("game.handled", peer_slot, TEL_N("opcode", opcode), TEL_S("name", name ? name : ""),
        TEL_N("took_us", bc_us_now() - began));
}

static void handle_packet(const bc_addr_t *from, u8 *data, int len)
{
    /* Update peer timestamp if known */
    int slot = bc_peers_find(&g_peers, from);
    if (slot >= 0) {
        g_peers.peers[slot].last_recv_time = bc_ms_now();
        bc_rebind_heard(slot);
    }

    /* Decrypt (byte 0 = direction flag, skipped by cipher) */
    alby_cipher_decrypt(data, (size_t)len);

    /* Parse transport envelope */
    bc_packet_t pkt;
    if (!bc_transport_parse(data, len, &pkt)) {
        /* Not what is in it: it may be somebody's password. */
        LOG_DEBUG("net", "Transport parse failed: len=%d", len);
        TEL("net.packet.bad", slot, TEL_N("len", len));
        return;
    }

    /* Trace-log incoming packet after decryption */
    bc_log_packet_trace(&pkt, slot, "RECV");
    bc_stel_packet_in(slot, from, &pkt, len);

    if (slot < 0) {
        if (bc_door_caller(from, &pkt)) return;
        slot = bc_peers_find(&g_peers, from);   /* their name may have seated them */
    }
    if (slot < 0) {                             /* a player whose port changed? */
        const int moved = bc_rebind_packet(from, &pkt, bc_ms_now());
        if (moved == 0) return;
        if (moved > 0) slot = moved;
    }
    if (slot < 0 && (bc_door_packet(from, &pkt) || bc_door_goodbye(from, &pkt))) return;

    /* Handle connection requests (direction 0xFF) */
    if (pkt.direction == BC_DIR_INIT) {
        /* Known peer still using init direction (hasn't received ConnectAck yet).
         * Check if this is a Connect retry or a regular message (e.g. ACK).
         * Connect retries have transport type 0x03; other messages should
         * be processed normally. */
        bool has_connect = false;
        u32 key = 0;
        const bc_transport_msg_t *asked = NULL;
        for (int i = 0; i < pkt.msg_count; i++) {
            if (pkt.msgs[i].type == BC_TRANSPORT_CONNECT) {
                has_connect = true;
                key = bc_connect_key(&pkt.msgs[i]);
                asked = &pkt.msgs[i];
                break;
            }
        }
        if (slot < 0) {
            bool captain;
            u32 said;
            if (has_connect && may_join(from, asked, key, &captain, &said))
                bc_handle_connect_said(from, key, captain, said);
            return;
        }
        if (has_connect && key != g_peers.peers[slot].connect_key) {
            /* The game was started again before we missed it. The old player goes, as
             * in the original; the client asks again until it is let in. */
            LOG_INFO("net", "slot=%d connects anew, dropping the old player", slot);
            bc_handle_peer_disconnect(slot, false);
            bool captain;
            u32 said;
            if (may_join(from, asked, key, &captain, &said))
                bc_handle_connect_said(from, key, captain, said);
            return;
        }
        if (has_connect) {
            char dup_addr[32];
            bc_addr_to_string(from, dup_addr, sizeof(dup_addr));
            LOG_WARN("net", "Duplicate connect from %s (slot %d)",
                     dup_addr, slot);

            /* ACK the reliable Connect so the client drains its retransmit
             * queue.  Below-0x32 messages carry reliability in payload[0]
             * (flags_len high byte), the number follows, low byte first. */
            for (int i = 0; i < pkt.msg_count; i++) {
                bc_transport_msg_t *cm = &pkt.msgs[i];
                if (cm->type == BC_TRANSPORT_CONNECT &&
                    cm->payload_len >= 3 && (cm->payload[0] & 0x80)) {
                    u16 conn_seq = (u16)(cm->payload[1] | (cm->payload[2] << 8));
                    bc_outbox_add_ack(&g_peers.peers[slot].outbox,
                                       conn_seq, 0x02);
                }
            }
            bc_flush_peer(slot);

            /* Our answer is repeated until acknowledged, like any other message. */
            return;
        }
        /* Fall through to process ACKs and other messages normally */
    }

    if (slot < 0) return;  /* Unknown peer, ignore */

    /* Validate direction byte: the client's is the player's number.
     * Init direction (0xFF) is acceptable during early handshake. */
    u8 expected_dir = (u8)bc_player_id_of(&g_player_ids, slot);
    if (pkt.direction != expected_dir && pkt.direction != BC_DIR_INIT) {
        LOG_WARN("net", "slot=%d direction byte mismatch: got 0x%02X, expected 0x%02X",
                 slot, pkt.direction, expected_dir);
    }

    /* Process each transport message.  Disconnect signals (0x05, 0x06) are
     * deferred until after all messages in the packet are processed, so that
     * ACKs and game data multiplexed in the same UDP packet are not skipped. */
    bool disconnect_pending = false;

    for (int i = 0; i < pkt.msg_count; i++) {
        bc_transport_msg_t *tmsg = &pkt.msgs[i];

        if (tmsg->type == BC_TRANSPORT_ACK) {
            /* Flag bit 1: this acknowledges a message below type 0x32, which
             * are numbered separately from game messages. */
            bc_peer_t *peer = &g_peers.peers[slot];
            bc_stel_ack(slot, tmsg);
            bc_reliable_ack((tmsg->flags & 0x02) ? &peer->system_out
                                                 : &peer->reliable_out,
                            tmsg->seq, tmsg->payload_len > 0 ? tmsg->payload[0] : -1);
            bc_announce_release(slot);
            continue;
        }

        /* ACK reliable below-0x32 messages.  Types 0x00-0x05 use the format
         * [type][flags_len:u16 LE][seq:u16 if reliable][...].  In the
         * generic parser, payload[0] = flags_len high byte (bit 7 = reliable),
         * payload[1..2] = seq.  Stock dedi sets ACK flags bit 1 (below32) so
         * the client matches against the correct retransmit queue channel. */
        if (tmsg->type < 0x32 && tmsg->type != BC_TRANSPORT_ACK &&
            tmsg->payload_len >= 3 && (tmsg->payload[0] & 0x80)) {
            u16 below32_seq = (u16)(tmsg->payload[1] | (tmsg->payload[2] << 8));
            bc_outbox_add_ack(&g_peers.peers[slot].outbox, below32_seq, 0x02);
        }

        if (tmsg->type == BC_TRANSPORT_DISCONNECT) {
            char addr_str[32];
            bc_addr_to_string(from, addr_str, sizeof(addr_str));
            LOG_INFO("net", "Player disconnected: %s (slot %d)", addr_str, slot);
            disconnect_pending = true;
            continue;
        }

        /* ConnectACK from a connected client = graceful disconnect signal.
         * The client sends type 0x05 when the user presses Escape / quits.
         * ACK is handled by the generic below-0x32 reliable ACK above. */
        if (tmsg->type == BC_TRANSPORT_CONNECT_ACK) {
            LOG_INFO("net", "slot=%d graceful disconnect (ConnectACK)", slot);
            disconnect_pending = true;
            continue;
        }

        /* Stale Connect retransmissions from a peer that's already connected.
         * These leak through when the client hasn't received our Connect
         * response yet.  Safe to ignore; ACK handled by the generic
         * below-0x32 reliable ACK above. */
        if (tmsg->type == BC_TRANSPORT_CONNECT ||
            tmsg->type == BC_TRANSPORT_BOOT) {
            continue;
        }

        /* ACK incoming reliable messages.  Stock dedi ACKs every client
         * reliable immediately, batched with its next outgoing message.
         * This also drives the client's retransmit logic.
         * Only ACK messages with the reliable flag (0x80) -- type 0x32
         * with flags=0x00 is unreliable data (no seq, no ACK needed).
         * Fragment messages need a 5-byte ACK with frag_idx so the
         * client drains the correct retransmit queue entry. */
        if (tmsg->type == BC_TRANSPORT_RELIABLE && (tmsg->flags & 0x80)) {
            bc_peer_t *peer = &g_peers.peers[slot];
            if (!bc_inbox_put(&peer->inbox, tmsg)) {
                LOG_WARN("net", "slot=%d reliable message %u is too far ahead of %u",
                         slot, (unsigned)tmsg->seq, (unsigned)peer->inbox.next);
                continue;
            }
            if ((tmsg->flags & BC_RELIABLE_FLAG_FRAGMENT) && tmsg->payload_len >= 1)
                bc_outbox_add_fragment_ack(&peer->outbox, tmsg->seq, tmsg->payload[0]);
            else
                bc_outbox_add_ack(&peer->outbox, tmsg->seq, 0x00);

            bc_transport_msg_t whole = *tmsg;
            whole.flags = 0x80;
            /* Handling a message may drop the player, and the inbox with them. */
            while (peer->state != PEER_EMPTY &&
                   (whole.payload = bc_inbox_next(&peer->inbox,
                                                  &whole.payload_len)) != NULL)
                handle_game_message(slot, &whole);
            continue;
        }

        /* Keepalive (type 0x00): client sends these throughout the session.
         * First one carries UTF-16LE player name; subsequent ones are heartbeats.
         * Format: [0x00][totalLen][flags:1][?:2][slot?:1][ip:4][name_utf16le...]
         * Game data uses type 0x32 (both reliable and unreliable), never 0x00. */
        if (tmsg->type == BC_TRANSPORT_KEEPALIVE) {
            if (tmsg->payload_len >= 8) {
                bc_peer_t *peer = &g_peers.peers[slot];
                if (peer->name[0] == '\0') {
                    bc_identity_name(tmsg->payload, tmsg->payload_len, peer->name);
                    if (peer->name[0]) {
                        /* Before the name is compared with the others': the one who
                         * has it may be this player from before. */
                        bc_take_own_seat(slot);
                        make_name_unique(slot);
                        LOG_INFO("net", "slot=%d player name: %s", slot, peer->name);
                        bc_try_restore_reconnect_score(slot, peer->name);
                        /* Update player record with real name */
                        for (int r = 0; r < g_stats.player_count; r++) {
                            if (g_stats.players[r].connect_time == peer->connect_time) {
                                snprintf(g_stats.players[r].name,
                                         sizeof(g_stats.players[r].name),
                                         "%s", peer->name);
                                break;
                            }
                        }
                    }
                }
                /* Kept for the once-a-second echo, and passed to the other
                 * players the first time. */
                bc_learn_identity(slot, tmsg->payload, tmsg->payload_len);
            }
            continue;  /* Keepalives are never game data */
        }

        /* Game message (reliable or unreliable) */
        if (tmsg->payload_len > 0) {
            handle_game_message(slot, tmsg);
        }
    }

    /* Deferred disconnect: flush queued ACK, then tear down the peer. */
    if (disconnect_pending) {
        bc_flush_peer(slot);
        bc_remember_leaver(from, g_peers.peers[slot].connect_key);
        bc_handle_peer_disconnect(slot, false);
    }
}

bool bc_server_fire_pulse(int slot, i32 cannon_id, i32 target_id, bc_vec3_t dir)
{
    u8 msg[32];
    bc_pulse_event_t ev;
    /* The byte after the weapon is the firing player's number: none. */
    const int len = bc_build_pulse_fire(msg, sizeof(msg), cannon_id, 0,
                                        dir.x, dir.y, dir.z, true, target_id);
    if (len <= 9) return false;
    msg[9] |= 0x01;                     /* with its sound, as the original sends it */
    if (!bc_parse_pulse_fire(msg, len, &ev)) return false;
    const bc_subsystem_def_t *cannon = pulse_weapon(&g_peers.peers[slot], cannon_id);
    if (!cannon || !bc_registry_find_projectile(&g_registry, cannon->projectile)) return false;

    /* The way a player's shot goes: it counts for the games that are shown it. */
    const bc_fired_t shot = { .bolt = true, .sounds = true, .weapon = cannon_id,
                             .target = target_id, .at_ms = bc_ms_now() };
    bc_shot_fired(slot, &shot, msg, len);
    launch_pulse(slot, &ev);
    bc_shot_over(msg, len);
    return true;
}

void bc_server_blast(int from_slot)
{
    const bc_peer_t *from = &g_peers.peers[from_slot];
    const bc_ship_class_t *from_cls =
        bc_registry_get_ship(&g_registry, from->class_index);
    if (!from_cls) return;
    const f32 reach = from_cls->blast_known ? from_cls->blast_reach : 2.0f * from_cls->radius,
              most = from_cls->blast_known ? from_cls->blast_damage : 0.1f * from_cls->hull_hp;
    if (!(most > 0.0f && reach > 0.0f)) return;

    for (int i = 1; i < bc_ship_slots(); i++) {
        bc_peer_t *p = &g_peers.peers[i];
        const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, p->class_index);
        if (i == from_slot || !cls || p->state != PEER_IN_GAME || !p->has_ship ||
            !p->ship.alive || !bc_same_place(&from->ship, &p->ship))
            continue;
        const f32 dist = bc_vec3_len(bc_vec3_sub(p->ship.pos, from->ship.pos));
        if (dist >= reach) continue;

        f32 hp_snap[BC_MAX_SUBSYSTEMS];
        memcpy(hp_snap, p->ship.subsystem_hp, sizeof(hp_snap));
        bc_combat_apply_damage(&p->ship, cls, (1.0f - dist / reach) * most, reach,
                               from->ship.pos, true, reach);
        if (p->ship.alive) generate_damage_events(i, hp_snap, cls);
        else lose_ship(i, cls, hp_snap, from_slot, 0, "blast");
    }
}

/* --- Set from outside the game --- */

void bc_set_condition(int slot, int hp_index, f32 value, const char *by)
{
    bc_peer_t *peer = &g_peers.peers[slot];
    bc_ship_state_t *ship = &peer->ship;
    const bc_ship_class_t *cls = bc_registry_get_ship(&g_registry, peer->class_index);
    f32 max = 0.0f;
    if (!cls || !ship->alive || !bc_ship_part(cls, hp_index, &max)) return;

    f32 hp_snap[BC_MAX_SUBSYSTEMS];
    memcpy(hp_snap, ship->subsystem_hp, sizeof(hp_snap));
    value = fminf(fmaxf(value, 0.0f), max);
    if (hp_index == bc_ship_hull_index(cls)) bc_ship_set_hull_hp(ship, cls, value);
    else ship->subsystem_hp[hp_index] = value;
    bc_combat_check_lost(ship, cls);
    if (ship->alive) generate_damage_events(slot, hp_snap, cls);
    else lose_ship(slot, cls, hp_snap, -1, 0, by);
}

void bc_handle_packet(const bc_addr_t *from, u8 *data, int len)
{
    handle_packet(from, data, len);
    bc_stel_done();
}
