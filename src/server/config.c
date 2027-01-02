#include "openbc/config.h"
#include "openbc/nearest.h"
#include "toml/toml.h"

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* -------------------------------------------------------------------------
 * Internal helpers
 * ---------------------------------------------------------------------- */

#define OBC_CFG_MAX_FILE_BYTES (1024L * 1024L)

static void str_copy(char *dst, size_t dstsz, const char *src)
{
    if (!dst || dstsz == 0 || !src) return;

    size_t src_len = strlen(src);
    size_t copy_len = src_len;
    if (copy_len >= dstsz) {
        fprintf(stderr,
                "config: warning: truncating a value to %zu chars\n",
                dstsz - 1);         /* not which: it may be the password */
        copy_len = dstsz - 1;
    }

    memcpy(dst, src, copy_len);
    dst[copy_len] = '\0';
}

/* The file being read, for what is said about it. */
static const char *g_reading = "server.toml";

static void refuse_maps(obc_server_cfg_t *cfg)
{
    fprintf(stderr, "config: %s: [game].maps takes a list of map numbers like [1, 4, 9], "
            "and [game].map_order \"listed\" or \"shuffled\"\n", g_reading);
    cfg->refused = true;
}

static void refuse_ships(obc_server_cfg_t *cfg, const char *key)
{
    fprintf(stderr, "config: %s: %s takes a list of ships' names like "
            "[\"Galaxy\", \"Warbird\"]\n", g_reading, key);
    cfg->refused = true;
}

/* The rotation: [game].maps and [game].map_order. */
static void take_maps(obc_server_cfg_t *cfg, const toml_table_t *game)
{
    toml_value_t order = toml_table_string(game, "map_order");
    if (order.ok) {
        cfg->maps_shuffled = strcmp(order.u.s, "shuffled") == 0;
        if (!cfg->maps_shuffled && strcmp(order.u.s, "listed") != 0) refuse_maps(cfg);
        free(order.u.s);
    }
    toml_array_t *maps = toml_table_array(game, "maps");
    if (!maps) return;
    cfg->maps[0] = '\0';
    size_t used = 0;
    for (int i = 0; i < toml_array_len(maps); i++) {
        toml_value_t map = toml_array_int(maps, i);
        int n = !map.ok || map.u.i < 1 || map.u.i > OBC_SYSTEM_MAX ? -1
              : snprintf(cfg->maps + used, sizeof(cfg->maps) - used, "%s%d",
                         used ? "," : "", (int)map.u.i);
        if (n < 0 || used + (size_t)n >= sizeof(cfg->maps)) {
            refuse_maps(cfg);
            return;
        }
        used += (size_t)n;
    }
}

/* Names of ships, kept as "Galaxy,Warbird". Whether the game has them is seen once its
 * data is read. */
static void take_ships(obc_server_cfg_t *cfg, toml_array_t *ships, const char *key,
                       char *out, size_t room)
{
    size_t used = 0;
    if (!ships) return;
    out[0] = '\0';
    for (int i = 0; i < toml_array_len(ships); i++) {
        toml_value_t ship = toml_array_string(ships, i);
        const int n = !ship.ok || !ship.u.s[0] || strchr(ship.u.s, ',') ? -1
                    : snprintf(out + used, room - used, "%s%s", used ? "," : "", ship.u.s);
        if (ship.ok) free(ship.u.s);
        if (n < 0 || used + (size_t)n >= room) {
            refuse_ships(cfg, key);
            return;
        }
        used += (size_t)n;
    }
}

static void take_team_ships(obc_server_cfg_t *cfg, const toml_table_t *game)
{
    take_ships(cfg, toml_table_array(game, "team1_ships"), "[game].team1_ships",
               cfg->team_ships[0], sizeof(cfg->team_ships[0]));
    take_ships(cfg, toml_table_array(game, "team2_ships"), "[game].team2_ships",
               cfg->team_ships[1], sizeof(cfg->team_ships[1]));
}

/* A number the file may hold: absent leaves *out alone; anything but a whole number
 * from least to most (or -1 where that means none) refuses the file. */
static void take_int(obc_server_cfg_t *cfg, const toml_table_t *table,
                     const char *section, const char *key, int least, int most,
                     bool or_none, int *out)
{
    bool there = false;
    for (int i = 0; i < toml_table_len(table) && !there; i++) {
        int length = 0;
        const char *name = toml_table_key(table, i, &length);
        there = name && strcmp(name, key) == 0;
    }
    if (!there) return;

    toml_value_t value = toml_table_int(table, key);
    if (value.ok && ((value.u.i >= least && value.u.i <= most) ||
                     (or_none && value.u.i == -1))) {
        *out = (int)value.u.i;
        return;
    }
    fprintf(stderr, "config: %s: [%s].%s", g_reading, section, key);
    if (value.ok) fprintf(stderr, " = %lld", (long long)value.u.i);
    fprintf(stderr, " is not allowed: it takes a whole number from %d to %d%s\n",
            least, most, or_none ? ", or -1 for none" : "");
    cfg->refused = true;
}

