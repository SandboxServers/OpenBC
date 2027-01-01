#include "openbc/server_mode.h"
#include "openbc/json_parse.h"
#include "openbc/log.h"
#include "openbc/server_state.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

#define FED_STARBASE 30         /* the original's species number */

static bc_mode_t g_mode;
static char g_mode_of[128];     /* the script g_mode is for */

/* A mission the original has, or one named like it */
static bool originals(const char *name)
{
    return !strcmp(name, "Mission1") || !strcmp(name, "Mission2") ||
           !strcmp(name, "Mission3") || !strcmp(name, "Mission5");
}

/* The last part of "Multiplayer.Episode.Mission1.Mission1" */
static const char *mission(void)
{
    const char *script = g_map_name ? g_map_name : "";
    const char *last = strrchr(script, '.');
    return last ? last + 1 : script;
}

static void originals_own(void)
{
    const char *name = mission();
    memset(&g_mode, 0, sizeof(g_mode));
    g_mode.teams = !strcmp(name, "Mission2") || !strcmp(name, "Mission3") ||
                   !strcmp(name, "Mission5");
    if (!strcmp(name, "Mission5")) g_mode.starbase = FED_STARBASE;
    snprintf(g_mode_of, sizeof(g_mode_of), "%s", g_map_name ? g_map_name : "");
}

void bc_mode_set(const bc_mode_t *mode)
{
    g_mode = *mode;
    snprintf(g_mode_of, sizeof(g_mode_of), "%s", g_map_name);
}

const bc_mode_t *bc_mode(void)
{
    if (strncmp(g_mode_of, g_map_name ? g_map_name : "", sizeof(g_mode_of) - 1) != 0 ||
        !g_mode_of[0]) originals_own();
    return &g_mode;
}

/* NULL without *there: there is no such file */
static json_value_t *read_json(const char *path, bool *there)
{
    FILE *f = fopen(path, "rb");
    *there = f != NULL;
    if (!f) return NULL;
    enum { MOST = 256 * 1024 };
    char *text = malloc(MOST);
    size_t n = text ? fread(text, 1, MOST - 1, f) : 0;
    fclose(f);
    if (text) text[n] = '\0';
    json_value_t *read = text ? json_parse(text) : NULL;
    free(text);
    return read;
}

/* The data of the original game says so itself */
static bool originals_data(const char *data_dir)
{
    char path[512];
    bool there;
    if (!data_dir) return true;
    snprintf(path, sizeof(path), "%s/manifest.json", data_dir);
    json_value_t *manifest = read_json(path, &there);
    const char *version = json_string(json_get(manifest, "version"));
    bool its = version && strncmp(version, "vanilla", 7) == 0;
    json_free(manifest);
    return its;
}

/* An explicit mod registry retains its own JSON modes. Standalone server
 * installations without the mode files retain the old built-in defaults. */
const char *bc_stock_mode_file(const char *data_dir)
{
    static const char *const scripts[] = {
        "Multiplayer.Episode.Mission1.Mission1", "Multiplayer.Episode.Mission2.Mission2",
        "Multiplayer.Episode.Mission3.Mission3"
    };
    static const char *const files[] = {
        "modes/deathmatch.toml", "modes/team-deathmatch.toml", "modes/faction-deathmatch.toml"
    };
    for (int i = 0; i < 3; ++i) {
        if (strcmp(g_map_name, scripts[i]) || !originals_data(data_dir)) continue;
        FILE *file = fopen(files[i], "rb");
        if (!file) return NULL;
        fclose(file);
        return files[i];
    }
    return NULL;
}

/* A ship's number, or 0 for none. "7.9" is no ship and not the seventh either. */
static bool is_number_of_ship(const json_value_t *v)
{
    double n = json_number(v);
    return v->type == JSON_NUMBER && n >= 0.0 && n <= 255.0 && n == floor(n);
}

static bool is_a(const json_value_t *v, json_type_t type) { return !v || v->type == type; }

/* What is wrong with a mode's file, or NULL: it is taken over */
static const char *take(const json_value_t *mode)
{
    const char *script = json_string(json_get(mode, "script"));
    const char *unsupported = json_string(json_get(mode, "unsupported"));
    const char *name = json_string(json_get(mode, "short_name"));
    const json_value_t *base = json_get(mode, "starbase"), *teams = json_get(mode, "teams");
    const json_value_t *spectators = json_get(mode, "spectators");
    const json_value_t *side = json_get(mode, "side0_faction");
    const json_value_t *by_script = json_get(mode, "by_script");
    if (!mode || mode->type != JSON_OBJECT) return "it is damaged";
    if (!script) return "it does not say which script it is for";
    if (strcmp(script, g_map_name) != 0) return "it is for another script";
    if (unsupported) return unsupported;
    if (!teams || !is_a(teams, JSON_BOOL)) return "it does not say whether there are teams";
    if (!is_a(by_script, JSON_BOOL)) return "its \"by_script\" is neither true nor false";
    if (!is_a(spectators, JSON_BOOL)) return "its \"spectators\" is neither true nor false";
    if (!is_a(side, JSON_STRING) ||
        (json_string(side) && strlen(json_string(side)) >= sizeof(g_mode.side0_faction)))
        return "its \"side0_faction\" is no name of a faction";
    if (base && !is_number_of_ship(base))
        return "its starbase is no number of a ship";
    if (base && json_int(base) && g_registry_loaded &&
        !bc_registry_find_ship(&g_registry, (u16)json_int(base)))
        return "its starbase is not among the ships of the data";
    g_mode.teams = json_bool(teams);
    g_mode.starbase = base ? json_int(base) : 0;
    g_mode.spectators = spectators && json_bool(spectators);
    g_mode.by_script = by_script && json_bool(by_script);
    snprintf(g_mode.short_name, sizeof(g_mode.short_name), "%s", name ? name : "");
    snprintf(g_mode.side0_faction, sizeof(g_mode.side0_faction), "%s",
             json_string(side) ? json_string(side) : "");
    return NULL;
}

bool bc_mode_load(const char *data_dir, char *why, size_t room)
{
    char path[512], file[64];
    size_t n = 0;
    bool there = false;
    json_value_t *mode = NULL;

    why[0] = '\0';
    originals_own();
    for (const char *p = mission(); *p && n < sizeof(file) - 1; p++) {
        if (!isalnum((unsigned char)*p) && *p != '_') {
            snprintf(why, room, "that is no name of a mission");
            return false;
        }
        file[n++] = (char)tolower((unsigned char)*p);
    }
    file[n] = '\0';
    snprintf(path, sizeof(path), "%s/gamemodes/%s.json", data_dir ? data_dir : "", file);
    if (data_dir && n) mode = read_json(path, &there);
    if (there) {
        const char *wrong = take(mode);
        if (wrong) snprintf(why, room, "%s: %s", path, wrong);
        json_free(mode);
        return !wrong;
    }
    if (originals(mission()) && originals_data(data_dir)) return true;
    snprintf(why, room, "%s%s says nothing about it", data_dir ? "the data in " : "the data",
             data_dir ? data_dir : "");
    return false;
}
