/* --scripts: the server reads the scripts of a modded game's weapons at the start, and does
 * not start with one that is not on the list. The files here are made up. */
#include "test_util.h"
#include "openbc/log.h"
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

static char g_said[2000];
static void heard(bc_log_level_t level, const char *tag, const char *fmt, va_list args)
{
    size_t had = strlen(g_said);
    (void)level; (void)tag;
    vsnprintf(g_said + had, sizeof(g_said) - had, fmt, args);
}

/* And whoever starts the server reads each time that it is so, and which. */
TEST(unknown_scripts_are_taken_only_when_asked_for)
{
    bc_log_set_hook(heard, LOG_WARN);
    bool ok = starts("Tactical/Projectiles/Pebble.pyc", true, true);
    bc_log_set_hook(NULL, LOG_WARN);
    ASSERT(ok);
    ASSERT(strstr(g_said, "--allow-unknown-scripts asks: 1") != NULL);
    ASSERT(strstr(g_said, "Tactical/Projectiles/Pebble.pyc") != NULL);
    g_said[0] = '\0';
    bc_log_set_hook(heard, LOG_WARN);
    ok = starts(NULL, true, true);
    bc_log_set_hook(NULL, LOG_WARN);
    ASSERT(ok && !strstr(g_said, "asks"));      /* all known: nothing to say */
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

/* What a script asks for while the server starts, by names it makes up. */
static script_files *g_open;
static py_host g_host;

static bool reopen(bool any)
{
    static const char *const START[] = { "Effects" };
    script_files_close(g_open);
    g_open = script_files_open(GAME "/scripts", LIST, START, 1, any, g_why, sizeof(g_why));
    if (g_open) script_files_host(g_open, &g_host);
    return g_open != NULL;
}
static bool gives(const char *path)
{
    size_t len;
    u32 when;
    char *text = g_host.read(g_host.ctx, path, &len, &when);
    free(text);
    return text != NULL;
}
static bool lists(const char *path, const char *want)
{
    char *there = g_host.list(g_host.ctx, path);
    bool same = there ? want && !strcmp(there, want) : !want;
    free(there);
    return same;
}
static bool wrong_with(const char *what)
{
    const char *why = script_files_fix(g_open);
    return why ? what && strstr(why, what) : !what;
}

TEST(what_a_script_asks_for_as_it_starts_is_checked_too)
{
    static const char *const WHERE[] = { GAME, GAME "/scripts", GAME "/scripts/More",
                                         GAME "/scripts/More/Extra" };
    static const char *const MADE[] = {
        GAME "/scripts/Effects.pyc", GAME "/scripts/More/Extra/b16.pyc", GAME "/scripts/More/Extra/A15.pyc",
        GAME "/scripts/More/Extra/note.txt", GAME "/scripts/Bare.py", GAME "/scripts/late.pyc" };
    char hash[65], names[65], end[65], text[1024];
    for (int i = 0; i < COUNT(WHERE); i++) MAKE_DIR(WHERE[i]);
    for (int i = 0; i < COUNT(MADE); i++) ASSERT(put(MADE[i], SCRIPT, sizeof(SCRIPT), '\0'));
    script_sha256("a15.pyc\nb16.pyc\nnote.txt\n", 25, names);
    script_sha256(SCRIPT, sizeof(SCRIPT), hash);
    int k = snprintf(text, sizeof(text), "Known\nhashed\tsha256 without the time stamp\nmod\tPebbles 1.0\n"
                     "file\t%s\t%d\tEffects.pyc\nfile\t%s\t%d\tMore/Extra/A15.pyc\nfile\t%s\t%d\tBare.py\n"
                     "folder\t%s\tmore/extra\n", hash, (int)sizeof(SCRIPT), hash, (int)sizeof(SCRIPT),
                     hash, (int)sizeof(SCRIPT), names);
    script_sha256(text, (size_t)k, end);
    k += snprintf(text + k, sizeof(text) - (size_t)k, "end\t%s\n", end);
    ASSERT(put(LIST, text, (size_t)k, '\0'));

    /* As it should be. Nothing outside the scripts, and once started nothing new. */
    ASSERT(reopen(false));
    ASSERT(lists("scripts/More/extra", "A15.pyc\nb16.pyc\nnote.txt\n"));
    ASSERT(gives("More/Extra/A15.pyc") && !gives("More/Nowhere.pyc") && !gives("More/Nowhere.py"));
    ASSERT(lists("scripts/../" GAME, NULL) && lists("scripts/", NULL) && lists("data", NULL));
    ASSERT(lists("scripts/Nowhere", NULL));
    ASSERT(wrong_with(NULL));
    ASSERT(put(GAME "/scripts/More/Extra/new.txt", "", 0, '\0'));
    ASSERT(lists("scripts\\more/Extra/", "A15.pyc\nb16.pyc\nnote.txt\n"));
    ASSERT(!gives("late.pyc") && !gives("More/Extra/b16.pyc") && gives("More/Extra/A15.pyc"));
    ASSERT(lists("scripts/More", NULL) && wrong_with(NULL));

    /* One file more in the folder now, one not known, and one never compiled */
    ASSERT(reopen(false) && lists("scripts/More/Extra", NULL) && wrong_with("More/Extra"));
    ASSERT(reopen(false) && !gives("More/Extra/b16.pyc") && wrong_with("b16.pyc"));
    ASSERT(reopen(false) && !gives("late.pyc") && !gives("More/Extra/A15.pyc") && wrong_with("late.pyc"));
    ASSERT(reopen(false) && gives("Bare.py") && wrong_with("Bare.py has no compiled file"));

    /* Asked to take unknown ones: all that, and they are counted */
    ASSERT(reopen(true) && gives("late.pyc") && gives("More/Extra/b16.pyc"));
    ASSERT(lists("scripts/More/Extra", "A15.pyc\nb16.pyc\nnew.txt\nnote.txt\n") && wrong_with(NULL));
    ASSERT_EQ(script_files_unknown(g_open), 2);
    ASSERT(!strcmp(script_unknown(g_open, 1), "More/Extra/b16.pyc"));

    script_files_close(g_open);
    g_open = NULL;
    remove(LIST);
    remove(GAME "/scripts/More/Extra/new.txt");
    for (int i = 0; i < COUNT(MADE); i++) remove(MADE[i]);
    for (int i = COUNT(WHERE); i-- > 0;) DROP_DIR(WHERE[i]);
}

TEST_MAIN_BEGIN()
    RUN(what_a_script_asks_for_as_it_starts_is_checked_too);
    RUN(a_game_whose_scripts_are_known_starts);
    RUN(one_changed_script_stops_the_start_and_is_named);
    RUN(unknown_scripts_are_taken_only_when_asked_for);
    RUN(without_the_list_nothing_starts);
    RUN(a_weapon_without_its_script_stops_the_start);
    RUN(a_folder_that_is_no_game_is_named);
TEST_MAIN_END()