static void warn_capacity_overflow(const char *field, int value, int max_value)
{
    fprintf(stderr,
            "config: warning: %s has %d entries (max %d); extras ignored\n",
            field, value, max_value);
}

static int clamp_with_warning(const char *field, int value, int max_value)
{
    if (value > max_value) {
        warn_capacity_overflow(field, value, max_value);
        return max_value;
    }
    return value;
}

static void process_server_section(toml_table_t *root, obc_server_cfg_t *cfg)
{
    toml_table_t *server = toml_table_table(root, "server");
    if (!server) return;

    int port = cfg->port;
    take_int(cfg, server, "server", "port", 1, OBC_PORT_MAX, false, &port);
    cfg->port = (uint16_t)port;
    take_int(cfg, server, "server", "max_players", 1, OBC_SEATS_MAX, false,
             &cfg->max_players);
    take_int(cfg, server, "server", "captains", 0, OBC_SEATS_MAX - 1, false,
             &cfg->captains);
    take_ships(cfg, toml_table_array(server, "captain_ships"), "[server].captain_ships",
               cfg->captain_ships, sizeof(cfg->captain_ships));

    toml_value_t value;
    value = toml_table_string(server, "name");
    if (value.ok) {
        str_copy(cfg->name, sizeof(cfg->name), value.u.s);
        free(value.u.s);
    }

    value = toml_table_string(server, "password");
    if (value.ok) {
        str_copy(cfg->password, sizeof(cfg->password), value.u.s);
        free(value.u.s);
    }

    value = toml_table_string(server, "log_level");
    if (value.ok) {
        str_copy(cfg->log_level, sizeof(cfg->log_level), value.u.s);
        free(value.u.s);
    }

    value = toml_table_string(server, "log_file");
    if (value.ok) {
        str_copy(cfg->log_file, sizeof(cfg->log_file), value.u.s);
        free(value.u.s);
    }
}

static void process_rcon_section(toml_table_t *root, obc_server_cfg_t *cfg)
{
    toml_table_t *rcon = toml_table_table(root, "rcon");
    if (!rcon) return;
    take_int(cfg, rcon, "rcon", "port", 1, OBC_PORT_MAX, false, &cfg->rcon_port);
    toml_value_t value = toml_table_string(rcon, "secret_file");
    if (value.ok) {
        str_copy(cfg->rcon_secret_file, sizeof(cfg->rcon_secret_file), value.u.s);
        free(value.u.s);
    }
    value = toml_table_string(rcon, "bind");
    if (value.ok) {
        str_copy(cfg->rcon_bind, sizeof(cfg->rcon_bind), value.u.s);
        free(value.u.s);
    }
    value = toml_table_bool(rcon, "allow_public");
    if (value.ok) cfg->rcon_allow_public = value.u.b != 0;
}

