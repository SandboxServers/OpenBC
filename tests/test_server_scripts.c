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
                                         GAME "/scripts/More/Extra", GAME "/scripts/More/Bare" };
    static const char *const MADE[] = {
        GAME "/scripts/Effects.pyc", GAME "/scripts/More/Extra/b16.pyc", GAME "/scripts/More/Extra/A15.pyc",
        GAME "/scripts/More/Extra/note.txt", GAME "/scripts/Bare.py", GAME "/scripts/late.pyc" };
    char hash[65], names[65], none[65], end[65], text[1024];
    for (int i = 0; i < COUNT(WHERE); i++) MAKE_DIR(WHERE[i]);
    for (int i = 0; i < COUNT(MADE); i++) ASSERT(put(MADE[i], SCRIPT, sizeof(SCRIPT), '\0'));
    script_sha256("a15.pyc\nb16.pyc\nnote.txt\n", 25, names);
    script_sha256("", 0, none);
    script_sha256(SCRIPT, sizeof(SCRIPT), hash);
    int k = snprintf(text, sizeof(text), "Known\nhashed\tsha256 without the time stamp\nmod\tPebbles 1.0\n"
                     "file\t%s\t%d\tEffects.pyc\nfile\t%s\t%d\tMore/Extra/A15.pyc\nfile\t%s\t%d\tBare.py\n"
                     "folder\t%s\tmore/extra\nfolder\t%s\tmore/bare\n", hash, (int)sizeof(SCRIPT),
                     hash, (int)sizeof(SCRIPT), hash, (int)sizeof(SCRIPT), names, none);
    script_sha256(text, (size_t)k, end);
    k += snprintf(text + k, sizeof(text) - (size_t)k, "end\t%s\n", end);
    ASSERT(put(LIST, text, (size_t)k, '\0'));

    /* As it should be. Nothing outside the scripts, and once started nothing new. */
    ASSERT(reopen(false));
    ASSERT(lists("scripts/More/extra", "A15.pyc\nb16.pyc\nnote.txt\n"));
    ASSERT(gives("More/Extra/A15.pyc") && !gives("More/Nowhere.pyc") && !gives("More/Nowhere.py"));
    ASSERT(lists("scripts/../" GAME, NULL) && lists("scripts/", NULL) && lists("data", NULL));
    ASSERT(lists("scripts/Nowhere", NULL) && lists("scripts/More/Bare", ""));       /* empty in the mod */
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

/* A folder that is a link to another: a junction on Windows, which needs no rights */
static bool link_folder(const char *at, const char *to)
{
#ifdef _WIN32
    char line[300], back[260], there[260];
    snprintf(back, sizeof(back), "%s", at);
    snprintf(there, sizeof(there), "%s", to);
    for (char *p = back; *p; p++) if (*p == '/') *p = '\\';
    for (char *p = there; *p; p++) if (*p == '/') *p = '\\';
    snprintf(line, sizeof(line), "mklink /J %.100s %.100s >nul", back, there);
    return system(line) == 0;
#else
    char up[300];                               /* a link's way begins where it lies */
    snprintf(up, sizeof(up), "../../%s", to);
    return symlink(up, at) == 0;
#endif
}
static void drop_link(const char *at)
{
#ifdef _WIN32
    _rmdir(at);
#else
    unlink(at);
#endif
}

