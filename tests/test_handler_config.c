#include "openbc/handler_config.h"
#include "test_util.h"

#define FIXTURE(name) "tests/fixtures/handler_config/" name ".toml"

static obc_handlers_t bindings;

TEST(mode_and_mission)
{
    char why[128] = "stale";
    ASSERT(obc_handlers_read(FIXTURE("mode"), &bindings, why, sizeof(why)));
    ASSERT(why[0] == '\0');
    ASSERT_EQ_INT(bindings.count, 2);
    ASSERT(strcmp(bindings.items[0].event, "ship_killed") == 0);
    ASSERT(strcmp(bindings.items[0].module, "scoring") == 0);
    ASSERT(strcmp(bindings.items[0].handler, "on_ffa_kill") == 0);
    ASSERT_EQ_INT(bindings.items[0].priority, 50);
    ASSERT(!bindings.items[0].optional);
    ASSERT_EQ_INT(bindings.items[1].priority, 0);
    ASSERT(bindings.items[1].optional);

    ASSERT(obc_handlers_read(FIXTURE("mission"), &bindings, NULL, 0));
    ASSERT_EQ_INT(bindings.count, 1);
    ASSERT_EQ_INT(bindings.items[0].priority, 255);
    ASSERT(!bindings.items[0].optional);

    ASSERT(obc_handlers_read(FIXTURE("empty"), &bindings, NULL, 0));
    ASSERT_EQ_INT(bindings.count, 0);
}

TEST(invalid_bindings)
{
    static const struct {
        const char *path;
        const char *message;
    } cases[] = {
        { FIXTURE("bad_shape"), "array of tables" },
        { FIXTURE("bad_priority"), "priority" },
        { FIXTURE("bad_optional"), "optional" },
        { FIXTURE("long_name"), "invalid handler" },
        { FIXTURE("nul_name"), "invalid handler" },
        { FIXTURE("duplicate"), "handlers[2]: duplicate" }
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char why[128];
        bindings.count = 1;
        ASSERT(!obc_handlers_read(cases[i].path, &bindings, why, sizeof(why)));
        ASSERT_EQ_INT(bindings.count, 0);
        ASSERT(strstr(why, cases[i].message) != NULL);
    }
}

TEST(short_diagnostic)
{
    char why[2] = { 'x', 'x' };
    bindings.count = 1;
    ASSERT(!obc_handlers_read(NULL, &bindings, why, sizeof(why)));
    ASSERT_EQ_INT(bindings.count, 0);
    ASSERT(why[0] != '\0' && why[1] == '\0');
}

TEST_MAIN_BEGIN()
    RUN(mode_and_mission);
    RUN(invalid_bindings);
    RUN(short_diagnostic);
TEST_MAIN_END()