static void process_game_section(toml_table_t *root, obc_server_cfg_t *cfg)
{
    toml_table_t *game = toml_table_table(root, "game");
    if (!game) return;

    toml_value_t value = toml_table_string(game, "map");
    if (value.ok) {
        str_copy(cfg->map, sizeof(cfg->map), value.u.s);
        free(value.u.s);
    }

    take_int(cfg, game, "game", "system", 1, OBC_SYSTEM_MAX, false, &cfg->system);
    cfg->system_set = toml_table_int(game, "system").ok;
    take_maps(cfg, game);
    take_team_ships(cfg, game);
    take_int(cfg, game, "game", "time_limit", 1, OBC_ROUND_LIMIT_MAX, true,
             &cfg->time_limit);
    take_int(cfg, game, "game", "restart_after", 0, OBC_RESTART_MAX, false,
             &cfg->restart_after);
    take_int(cfg, game, "game", "frag_limit", 1, OBC_ROUND_LIMIT_MAX, true,
             &cfg->frag_limit);
    take_int(cfg, game, "game", "chat_limit", 0, OBC_ROUND_LIMIT_MAX, false,
             &cfg->chat_limit);

    value = toml_table_bool(game, "collision_damage");
    if (value.ok) cfg->collision_damage = value.u.b;

    value = toml_table_bool(game, "clear_wrecks");
    if (value.ok) cfg->clear_wrecks = value.u.b;
    value = toml_table_bool(game, "mend_first_switch");
    if (value.ok) cfg->mend_first_switch = value.u.b;
    value = toml_table_bool(game, "warp_beam_guard");
    if (value.ok) cfg->warp_beam_guard = value.u.b;
    value = toml_table_bool(game, "fresh_music");
    if (value.ok) cfg->fresh_music = value.u.b;
    value = toml_table_bool(game, "all_maps");
    if (value.ok) cfg->all_maps = value.u.b;
    value = toml_table_bool(game, "all_systems");
    if (value.ok) cfg->all_systems = value.u.b;
    value = toml_table_bool(game, "stations");
    if (value.ok) cfg->stations = value.u.b;
    value = toml_table_bool(game, "torpedo_fix");
    if (value.ok) cfg->torpedo_fix = value.u.b;
    value = toml_table_string(game, "shot_record");
    if (value.ok) {
        str_copy(cfg->shot_record, sizeof(cfg->shot_record), value.u.s);
        free(value.u.s);
    }
    value = toml_table_string(game, "shot_record_key_file");
    if (value.ok) {
        str_copy(cfg->shot_record_key_file, sizeof(cfg->shot_record_key_file), value.u.s);
        free(value.u.s);
    }
    value = toml_table_bool(game, "clock_fix");
    if (value.ok) cfg->clock_fix = value.u.b;

    value = toml_table_bool(game, "friendly_fire");
    if (value.ok) cfg->friendly_fire = value.u.b;

    value = toml_table_string(game, "friendly_fire_mode");
    if (value.ok) {
        if (strcmp(value.u.s, "permissive") != 0 && strcmp(value.u.s, "warning") != 0 &&
            strcmp(value.u.s, "strict") != 0) {
            fprintf(stderr, "config: %s: [game].friendly_fire_mode = \"%s\" is not allowed: "
                    "it takes permissive, warning or strict\n",
                    g_reading ? g_reading : "server.toml", value.u.s);
            cfg->refused = true;
        }
        str_copy(cfg->friendly_fire_mode, sizeof(cfg->friendly_fire_mode),
                 value.u.s);
        free(value.u.s);
    }

    value = toml_table_double(game, "friendly_fire_tolerance");
    if (value.ok && !isnan(value.u.d) && !isinf(value.u.d))
        cfg->friendly_fire_tolerance = value.u.d;

    value = toml_table_double(game, "friendly_fire_warning_points");
    if (value.ok && !isnan(value.u.d) && !isinf(value.u.d))
        cfg->friendly_fire_warning_points = value.u.d;

    take_int(cfg, game, "game", "difficulty", 0, 2, false, &cfg->difficulty);
    take_int(cfg, game, "game", "respawn_time", 0, 3600, false, &cfg->respawn_time);

    value = toml_table_string(game, "mode_file");
    if (value.ok) {
        str_copy(cfg->mode_file, sizeof(cfg->mode_file), value.u.s);
        free(value.u.s);
    }
}

static void process_data_section(toml_table_t *root, obc_server_cfg_t *cfg)
{
    toml_table_t *data = toml_table_table(root, "data");
    if (!data) return;

    toml_value_t value = toml_table_string(data, "registry");
    if (value.ok) {
        str_copy(cfg->registry, sizeof(cfg->registry), value.u.s);
        free(value.u.s);
    }

    value = toml_table_string(data, "manifest");
    if (value.ok) {
        str_copy(cfg->manifest_path, sizeof(cfg->manifest_path), value.u.s);
        free(value.u.s);
    }

    value = toml_table_string(data, "scripts");
    if (value.ok) {
        str_copy(cfg->scripts, sizeof(cfg->scripts), value.u.s);
        free(value.u.s);
    }

    value = toml_table_bool(data, "allow_unknown_scripts");
    if (value.ok) cfg->allow_unknown_scripts = value.u.b;

    toml_array_t *packs = toml_table_array(data, "mod_packs");
    if (!packs) return;

    int pack_count = toml_array_len(packs);
    pack_count = clamp_with_warning("[data].mod_packs", pack_count, OBC_CFG_MOD_PACKS_MAX);

    cfg->mod_pack_count = 0;
    for (int i = 0; i < pack_count; i++) {
        toml_value_t string_value = toml_array_string(packs, i);
        if (!string_value.ok) continue;

        str_copy(cfg->mod_packs[cfg->mod_pack_count],
                 sizeof(cfg->mod_packs[0]), string_value.u.s);
        free(string_value.u.s);
        cfg->mod_pack_count++;
    }
}

static void process_gamespy_section(toml_table_t *root, obc_server_cfg_t *cfg)
{
    toml_table_t *gamespy = toml_table_table(root, "gamespy");
    if (!gamespy) return;

    toml_value_t value = toml_table_bool(gamespy, "enabled");
    if (value.ok) cfg->gamespy_enabled = value.u.b;

    value = toml_table_bool(gamespy, "lan_discovery");
    if (value.ok) cfg->lan_discovery = value.u.b;

    value = toml_table_bool(gamespy, "public");
    if (value.ok) cfg->gamespy_public = value.u.b;

    toml_array_t *master_array = toml_table_array(gamespy, "master");
    if (!master_array) return;

    int master_count = toml_array_len(master_array);
    master_count = clamp_with_warning("[gamespy].master", master_count, OBC_CFG_MASTERS_MAX);

    cfg->master_count = 0;
    for (int i = 0; i < master_count; i++) {
        toml_value_t string_value = toml_array_string(master_array, i);
        if (!string_value.ok) continue;

        str_copy(cfg->masters[cfg->master_count],
                 sizeof(cfg->masters[0]), string_value.u.s);
        free(string_value.u.s);
        cfg->master_count++;
    }
}

