#include "openbc/module_api.h"
#include <string.h>

static void after_mute(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    if (ctx->suppress_relay) ctx->cancelled = true;
}

static void record_loss(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    const obc_ship_killed_t *loss = ctx->event_data;
    if (ctx->suppress_relay && loss->victim_slot == 1 && loss->victim_id == 2 &&
        loss->killer_slot == -1 && !loss->killer_id && !strcmp(loss->reason, "self-destruct"))
        api->event_fire("observed_loss", -1, NULL);
}

OBC_MODULE_EXPORT obc_event_handler_fn obc_find_handler(const char *name)
{
    if (!strcmp(name, "record_loss")) return record_loss;
    return !strcmp(name, "after_mute") ? after_mute : NULL;
}

OBC_MODULE_EXPORT int obc_module_load(const obc_engine_api_t *api, obc_module_t *self)
{
    (void)self;
    return api->api_version >= 4 ? 0 : -1;
}