/* The files behind it are the known ones, so that nothing but the link is wrong. */
TEST(a_link_in_the_scripts_is_not_followed)
{
    static const char *const WHERE[] = { GAME, GAME "/scripts", GAME "/away", GAME "/away/Extra" };
    static const char *const MADE[] = { GAME "/scripts/Effects.pyc", GAME "/away/Extra/A15.pyc",
                                        GAME "/away/A15.pyc" };
    char hash[65], names[65], end[65], text[1024];
    for (int i = 0; i < COUNT(WHERE); i++) MAKE_DIR(WHERE[i]);
    for (int i = 0; i < COUNT(MADE); i++) ASSERT(put(MADE[i], SCRIPT, sizeof(SCRIPT), '\0'));
    ASSERT(link_folder(GAME "/scripts/More", GAME "/away"));
    script_sha256("a15.pyc\n", 8, names);
    script_sha256(SCRIPT, sizeof(SCRIPT), hash);
    int k = snprintf(text, sizeof(text), "Known\nhashed\tsha256 without the time stamp\nmod\tPebbles 1.0\n"
                     "file\t%s\t%d\tEffects.pyc\nfile\t%s\t%d\tMore/A15.pyc\nfile\t%s\t%d\tMore/Extra/A15.pyc\n"
                     "folder\t%s\tmore/extra\n", hash, (int)sizeof(SCRIPT), hash, (int)sizeof(SCRIPT),
                     hash, (int)sizeof(SCRIPT), names);
    script_sha256(text, (size_t)k, end);
    k += snprintf(text + k, sizeof(text) - (size_t)k, "end\t%s\n", end);
    ASSERT(put(LIST, text, (size_t)k, '\0'));

    for (int any = 0; any < 2; any++) {         /* taking unknown ones does not take links */
        ASSERT(reopen(any) && !gives("More/A15.pyc") && wrong_with("More/A15.pyc is a link"));
        ASSERT(reopen(any) && !gives("More/Extra/A15.pyc") && wrong_with("is a link"));
        ASSERT(reopen(any) && lists("scripts/More/Extra", NULL) && wrong_with("More/Extra is a link"));
        ASSERT(reopen(any) && lists("scripts/More", NULL) && wrong_with("More is a link"));
#ifndef _WIN32                                  /* a link of another case, and a file that is one */
        ASSERT(reopen(any) && !gives("more/A15.pyc") && wrong_with("more/A15.pyc is a link"));
        ASSERT(symlink("Effects.pyc", GAME "/scripts/One.pyc") == 0);
        ASSERT(reopen(any) && !gives("One.pyc") && wrong_with("One.pyc is a link"));
        remove(GAME "/scripts/One.pyc");
#endif
        ASSERT(reopen(any) && !gives("Nowhere.pyc") && wrong_with(NULL));
    }
    drop_link(GAME "/scripts/More");
    /* the same files in the folder itself are taken */
    MAKE_DIR(GAME "/scripts/More");
    ASSERT(put(GAME "/scripts/More/A15.pyc", SCRIPT, sizeof(SCRIPT), '\0'));
    ASSERT(reopen(false) && gives("More/A15.pyc") && wrong_with(NULL));
    remove(GAME "/scripts/More/A15.pyc");
    DROP_DIR(GAME "/scripts/More");

    script_files_close(g_open);
    g_open = NULL;
    remove(LIST);
    for (int i = 0; i < COUNT(MADE); i++) remove(MADE[i]);
    for (int i = COUNT(WHERE); i-- > 0;) DROP_DIR(WHERE[i]);
}

/* Windows opens a device for such a name, whatever folder and ending it has. */
TEST(no_script_has_the_name_of_a_device)
{
    static const char *const NAMES[] = { "aux.pyc", "Con.py", "NUL.pyc", "prn.pyc", "com1.pyc", "LPT9.py" };
    static const char *const FINE[] = { "auxes.pyc", "comet.pyc", "com.pyc", "lpt12.pyc" };
    MAKE_DIR(GAME);
    MAKE_DIR(GAME "/scripts");
    char path[128], end[65], hash[65], text[512];
    script_sha256(SCRIPT, sizeof(SCRIPT), hash);
    ASSERT(put(GAME "/scripts/Effects.pyc", SCRIPT, sizeof(SCRIPT), '\0'));
#ifndef _WIN32
    for (int i = 0; i < COUNT(NAMES); i++) {
        snprintf(path, sizeof(path), GAME "/scripts/%s", NAMES[i]);
        ASSERT(put(path, SCRIPT, sizeof(SCRIPT), '\0'));
    }
#endif
    for (int i = 0; i < COUNT(FINE); i++) {
        snprintf(path, sizeof(path), GAME "/scripts/%s", FINE[i]);
        ASSERT(put(path, SCRIPT, sizeof(SCRIPT), '\0'));
    }
    int k = snprintf(text, sizeof(text), "Known\nhashed\tsha256 without the time stamp\nmod\tPebbles 1.0\n"
                     "file\t%s\t%d\tEffects.pyc\n", hash, (int)sizeof(SCRIPT));
    script_sha256(text, (size_t)k, end);
    snprintf(text + k, sizeof(text) - (size_t)k, "end\t%s\n", end);
    ASSERT(put(LIST, text, strlen(text), '\0'));

    ASSERT(reopen(true));                       /* any script, but not these */
    for (int i = 0; i < COUNT(NAMES); i++) ASSERT(!gives(NAMES[i]));
    ASSERT(!gives("Nul/Deep.pyc") && lists("scripts/aux", NULL));
    for (int i = 0; i < COUNT(FINE); i++) ASSERT(gives(FINE[i]));
    ASSERT(wrong_with(NULL));

    script_files_close(g_open);
    g_open = NULL;
    remove(LIST);
    remove(GAME "/scripts/Effects.pyc");
#ifndef _WIN32
    for (int i = 0; i < COUNT(NAMES); i++) {
        snprintf(path, sizeof(path), GAME "/scripts/%s", NAMES[i]);
        remove(path);
    }
#endif
    for (int i = 0; i < COUNT(FINE); i++) {
        snprintf(path, sizeof(path), GAME "/scripts/%s", FINE[i]);
        remove(path);
    }
    DROP_DIR(GAME "/scripts");
    DROP_DIR(GAME);
}