static void process_master_section(toml_table_t *root, obc_server_cfg_t *cfg)
{
    toml_table_t *master = toml_table_table(root, "master");
    if (!master) return;

    take_int(cfg, master, "master", "heartbeat_interval", 10, 3600, false,
             &cfg->heartbeat_interval);
}

static void process_module_table(toml_table_t *module, obc_module_cfg_t *out_module)
{
    toml_value_t value = toml_table_string(module, "name");
    if (value.ok) {
        str_copy(out_module->name, sizeof(out_module->name), value.u.s);
        free(value.u.s);
    }

    value = toml_table_string(module, "dll");
    if (value.ok) {
        str_copy(out_module->dll, sizeof(out_module->dll), value.u.s);
        free(value.u.s);
    }

    value = toml_table_string(module, "lua");
    if (value.ok) {
        str_copy(out_module->lua, sizeof(out_module->lua), value.u.s);
        free(value.u.s);
    }

    toml_table_t *module_config = toml_table_table(module, "config");
    if (!module_config) return;

    int key_count = toml_table_len(module_config);
    if (key_count > OBC_CFG_MODCFG_MAX)
        warn_capacity_overflow("[modules.config]", key_count, OBC_CFG_MODCFG_MAX);

    for (int key_index = 0;
         key_index < key_count && out_module->kv_count < OBC_CFG_MODCFG_MAX;
         key_index++) {
        int key_length = 0;
        const char *key = toml_table_key(module_config, key_index, &key_length);
        (void)key_length;
        if (!key) continue;

        obc_mod_kv_t *kv = &out_module->kv[out_module->kv_count];
        str_copy(kv->key, sizeof(kv->key), key);

        toml_value_t string_value = toml_table_string(module_config, key);
        if (string_value.ok) {
            str_copy(kv->val, sizeof(kv->val), string_value.u.s);
            free(string_value.u.s);
            out_module->kv_count++;
            continue;
        }

        toml_value_t int_value = toml_table_int(module_config, key);
        if (int_value.ok) {
            snprintf(kv->val, sizeof(kv->val), "%lld", (long long)int_value.u.i);
            out_module->kv_count++;
            continue;
        }

        toml_value_t bool_value = toml_table_bool(module_config, key);
        if (bool_value.ok) {
            str_copy(kv->val, sizeof(kv->val), bool_value.u.b ? "true" : "false");
            out_module->kv_count++;
            continue;
        }

        toml_value_t double_value = toml_table_double(module_config, key);
        if (double_value.ok) {
            snprintf(kv->val, sizeof(kv->val), "%.17g", double_value.u.d);
            out_module->kv_count++;
            continue;
        }

        /* Nested arrays/tables inside [modules.config] are unsupported and
         * intentionally skipped. */
    }
}

static void process_modules_section(toml_table_t *root, obc_server_cfg_t *cfg)
{
    toml_array_t *modules = toml_table_array(root, "modules");
    if (!modules) return;

    int module_count = toml_array_len(modules);
    module_count = clamp_with_warning("[[modules]]", module_count, OBC_CFG_MODULES_MAX);

    cfg->module_count = 0;
    for (int i = 0; i < module_count; i++) {
        toml_table_t *module = toml_array_table(modules, i);
        if (!module) continue;

        obc_module_cfg_t *out_module = &cfg->modules[cfg->module_count];
        memset(out_module, 0, sizeof(*out_module));
        process_module_table(module, out_module);
        cfg->module_count++;
    }
}

/*
 * Process a parsed TOML root table into cfg.
 * All fields present in root override the current cfg values; absent
 * fields are left untouched.
 */
static void process_telemetry_section(toml_table_t *root, obc_server_cfg_t *cfg)
{
    toml_table_t *section = toml_table_table(root, "telemetry");
    if (!section) return;

    const struct { const char *key; char *to; size_t size; } texts[] = {
#define TEXT(key, field) { key, cfg->field, sizeof(cfg->field) }
        TEXT("address", telemetry_address), TEXT("user", telemetry_user),
        TEXT("password", telemetry_password), TEXT("key", telemetry_key),
        TEXT("run", telemetry_run), TEXT("machine", telemetry_machine),
        TEXT("scene", telemetry_scene), TEXT("build", telemetry_build),
#undef TEXT
    };
    for (size_t i = 0; i < sizeof(texts) / sizeof(texts[0]); i++) {
        toml_value_t value = toml_table_string(section, texts[i].key);
        if (value.ok) {
            str_copy(texts[i].to, texts[i].size, value.u.s);
            free(value.u.s);
        }
    }
    toml_value_t personal = toml_table_bool(section, "personal");
    if (personal.ok) cfg->telemetry_personal = personal.u.b;
}

/* Every section and key server.toml may hold. What is not here is warned about and
 * passed over, so that an old file still starts. */
