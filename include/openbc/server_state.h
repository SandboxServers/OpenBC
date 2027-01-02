#ifndef OPENBC_SERVER_STATE_H
#define OPENBC_SERVER_STATE_H

#include "openbc/config.h"
#include "openbc/player_ids.h"
#include "openbc/types.h"
#include "openbc/net.h"
#include "openbc/peer.h"
#include "openbc/manifest.h"
#include "openbc/master.h"
#include "openbc/ship_data.h"
#include "openbc/combat.h"
#include "openbc/tick.h"
#include "openbc/torpedo_tracker.h"
#include "openbc/world.h"
#include "openbc/gamespy.h"

#ifdef _WIN32
#  include <windows.h>
#endif

/* --- Session statistics types --- */

typedef struct {
    char name[BC_PLAYER_NAME_SIZE];
    u32  connect_time;      /* GetTickCount() when connected */
    u32  disconnect_time;   /* GetTickCount() when left (0 = still connected) */
} player_record_t;

typedef struct {
    u32  start_time;
    u32  total_connections;
    u32  peak_players;
    u32  boots_full;
    u32  boots_checksum;
    u32  disconnects;
    u32  timeouts;
    u32  gamespy_queries;
    u32  reliable_retransmits;
    u32  opcodes_recv[256];
    u32  opcodes_rejected[256];   /* unhandled or wrong-state opcodes */
    player_record_t players[32];
    int  player_count;
} bc_session_stats_t;

/* System lookup table entry */
typedef struct {
    const char *key;    /* System key: "Multi1", "Multi2", etc. */
    const char *name;   /* Display name: "Asteroids", etc. */
} bc_system_entry_t;

#define SYSTEM_TABLE_SIZE 100

/* --- Server globals --- */

extern obc_server_cfg_t    g_server_cfg;
extern bc_session_stats_t  g_stats;
extern volatile bool       g_running;
#ifdef _WIN32
extern HANDLE              g_shutdown_done;
#endif

extern bc_socket_t         g_socket;
extern bc_socket_t         g_query_socket;
extern bool                g_query_socket_open;
extern bc_peer_mgr_t       g_peers;
/* The ships there can be: the players', the starbase, and more of the server's own. */
static inline int bc_ship_slots(void) { return BC_BASE_SLOT + 1 + g_peers.more_ships; }

extern bc_server_info_t    g_info;

extern bc_game_registry_t  g_registry;
extern bool                g_registry_loaded;
extern bc_torpedo_mgr_t    g_torpedoes;

/* The holes in a player's hull, as clients draw them: a player who joins later is told
 * of them. The oldest give way. In the ship's own frame and in game units. */
#define BC_MAX_HOLES 128
typedef struct {
    bc_vec3_t at;
    f32       radius, strength;
} bc_hole_t;
typedef struct {
    bc_hole_t holes[BC_MAX_HOLES];
    int       count, next;
} bc_holes_t;
extern bc_holes_t          g_holes[BC_SHIP_SLOTS];
void bc_holes_add(int slot, bc_vec3_t at, f32 radius, f32 strength);
extern bc_world_t          g_world;

extern bc_system_entry_t g_system_table[SYSTEM_TABLE_SIZE];

extern bool        g_collision_dmg;
extern bool        g_clear_wrecks;    /* see clear_wreck_under() */
extern bool        g_mend_first_switch;   /* see mend_first_switch() */
extern bool        g_warp_beam_guard;     /* see stop_beams_of_warp() */
extern bool        g_fresh_music;     /* see start_music_afresh() */
extern u32 g_warn_at[2];    /* shots at which the two warnings are said */
extern bool        g_clock_fix;       /* offer the clock part of that file too */
extern bool        g_light_fix;       /* and the part against a torpedo's light left on a ship */
/* Parts a player's game must have, or it is not let in: for what the server cannot do
 * without, as the single-player systems. 0: the file is never a condition. */
extern u32         g_required_parts;
extern bool        g_torpedo_fix;     /* offer stock clients our file (client_fix.h) */
extern bool        g_friendly_fire;
extern int         g_named_shots_after;   /* see bc_shot_fired(); -1: not given, -2: off */
extern const char *g_map_name;
extern int         g_system_index;
#define BC_STOCK_MAPS 9
extern bool        g_all_maps;        /* every stock map at once, to warp between */
extern bool        g_all_systems;     /* and the single-player systems, for who has our file */
extern bool        g_stations;        /* and Starbase 12 and Vesuvi with their stations */
extern int         g_max_players;
extern u32         g_bound_ip;          /* the one address listened on, 0 = all */
extern int         g_time_limit;
extern u32         g_ship_losses[BC_SHIP_SLOTS];  /* ships lost from each seat, ever */
extern int         g_restart_after;
extern int         g_frag_limit;
extern f32         g_game_time;
extern f32         g_round_end_time;
extern bool        g_use_score_limit;
extern bool        g_team_mode;
extern bool        g_accept_new_players;
extern bool        g_dedi_listed;        /* "Dedicated Server" in the query's players */

