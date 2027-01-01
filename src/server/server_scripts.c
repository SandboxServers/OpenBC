#include "openbc/server_scripts.h"
#include "openbc/log.h"
#include "openbc/server_state.h"
#include "openbc/telemetry.h"
#include "script/script_files.h"
#include "server_script_game.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#define NAME_ROOM 64

static script_files *g_files;

static bool is_folder(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && (st.st_mode & S_IFMT) == S_IFDIR;
}

bool bc_scripts_open(const char *game, const char *list, bool any, char *why, size_t room)
{
    char folder[300];
    bc_scripts_close();                         /* whatever comes: not the ones from before */
    int n = snprintf(folder, sizeof(folder), "%s/scripts", game);
    if (n < 0 || (size_t)n >= sizeof(folder) || !is_folder(folder)) {
        snprintf(why, room, "there is no folder %s/scripts: --scripts wants the folder of the "
                 "modded game", game);
        return false;
    }

    int count = g_registry.projectile_count;
    char (*names)[NAME_ROOM] = calloc((size_t)count + 1, sizeof(*names));
    const char **modules = calloc((size_t)count + 1, sizeof(*modules));
    if (names && modules) {
        for (int i = 0; i < count; i++) {
            snprintf(names[i], NAME_ROOM, "Tactical.Projectiles.%s",
                     g_registry.projectiles[i].script);
            modules[i] = names[i];
        }
        snprintf(names[count], NAME_ROOM, "Effects");
        modules[count] = names[count];
        g_files = script_files_open(folder, list, modules, count + 1, any, why, room);
    } else snprintf(why, room, "there is no memory for the list of scripts");
    free(names);
    free(modules);
    if (!g_files) return false;

    /* Loaded and tried now, while what they ask for is still read and checked. */
    py_host host = { 0 };
    script_files_host(g_files, &host);
    const bool runs = bc_script_game_start(&host, why, room) &&
                      bc_script_mission_start(&host, why, room);
    const char *wrong = script_files_fix(g_files);
    if (wrong) snprintf(why, room, "%s", wrong);
    if (wrong || !runs) {
        bc_scripts_close();
        return false;
    }

    int unknown = script_files_unknown(g_files);
    const char *mod = script_files_name(g_files);
    LOG_INFO("init", "Scripts: %d files checked, %d of them known (%s)",
             script_files_count(g_files), script_files_count(g_files) - unknown,
             mod[0] ? mod : "no known mod");
    int not_said = 0;
    for (int i = 0; i < g_registry.ship_count; i++) {
        const bc_ship_class_t *cls = &g_registry.ships[i];
        not_said += cls->aiming_not_said && (cls->pulse_weapons || cls->torpedo_tubes);
    }
    if (not_said)
        LOG_WARN("init", "The data of %d ships is older and doesn't say whether their cannons and torpedoes "
                 "have to be aimed: flown by a script they aim both. Make the data again to have it said", not_said);
    if (unknown > 0) {
        LOG_WARN("init", "Scripts not on the list of known ones, taken all the same as "
                 "--allow-unknown-scripts asks: %d", unknown);
        for (int i = 0; i < unknown; i++)
            LOG_WARN("init", "  %s", script_unknown(g_files, i));
    }
    TEL("script.files", -1, TEL_DATA("mod", mod), TEL_N("files", script_files_count(g_files)),
        TEL_N("unknown", unknown));
    return true;
}

void bc_scripts_close(void)
{
    bc_script_mission_stop();                   /* they read through the files */
    bc_script_game_stop();
    script_files_close(g_files);
    g_files = NULL;
}
