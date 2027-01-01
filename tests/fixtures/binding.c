#include "openbc/module_api.h"
#include <string.h>

static void after_mute(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    if (ctx->suppress_relay) ctx->cancelled = true;
}

OBC_MODULE_EXPORT obc_event_handler_fn obc_find_handler(const char *name)
{
    return !strcmp(name, "after_mute") ? after_mute : NULL;
}

OBC_MODULE_EXPORT int obc_module_load(const obc_engine_api_t *api, obc_module_t *self)
{
    (void)self;
    return api->api_version >= 4 ? 0 : -1;
}
