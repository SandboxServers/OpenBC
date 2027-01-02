#include "openbc/server_state.h"
#include "openbc/access.h"

bc_holes_t g_holes[BC_SHIP_SLOTS];

void bc_holes_add(int slot, bc_vec3_t at, f32 radius, f32 strength)
{
    bc_holes_t *h = &g_holes[slot];
    h->holes[h->next] = (bc_hole_t){ at, radius, strength };
    h->next = (h->next + 1) % BC_MAX_HOLES;
    if (h->count < BC_MAX_HOLES) h->count++;
}

/* --- Server configuration (loaded from server.toml, then overridden by CLI) --- */

obc_server_cfg_t g_server_cfg;

/* --- Session statistics --- */

bc_session_stats_t g_stats;

/* --- Server state --- */

volatile bool g_running = true;
#ifdef _WIN32
HANDLE g_shutdown_done;  /* Signaled after main thread completes cleanup */
#endif

bc_socket_t    g_socket;       /* Game port (default 22101) */
bc_socket_t    g_query_socket; /* LAN query port (6500) */
bool           g_query_socket_open = false;
bc_peer_mgr_t  g_peers;
bc_server_info_t g_info;

/* Ship data registry (Phase E: server-authoritative damage) */
bc_game_registry_t g_registry;
bool               g_registry_loaded = false;
bc_torpedo_mgr_t   g_torpedoes;
bc_world_t         g_world;

/* System lookup table: index 1-9 maps to SpeciesToSystem key + display name.
 * Keys come from Multiplayer/SpeciesToSystem.py. The names are what the original's map
 * menu shows for those keys, from its data/TGL/Systems.TGL.
 * A mod has others, and counts them its own way: see bc_rotation_name_map(). */
bc_system_entry_t g_system_table[SYSTEM_TABLE_SIZE] = {
    [0] = { NULL,       NULL },            /* unused (1-based indexing) */
    [1] = { "Multi1",   "Asteroids" },
    [2] = { "Multi2",   "Planetorama" },
    [3] = { "Multi3",   "Space" },
    [4] = { "Multi4",   "Sunny" },
    [5] = { "Multi5",   "Cloudy" },
    [6] = { "Multi6",   "Showers" },
    [7] = { "Multi7",   "Star System" },
    [8] = { "Albirea3", "Albirea" },       /* campaign map; the region ships are in */
    [9] = { "Poseidon2", "Poseidon" },     /* the same */
};

/* Game settings */
bool        g_collision_dmg = true;
bool        g_clear_wrecks = true;
bool        g_mend_first_switch = false;
bool        g_warp_beam_guard = true;
bool        g_fresh_music = true;
u32 g_warn_at[2] = { 2000, 2600 };
bool        g_all_maps = false;
bool        g_all_systems = false;
bool        g_stations = false;
bool        g_torpedo_fix = false;
bool        g_clock_fix = false;
u32         g_required_parts = 0;
bool        g_friendly_fire = false;
int         g_named_shots_after = -1;
const char *g_map_name = "Multiplayer.Episode.Mission1.Mission1";
int         g_system_index = 1;   /* Star system 1-9 (SpeciesToSystem) */
u32         g_bound_ip;
int         g_max_players = BC_DEFAULT_SEATS;  /* Total slots incl. dedi */
int         g_time_limit = -1;    /* Minutes, -1 = no limit */
u32         g_ship_losses[BC_SHIP_SLOTS];
int         g_restart_after = 30; /* Seconds from a round to the next, 0 = never */
int         g_frag_limit = -1;    /* Tens of thousands of points, -1 = no limit */
int         g_chat_limit = 8;     /* Chat lines a second per player, 0 = no limit */
bool        g_use_score_limit = true;   /* as every stock mission; false: kills */
f32         g_game_time = 0.0f;
f32         g_round_end_time = -1.0f;
bool        g_team_mode = false;
bool        g_accept_new_players = true;
bool        g_dedi_listed = true;

/* Win condition */
bool g_game_ended = false;
bool g_base_lost = false;       /* Mission5's starbase has been destroyed */

/* Friendly-fire tracking (Issue #203). Defaults to PERMISSIVE (no tracking).
 * Stock default is WARNING with warning_points=100. Configured at startup via
 * bc_ff_configure() from server.toml / CLI. */
bc_friendly_fire_t g_ff = {
    BC_FF_MODE_PERMISSIVE,  /* mode */
    1000.0f,                /* tolerance */
    0.0f,                   /* current */
    100.0f,                 /* warning_points (stock default) */
    false,                  /* game_over_on_threshold */
    false                   /* warned */
};

i32 g_player_scores[BC_MAX_PLAYERS];
i32 g_player_kills[BC_MAX_PLAYERS];
i32 g_player_deaths[BC_MAX_PLAYERS];
u8  g_player_teams[BC_MAX_PLAYERS];
i32 g_team_scores[2];
i32 g_team_kills[2];
bc_damage_ledger_entry_t g_damage_ledger[BC_SHIP_SLOTS][BC_MAX_PLAYERS];
f32 g_last_hit_time[BC_MAX_PLAYERS];
bc_reconnect_score_t g_reconnect_scores[BC_MAX_PLAYERS];
bc_player_ids_t g_player_ids;
bc_gone_score_t g_gone_scores[BC_LAST_PLAYER_ID + 1];
f32 g_gone_damage[BC_SHIP_SLOTS][BC_LAST_PLAYER_ID + 1];

/* Manifest / checksum validation */
bc_manifest_t g_manifest;
bool          g_manifest_loaded = false;
bool          g_no_checksum = false;  /* --no-checksum */
const char   *g_password = "";
const char   *g_banlist_path = BC_BANLIST_DEFAULT;   /* as the original's, where it runs */

/* Master servers */
bc_master_list_t g_masters;
