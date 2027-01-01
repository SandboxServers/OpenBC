#ifndef OPENBC_LUA_MODULE_H
#define OPENBC_LUA_MODULE_H

#include "openbc/event_bus.h"

typedef struct obc_lua obc_lua_t;

/* Load and run a text module. Return NULL on failure. */
obc_lua_t *obc_lua_open(const char *path);
const char *obc_lua_error(const obc_lua_t *module);
void obc_lua_close(obc_lua_t *module);

/* Test for a function stored directly in the module's globals. */
bool obc_lua_has(obc_lua_t *module, const char *name);

/* Return true on success. Successful calls may latch the two event flags. */
bool obc_lua_call(obc_lua_t *module, const char *name, obc_event_ctx_t *ctx);

#endif /* OPENBC_LUA_MODULE_H */