typedef enum { KEY_NUMBER, KEY_TEXT, KEY_BOOL, KEY_DECIMAL, KEY_LIST, KEY_TABLE } key_type_t;
typedef struct { const char *section, *name; key_type_t type; } known_key_t;
static const known_key_t KEYS[] = {
    { "server", "port", KEY_NUMBER }, { "server", "max_players", KEY_NUMBER },
    { "server", "captains", KEY_NUMBER }, { "server", "captain_ships", KEY_LIST },
    { "server", "name", KEY_TEXT }, { "server", "password", KEY_TEXT },
    { "server", "log_level", KEY_TEXT }, { "server", "log_file", KEY_TEXT },
    { "game", "map", KEY_TEXT }, { "game", "system", KEY_NUMBER },
    { "game", "maps", KEY_LIST }, { "game", "map_order", KEY_TEXT }, { "game", "all_maps", KEY_BOOL },
    { "game", "all_systems", KEY_BOOL }, { "game", "stations", KEY_BOOL },
    { "game", "time_limit", KEY_NUMBER }, { "game", "restart_after", KEY_NUMBER },
    { "game", "frag_limit", KEY_NUMBER }, { "game", "collision_damage", KEY_BOOL },
    { "game", "clear_wrecks", KEY_BOOL }, { "game", "mend_first_switch", KEY_BOOL }, { "game", "warp_beam_guard", KEY_BOOL }, { "game", "fresh_music", KEY_BOOL }, { "game", "torpedo_fix", KEY_BOOL }, { "game", "clock_fix", KEY_BOOL }, { "game", "shot_record", KEY_TEXT }, { "game", "shot_record_key_file", KEY_TEXT }, { "game", "friendly_fire", KEY_BOOL },
    { "game", "friendly_fire_mode", KEY_TEXT },
    { "game", "friendly_fire_tolerance", KEY_DECIMAL },
    { "game", "friendly_fire_warning_points", KEY_DECIMAL },
    { "game", "difficulty", KEY_NUMBER }, { "game", "respawn_time", KEY_NUMBER },
    { "game", "mode_file", KEY_TEXT },
    { "game", "team1_ships", KEY_LIST }, { "game", "team2_ships", KEY_LIST },
    { "data", "registry", KEY_TEXT }, { "data", "manifest", KEY_TEXT },
    { "data", "scripts", KEY_TEXT }, { "data", "allow_unknown_scripts", KEY_BOOL },
    { "data", "mod_packs", KEY_LIST },
    { "gamespy", "enabled", KEY_BOOL }, { "gamespy", "lan_discovery", KEY_BOOL },
    { "gamespy", "public", KEY_BOOL },
    { "gamespy", "master", KEY_LIST },
    { "master", "heartbeat_interval", KEY_NUMBER },
    { "rcon", "port", KEY_NUMBER }, { "rcon", "secret_file", KEY_TEXT },
    { "rcon", "bind", KEY_TEXT }, { "rcon", "allow_public", KEY_BOOL },
    { "telemetry", "address", KEY_TEXT }, { "telemetry", "user", KEY_TEXT },
    { "telemetry", "password", KEY_TEXT }, { "telemetry", "key", KEY_TEXT },
    { "telemetry", "run", KEY_TEXT }, { "telemetry", "machine", KEY_TEXT },
    { "telemetry", "scene", KEY_TEXT }, { "telemetry", "build", KEY_TEXT },
    { "telemetry", "personal", KEY_BOOL },
    { "modules", "name", KEY_TEXT }, { "modules", "dll", KEY_TEXT },
    { "modules", "lua", KEY_TEXT }, { "modules", "config", KEY_TABLE },
};
#define KEY_COUNT (sizeof(KEYS) / sizeof(KEYS[0]))

/* Follows one line of the file as far as it matters for finding a section: whether it
 * ends inside a string of several lines, and how many brackets are open. */
static void scan_line(const char *p, char *quote, int *depth)
{
    while (*p && *p != '\n') {
        if (*quote) {                   /* inside a string of several lines */
            if (*quote == '"' && *p == '\\' && p[1] && p[1] != '\n') { p += 2; continue; }
            if (p[0] == *quote && p[1] == *quote && p[2] == *quote) { *quote = 0; p += 3; }
            else p++;
        } else if (*p == '#') {
            return;
        } else if (*p == '"' || *p == '\'') {
            const char c = *p;
            if (p[1] == c && p[2] == c) { *quote = c; p += 3; continue; }
            for (p++; *p && *p != '\n' && *p != c; p++)
                if (c == '"' && *p == '\\' && p[1] && p[1] != '\n') p++;
            if (*p == c) p++;
        } else {
            if (*p == '[' || *p == '{') (*depth)++;
            else if ((*p == ']' || *p == '}') && *depth > 0) (*depth)--;
            p++;
        }
    }
}

/* The line of the file that names a section (key NULL) or a key in one, 0 if it is
 * written some way this does not follow, as in an inline table. Of [[modules]], which
 * comes several times, `entry` says which one; -1 elsewhere. */
