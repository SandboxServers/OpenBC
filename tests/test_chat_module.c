#include "test_util.h"
#include "openbc/module_api.h"
#include "openbc/opcodes.h"
#include "openbc/protocol_module.h"

int obc_module_load(const obc_engine_api_t *api, obc_module_t *self);

/* Slots 1 and 2 are teammates, 2 is dying, 3 is an opponent,
 * 4 is in game without a ship, and 5 is in the lobby. */
static obc_module_t module;
static int teams, team_enabled, limit;
static unsigned recipients;
static int sends;
static bool bad_send;
static u8 wire[264];
static obc_packet_t packet;

static int has_ship(int slot)
{
    return slot >= 1 && slot <= 3;
}

static int same_team(int a, int b)
{
    /* Slot 4 has a team but no ship. The lobby sender has neither. */
    if (a == 5 || b == 5) return 0;
    return (a == 3) == (b == 3);
}

static int team_mode(void)
{
    return teams;
}

static int config_bool(const obc_module_t *self, const char *key, int def)
{
    return self == &module && strcmp(key, "team_chat_enabled") == 0 &&
           team_enabled >= 0 ? team_enabled : def;
}

static int config_int(const obc_module_t *self, const char *key, int def)
{
    return self == &module && strcmp(key, "max_message_length") == 0 &&
           limit >= 0 ? limit : def;
}

static void send_reliable(int slot, const void *data, int len)
{
    sends++;
    if (slot < 1 || slot > 4 || data != wire || len != packet.len) {
        bad_send = true;
        return;
    }
    recipients |= 1u << slot;
}

static void send_all(const void *data, int len, int reliable)
{
    if (reliable != 1) bad_send = true;
    for (int slot = 1; slot <= 4; slot++)
        send_reliable(slot, data, len);
}

static const obc_engine_api_t api = {
    .api_version = 5,
    .event_subscribe = obc_event_subscribe,
    .event_unsubscribe = obc_event_unsubscribe,
    .send_to_all = send_all,
    .send_reliable = send_reliable,
    .config_bool = config_bool,
    .config_int = config_int,
    .chat_has_ship = has_ship,
    .chat_same_team = same_team,
    .chat_teams = team_mode
};

static obc_event_result_t fire(u8 opcode, int sender, int bytes, int declared)
{
    const char *event = opcode == BC_MSG_CHAT ? "chat" : "team_chat";
    recipients = 0;
    sends = 0;
    bad_send = false;
    wire[0] = opcode;
    wire[1] = 42; /* Host-corrected player number, distinct from the seat. */
    wire[5] = (u8)declared;
    wire[6] = (u8)((unsigned)declared >> 8);
    packet = (obc_packet_t){
        .opcode = opcode, .wire = wire, .len = 7 + bytes
    };
    packet.data.chat.sender_id = 42;
    packet.data.chat.message_len = bytes > 255 ? 255 : bytes;
    return obc_event_fire(&api, event, sender, &packet);
}

static void suppress(const obc_engine_api_t *engine, obc_event_ctx_t *ctx)
{
    (void)engine;
    ctx->suppress_relay = true;
}

static void cancel(const obc_engine_api_t *engine, obc_event_ctx_t *ctx)
{
    (void)engine;
    ctx->cancelled = true;
}

TEST(routing_and_default_limit)
{
    ASSERT_EQ_INT(obc_module_load(&api, &module), 0);
    ASSERT(fire(BC_MSG_CHAT, 1, 256, 256).suppress_relay);
    ASSERT(recipients == 0x1Eu && sends == 4 && !bad_send);
    ASSERT(fire(BC_MSG_CHAT, 5, 0, 0).suppress_relay);
    ASSERT(recipients == 0x1Eu && sends == 4 && !bad_send);
    ASSERT(fire(BC_MSG_CHAT, 1, 257, 257).suppress_relay && sends == 0);
    ASSERT(fire(BC_MSG_TEAM_CHAT, 1, 1, 1).suppress_relay);
    ASSERT(recipients == 0x06u && sends == 2 && !bad_send);
    ASSERT(fire(BC_MSG_TEAM_CHAT, 2, 1, 1).suppress_relay);
    ASSERT(recipients == 0x06u && sends == 2 && !bad_send);
    ASSERT(fire(BC_MSG_TEAM_CHAT, 4, 1, 1).suppress_relay);
    ASSERT(recipients == 0x06u && sends == 2 && !bad_send);
    ASSERT(fire(BC_MSG_TEAM_CHAT, 5, 1, 1).suppress_relay);
    ASSERT(recipients == 0 && sends == 0 && !bad_send);
    teams = 0;
    ASSERT(fire(BC_MSG_TEAM_CHAT, 1, 1, 1).suppress_relay);
    ASSERT(recipients == 0x0Eu && sends == 3 && !bad_send);
}