/* Known content in its known place. Every file here has content of its own, all of one size,
 * so that nothing but the hash and the place tells them apart. */
typedef struct { const char *path; char what; } laid;
static const laid ROUND[] = {                   /* a mod as the list has it */
    { "Effects.pyc", 'I' }, { "Tactical/__init__.pyc", 'b' }, { "Tactical/Projectiles/__init__.pyc", 'c' },
    { "Tactical/Projectiles/Pebble.pyc", 'd' }, { "Tactical/Projectiles/Stone.pyc", 'e' },
    { "Helper.pyc", 'h' },                      /* asked for by Effects as it starts */
    { "Spare/Pebble.pyc", 's' }, { "Tactical/Projectiles/Pebble2.pyc", 'n' }, { "Spare/Helper.pyc", 't' },
};
static const laid SQUARE[] = {                  /* and another one beside it */
    { "Effects.pyc", 'I' }, { "Tactical/__init__.pyc", 'B' }, { "Tactical/Projectiles/__init__.pyc", 'c' },
    { "Tactical/Projectiles/Pebble.pyc", 'D' }, { "Tactical/Projectiles/Stone.pyc", 'E' },
    { "Helper.pyc", 'H' },
};
#define PLAYED 6                                /* of each mod's files, those the game has */
#define PEBBLE "Tactical/Projectiles/Pebble.pyc"
#define STONE  "Tactical/Projectiles/Stone.pyc"

/* 'I' imports Helper; the others do nothing, with that letter in the name they carry. */
static size_t content(char what, u8 out[128])
{
    static const u8 IMPORTS[] = {
        0x99, 0x4E, 0x0D, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x63, 0x00, 0x00, 0x00,
        0x00, 0x04, 0x00, 0x00, 0x00, 0x73, 0x0A, 0x00, 0x00, 0x00, 0x6B, 0x00,
        0x00, 0x5A, 0x00, 0x00, 0x64, 0x00, 0x00, 0x53, 0x28, 0x01, 0x00, 0x00,
        0x00, 0x4E, 0x28, 0x01, 0x00, 0x00, 0x00, 0x73, 0x06, 0x00, 0x00, 0x00,
        0x48, 0x65, 0x6C, 0x70, 0x65, 0x72, 0x28, 0x00, 0x00, 0x00, 0x00, 0x73,
        0x07, 0x00, 0x00, 0x00, 0x6D, 0x61, 0x64, 0x65, 0x2E, 0x70, 0x79, 0x73,
        0x01, 0x00, 0x00, 0x00, 0x3F, 0x01, 0x00, 0x73, 0x00, 0x00, 0x00, 0x00,
    };
    if (what == 'I') { memcpy(out, IMPORTS, sizeof(IMPORTS)); return sizeof(IMPORTS); }
    memcpy(out, SCRIPT, sizeof(SCRIPT));
    out[47] = (u8)what;                         /* the m of made.py */
    return sizeof(SCRIPT);
}

/* Does a game start that has this mod's files, but for up to two that hold something else? */
static bool plays(const laid *mod, laid one, laid two)
{
    static bc_projectile_def_t kinds[] = { { .name = "Pebble", .script = "Pebble" },
                                           { .name = "Stone", .script = "Stone" } };
    static const char *const EFFECTS = GAME "/scripts/Effects";
    char text[4096], path[256], hash[65];
    u8 data[128];
    int n = snprintf(text, sizeof(text), "Known\nhashed\tsha256 without the time stamp\n");
    for (int m = 0; m < 2; m++) {
        n += snprintf(text + n, sizeof(text) - (size_t)n, "mod\t%s\n", m ? "Squares 2.0" : "Rounds 1.0");
        for (int i = 0; i < (m ? COUNT(SQUARE) : COUNT(ROUND)); i++) {
            const laid *f = m ? &SQUARE[i] : &ROUND[i];
            size_t len = content(f->what, data);
            script_sha256(data, len, hash);
            n += snprintf(text + n, sizeof(text) - (size_t)n, "file\t%s\t%d\t%s\n", hash, (int)len, f->path);
        }
    }
    script_sha256(text, (size_t)n, hash);
    n += snprintf(text + n, sizeof(text) - (size_t)n, "end\t%s\n", hash);

    for (int i = 0; i < COUNT(FOLDERS); i++) MAKE_DIR(FOLDERS[i]);
    MAKE_DIR(EFFECTS);
    laid all[PLAYED + 2];
    memcpy(all, mod, PLAYED * sizeof(*mod));
    all[PLAYED] = one;                          /* written last: over the mod's own, or beside it */
    all[PLAYED + 1] = two;
    bool made = put(LIST, text, (size_t)n, '\0');
    for (int i = 0; i < PLAYED + 2; i++) {
        if (!all[i].path) continue;
        snprintf(path, sizeof(path), GAME "/scripts/%s", all[i].path);
        made &= put(path, data, content(all[i].what, data), '\0');
    }
    g_registry.projectiles = kinds;
    g_registry.projectile_count = COUNT(kinds);
    snprintf(g_why, sizeof(g_why), "the test could not write its files");
    bool ok = made && bc_scripts_open(GAME, LIST, false, g_why, sizeof(g_why));
    bc_scripts_close();

    g_registry.projectiles = NULL;
    g_registry.projectile_count = 0;
    remove(LIST);
    for (int i = 0; i < PLAYED + 2; i++) {
        if (!all[i].path) continue;
        snprintf(path, sizeof(path), GAME "/scripts/%s", all[i].path);
        remove(path);
    }
    DROP_DIR(EFFECTS);
    for (int i = COUNT(FOLDERS); i-- > 0;) DROP_DIR(FOLDERS[i]);
    if (!ok) printf("[%s] ", g_why);
    return ok;
}
#define AS_IT_IS (laid){ NULL, 0 }
/* It does not start, and says that this file is why. */
#define STOPS_AT(file, mod, one, two) \
    ASSERT(!plays(mod, one, two) && strstr(g_why, "The script " file " is ") != NULL)

