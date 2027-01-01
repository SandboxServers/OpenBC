#include "openbc/module_api.h"
#include "openbc/opcodes.h"
#include <string.h>
#include "openbc/protocol_module.h"

enum { CHAT_HEADER_LEN = 7, CHAT_DEFAULT_LIMIT = 256 };

static obc_module_t *chat_owner;
static int team_chat_enabled;
static int max_message_length;

static void deliver(const obc_engine_api_t *api, const obc_event_ctx_t *ctx)
{
    const obc_packet_t *pkt = ctx->event_data;
    int sender = ctx->sender_slot;
    if (!pkt || !pkt->wire || pkt->len < CHAT_HEADER_LEN ||
        pkt->wire[0] != pkt->opcode ||
        sender < 1 || sender >= BC_MAX_PLAYERS)
        return;

    int text_len = pkt->len - CHAT_HEADER_LEN;
    unsigned declared = (unsigned)pkt->wire[5] | ((unsigned)pkt->wire[6] << 8);
    if ((unsigned)text_len != declared || text_len > max_message_length)
        return;

    bool team = pkt->opcode == BC_MSG_TEAM_CHAT;
    if (team && !team_chat_enabled) return;
    bool one_side = team && api->chat_teams();
    if (one_side && !api->chat_same_team(sender, sender)) return;
    if (api->log_info && api->peer_name) {
        const char *name = api->peer_name(sender);
        api->log_info("[%s] %s: %s", team ? "TEAM" : "ALL", name ? name : "?", pkt->data.chat.message);
    }
    if (!team) {
        api->send_to_all(pkt->wire, pkt->len, 1);
        return;
    }
    for (int slot = 1; slot < BC_MAX_PLAYERS; slot++) {
        if (!api->chat_has_ship(slot)) continue;
        if (one_side && slot != sender && !api->chat_same_team(sender, slot))
            continue;
        api->send_reliable(slot, pkt->wire, pkt->len);
    }
}

static void on_chat(const obc_engine_api_t *api, obc_event_ctx_t *ctx)
{
    (void)api;
    if (!chat_owner || ctx->cancelled || ctx->suppress_relay) return;
    const obc_packet_t *pkt = ctx->event_data;
    const u8 expected = !strcmp(ctx->event_name, "chat") ? BC_MSG_CHAT : BC_MSG_TEAM_CHAT;
    if (!pkt || pkt->opcode != expected) ctx->suppress_relay = true;
    else ctx->deliver = deliver;
}

static void shutdown_chat(const obc_engine_api_t *api, obc_module_t *self)
{
    api->event_unsubscribe("team_chat", on_chat);
    api->event_unsubscribe("chat", on_chat);
    chat_owner = NULL;
    self->shutdown = NULL;
}

OBC_MODULE_EXPORT int obc_module_load(const obc_engine_api_t *api,
                                      obc_module_t *self)
{
    if (!api || !self || api->api_version < 5 || chat_owner ||
        !api->chat_has_ship || !api->chat_same_team || !api->chat_teams)
        return -1;

    team_chat_enabled = api->config_bool(self, "team_chat_enabled", 1);
    max_message_length = api->config_int(self, "max_message_length",
                                         CHAT_DEFAULT_LIMIT);
    if (max_message_length < 0) max_message_length = CHAT_DEFAULT_LIMIT;

    if (api->event_subscribe("chat", on_chat, 255) != 0) return -1;
    if (api->event_subscribe("team_chat", on_chat, 255) != 0) {
        api->event_unsubscribe("chat", on_chat);
        return -1;
    }

    chat_owner = self;
    self->shutdown = shutdown_chat;
    return 0;
}
