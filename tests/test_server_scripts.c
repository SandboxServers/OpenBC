/* --scripts: the server reads the scripts of a modded game's weapons at the start, and does
 * not start with one that is not on the list. The files here are made up. */
#include "test_util.h"
#include "openbc/server_scripts.h"
#include "openbc/server_state.h"
#include "script/script_files.h"

#ifdef _WIN32
#  include <direct.h>
#  define MAKE_DIR(p) _mkdir(p)
#  define DROP_DIR(p) _rmdir(p)
#else
#  include <sys/stat.h>
#  include <unistd.h>
#  define MAKE_DIR(p) mkdir(p, 0755)
#  define DROP_DIR(p) rmdir(p)
#endif

#define GAME "test_server_scripts_game"
#define LIST "test_server_scripts_list.txt"

/* A script that does nothing, compiled by hand */
static const u8 SCRIPT[] = {
    0x99, 0x4E, 0x0D, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x63, 0x00, 0x00, 0x00,
    0x00, 0x04, 0x00, 0x00, 0x00, 0x73, 0x04, 0x00, 0x00, 0x00, 0x64, 0x00,
    0x00, 0x53, 0x28, 0x01, 0x00, 0x00, 0x00, 0x4E, 0x28, 0x00, 0x00, 0x00,
    0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x73, 0x07, 0x00, 0x00, 0x00, 0x6D,
    0x61, 0x64, 0x65, 0x2E, 0x70, 0x79, 0x73, 0x01, 0x00, 0x00, 0x00, 0x3F,
    0x01, 0x00, 0x73, 0x00, 0x00, 0x00, 0x00,
};
static const char *const FOLDERS[] = {
    GAME, GAME "/scripts", GAME "/scripts/Tactical", GAME "/scripts/Tactical/Projectiles",
};
static const char *const FILES[] = {
    "Effects.pyc", "Tactical/__init__.pyc", "Tactical/Projectiles/__init__.pyc",
    "Tactical/Projectiles/Pebble.pyc",
};
#define COUNT(a) (int)(sizeof(a) / sizeof((a)[0]))

static char g_why[700];
static const char *g_missing;                   /* one of FILES that is not there */

static bool put(const char *path, const void *data, size_t len, char more)
{
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, len, f) == len;
    if (more) fputc(more, f);
    return fclose(f) == 0 && ok;
}

/* Does the server start? `changed` has a letter more than the list knows, or is NULL. */
static bool starts(const char *changed, bool list, bool any)
{
    static bc_projectile_def_t pebble = { .name = "Pebble", .script = "Pebble" };
    char text[2048], path[256], hash[65];
    g_registry.projectiles = &pebble;
    g_registry.projectile_count = 1;
    g_why[0] = '\0';

    int n = snprintf(text, sizeof(text), "Scripts known to us\nhashed\tsha256 without the time "
                     "stamp\nmod\tPebbles 1.0\n");
    script_sha256(SCRIPT, sizeof(SCRIPT), hash);        /* its time is 0 already */
    for (int i = 0; i < COUNT(FOLDERS); i++) MAKE_DIR(FOLDERS[i]);
    bool made = true;
    for (int i = 0; i < COUNT(FILES); i++) {
        n += snprintf(text + n, sizeof(text) - (size_t)n, "file\t%s\t%d\t%s\n", hash,
                      (int)sizeof(SCRIPT), FILES[i]);
        snprintf(path, sizeof(path), GAME "/scripts/%s", FILES[i]);
        made &= put(path, SCRIPT, sizeof(SCRIPT),
                    changed && strcmp(changed, FILES[i]) == 0 ? 'x' : '\0');
        if (g_missing && !strcmp(g_missing, FILES[i])) remove(path);
    }
    script_sha256(text, (size_t)n, hash);
    n += snprintf(text + n, sizeof(text) - (size_t)n, "end\t%s\n", hash);
    if (list) made &= put(LIST, text, (size_t)n, '\0');

    bool ok = made && bc_scripts_open(GAME, LIST, any, g_why, sizeof(g_why));
    bc_scripts_close();
    if (!made) snprintf(g_why, sizeof(g_why), "the test could not write its files");

    remove(LIST);
    for (int i = 0; i < COUNT(FILES); i++) {
        snprintf(path, sizeof(path), GAME "/scripts/%s", FILES[i]);
        remove(path);
    }
    for (int i = COUNT(FOLDERS); i-- > 0;) DROP_DIR(FOLDERS[i]);
    g_registry.projectiles = NULL;
    g_registry.projectile_count = 0;
    if (!ok) printf("[%s] ", g_why);
    return ok;
}

TEST(a_game_whose_scripts_are_known_starts)
{
    ASSERT(starts(NULL, true, false));
}

TEST(one_changed_script_stops_the_start_and_is_named)
{
    ASSERT(!starts("Tactical/Projectiles/Pebble.pyc", true, false));
    ASSERT(strstr(g_why, "Pebble.pyc") != NULL);
    ASSERT(!starts("Effects.pyc", true, false));
    ASSERT(strstr(g_why, "Effects.pyc") != NULL);
}