extern bool             g_game_ended;
extern bool             g_base_lost;

#define BC_TEAM_NONE 0xFF

/* --- Friendly-fire tracking (Issue #203) ---
 * Core types (bc_ff_mode_t, bc_friendly_fire_t, bc_ff_outcome_t) and the pure
 * accumulation step bc_ff_step() live in <openbc/combat.h>. The declarations
 * below are the server-side global + I/O wrappers. */

extern bc_friendly_fire_t g_ff;

/* Reset FF accumulator/latch to a fresh round (keeps configured thresholds). */
void bc_ff_reset_round(void);
void bc_keep_empty_server_open(void);

/* Before the first person among captains takes a seat: a new round, if it has a limit
 * and they were not in this one. Then what tells that they were, and the clock, which
 * stands still while the captains are alone. */
void bc_round_for_first_person(u32 ip);
/* A person's files are as they must be, and they have yet to hear of the round. */
void bc_round_for_accepted_person(void);
/* Captains with no person among them, or nobody at all on a server with captains. */
bool bc_captains_alone(void);
/* Rounds and maps go on with only the captains there: they have a list of maps, or
 * every map at once, and a time from one round to the next. */
bool bc_rounds_run_alone(void);
/* The captains are alone, and the round's time and end wait for a person. */
bool bc_round_waits_for_people(void);
/* In the game, the captains not counted */
int bc_people_present(void);
/* A tick of the game clock, which starts over where no person has been for long: the
 * seconds taken off it, 0 if it runs on. */
f32 bc_tick_game_clock(bc_match_clock_t *clock, u32 elapsed_ms);
/* The captains leave and join again. */
void bc_restart_captains(void);
void bc_note_person_left(u32 ip);
void bc_hold_round_clock(f32 before, f32 now, f32 dropped);

/* The numbers a seat's ships have had, so that no captain repeats one: a game that has
 * had a number may not take it again. Never forgotten while the server runs. */
void bc_note_ship_number(int seat, i32 object_id, bool captain);
i32  bc_next_ship_number(int seat);
void bc_next_round_tick(f32 dt);

/* Configure the FF tracker from the parsed three-mode config. Sets thresholds
 * and game-over policy based on mode; resets the round accumulator. */
void bc_ff_configure(bc_ff_mode_t mode, f32 tolerance, f32 warning_points);

/* Record same-team (friendly-fire) damage and react per the configured mode.
 * Wraps bc_ff_step() on g_ff and performs the side effects: fires a one-shot
 * warning chat at warning_points and (STRICT only) triggers END_GAME once
 * `current` exceeds tolerance. Returns true if the warning fired on this call. */
bool bc_ff_record(f32 damage_amount);

typedef struct {
    f32 shield_damage;
    f32 hull_damage;
} bc_damage_ledger_entry_t;

/* When the player's ship was last hit by another, in game time. */
extern f32 g_last_hit_time[BC_MAX_PLAYERS];

typedef struct {
    bool valid;
    char name[BC_PLAYER_NAME_SIZE];
    i32 score;
    i32 kills;
    i32 deaths;
    u8  team_id;
    int old_slot;
} bc_reconnect_score_t;

extern i32 g_player_scores[BC_MAX_PLAYERS];
extern i32 g_player_kills[BC_MAX_PLAYERS];
extern i32 g_player_deaths[BC_MAX_PLAYERS];
extern u8  g_player_teams[BC_MAX_PLAYERS];
extern i32 g_team_scores[2];
extern i32 g_team_kills[2];
extern bc_damage_ledger_entry_t
    g_damage_ledger[BC_SHIP_SLOTS][BC_MAX_PLAYERS];
extern bc_reconnect_score_t g_reconnect_scores[BC_MAX_PLAYERS];
extern bc_player_ids_t g_player_ids;

/* The score of a player number whose player has gone. The original never takes an entry
 * off its list, and gives a newcomer all of them. Emptied, not removed, by a restart. */
typedef struct {
    bool listed;
    i32  kills, deaths, score;
    u8   team_id;
    char name[BC_PLAYER_NAME_SIZE];  /* whom to give it to, if they come back */
} bc_gone_score_t;

extern bc_gone_score_t g_gone_scores[BC_LAST_PLAYER_ID + 1];

/* What players who have since left did to each ship, by player number. The original
 * keeps damage by number and never drops it, so they are credited when it dies. */
extern f32 g_gone_damage[BC_SHIP_SLOTS][BC_LAST_PLAYER_ID + 1];

extern bc_manifest_t    g_manifest;
extern bool             g_manifest_loaded;
extern bool             g_no_checksum;
extern const char      *g_password;     /* "" = none */
extern const char      *g_banlist_path; /* see openbc/access.h */

extern bc_master_list_t g_masters;

#endif /* OPENBC_SERVER_STATE_H */
