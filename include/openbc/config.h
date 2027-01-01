#ifndef OPENBC_CONFIG_H
#define OPENBC_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#include "openbc/opcodes.h"

/* What a number may be, on the command line and in server.toml alike. The original
 * offers fixed choices for these, so a wrong one is refused and not rounded. A round's
 * limit is -1 for none, else what fits the byte clients are told it in, 255 meaning
 * none there. */
#define OBC_PORT_MAX        65535
#define OBC_SEATS_MAX       BC_MAX_PLAYERS      /* one of them the server's own */
#define OBC_SYSTEM_MAX      99      /* the original has 9, a mod may have more */
#define OBC_ROUND_LIMIT_MAX 254
#define OBC_RESTART_MAX     86400

/* Maximum counts for array fields in obc_server_cfg_t. */
#define OBC_CFG_MODULES_MAX    16
#define OBC_CFG_MASTERS_MAX    16
#define OBC_CFG_MOD_PACKS_MAX   8
#define OBC_CFG_MODCFG_MAX     32

/*
 * A single key=value pair in a module's [modules.config] sub-table.
 * All values are stored as strings regardless of their TOML type.
 */
typedef struct {
    char key[64];
    char val[256];
} obc_mod_kv_t;

/*
 * Configuration for one [[modules]] entry in server.toml.
 * Exactly one of dll[] or lua[] will be non-empty for a valid module.
 */
typedef struct {
    char        name[64];
    /* SECURITY: dll/lua paths are admin-controlled in server.toml today.
     * When module loading is added, enforce allowlisted base directories and
     * reject traversal sequences (e.g. "../"). */
    char        dll[256];
    char        lua[256];
    obc_mod_kv_t kv[OBC_CFG_MODCFG_MAX];
    int          kv_count;
} obc_module_cfg_t;

/*
 * Complete server configuration parsed from server.toml.
 * All string fields use fixed-size arrays — no heap allocation.
 *
 * Layering:  obc_config_defaults() → obc_config_load() → CLI args
 * Fields absent from the TOML file keep their default values.
 */
typedef struct {
    /* [server] */
    uint16_t port;
    int      max_players;
    int      captains;        /* computer captains the server runs, 0 = none */
    char     captain_ships[2048];   /* the only ones they fly, "Galaxy,Warbird"; empty = all */
    char     name[64];        /* Capped at GameSpy hostname field size */
    char     password[512];   /* "" = anybody may join; longer than a game can send */
    char     log_level[16];   /* quiet|error|warn|info|debug|trace */
    char     log_file[256];   /* empty = auto-generate */

    /* [game] */
    char map[64];             /* Capped at GameSpy missionscript field size */
    int  system;              /* Star system index 1-9 */
    bool system_set;          /* it was given, not left as it comes */
    char maps[192];           /* A new map each round, "1,4,9"; empty = off */
    char team_ships[2][512];  /* Ships nobody flies on each side, "Galaxy,Warbird"; empty = the usual ones */
    bool maps_shuffled;       /* shuffled rather than in the list's order */
    bool all_maps;            /* see --all-maps */
    bool all_systems;         /* see --all-systems */
    bool stations;            /* see --stations */
    bool time_limit_set, frag_limit_set; /* Explicit -1 overrides a mode default. */
    int  time_limit;          /* Minutes; -1 = no limit */
    int  restart_after;       /* Seconds from a round to the next; 0 = never */
    int  frag_limit;          /* Tens of thousands of points; -1 = no limit */
    bool collision_damage;
    bool clear_wrecks;          /* see --keep-wrecks */
    bool mend_first_switch;     /* see --mend-first-switch */
    bool fresh_music;           /* see --no-fresh-music */
    bool torpedo_fix;           /* see --torpedo-fix */
    char shot_record[200];      /* see --shot-record */
    char shot_record_key_file[260];
    bool clock_fix;             /* see --clock-fix */
    bool friendly_fire;
    /* Friendly-fire tracking (Issue #203). Independent of friendly_fire, which
     * gates whether FF damage applies at all; these control accumulation /
     * warnings / game-over. mode: "permissive" (default), "warning", "strict". */
    char friendly_fire_mode[16];
    double friendly_fire_tolerance;       /* FF damage that ends game (strict) */
    double friendly_fire_warning_points;  /* FF damage that fires a warning */
    int  difficulty;          /* 0=Easy, 1=Normal, 2=Hard */
    int  respawn_time;        /* Seconds */
    char mission_file[256];   /* Additional mission-specific event bindings */
    char mode_file[256];      /* Optional game-mode TOML path */

    /* [data] */
    char registry[256];       /* Ship data directory; empty = auto-detect */
    char manifest_path[256];  /* Hash manifest JSON; empty = auto-detect */
    char scripts[256];        /* Folder of a modded game: its scripts are checked, none is run yet */
    bool allow_unknown_scripts;     /* also those not in manifests/known-scripts.txt */
    char mod_packs[OBC_CFG_MOD_PACKS_MAX][256];
    int  mod_pack_count;

    /* [telemetry]: off while address is empty, see docs/telemetry/README.md */
    char telemetry_address[256];  /* file:<path> or http://<host>:<port> */
    char telemetry_user[64];
    char telemetry_password[256];
    char telemetry_key[128];      /* names and addresses are hashed with it */
    char telemetry_run[128];
    char telemetry_machine[64];
    char telemetry_scene[64];
    char telemetry_build[64];
    bool telemetry_personal;      /* names, addresses and message bytes as they are */

    /* [gamespy] */
    bool gamespy_enabled;
    bool lan_discovery;
    bool gamespy_public;        /* false: no master server is told of this one */
    char masters[OBC_CFG_MASTERS_MAX][256];  /* host:port strings */
    int  master_count;

    /* [master] */
    int heartbeat_interval;   /* Read but not used: masters get the original timing */

    /* [[modules]] */
    obc_module_cfg_t modules[OBC_CFG_MODULES_MAX];
    int              module_count;

    /* [rcon]: off without a port and a secret */
    int      rcon_port;
    char     rcon_secret_file[260];
    char     rcon_bind[20];           /* empty: 127.0.0.1 */
    bool     rcon_allow_public;

    bool refused;             /* a file was given that may not be run with */
} obc_server_cfg_t;