TEST(config_and_malformed_lengths)
{
    team_enabled = 0;
    limit = 2;
    ASSERT_EQ_INT(obc_module_load(&api, &module), 0);
    wire[7] = 'a';
    wire[8] = 0;
    ASSERT(fire(BC_MSG_CHAT, 1, 2, 2).suppress_relay && sends == 4 && !bad_send);
    ASSERT(fire(BC_MSG_CHAT, 1, 3, 3).suppress_relay && sends == 0);
    ASSERT(fire(BC_MSG_CHAT, 1, 1, 2).suppress_relay && sends == 0);
    ASSERT(fire(BC_MSG_CHAT, 1, 2, 1).suppress_relay && sends == 0);
    ASSERT(fire(BC_MSG_CHAT, 1, -1, 0).suppress_relay && sends == 0);
    ASSERT(fire(BC_MSG_TEAM_CHAT, 1, 1, 1).suppress_relay && sends == 0);
}

TEST(event_control_and_shutdown)
{
    ASSERT_EQ_INT(obc_module_load(&api, &module), 0);
    ASSERT_EQ_INT(obc_event_subscribe("chat", suppress, 255), 0);
    ASSERT_EQ_INT(obc_event_subscribe("team_chat", cancel, 255), 0);
    ASSERT(fire(BC_MSG_CHAT, 1, 1, 1).suppress_relay && sends == 0);
    ASSERT(fire(BC_MSG_TEAM_CHAT, 1, 1, 1).cancelled && sends == 0);
    obc_event_unsubscribe("chat", suppress);
    obc_event_unsubscribe("team_chat", cancel);
    ASSERT(module.shutdown != NULL);
    module.shutdown(&api, &module);
    ASSERT(!fire(BC_MSG_CHAT, 1, 1, 1).suppress_relay && sends == 0);
    ASSERT(!fire(BC_MSG_TEAM_CHAT, 1, 1, 1).suppress_relay && sends == 0);
    ASSERT_EQ_INT(obc_module_load(&api, &module), 0);
}

TEST(partial_load_rolls_back)
{
    char name[32];
    for (int i = 0; i < OBC_EVENT_MAX_EVENTS - 1; i++) {
        snprintf(name, sizeof(name), "occupied_%d", i);
        ASSERT_EQ_INT(obc_event_subscribe(name, suppress, 0), 0);
    }
    ASSERT_EQ_INT(obc_module_load(&api, &module), -1);
    ASSERT(module.shutdown == NULL);
    ASSERT(!fire(BC_MSG_CHAT, 1, 1, 1).suppress_relay && sends == 0);
    obc_event_bus_shutdown();
    obc_event_bus_init();
    ASSERT_EQ_INT(obc_module_load(&api, &module), 0);
}

#define RUN_CHAT_TEST(name) do { \
    obc_event_bus_init(); \
    teams = 1; \
    team_enabled = limit = -1; \
    RUN(name); \
    if (module.shutdown) module.shutdown(&api, &module); \
    obc_event_bus_shutdown(); \
} while (0)

TEST_MAIN_BEGIN()
    RUN_CHAT_TEST(routing_and_default_limit);
    RUN_CHAT_TEST(config_and_malformed_lengths);
    RUN_CHAT_TEST(event_control_and_shutdown);
    RUN_CHAT_TEST(partial_load_rolls_back);
TEST_MAIN_END()