static int line_of(const char *text, const char *section, const char *key, int entry)
{
    char in[64] = "", quote = 0;
    int line = 0, depth = 0, nth = -1;
    for (const char *p = text; p && *p; p = strchr(p, '\n'), p = p ? p + 1 : NULL) {
        line++;
        const bool starts = !quote && !depth;  /* not the middle of a value */
        const char *at = p + strspn(p, " \t");
        scan_line(p, &quote, &depth);
        if (!starts) continue;
        if (*at == '[') {
            const char *from = at + strspn(at, "[ \t\"'");
            size_t n = strcspn(from, "] \t\"'\r\n");
            snprintf(in, sizeof(in), "%.*s", (int)n, from);
            if (strcmp(in, section) != 0) continue;
            if (at[1] == '[') nth++;
            if (!key && (entry < 0 || nth == entry)) return line;
            continue;
        }
        if (!key || strcmp(in, section) != 0 || (entry >= 0 && nth != entry)) continue;
        const char *from = *at == '"' || *at == '\'' ? at + 1 : at;
        if (strncmp(from, key, strlen(key)) != 0) continue;
        from += strlen(key);
        from += strspn(from, " \t\"'");
        if (*from == '=') return line;
    }
    return 0;
}

static void warn_entry(const char *text, const char *section, int entry, const char *key,
                       const char *what, const char *meant)
{
    const int line = line_of(text, section, key, entry);
    fprintf(stderr, "config: warning: %s", g_reading);
    if (line) fprintf(stderr, " line %d", line);
    if (!key) fprintf(stderr, ": [%s] %s", section, what);
    else if (section[0]) fprintf(stderr, ": [%s].%s %s", section, key, what);
    else fprintf(stderr, ": %s %s", key, what);
    if (meant) fprintf(stderr, ", did you mean %s?", meant);
    fprintf(stderr, "\n");
}

static void warn_at(const char *text, const char *section, const char *key,
                    const char *what, const char *meant)
{
    warn_entry(text, section, -1, key, what, meant);
}

static bool has_type(const toml_table_t *table, const char *key, key_type_t type)
{
    toml_value_t value;
    switch (type) {
    case KEY_TEXT:
        value = toml_table_string(table, key);
        if (value.ok) free(value.u.s);
        return value.ok;
    case KEY_BOOL:    return toml_table_bool(table, key).ok;
    case KEY_DECIMAL: return toml_table_double(table, key).ok ||
                             toml_table_int(table, key).ok;
    case KEY_LIST:    return toml_table_array(table, key) != NULL;
    case KEY_TABLE:   return toml_table_table(table, key) != NULL;
    case KEY_NUMBER:  return true;      /* take_int() refuses the file */
    }
    return true;
}

static void check_keys(const toml_table_t *table, const char *section, int entry,
                       const char *text)
{
    const char *names[KEY_COUNT];
    size_t count = 0;
    for (size_t k = 0; k < KEY_COUNT; k++)
        if (strcmp(KEYS[k].section, section) == 0) names[count++] = KEYS[k].name;
    for (int i = 0; i < toml_table_len(table); i++) {
        int length = 0;
        const char *key = toml_table_key(table, i, &length);
        if (!key) continue;
        const known_key_t *known = NULL;
        for (size_t k = 0; k < KEY_COUNT && !known; k++)
            if (strcmp(KEYS[k].section, section) == 0 && strcmp(KEYS[k].name, key) == 0)
                known = &KEYS[k];
        if (!known)
            warn_entry(text, section, entry, key, "is no setting and is passed over",
                       bc_nearest(key, names, count));
        else if (!has_type(table, key, known->type))
            warn_entry(text, section, entry, key,
                       "is not of the kind it takes and is passed over", NULL);
    }
}

static void check_known(const toml_table_t *root, const char *text)
{
    static const char *const sections[] = {
        "server", "game", "data", "gamespy", "master", "rcon", "telemetry", "modules",
    };
    const size_t section_count = sizeof(sections) / sizeof(sections[0]);
    for (int i = 0; i < toml_table_len(root); i++) {
        int length = 0;
        const char *name = toml_table_key(root, i, &length);
        if (!name) continue;
        size_t s = 0;
        while (s < section_count && strcmp(sections[s], name) != 0) s++;
        const toml_table_t *table = toml_table_table(root, name);
        const toml_array_t *array = toml_table_array(root, name);
        if (s == section_count) {
            if (table || array)
                warn_at(text, name, NULL, "is no section and is passed over",
                        bc_nearest(name, sections, section_count));
            else
                warn_at(text, "", name, "stands before every section and is passed over",
                        NULL);
        } else if (strcmp(name, "modules") == 0) {
            const int entries = array ? toml_array_len((toml_array_t *)array) : 0;
            bool wrong = !array;
            for (int m = 0; m < entries; m++) {
                const toml_table_t *module =
                    toml_array_table((toml_array_t *)array, m);
                if (module) check_keys(module, name, m, text);
                else wrong = true;
            }
            if (wrong)
                warn_at(text, table ? name : "", table ? NULL : name,
                        "wants [[modules]] sections and is passed over", NULL);
        } else if (table) {
            check_keys(table, name, -1, text);
        } else {
            /* gamespy = false, say, would otherwise leave the server listed */
            char what[64];
            snprintf(what, sizeof(what), "wants a section, [%s], and is passed over", name);
            warn_at(text, array ? name : "", array ? NULL : name, what, NULL);
        }
    }
}

