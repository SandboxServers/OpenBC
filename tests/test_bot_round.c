/* What a bot does when a round ends: nothing with a ship, until the restart.
 *
 * The bot's own message handling and tick, compiled in, with no host behind the
 * socket. */

#include "test_util.h"

#define main openbc_bot_main
#include "../src/bot/main.c"
#undef main

#include "openbc/opcodes.h"

/* Messages waiting to be delivered and bytes waiting to be sent. */
static int queued(const bot_t *b)
{
    int n = b->net.out_len;
    for (int i = 0; i < BOT_MAX_PENDING; i++) n += b->net.pending[i].used ? 1 : 0;
    return n;
}

/* There is no host to acknowledge: taken as delivered, or the bot gives up. */
static void delivered(bot_t *b)
{
    memset(b->net.pending, 0, sizeof(b->net.pending));
}

static void hear_opcode(bot_t *b, u8 opcode)
{
    u8 msg[8] = { opcode };
    on_message(b, msg, opcode == BC_MSG_END_GAME ? 5 : 1);
}

TEST(a_bot_has_no_ship_from_the_end_of_a_round_to_the_restart)
{
    static bot_t b;
    bc_addr_t host;
    u32 now;

    ASSERT(bc_net_init());
    ASSERT(bc_registry_load_dir(&g_reg, g_data));
    ASSERT(bot_resolve("127.0.0.1:9", &host));
    memset(&b, 0, sizeof(b));
    snprintf(b.net.name, sizeof(b.net.name), "Roundbot");
    ASSERT(bot_client_open(&b.net, &host));
    b.net.on_message = on_message;
    b.net.ctx = &b;
    b.net.state = BOT_IN_GAME;
    b.shown_state = BOT_IN_GAME;
    b.net.slot = 1;
    b.net.wire_slot = 2;
    b.net.system_index = 1;
    now = bc_ms_now();

    b.spawn_due = true;
    b.spawn_at_ms = now;
    bot_tick(&b, now, 0.01f);
    ASSERT_EQ_INT(1, b.spawns);
    ASSERT(b.flying);
    delivered(&b);

    b.died_trace = 42;          /* a loss heard of, and not yet told */
    b.died_conn = 7;
    hear_opcode(&b, BC_MSG_END_GAME);
    ASSERT(b.died_trace == 0 && b.died_conn == 0);
    ASSERT(!b.flying);
    ASSERT(own_ship(&b) == NULL);

    int before = queued(&b);
    u16 game = b.net.game_counter, low = b.net.low_counter;
    for (int i = 1; i <= 50; i++) bot_tick(&b, now + (u32)i * 200u, 0.2f);
    ASSERT_EQ_INT(1, b.spawns);
    ASSERT_EQ_INT((int)game, (int)b.net.game_counter);
    ASSERT_EQ_INT((int)low, (int)b.net.low_counter);
    ASSERT(queued(&b) <= before);

    /* Due to come back when the end arrives, or told to meanwhile: it waits. */
    b.spawn_due = true;
    b.spawn_at_ms = now;
    bot_tick(&b, now + 11000u, 0.01f);
    ASSERT_EQ_INT(1, b.spawns);

    hear_opcode(&b, BC_MSG_RESTART);
    bot_tick(&b, bc_ms_now() + RESTART_SPAWN_MS + 100u, 0.01f);
    ASSERT_EQ_INT(2, b.spawns);
    ASSERT(b.flying);
}

TEST_MAIN_BEGIN()
    RUN(a_bot_has_no_ship_from_the_end_of_a_round_to_the_restart);
TEST_MAIN_END()
