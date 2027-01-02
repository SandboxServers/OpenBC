#include "server_rotation.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "openbc/config.h"
#include "openbc/log.h"
#include "openbc/server_state.h"
#include "openbc/telemetry.h"
#include "openbc/world.h"
#include "server_admin.h"

static const int WARN_MINUTES[] = { 10, 5, 1 };

static int  g_listed[BC_ROTATION_MAX];
static int  g_count;
static bool g_shuffled;
static int  g_left[BC_ROTATION_MAX];    /* shuffled: still to come in this pass */
static int  g_left_count_maps;
static int  g_next;                     /* in order: where the list goes on */
static int  g_queued;                   /* 0 = none */
static int  g_drawn;                    /* the list's next, once asked for; 0 = none */
static bool g_moved;                    /* the map was changed while running */
static char g_data_dir[512];
static bool g_no_clock[BC_MAX_PLAYERS];  /* see bc_rotation_clock() */

static bool map_exists(int system)
{
    return system >= 1 && system < SYSTEM_TABLE_SIZE &&
           (g_system_table[system].key || g_data_dir[0]);
}

void bc_rotation_name_map(int system, const char *region)
{
    static char names[SYSTEM_TABLE_SIZE][BC_MAP_NAME];      /* one for each map */
    bc_system_entry_t *map = &g_system_table[system];
    if (map->key && strcmp(map->key, region) == 0) return;
    /* "Albirea3" is the original's Albirea; players are told the menu's name. */
    const bool ours = map->key && strncmp(region, map->key, strlen(map->key)) == 0;
    snprintf(names[system], sizeof(names[system]), "%s", region);
    if (!ours) map->name = names[system];
    map->key = names[system];
}

static bool g_left_out[SYSTEM_TABLE_SIZE];

void bc_rotation_leave_out(int system, const char *why)
{
    if (!g_left_out[system])
        LOG_WARN("init", "Map %d is left out, it is not fit for multiplayer: %s", system, why);
    if (!g_left_out[system])
        TEL("map.left_out", -1, TEL_N("system", system), TEL_DATA("why", why));
    g_left_out[system] = true;
}

bool bc_rotation_leaves_out(int system)
{
    return g_left_out[system];
}

/* The names of a map's data, so that it is told right before it is first played. */
static bool read_name(int system)
{
    static bc_world_t world;
    bool damaged = false;
    if (g_data_dir[0] && bc_world_load(&world, g_data_dir, system, &damaged))
        bc_rotation_name_map(system, world.name);
    else if (g_data_dir[0] && world.unfit[0])
        bc_rotation_leave_out(system, world.unfit);
    return !damaged && !g_left_out[system] && g_system_table[system].key;
}

bool bc_rotation_set(const char *list, bool shuffled, char *why, size_t why_size)
{
    g_count = g_next = g_left_count_maps = g_queued = g_drawn = 0;
    g_moved = false;
    g_shuffled = shuffled;
    if (!list || !*list) return true;
    const char *at = list;
    for (;;) {
        char *end = NULL;
        long n = strtol(at, &end, 10);
        if (end == at || n < 1 || n > OBC_SYSTEM_MAX || (*end && *end != ',')) {
            snprintf(why, why_size, "\"%s\" is not a list of map numbers like 1,4,9", list);
            g_count = 0;
            return false;
        }
        if (g_count == BC_ROTATION_MAX) {
            snprintf(why, why_size, "more than %d maps", BC_ROTATION_MAX);
            g_count = 0;
            return false;
        }
        for (int i = 0; i < g_count; i++)
            if (g_listed[i] == (int)n) {    /* the next map could not be told ahead */
                snprintf(why, why_size, "map %ld is listed twice", n);
                g_count = 0;
                return false;
            }
        const bool named = read_name((int)n);
        if (!named && !g_left_out[n]) {
            snprintf(why, why_size, "map %ld has no data, or damaged data", n);
            g_count = 0;
            return false;
        }
        if (named) g_listed[g_count++] = (int)n;
        if (!*end) break;
        at = end + 1;
    }
    if (!g_count) snprintf(why, why_size, "none of these maps is fit for multiplayer");
    return g_count > 0;
}

void bc_rotation_data(const char *data_dir)
{
    snprintf(g_data_dir, sizeof(g_data_dir), "%s", data_dir ? data_dir : "");
}

bool bc_rotation_listed(void)
{
    return g_count > 0;
}

bool bc_rotation_queue(int system)
{
    if (g_all_maps || !map_exists(system) || !read_name(system)) return false;
    g_queued = system;
    return true;
}

/* The next of the list, 0 when there is none. */
static int draw(void)
{
    if (g_count <= 0) return 0;
    if (!g_shuffled) {
        /* The list goes on after the map being played, if that is in it. */
        for (int i = 0; i < g_count; i++) {
            int at = (g_next + i) % g_count;
            if (g_listed[at] == g_system_index) continue;
            g_next = (at + 1) % g_count;
            return g_listed[at];
        }
        return 0;
    }
    if (g_left_count_maps == 0) {
        memcpy(g_left, g_listed, (size_t)g_count * sizeof(g_left[0]));
        g_left_count_maps = g_count;
    }
    int i = rand() % g_left_count_maps;
    if (g_left[i] == g_system_index && g_left_count_maps > 1)
        i = (i + 1) % g_left_count_maps;
    int system = g_left[i];
    g_left[i] = g_left[--g_left_count_maps];
    return system;
}

