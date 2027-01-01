#include "openbc/lua_module.h"
#include "test_util.h"
#include <string.h>

#define FIXTURES "tests/fixtures/lua_module/"

TEST(sandbox_and_isolation)
{
    obc_lua_t *first = obc_lua_open(FIXTURES "handlers.lua");
    obc_lua_t *second = obc_lua_open(FIXTURES "handlers.lua");
    obc_event_ctx_t ctx = { .event_name = "demo", .sender_slot = -1 };

    ASSERT(first && second);
    ASSERT(obc_lua_has(first, "handle"));
    ASSERT(!obc_lua_has(first, "missing"));
    ASSERT(!obc_lua_has(first, "counter"));
    ASSERT(!obc_lua_call(first, "missing", &ctx));
    ASSERT(obc_lua_call(first, "handle", &ctx));
    ASSERT(ctx.cancelled && ctx.suppress_relay);

    ctx.cancelled = ctx.suppress_relay = false;
    ASSERT(obc_lua_call(first, "handle", &ctx));
    ASSERT(!ctx.cancelled && !ctx.suppress_relay);
    ASSERT(obc_lua_call(second, "handle", &ctx));
    ASSERT(ctx.cancelled && ctx.suppress_relay);
    ASSERT(obc_lua_call(second, "clear", &ctx));
    ASSERT(ctx.cancelled && ctx.suppress_relay);

    ASSERT(obc_lua_call(first, "below_budget", &ctx));
    ASSERT(obc_lua_call(first, "below_budget", &ctx));
    ASSERT(obc_lua_call(second, "below_budget", &ctx));
    obc_lua_close(second);
    obc_lua_close(first);
}

TEST(quota_and_error_recovery)
{
    obc_lua_t *module = obc_lua_open(FIXTURES "handlers.lua");
    obc_event_ctx_t ctx = { .event_name = "demo", .sender_slot = -1 };

    ASSERT(module);
    ASSERT(!obc_lua_call(module, "too_many", &ctx));
    ASSERT(strstr(obc_lua_error(module), "instruction limit"));
    ASSERT(!obc_lua_call(module, "spin", &ctx));
    ASSERT(!ctx.cancelled && !ctx.suppress_relay);
    ASSERT(!obc_lua_call(module, "memory", &ctx));
    ASSERT(strstr(obc_lua_error(module), "memory limit"));
    ASSERT(!ctx.cancelled && !ctx.suppress_relay);
    ASSERT(!obc_lua_call(module, "fail", &ctx));
    ASSERT(strstr(obc_lua_error(module), "handler failed"));
    ASSERT(!ctx.cancelled && !ctx.suppress_relay);
    ASSERT(obc_lua_call(module, "handle", &ctx));
    ASSERT(ctx.cancelled && ctx.suppress_relay);

    obc_lua_close(module);
}

TEST(load_rejection)
{
    ASSERT(!obc_lua_open(NULL));
    ASSERT(!obc_lua_open(FIXTURES "missing.lua"));
    ASSERT(!obc_lua_open(FIXTURES "spin.lua"));
}

TEST_MAIN_BEGIN()
    RUN(sandbox_and_isolation);
    RUN(quota_and_error_recovery);
    RUN(load_rejection);
TEST_MAIN_END()
