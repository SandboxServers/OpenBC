#include "openbc/protocol_module.h"

#include "openbc/game_builders.h"
#include "openbc/handshake.h"
#include "openbc/opcodes.h"
#include "test_util.h"

int obc_module_load(const obc_engine_api_t *, obc_module_t *);

TEST(module_abi)
{
    obc_engine_api_t api = { .api_version = OBC_API_VERSION - 1 };
    obc_module_t module = { .name = "protocol" };
    ASSERT(obc_module_load(&api, &module) != 0);
    ASSERT(obc_module_load(NULL, &module) != 0);
    api.api_version = OBC_API_VERSION;
    ASSERT(obc_module_load(&api, NULL) != 0);
    ASSERT_EQ_INT(obc_module_load(&api, &module), 0);
    ASSERT(strcmp(module.name, "protocol") == 0);
    ASSERT(module.user_data == NULL && module.shutdown == NULL);
}

TEST(chat_metadata_and_bounds)
{
    u8 wire[32];
    obc_packet_t pkt;
    for (int team = 0; team < 2; team++) {
        const int len = bc_build_chat(wire, sizeof(wire), 0x12345678, team != 0, "hello");
        ASSERT(len > 0);
        ASSERT(obc_protocol_decode(wire, len, &pkt));
        ASSERT(strcmp(pkt.name, team ? "team_chat" : "chat") == 0);
        ASSERT(pkt.wire == wire);
        ASSERT_EQ_INT(pkt.len, len);
        ASSERT_EQ(pkt.opcode, team ? BC_MSG_TEAM_CHAT : BC_MSG_CHAT);
        ASSERT_EQ(pkt.data.chat.sender_id, 0x12345678);
        ASSERT_EQ_INT(pkt.data.chat.message_len, 5);
        ASSERT(strcmp(pkt.data.chat.message, "hello") == 0);
        ASSERT(!obc_protocol_decode(wire, len - 1, &pkt));
        ASSERT_EQ_INT(pkt.len, len);
    }
}

TEST(new_player_modem_flag)
{
    u8 wire[] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20, 'B' };
    obc_packet_t packet;
    ASSERT(obc_protocol_decode(wire, 2, &packet));
    ASSERT(!packet.data.new_player_in_game.on_modem);
    ASSERT_EQ_INT(0, packet.data.new_player_in_game.extension.len);
    wire[1] = 0x21;
    ASSERT(obc_protocol_decode(wire, 3, &packet));
    ASSERT(packet.data.new_player_in_game.on_modem);
    ASSERT_EQ_INT('B', packet.data.new_player_in_game.extension.bytes[0]);
}

TEST(pulse_and_state)
{
    const u8 pulse[] = { BC_OP_PULSE_FIRE, 43, 0, 0, 0, 2, 0, 127, 0, 2, 71, 0, 0, 0 };
    const u8 update[] = { BC_OP_STATE_UPDATE, 43, 0, 0, 0, 0, 0, 0, 0,
                          BC_DIRTY_ORIENT_FWD, 0, 127, 0 };
    obc_packet_t pkt;
    ASSERT(obc_protocol_decode(pulse, sizeof(pulse), &pkt));
    ASSERT(strcmp(pkt.name, "pulse_fire") == 0);
    ASSERT_EQ_INT(pkt.data.pulse_fire.shooter_id, 43);
    ASSERT(pkt.data.pulse_fire.has_target);
    ASSERT_EQ_INT(pkt.data.pulse_fire.target_id, 71);
    ASSERT(!obc_protocol_decode(pulse, sizeof(pulse) - 1, &pkt));

    ASSERT(obc_protocol_decode(update, sizeof(update), &pkt));
    ASSERT(strcmp(pkt.name, "state_update") == 0);
    ASSERT_EQ_INT(pkt.data.state_update.object_id, 43);
    ASSERT(pkt.data.state_update.fwd_y == 1.0f);
    ASSERT(!obc_protocol_decode(update, sizeof(update) - 1, &pkt));
}

TEST(object_and_python)
{
    const u8 create[] = { BC_OP_OBJ_CREATE, 2, 9, 0x80, 0, 0, 17, 0, 0, 0 };
    const u8 exploding[25] = {
        BC_OP_PYTHON_EVENT, 0x29, 0x81, 0, 0, 0x4E, 0, 0, 0,
        11, 0, 0, 0, 12, 0, 0, 0, 13, 0, 0, 0
    };
    const u8 variant[17] = { BC_OP_PYTHON_EVENT2, 1, 1, 0, 0 };
    obc_packet_t pkt;
    ASSERT(obc_protocol_decode(create, sizeof(create), &pkt));
    ASSERT(strcmp(pkt.name, "obj_create") == 0);
    ASSERT(!pkt.data.obj_create.has_ship);
    ASSERT_EQ(pkt.data.obj_create.class_id, 0x8009);
    ASSERT_EQ_INT(pkt.data.obj_create.object_id, 17);
    ASSERT(pkt.data.obj_create.object.bytes == create + 2);
    ASSERT(!obc_protocol_decode(create, sizeof(create) - 1, &pkt));

    ASSERT(obc_protocol_decode(exploding, sizeof(exploding), &pkt));
    ASSERT(strcmp(pkt.name, "python_event") == 0);
    ASSERT(pkt.data.python_event.has_exploding);
    ASSERT_EQ_INT(pkt.data.python_event.exploding.dest_object_id, 12);
    ASSERT_EQ_INT(pkt.data.python_event.exploding.killer_id, 13);
    ASSERT(!obc_protocol_decode(exploding, sizeof(exploding) - 1, &pkt));
    ASSERT(obc_protocol_decode(variant, sizeof(variant), &pkt));
    ASSERT(strcmp(pkt.name, "python_event") == 0);
    ASSERT(!pkt.data.python_event.has_exploding);
}

