#include "openbc/mode_toml.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
        return false; \
    } \
} while (0)

static bool stock_modes(void)
{
    static const struct {
        const char *path, *name, *script, *faction;
        bool teams;
    } cases[] = {
        { "modes/deathmatch.toml", "Deathmatch",
          "Multiplayer.Episode.Mission1.Mission1", "", false },
        { "modes/team-deathmatch.toml", "Team Deathmatch",
          "Multiplayer.Episode.Mission2.Mission2", "", true },
        { "modes/faction-deathmatch.toml", "Faction Deathmatch",
          "Multiplayer.Episode.Mission3.Mission3", "Federation", true },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        obc_mode_file_t result;
        char why[256];
        if (!obc_mode_read(cases[i].path, &result, why, sizeof(why))) {
            fprintf(stderr, "%s\n", why);
            return false;
        }
        CHECK(!why[0]);
        CHECK(strcmp(result.name, cases[i].name) == 0);
        CHECK(result.description[0]);
        CHECK(strcmp(result.script, cases[i].script) == 0);
        CHECK(result.mode.teams == cases[i].teams);
        CHECK(strcmp(result.mode.side0_faction, cases[i].faction) == 0);
        CHECK(!result.mode.starbase && !result.mode.by_script && !result.mode.spectators);
        CHECK(!result.mode.short_name[0]);
        CHECK(result.default_frag_limit == -1 && result.default_time_limit == -1);
    }
    return true;
}

/* Exclusive creation protects existing files. Run from the repository root. */
static bool read_fixture(const char *text, size_t len, bool expected,
                         const char *diagnostic, obc_mode_file_t *result)
{
    const char *path = "test_mode_toml_input.toml";
    FILE *fp = fopen(path, "wbx");
    CHECK(fp != NULL);
    size_t written = fwrite(text, 1, len, fp);
    int closed = fclose(fp);
    if (written != len || closed != 0) {
        remove(path);
        CHECK(written == len && closed == 0);
    }

    char why[256];
    bool ok = obc_mode_read(path, result, why, sizeof(why));
    CHECK(remove(path) == 0);
    if (ok != expected || (diagnostic && !strstr(why, diagnostic))) {
        fprintf(stderr, "Unexpected outcome for input:\n%s\nDiagnostic: %s\n", text, why);
        return false;
    }
    return true;
}

static bool custom_mode(void)
{
    static const char text[] =
        "[mode]\nname = 'Arena'\nscript = 'Mods.Arena_2'\n"
        "teams = true\nteam_count = 2\nshort_name = 'AR'\n"
        "by_script = true\nspectators = true\nstarbase = 255\n"
        "default_frag_limit = 254\ndefault_time_limit = 1\n"
        "[[handlers]]\nevent = 'ship_killed'\nmodule = 'arena'\n"
        "handler = 'on_kill'\noptional = true\n";
    obc_mode_file_t result;
    CHECK(read_fixture(text, sizeof(text) - 1, true, NULL, &result));
    CHECK(strcmp(result.name, "Arena") == 0 && strcmp(result.script, "Mods.Arena_2") == 0);
    CHECK(strcmp(result.mode.short_name, "AR") == 0 && !result.description[0]);
    CHECK(result.mode.teams && result.mode.by_script && result.mode.spectators);
    CHECK(result.mode.starbase == 255);
    CHECK(result.default_frag_limit == 254 && result.default_time_limit == 1);
    static const char documented[] =
        "[mode]\nname='Deathmatch'\nteams=false\nteam_count=0\nrespawn_time=10\n"
        "default_frag_limit=10\ndefault_time_limit=15\n[mode.overrides]\n"
        "collision_damage=true\nfriendly_fire=false\n";
    CHECK(read_fixture(documented, sizeof(documented) - 1, true, NULL, &result));
    CHECK(!result.script[0] && result.collision_damage == 1 && result.friendly_fire == 0);
    CHECK(result.default_time_limit == 15 && result.respawn_time == 10);
    return true;
}

static bool rejects_invalid_modes(void)
{
#define VALID_MODE "[mode]\nname = 'Arena'\nscript = 'Mods.Arena'\n"
    static const struct {
        const char *text, *diagnostic;
    } cases[] = {
        { "[mode\n", NULL },
        { "[mode]\nscript = 'Mods.Arena'\n", "name is required" },
        { "[mode]\nname = 'Arena'\nscript = 'Mods..Arena'\n", "mission module name" },
        { VALID_MODE "description = []\n", "description" },
        { VALID_MODE "description = \"a\\u0000b\"\n", "description" },
        { VALID_MODE "teams = 1\n", "teams" },
        { VALID_MODE "teams = true\nteam_count = 0\n", "team_count" },
        { VALID_MODE "side0_faction = 'Federation'\n", "require teams" },
        { VALID_MODE "default_frag_limit = 255\n", "default_frag_limit" },
        { VALID_MODE "default_time_limit = 0\n", "default_time_limit" },
        { VALID_MODE "default_time_limit = 1.0\n", "default_time_limit" },
        { VALID_MODE "defaut_time_limit = 5\n", "unknown field" },
        { "handlers = [1]\n" VALID_MODE, "array of tables" },
    };
    obc_mode_file_t result = { .name = "unchanged", .default_frag_limit = 123 };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        CHECK(read_fixture(cases[i].text, strlen(cases[i].text), false,
                           cases[i].diagnostic, &result));
        CHECK(strcmp(result.name, "unchanged") == 0 && result.default_frag_limit == 123);
    }
    static const char nul[] = VALID_MODE "\0unexpected";
    CHECK(read_fixture(nul, sizeof(nul) - 1, false, "NUL byte", &result));
#undef VALID_MODE
    return true;
}

int main(void)
{
    if (!stock_modes() || !custom_mode() || !rejects_invalid_modes()) return EXIT_FAILURE;
    puts("Mode TOML tests passed");
    return EXIT_SUCCESS;
}
