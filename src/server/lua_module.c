#include "openbc/lua_module.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "lua/lua.h"
#include "lua/lauxlib.h"
#include "lua/lualib.h"

#define OBC_LUA_MEMORY_LIMIT (16u * 1024u * 1024u)
#define OBC_LUA_INSTRUCTION_LIMIT 1000000

struct obc_lua {
    lua_State *state;
    size_t allocated;
    char error[192];
};

typedef union {
    max_align_t alignment;
    size_t size;
} lua_block_t;

typedef struct {
    const char *name;
    const obc_event_ctx_t *ctx;
    bool cancelled;
    bool suppress_relay;
} lua_request_t;

static void *module_alloc(void *data, void *ptr, size_t old_size, size_t size)
{
    obc_lua_t *module = data;
    lua_block_t *block = ptr ? (lua_block_t *)ptr - 1 : NULL;
    size_t previous = block ? sizeof(*block) + block->size : 0;
    size_t retained = module->allocated - previous;

    (void)old_size;
    if (size == 0) {
        free(block);
        module->allocated = retained;
        return NULL;
    }

    if (size > OBC_LUA_MEMORY_LIMIT - sizeof(*block))
        return NULL;

    size_t total = sizeof(*block) + size;
    if (total > OBC_LUA_MEMORY_LIMIT - retained)
        return NULL;

    lua_block_t *resized = realloc(block, total);
    if (!resized) {
        /* A failed shrink can keep the original block and its charge. */
        if (total <= previous)
            return ptr;
        return NULL;
    }

    resized->size = size;
    module->allocated = retained + total;
    return resized + 1;
}

static void instruction_limit(lua_State *state, lua_Debug *debug)
{
    (void)debug;
    lua_pushliteral(state, "Lua instruction limit exceeded");
    (void)lua_error(state);
}

static void remove_fields(lua_State *state, const char *const *names)
{
    for (; *names; ++names) {
        lua_pushnil(state);
        lua_setfield(state, -2, *names);
    }
}

static int load_module(lua_State *state)
{
    static const char *const removed_globals[] = {
        "io", "os", "debug", "package", "require",
        "load", "loadfile", "dofile", "pcall", "xpcall",
        "getmetatable", "setmetatable", "collectgarbage", "print", "warn",
        NULL
    };
    /* Pattern searches can do unbounded native work without executing
     * Lua instructions. Keep the non-pattern string operations. */
    static const char *const removed_string[] = {
        "find", "match", "gmatch", "gsub", "dump", NULL
    };
    static const char *const removed_coroutine[] = {
        "create", "resume", "wrap", "yield", "close", NULL
    };
    static const luaL_Reg libraries[] = {
        { LUA_GNAME, luaopen_base },
        { LUA_STRLIBNAME, luaopen_string },
        { LUA_TABLIBNAME, luaopen_table },
        { LUA_MATHLIBNAME, luaopen_math },
        { LUA_UTF8LIBNAME, luaopen_utf8 },
        { LUA_COLIBNAME, luaopen_coroutine },
        { NULL, NULL }
    };
    const char *path = lua_touserdata(state, 1);

    for (const luaL_Reg *lib = libraries; lib->name; ++lib) {
        luaL_requiref(state, lib->name, lib->func, 1);
        if (lib->func == luaopen_base)
            remove_fields(state, removed_globals);
        if (lib->func == luaopen_string)
            remove_fields(state, removed_string);
        if (lib->func == luaopen_coroutine)
            remove_fields(state, removed_coroutine);
        lua_pop(state, 1);
    }

    if (luaL_loadfilex(state, path, "t") != LUA_OK)
        return lua_error(state);
    lua_call(state, 0, 0); /* inside run_protected */

    lua_pushboolean(state, 1);
    return 1;
}

static void push_global(lua_State *state, const char *name)
{
    lua_pushglobaltable(state);
    lua_pushstring(state, name);
    lua_rawget(state, -2);
    lua_remove(state, -2);
}