/* Keys that are read and change nothing: said, but only where the file asks for
 * something else than the server does. */
static void warn_unused(const obc_server_cfg_t *cfg, const toml_table_t *root,
                        const char *text)
{
    const toml_table_t *game = toml_table_table(root, "game");
    if (game) {
        toml_value_t value = toml_table_bool(game, "friendly_fire");
        if (value.ok && !value.u.b)
            warn_at(text, "game", "friendly_fire", "= false changes nothing: as in the "
                    "original, teammates can always be hurt", NULL);
    }
    if (cfg->difficulty != 1)
        warn_at(text, "game", "difficulty", "is not used yet", NULL);
    if (cfg->respawn_time != 10)
        warn_at(text, "game", "respawn_time", "is not used yet", NULL);
    if (cfg->mode_file[0])
        warn_at(text, "game", "mode_file", "is not used yet", NULL);
    if (cfg->mod_pack_count)
        warn_at(text, "data", "mod_packs", "is not used yet", NULL);
    if (cfg->heartbeat_interval != 60)
        warn_at(text, "master", "heartbeat_interval",
                "is not used: masters get the original timing", NULL);
}

static void process_toml(toml_table_t *root, obc_server_cfg_t *cfg)
{
    process_server_section(root, cfg);
    process_rcon_section(root, cfg);
    process_game_section(root, cfg);
    process_data_section(root, cfg);
    process_gamespy_section(root, cfg);
    process_master_section(root, cfg);
    process_modules_section(root, cfg);
    process_telemetry_section(root, cfg);
}

/* -------------------------------------------------------------------------
 * Public API
 * ---------------------------------------------------------------------- */

void obc_config_defaults(obc_server_cfg_t *cfg)
{
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));

    /* [server] */
    cfg->port        = 22101;
    cfg->max_players = BC_DEFAULT_SEATS;   /* its own and eight, as the original */
    str_copy(cfg->name,      sizeof(cfg->name),      "OpenBC Server");
    str_copy(cfg->log_level, sizeof(cfg->log_level), "info");
    /* log_file: empty = auto-generate timestamped name */

    /* [game] */
    str_copy(cfg->map, sizeof(cfg->map),
             "Multiplayer.Episode.Mission1.Mission1");
    cfg->system           = 1;
    cfg->time_limit       = -1;
    cfg->restart_after    = 30;
    cfg->frag_limit       = -1;
    cfg->chat_limit       = 8;
    cfg->collision_damage = true;
    cfg->clear_wrecks     = true;
    cfg->mend_first_switch = false;
    cfg->warp_beam_guard  = true;
    cfg->fresh_music      = true;
    cfg->all_maps         = false;
    cfg->all_systems      = false;
    cfg->stations         = false;
    cfg->torpedo_fix      = false;
    cfg->shot_record[0]   = '\0';
    cfg->shot_record_key_file[0] = '\0';
    cfg->clock_fix        = false;
    cfg->friendly_fire    = false;
    str_copy(cfg->friendly_fire_mode, sizeof(cfg->friendly_fire_mode),
             "permissive");
    cfg->friendly_fire_tolerance      = 1000.0;
    cfg->friendly_fire_warning_points = 100.0;  /* stock default */
    cfg->difficulty       = 1;
    cfg->respawn_time     = 10;

    /* [data]: empty = auto-detect */

    /* [gamespy] */
    cfg->gamespy_enabled = true;
    cfg->lan_discovery   = true;
    cfg->gamespy_public  = true;

    /* [master] */
    cfg->heartbeat_interval = 60;
}

bool obc_config_load(const char *path, obc_server_cfg_t *cfg)
{
    if (!path || !cfg) return false;

    FILE *fp = fopen(path, "r");
    if (!fp) {
        if (errno == ENOENT) return false;  /* Missing file is silently OK */
        fprintf(stderr, "config: cannot open '%s': %s\n", path, strerror(errno));
        cfg->refused = true;
        return false;
    }
    g_reading = path;

    if (fseek(fp, 0, SEEK_END) != 0) {
        fprintf(stderr, "config: failed to inspect '%s' (must be a regular file)\n", path);
        cfg->refused = true;
        fclose(fp);
        return false;
    }

    long file_size = ftell(fp);
    if (file_size < 0) {
        fprintf(stderr, "config: failed to inspect '%s'\n", path);
        cfg->refused = true;
        fclose(fp);
        return false;
    }
    if (file_size > OBC_CFG_MAX_FILE_BYTES) {
        fprintf(stderr, "config: '%s' too large (%ld bytes, max %ld)\n",
                path, file_size, OBC_CFG_MAX_FILE_BYTES);
        cfg->refused = true;
        fclose(fp);
        return false;
    }
    rewind(fp);

    /* Kept as read, for the line numbers of what is said about it. */
    char *text = calloc(1, (size_t)file_size + 1);
    char *copy = calloc(1, (size_t)file_size + 1);
    size_t got = text && copy ? fread(text, 1, (size_t)file_size, fp) : 0;
    const bool unread = !text || !copy || ferror(fp);
    fclose(fp);
    if (unread) {
        fprintf(stderr, "config: cannot read '%s'\n", path);
        cfg->refused = true;
        free(text);
        free(copy);
        return false;
    }
    memcpy(copy, text, got);

    char errbuf[256];
    toml_table_t *root = toml_parse(copy, errbuf, sizeof(errbuf));
    free(copy);

    if (!root) {
        fprintf(stderr, "config: failed to parse '%s': %s\n", path, errbuf);
        cfg->refused = true;
        free(text);
        return false;
    }

    process_toml(root, cfg);
    check_known(root, text);
    warn_unused(cfg, root, text);
    toml_free(root);
    free(text);
    return !cfg->refused;
}