TEST(unknown_scripts_are_taken_only_when_asked_for)
{
    ASSERT(starts("Tactical/Projectiles/Pebble.pyc", true, true));
}

TEST(without_the_list_nothing_starts)
{
    ASSERT(!starts(NULL, false, false));
    ASSERT(strstr(g_why, LIST) != NULL);
    ASSERT(strstr(g_why, "without --scripts") != NULL);     /* and what to do about it */
}

/* The packages it would be in are there, and are not taken for it. */
TEST(a_weapon_without_its_script_stops_the_start)
{
    g_missing = "Tactical/Projectiles/Pebble.pyc";
    bool one = starts(NULL, true, false), any = starts(NULL, true, true);
    g_missing = NULL;
    ASSERT(!one && !any);
    ASSERT(strstr(g_why, "Tactical.Projectiles.Pebble") != NULL);
}

TEST(a_folder_that_is_no_game_is_named)
{
    ASSERT(!bc_scripts_open("test_server_scripts_nowhere", LIST, true, g_why, sizeof(g_why)));
    ASSERT(strstr(g_why, "test_server_scripts_nowhere/scripts") != NULL);
}

/* The same script, but that it names a folder: what lies there may be imported. */
static size_t names_folder(u8 *out, const char *folder)
{
    const u8 *none = SCRIPT + 31;               /* its only constant */
    size_t before = (size_t)(none - SCRIPT), n = strlen(folder);
    memcpy(out, SCRIPT, before);
    out[before] = 's';
    out[before + 1] = (u8)n;
    memset(out + before + 2, 0, 3);
    memcpy(out + before + 5, folder, n);
    memcpy(out + before + 5 + n, none + 1, sizeof(SCRIPT) - before - 1);
    return sizeof(SCRIPT) + 4 + n;
}

TEST(a_folder_a_script_names_is_read_and_checked_too)
{
    static const char *const WHERE[] = { GAME, GAME "/More", GAME "/More/Extra" };
    static const char *const MADE[] = { GAME "/Effects.pyc", GAME "/More/Extra/b16.pyc",
                                        GAME "/More/Extra/A15.pyc", GAME "/More/Extra/note.txt" };
    static const char *const START[] = { "Effects" };
    u8 looks[200];
    char hash[65], hash2[65], text[1024];
    const size_t n = names_folder(looks, "scripts\\more/Extra/");
    for (int i = 0; i < 3; i++) MAKE_DIR(WHERE[i]);
    ASSERT(put(MADE[0], looks, n, '\0'));
    for (int i = 1; i < 4; i++) ASSERT(put(MADE[i], SCRIPT, sizeof(SCRIPT), '\0'));

    script_sha256(looks, n, hash);
    script_sha256(SCRIPT, sizeof(SCRIPT), hash2);
    for (int all = 0; all < 2; all++) {
        int k = snprintf(text, sizeof(text), "Known\nhashed\tsha256 without the time stamp\nmod\tPebbles 1.0\n"
                         "file\t%s\t%d\tEffects.pyc\nfile\t%s\t%d\tMore/Extra/A15.pyc\n",
                         hash, (int)n, hash2, (int)sizeof(SCRIPT));
        if (all) k += snprintf(text + k, sizeof(text) - (size_t)k, "file\t%s\t%d\tMore/Extra/b16.pyc\n",
                               hash2, (int)sizeof(SCRIPT));
        char end[65];
        script_sha256(text, (size_t)k, end);
        k += snprintf(text + k, sizeof(text) - (size_t)k, "end\t%s\n", end);
        ASSERT(put(LIST, text, (size_t)k, '\0'));
        script_files *f = script_files_open(GAME, LIST, START, 1, false, g_why, sizeof(g_why));
        ASSERT(!f == !all);
        if (!f) {
            ASSERT(strstr(g_why, "b16.pyc") != NULL);
            continue;
        }
        py_host host = { 0 };
        script_files_host(f, &host);
        char *names = host.list(host.ctx, "scripts/More/extra");
        ASSERT(names && !strcmp(names, "A15.pyc\nb16.pyc\n"));     /* and not the note */
        free(names);
        ASSERT(!host.list(host.ctx, "scripts/../" GAME) && !host.list(host.ctx, "scripts/Nowhere"));
        ASSERT(!host.list(host.ctx, "scripts/") && !host.list(host.ctx, "data"));
        script_files_close(f);
    }
    remove(LIST);
    for (int i = 0; i < 4; i++) remove(MADE[i]);
    for (int i = 3; i-- > 0;) DROP_DIR(WHERE[i]);
}

TEST_MAIN_BEGIN()
    RUN(a_folder_a_script_names_is_read_and_checked_too);
    RUN(a_game_whose_scripts_are_known_starts);
    RUN(one_changed_script_stops_the_start_and_is_named);
    RUN(unknown_scripts_are_taken_only_when_asked_for);
    RUN(without_the_list_nothing_starts);
    RUN(a_weapon_without_its_script_stops_the_start);
    RUN(a_folder_that_is_no_game_is_named);
TEST_MAIN_END()