static int has_handler(lua_State *state)
{
    const lua_request_t *request = lua_touserdata(state, 1);

    push_global(state, request->name);
    lua_pushboolean(state, lua_isfunction(state, -1));
    return 1;
}

static bool read_flag(lua_State *state, int table, const char *name)
{
    lua_pushstring(state, name);
    int type = lua_rawget(state, table);
    bool flag = type == LUA_TBOOLEAN && lua_toboolean(state, -1);
    lua_pop(state, 1);
    return flag;
}

static int call_handler(lua_State *state)
{
    lua_request_t *request = lua_touserdata(state, 1);
    const obc_event_ctx_t *ctx = request->ctx;

    push_global(state, request->name);
    if (!lua_isfunction(state, -1))
        return 0;
    int handler = lua_gettop(state);

    lua_createtable(state, 0, 4);
    int table = lua_gettop(state);
    lua_pushstring(state, ctx->event_name);
    lua_setfield(state, table, "event_name");
    lua_pushinteger(state, ctx->sender_slot);
    lua_setfield(state, table, "sender_slot");
    lua_pushboolean(state, ctx->cancelled);
    lua_setfield(state, table, "cancelled");
    lua_pushboolean(state, ctx->suppress_relay);
    lua_setfield(state, table, "suppress_relay");

    lua_pushvalue(state, handler);
    lua_pushvalue(state, table);
    lua_call(state, 1, 0); /* inside run_protected */

    request->cancelled = read_flag(state, table, "cancelled");
    request->suppress_relay = read_flag(state, table, "suppress_relay");
    lua_pushboolean(state, 1);
    return 1;
}

static bool run_protected(obc_lua_t *module, lua_CFunction fn, void *arg)
{
    lua_State *state = module->state;
    module->error[0] = '\0';
    /* Zero-upvalue C functions and light userdata require no allocation. */
    lua_pushcfunction(state, fn);
    lua_pushlightuserdata(state, arg);
    lua_sethook(state, instruction_limit, LUA_MASKCOUNT, OBC_LUA_INSTRUCTION_LIMIT);
    int status = lua_pcall(state, 1, 1, 0);
    lua_sethook(state, NULL, 0, 0);

    bool ok = status == LUA_OK && lua_toboolean(state, -1);
    if (!ok) {
        const char *why = status == LUA_ERRMEM ? "Lua memory limit exceeded" :
            lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "Lua call failed";
        snprintf(module->error, sizeof(module->error), "%s", why);
        for (char *p = module->error; *p; ++p)
            if ((unsigned char)*p < 32) *p = ' ';
    }
    lua_pop(state, 1);
    return ok;
}

obc_lua_t *obc_lua_open(const char *path)
{
    if (!path || !*path)
        return NULL;

    obc_lua_t *module = calloc(1, sizeof(*module));
    if (!module)
        return NULL;

    module->state = lua_newstate(module_alloc, module);
    if (!module->state || !run_protected(module, load_module, (void *)path)) {
        fprintf(stderr, "Lua module %s: %s\n", path, module->state ? module->error : "no memory");
        obc_lua_close(module);
        return NULL;
    }

    return module;
}

const char *obc_lua_error(const obc_lua_t *module)
{
    return module ? module->error : "no Lua state";
}

void obc_lua_close(obc_lua_t *module)
{
    if (!module)
        return;
    if (module->state)
        lua_close(module->state);
    free(module);
}

bool obc_lua_has(obc_lua_t *module, const char *name)
{
    lua_request_t request = { .name = name };
    return module && name && run_protected(module, has_handler, &request);
}

bool obc_lua_call(obc_lua_t *module, const char *name, obc_event_ctx_t *ctx)
{
    if (!module || !name || !ctx)
        return false;

    lua_request_t request = { .name = name, .ctx = ctx };
    if (!run_protected(module, call_handler, &request))
        return false;

    ctx->cancelled = ctx->cancelled || request.cancelled;
    ctx->suppress_relay = ctx->suppress_relay || request.suppress_relay;
    return true;
}
