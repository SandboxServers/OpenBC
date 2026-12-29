#include "openbc/server_mode.h"
#include "openbc/json_parse.h"
#include "openbc/log.h"
#include "openbc/server_state.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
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

const bc_mode_t *bc_mode(void)
{
    if (strncmp(g_mode_of, g_map_name ? g_map_name : "", sizeof(g_mode_of) - 1) != 0 ||
        !g_mode_of[0]) originals_own();
    return &g_mode;
}

static json_value_t *read_mode(const char *path)
{
    static char text[8192];
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    size_t n = fread(text, 1, sizeof(text) - 1, f);
    fclose(f);
    text[n] = '\0';
    return json_parse(text);
}

static bool load(const char *data_dir)
{
    char path[512], file[64];
    size_t n = 0;
    for (const char *p = mission(); *p && n < sizeof(file) - 1; p++) {
        if (!isalnum((unsigned char)*p) && *p != '_') return false;
        file[n++] = (char)tolower((unsigned char)*p);
    }
    file[n] = '\0';
    if (!data_dir || !n) return false;
    snprintf(path, sizeof(path), "%s/gamemodes/%s.json", data_dir, file);
    json_value_t *mode = read_mode(path);
    if (!mode) return false;

    const char *script = json_string(json_get(mode, "script"));
    const char *name = json_string(json_get(mode, "short_name"));
    bool its = script && g_map_name && strcmp(script, g_map_name) == 0;
    if (its) {
        json_value_t *base = json_get(mode, "starbase");
        int species = base ? json_int(base) : 0;
        g_mode.teams = json_bool(json_get(mode, "teams"));
        g_mode.starbase = species > 0 && species <= 255 ? species : 0;
        g_mode.spectators = json_bool(json_get(mode, "spectators"));
        snprintf(g_mode.short_name, sizeof(g_mode.short_name), "%s", name ? name : "");
    } else {
        LOG_WARN("init", "%s is not for %s", path, g_map_name);
    }
    json_free(mode);
    return its;
}

bool bc_mode_load(const char *data_dir)
{
    originals_own();
    if (load(data_dir)) return true;
    if (!originals(mission()))
        LOG_WARN("init", "The data does not know %s: it is played as a deathmatch", g_map_name);
    return false;
}
