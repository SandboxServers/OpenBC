/* openbc-hash, compiled into the test: the list it makes of a game's folder checks
 * all that the shipped one checks. The files here are made up. */
#include "test_util.h"
#include "openbc/manifest.h"

#define main hash_tool
#include "../tools/manifest.c"
#undef main

#ifdef _WIN32
#  include <direct.h>
#  define MAKE_DIR(p) _mkdir(p)
#  define DROP_DIR(p) _rmdir(p)
#else
#  include <unistd.h>
#  define MAKE_DIR(p) mkdir(p, 0755)
#  define DROP_DIR(p) rmdir(p)
#endif

#define GAME "test_hash_tool_game"

static const char *const FOLDERS[] = {
    "", "/scripts", "/scripts/ships", "/scripts/ships/Hardpoints", "/scripts/mainmenu",
    "/scripts/Multiplayer", "/scripts/Multiplayer/Episode",
    "/scripts/Multiplayer/Episode/Mission1",
};
static const char *const FILES[] = {
    "/scripts/App.pyc", "/scripts/Autoexec.pyc", "/scripts/Other.pyc",
    "/scripts/ships/One.pyc", "/scripts/ships/One.py", "/scripts/ships/Hardpoints/one.pyc",
    "/scripts/ships/Hardpoints/Beam.PYC",
    "/scripts/mainmenu/menu.pyc", "/scripts/Multiplayer/Shared.pyc",
    "/scripts/Multiplayer/Episode/Episode.pyc",
    "/scripts/Multiplayer/Episode/Mission1/Mission1.pyc",
};
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static bool make_game(void)
{
    char path[256];
    for (size_t i = 0; i < COUNT(FOLDERS); i++) {
        snprintf(path, sizeof(path), GAME "%s", FOLDERS[i]);
        MAKE_DIR(path);
    }
    for (size_t i = 0; i < COUNT(FILES); i++) {
        snprintf(path, sizeof(path), GAME "%s", FILES[i]);
        FILE *f = fopen(path, "wb");
        if (!f) return false;
        fprintf(f, "12345678 file %d", (int)i);
        fclose(f);
    }
    return true;
}

static void drop_game(void)
{
    char path[256];
    for (size_t i = 0; i < COUNT(FILES); i++) {
        snprintf(path, sizeof(path), GAME "%s", FILES[i]);
        remove(path);
    }
    for (size_t i = COUNT(FOLDERS); i-- > 0;) {
        snprintf(path, sizeof(path), GAME "%s", FOLDERS[i]);
        DROP_DIR(path);
    }
}

static int generate(const char *game, const char *out)
{
    char tool[] = "openbc-hash", cmd[] = "generate", o[] = "-o", from[128], to[128];
    char *argv[] = { tool, cmd, from, o, to, NULL };
    snprintf(from, sizeof(from), "%s", game);
    snprintf(to, sizeof(to), "%s", out);
    return hash_tool(5, argv);
}

TEST(a_generated_list_has_every_group_of_the_shipped_one)
{
    static bc_manifest_t shipped, made;
    ASSERT(make_game());
    ASSERT_EQ_INT(generate(GAME, "test_hash_tool.json"), 0);
    bool loaded = bc_manifest_load(&made, "test_hash_tool.json");
    remove("test_hash_tool.json");
    drop_game();
    ASSERT(loaded);
    ASSERT(bc_manifest_load(&shipped, "manifests/vanilla-1.1.json"));

    ASSERT_EQ_INT(made.dir_count, shipped.dir_count);
    ASSERT_EQ(made.version_hash, shipped.version_hash);
    for (int i = 0; i < shipped.dir_count; i++) {
        ASSERT(strcmp(made.dirs[i].path, shipped.dirs[i].path) == 0);
        ASSERT_EQ(made.dirs[i].dir_name_hash, shipped.dirs[i].dir_name_hash);
        ASSERT_EQ(made.dirs[i].recursive, shipped.dirs[i].recursive);
        ASSERT(made.dirs[i].file_count > 0);
        ASSERT_EQ_INT(made.dirs[i].subdir_count > 0, shipped.dirs[i].subdir_count > 0);
    }
    ASSERT_EQ_INT(made.dirs[2].subdirs[0].file_count, 2);       /* Beam.PYC is one too */
    const bc_manifest_dir_t *play = &made.dirs[BC_MANIFEST_MULTIPLAYER];
    ASSERT_EQ_INT(play->subdir_count, 2);
    ASSERT(strcmp(play->subdirs[1].name, "Episode/Mission1") == 0);
    ASSERT_EQ_INT(play->subdirs[1].file_count, 1);
}

TEST(a_folder_with_scripts_only_further_in_is_not_empty)
{
    static bc_manifest_t made;
    ASSERT(make_game());
    ASSERT_EQ_INT(remove(GAME "/scripts/ships/One.pyc"), 0);
    int rc = generate(GAME, "test_hash_tool_deep.json");
    bool loaded = bc_manifest_load(&made, "test_hash_tool_deep.json");
    remove("test_hash_tool_deep.json");
    drop_game();
    ASSERT_EQ_INT(rc, 0);
    ASSERT(loaded);
    ASSERT_EQ_INT(made.dirs[2].file_count, 0);
    ASSERT_EQ_INT(made.dirs[2].subdirs[0].file_count, 2);
}

/* Nor does a folder with only sources in it, as before the game's first start. */
TEST(a_folder_that_is_missing_or_empty_makes_no_list)
{
    ASSERT(make_game());
    ASSERT(generate(GAME "/scripts", "test_hash_tool_none.json") != 0);
    ASSERT_EQ_INT(remove(GAME "/scripts/mainmenu/menu.pyc"), 0);
    ASSERT(generate(GAME, "test_hash_tool_none.json") != 0);
    drop_game();
    FILE *f = fopen("test_hash_tool_none.json", "r");
    if (f) fclose(f);
    ASSERT(f == NULL);
}

TEST(a_list_without_the_multiplayer_scripts_is_noticed)
{
    static bc_manifest_t m;
    char out[128];
    ASSERT(bc_manifest_load(&m, "manifests/vanilla-1.1.json"));
    ASSERT_EQ_INT(bc_manifest_unlisted(&m, out, sizeof(out)), 0);
    const int all = m.dir_count;
    m.dir_count = BC_MANIFEST_MULTIPLAYER;
    ASSERT_EQ_INT(bc_manifest_unlisted(&m, out, sizeof(out)), 1);
    ASSERT(strcmp(out, "scripts/Multiplayer") == 0);
    m.dir_count = all;
    bc_manifest_free(&m);
}

TEST_MAIN_BEGIN()
    RUN(a_generated_list_has_every_group_of_the_shipped_one);
    RUN(a_folder_with_scripts_only_further_in_is_not_empty);
    RUN(a_folder_that_is_missing_or_empty_makes_no_list);
    RUN(a_list_without_the_multiplayer_scripts_is_noticed);
TEST_MAIN_END()