TEST(score_and_round)
{
    u8 wire[64];
    const bc_score_entry_t extra[] = { { .player_id = 7, .score = -8 } };
    obc_packet_t pkt;
    int len = bc_build_score_change(wire, sizeof(wire), 4, 5, -6, 2, 3, extra, 1);
    ASSERT(len > 0);
    ASSERT(obc_protocol_decode(wire, len, &pkt));
    ASSERT(strcmp(pkt.name, "score_change") == 0);
    ASSERT_EQ_INT(pkt.data.score_change.killer_score, -6);
    ASSERT_EQ_INT(pkt.data.score_change.victim_id, 2);
    ASSERT_EQ_INT(pkt.data.score_change.update_count, 1);
    ASSERT_EQ_INT(pkt.data.score_change.updates.len, 8);
    ASSERT(pkt.data.score_change.updates.bytes == wire + 22);
    ASSERT(!obc_protocol_decode(wire, len - 1, &pkt));

    len = bc_build_score_change(wire, sizeof(wire), 0, 0, 0, 2, 3, NULL, 0);
    ASSERT_EQ_INT(len, 14);
    ASSERT(obc_protocol_decode(wire, len, &pkt));
    ASSERT_EQ_INT(pkt.data.score_change.victim_deaths, 3);
    ASSERT_EQ_INT(pkt.data.score_change.updates.len, 0);

    len = bc_build_end_game(wire, sizeof(wire), 3);
    ASSERT_EQ_INT(len, 5);
    ASSERT(obc_protocol_decode(wire, len, &pkt));
    ASSERT(strcmp(pkt.name, "end_game") == 0);
    ASSERT_EQ_INT(pkt.data.end_game, 3);

    len = bc_build_restart_game(wire, sizeof(wire));
    ASSERT_EQ_INT(len, 1);
    ASSERT(obc_protocol_decode(wire, len, &pkt));
    ASSERT(strcmp(pkt.name, "restart_game") == 0);
}

TEST(counted_fields)
{
    u8 wire[64];
    obc_packet_t pkt;
    int len = bc_settings_build(wire, sizeof(wire), 1.0f, true, false, 2, "Map", "Name");
    ASSERT(len > 0);
    ASSERT(obc_protocol_decode(wire, len, &pkt));
    ASSERT(strcmp(pkt.name, "settings") == 0);
    ASSERT(!obc_protocol_decode(wire, len - 1, &pkt));

    len = bc_build_enter_set(wire, sizeof(wire), 17, "Set");
    ASSERT(len > 0);
    ASSERT(obc_protocol_decode(wire, len, &pkt));
    ASSERT_EQ_INT(pkt.data.enter_set.object_id, 17);
    ASSERT_EQ_INT(pkt.data.enter_set.set_name.len, 3);
    ASSERT(memcmp(pkt.data.enter_set.set_name.bytes, "Set", 3) == 0);
    wire[len - 1] = 1;
    ASSERT(!obc_protocol_decode(wire, len, &pkt));

    const u8 anim[68] = { BC_OP_DELETE_PLAYER_ANIM, 64 };
    ASSERT(!obc_protocol_decode(anim, sizeof(anim), &pkt));
}

TEST(unsupported_and_invalid_input)
{
    const u8 unsupported[] = { 0x04, BC_OP_CHECKSUM_RESP, BC_OP_FILE_TRANSFER_ACK,
                               BC_MAX_MESSAGE_TYPES, 0x2E, 0x34, 0xFF };
    obc_packet_t pkt = { .len = 123 };
    for (size_t i = 0; i < sizeof(unsupported); i++)
        ASSERT(!obc_protocol_decode(unsupported + i, 1, &pkt));
    ASSERT(!obc_protocol_decode(NULL, 1, &pkt));
    ASSERT(!obc_protocol_decode(unsupported, 0, &pkt));
    ASSERT(!obc_protocol_decode(unsupported, -1, &pkt));
    ASSERT(!obc_protocol_decode(unsupported, 1, NULL));
    ASSERT_EQ_INT(pkt.len, 123);
}

TEST_MAIN_BEGIN()
    RUN(module_abi);
    RUN(chat_metadata_and_bounds);
    RUN(new_player_modem_flag);
    RUN(pulse_and_state);
    RUN(object_and_python);
    RUN(score_and_round);
    RUN(counted_fields);
    RUN(unsupported_and_invalid_input);
TEST_MAIN_END()