/* The map's own bodies and name. One whose data is damaged is not played. */
static bool play(int system)
{
    static bc_world_t world;
    bc_system_entry_t *map = &g_system_table[system];
    bool damaged = false;
    if (g_data_dir[0] && bc_world_load(&world, g_data_dir, system, &damaged)) {
        g_world = world;
        bc_rotation_name_map(system, g_world.name);
    } else if (damaged || !map->key) {
        LOG_ERROR("game", "Map %d cannot be played: its data is missing or damaged", system);
        TEL("map.play", -1, TEL_N("system", system), TEL_N("ok", 0), TEL_N("data", 0));
        return false;
    } else {
        memset(&g_world, 0, sizeof(g_world));
        LOG_WARN("game", "No data for map %d: ships and shots pass through "
                 "whatever is on it", system);
    }
    g_system_index = system;
    snprintf(g_info.system, sizeof(g_info.system), "%s",
             bc_rotation_listed_system(map->key, map->name));
    TEL("map.play", -1, TEL_N("system", system), TEL_N("ok", 1),
        TEL_N("data", g_world.name[0] != 0), TEL_DATA("name", map->key));
    return true;
}

bool bc_rotation_start(void)
{
    if (g_count <= 0) return false;
    const int i = rand() % g_count;
    if (!play(g_listed[i])) return false;
    if (g_shuffled) {                   /* it is of the first pass */
        memcpy(g_left, g_listed, (size_t)g_count * sizeof(g_left[0]));
        g_left[i] = g_left[g_count - 1];
        g_left_count_maps = g_count - 1;
    } else {
        g_next = (i + 1) % g_count;
    }
    return true;
}

/* The list's next, drawn once: what is told beforehand is what is played. A map
 * that was queued goes ahead of it and leaves it for the round after. */
static int listed_next(void)
{
    if (!g_drawn || g_drawn == g_system_index) g_drawn = draw();
    return g_drawn;
}

int bc_rotation_next(void)
{
    int system = g_queued ? g_queued : listed_next();
    return system ? system : g_system_index;
}

bool bc_rotation_advance(void)
{
    int system = g_queued ? g_queued : listed_next();
    if (!g_queued) g_drawn = 0;
    g_queued = 0;
    if (!system || system == g_system_index || !play(system)) return false;
    g_moved = true;
    LOG_INFO("game", "Next map: %d, %s", system, g_system_table[system].key);
    return true;
}

bool bc_rotation_on(void)
{
    return g_count > 0 || g_moved;
}

/* Seconds left in the round, below zero where there is no limit or the round is over. */
static float seconds_left(void)
{
    if (g_time_limit <= 0 || g_round_end_time < 0.0f || g_game_ended) return -1.0f;
    return g_round_end_time - g_game_time;
}

void bc_rotation_clock(int seat, bool shown)
{
    if (seat > 0 && seat < BC_MAX_PLAYERS) g_no_clock[seat] = !shown;
}

void bc_rotation_say_left(int seat)
{
    const float left = seconds_left();
    if (left < 0.0f) return;
    const int minutes = (int)((left + 59.0f) / 60.0f);
    char line[64];
    snprintf(line, sizeof(line), "%d minute%s left in this round", minutes,
             minutes == 1 ? "" : "s");
    bc_server_say(seat, line);
}

/* To those in the game whose own clock does not show it. */
static void say_time(const char *line)
{
    for (int i = 1; i < BC_MAX_PLAYERS; i++) {
        const bc_peer_t *p = &g_peers.peers[i];
        if (i != BC_BASE_SLOT && g_no_clock[i] && p->state >= PEER_IN_GAME && !p->captain)
            bc_server_say(i, line);
    }
}

void bc_rotation_tick(void)
{
    static float before = -1.0f;
    static bool ended;
    float left = seconds_left();
    for (size_t i = 0; i < sizeof(WARN_MINUTES) / sizeof(WARN_MINUTES[0]); i++) {
        float at = (float)WARN_MINUTES[i] * 60.0f;
        /* Passed just now, in a round longer than that. */
        if (WARN_MINUTES[i] >= g_time_limit || before <= at || left > at || left < 0.0f)
            continue;
        char line[64];
        snprintf(line, sizeof(line), "%d minute%s left", WARN_MINUTES[i],
                 WARN_MINUTES[i] == 1 ? "" : "s");
        say_time(line);
    }
    if (bc_rotation_on() && g_game_ended && !ended && !g_all_maps) {
        char line[96];
        snprintf(line, sizeof(line), "Round over. Next map: %s",
                 g_system_table[bc_rotation_next()].name);
        bc_server_say(0, line);
    }
    before = left;
    ended = g_game_ended;
}