TEST(both_mods_start_with_every_file_in_its_place)
{
    ASSERT(plays(ROUND, AS_IT_IS, AS_IT_IS));
    ASSERT(plays(SQUARE, AS_IT_IS, AS_IT_IS));
}

TEST(a_known_script_under_another_folder_or_name_stops_the_start)
{
    STOPS_AT(PEBBLE, ROUND, ((laid){ PEBBLE, 's' }), AS_IT_IS);     /* the one from Spare */
    STOPS_AT(PEBBLE, ROUND, ((laid){ PEBBLE, 'n' }), AS_IT_IS);     /* Pebble2 beside it */
    /* where the list has no file at all */
    STOPS_AT("Effects/__init__.pyc", ROUND, ((laid){ "Effects/__init__.pyc", 'h' }), AS_IT_IS);
}

TEST(two_known_scripts_that_changed_places_stop_the_start)
{
    STOPS_AT(PEBBLE, ROUND, ((laid){ PEBBLE, 'e' }), ((laid){ STONE, 'd' }));
}

TEST(a_known_script_of_another_mod_stops_the_start)
{
    STOPS_AT(PEBBLE, ROUND, ((laid){ PEBBLE, 'D' }), AS_IT_IS);
    STOPS_AT(PEBBLE, SQUARE, ((laid){ PEBBLE, 'd' }), AS_IT_IS);
}

/* Helper is read only when Effects imports it. */
TEST(what_is_asked_for_as_it_starts_must_be_in_its_place_too)
{
    STOPS_AT("Helper.pyc", ROUND, ((laid){ "Helper.pyc", 'x' }), AS_IT_IS);     /* known nowhere */
    STOPS_AT("Helper.pyc", ROUND, ((laid){ "Helper.pyc", 't' }), AS_IT_IS);     /* from another folder */
    STOPS_AT("Helper.pyc", ROUND, ((laid){ "Helper.pyc", 'e' }), AS_IT_IS);     /* of another name */
    STOPS_AT("Helper.pyc", ROUND, ((laid){ "Helper.pyc", 'H' }), AS_IT_IS);     /* of another mod */
    STOPS_AT("Helper.pyc", SQUARE, ((laid){ "Helper.pyc", 'h' }), AS_IT_IS);
}

TEST_MAIN_BEGIN()
    RUN(both_mods_start_with_every_file_in_its_place);
    RUN(a_known_script_under_another_folder_or_name_stops_the_start);
    RUN(two_known_scripts_that_changed_places_stop_the_start);
    RUN(a_known_script_of_another_mod_stops_the_start);
    RUN(what_is_asked_for_as_it_starts_must_be_in_its_place_too);
    RUN(what_a_script_asks_for_as_it_starts_is_checked_too);
    RUN(a_link_in_the_scripts_is_not_followed);
    RUN(no_script_has_the_name_of_a_device);
    RUN(a_game_whose_scripts_are_known_starts);
    RUN(one_changed_script_stops_the_start_and_is_named);
    RUN(unknown_scripts_are_taken_only_when_asked_for);
    RUN(without_the_list_nothing_starts);
    RUN(a_weapon_without_its_script_stops_the_start);
    RUN(a_folder_that_is_no_game_is_named);
TEST_MAIN_END()