/*
 * Fill cfg with hardcoded defaults matching stock server.toml.
 * Always call this before obc_config_load() or obc_config_load_str().
 */
void obc_config_defaults(obc_server_cfg_t *cfg);

/*
 * Load a TOML file at path into cfg.  Fields present in the file override
 * current values; absent fields are left untouched.
 *
 * Returns true on success.
 * Returns false (silently) if there is no such file: a missing server.toml is
 * not an error. A file that was asked for by name is the caller's to insist on.
 * Returns false (with stderr message) if the file cannot be opened, read or parsed, or holds
 * a number that is not allowed; cfg->refused is then set and nothing should start.
 */
bool obc_config_load(const char *path, obc_server_cfg_t *cfg);

/*
 * Parse TOML from a NUL-terminated string into cfg.
 * Useful for unit tests and embedded configuration.
 * Fields present in src override cfg; absent fields are left untouched.
 *
 * Returns true on success, false on parse failure or a number that is not allowed.
 */
bool obc_config_load_str(const char *src, obc_server_cfg_t *cfg);

/*
 * Release resources held by cfg.  Currently a no-op (all strings are
 * fixed-size arrays).  Reserved for future dynamically-allocated fields.
 */
void obc_config_free(obc_server_cfg_t *cfg);

/*
 * Per-module config accessors.
 * All return default_val if the module or key is not found.
 * obc_config_mod_string() returns a pointer into cfg — do not free it.
 */
const char *obc_config_mod_string(const obc_server_cfg_t *cfg,
                                   const char *module_name,
                                   const char *key,
                                   const char *default_val);
int         obc_config_mod_int   (const obc_server_cfg_t *cfg,
                                   const char *module_name,
                                   const char *key,
                                   int         default_val);
double      obc_config_mod_float (const obc_server_cfg_t *cfg,
                                   const char *module_name,
                                   const char *key,
                                   double      default_val);
bool        obc_config_mod_bool  (const obc_server_cfg_t *cfg,
                                   const char *module_name,
                                   const char *key,
                                   bool        default_val);

#endif /* OPENBC_CONFIG_H */