bool obc_config_load_str(const char *src, obc_server_cfg_t *cfg)
{
    if (!src || !cfg) return false;

    /* toml_parse() modifies the input buffer, so we must copy it.
     * Use malloc+memcpy instead of strdup for C11 portability. */
    size_t len = strlen(src);
    char *buf = malloc(len + 1);
    if (!buf) return false;
    memcpy(buf, src, len + 1);

    char errbuf[256];
    toml_table_t *root = toml_parse(buf, errbuf, sizeof(errbuf));
    free(buf);

    if (!root) {
        fprintf(stderr, "config: failed to parse TOML string: %s\n", errbuf);
        cfg->refused = true;
        return false;
    }

    g_reading = "server.toml";
    process_toml(root, cfg);
    check_known(root, src);
    warn_unused(cfg, root, src);
    toml_free(root);
    return !cfg->refused;
}

void obc_config_free(obc_server_cfg_t *cfg)
{
    (void)cfg;
    /* All strings are fixed-size arrays; nothing to release. */
}

/* -------------------------------------------------------------------------
 * Per-module config accessors
 * ---------------------------------------------------------------------- */

static const obc_module_cfg_t *find_module(const obc_server_cfg_t *cfg,
                                            const char *module_name)
{
    if (!cfg || !module_name) return NULL;
    for (int i = 0; i < cfg->module_count; i++) {
        if (strcmp(cfg->modules[i].name, module_name) == 0)
            return &cfg->modules[i];
    }
    return NULL;
}

static const char *find_kv(const obc_module_cfg_t *mod, const char *key)
{
    if (!mod || !key) return NULL;
    for (int i = 0; i < mod->kv_count; i++) {
        if (strcmp(mod->kv[i].key, key) == 0)
            return mod->kv[i].val;
    }
    return NULL;
}

const char *obc_config_mod_string(const obc_server_cfg_t *cfg,
                                   const char *module_name,
                                   const char *key,
                                   const char *default_val)
{
    const obc_module_cfg_t *mod = find_module(cfg, module_name);
    if (!mod) return default_val;
    const char *v = find_kv(mod, key);
    return v ? v : default_val;
}

int obc_config_mod_int(const obc_server_cfg_t *cfg,
                        const char *module_name,
                        const char *key,
                        int         default_val)
{
    const obc_module_cfg_t *mod = find_module(cfg, module_name);
    if (!mod) return default_val;
    const char *v = find_kv(mod, key);
    if (!v) return default_val;

    char *end = NULL;
    errno = 0;
    long parsed = strtol(v, &end, 10);
    if (end == v || *end != '\0' || errno == ERANGE)
        return default_val;
    if (parsed < INT_MIN || parsed > INT_MAX)
        return default_val;
    return (int)parsed;
}

double obc_config_mod_float(const obc_server_cfg_t *cfg,
                             const char *module_name,
                             const char *key,
                             double      default_val)
{
    const obc_module_cfg_t *mod = find_module(cfg, module_name);
    if (!mod) return default_val;
    const char *v = find_kv(mod, key);
    if (!v) return default_val;

    char *end = NULL;
    errno = 0;
    double parsed = strtod(v, &end);
    if (end == v || *end != '\0' || errno == ERANGE)
        return default_val;
    if (isnan(parsed) || isinf(parsed))
        return default_val;
    return parsed;
}

bool obc_config_mod_bool(const obc_server_cfg_t *cfg,
                          const char *module_name,
                          const char *key,
                          bool        default_val)
{
    const obc_module_cfg_t *mod = find_module(cfg, module_name);
    if (!mod) return default_val;
    const char *v = find_kv(mod, key);
    if (!v) return default_val;

    /* TOML booleans are stored as "true"/"false"; "1"/"0" are accepted too.
     * Any other string is treated as invalid and falls back to default_val. */
    if (strcmp(v, "true") == 0 || strcmp(v, "1") == 0) return true;
    if (strcmp(v, "false") == 0 || strcmp(v, "0") == 0) return false;
    return default_val;
}
