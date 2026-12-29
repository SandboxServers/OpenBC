/* A system's type is a word, and one the ship data does not have matches nothing: the
 * code that compares against it does so for ever in vain. Every such word in the sources
 * is held against the types the ships have. */
#include "test_util.h"
#include "openbc/ship_data.h"
#include <dirent.h>
#include <string.h>

static bc_game_registry_t g_reg;

static bool a_ships_type(const char *word)
{
    for (int i = 0; i < g_reg.ship_count; i++)
        for (int k = 0; k < g_reg.ships[i].subsystem_count; k++)
            if (strcmp(g_reg.ships[i].subsystems[k].type, word) == 0) return true;
    return false;
}

/* For a word looked for within types (strstr). */
static bool in_a_ships_type(const char *word)
{
    for (int i = 0; i < g_reg.ship_count; i++)
        for (int k = 0; k < g_reg.ships[i].subsystem_count; k++)
            if (strstr(g_reg.ships[i].subsystems[k].type, word)) return true;
    return false;
}

static bool ends_with(const char *s, size_t len, const char *end)
{
    size_t n = strlen(end);
    return len >= n && memcmp(s + len - n, end, n) == 0;
}

/* Where the sources name a type: a comparison with something called type, a list or a
 * variable of them, or a function that looks a system up by it. */
static const char *const k_lookups[] = {
    "_by_type(", "_of_type(", "bc_powered_efficiency(", "part_of(", "group_id(",
    "system_id(", "set_switch(", "switched_on(", "types[",
};

static bool names_a_type(const char *line, const char *quote)
{
    size_t before = (size_t)(quote - line);
    if (ends_with(line, before, "type, ") || ends_with(line, before, "kind = ")) return true;
    for (size_t i = 0; i < sizeof(k_lookups) / sizeof(k_lookups[0]); i++) {
        const char *at = strstr(line, k_lookups[i]);
        if (at && at < quote) return true;
    }
    return false;
}

static int g_names, g_unknown;

static void read_source(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[1024];
    for (int number = 1; fgets(line, sizeof(line), f); number++) {
        const char *quote = strchr(line, '"');
        while (quote) {
            const char *end = strchr(quote + 1, '"');
            if (!end) break;
            char word[32];
            size_t n = (size_t)(end - quote - 1);
            bool a_word = n > 0 && n < sizeof(word) &&
                          strspn(quote + 1, "abcdefghijklmnopqrstuvwxyz_") == n;
            if (a_word && names_a_type(line, quote)) {
                memcpy(word, quote + 1, n);
                word[n] = '\0';
                g_names++;
                bool part = strstr(line, "strstr(") != NULL;
                if (!(part ? in_a_ships_type(word) : a_ships_type(word))) {
                    printf("\n    %s:%d: no ship has a \"%s\"", path, number, word);
                    g_unknown++;
                }
            }
            quote = strchr(end + 1, '"');
        }
    }
    fclose(f);
}

static void read_folder(const char *folder)
{
    DIR *dir = opendir(folder);
    if (!dir) return;
    struct dirent *e;
    while ((e = readdir(dir)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", folder, e->d_name);
        size_t n = strlen(path);
        if (ends_with(path, n, ".c") || ends_with(path, n, ".h")) read_source(path);
        else if (!strchr(e->d_name, '.')) read_folder(path);
    }
    closedir(dir);
}

TEST(every_type_the_code_asks_for_is_one_a_ship_has)
{
    ASSERT(bc_registry_load_dir(&g_reg, "data/vanilla-1.1"));
    ASSERT(a_ships_type("warp_engine") && !a_ships_type("warp_drive"));
    /* Where only the test programs and the data are, as in the Windows runs, there is
     * nothing to read: the runs that have the sources hold them to this. */
    DIR *sources = opendir("src/server");
    if (!sources) {
        printf("(no sources here, not looked at) ");
        return;
    }
    closedir(sources);
    read_folder("src/server");
    read_folder("src/shared");
    read_folder("src/bot");
    ASSERT(g_names > 40);               /* or the sources were not read */
    ASSERT_EQ_INT(g_unknown, 0);
}

TEST_MAIN_BEGIN()
    RUN(every_type_the_code_asks_for_is_one_a_ship_has);
TEST_MAIN_END()
