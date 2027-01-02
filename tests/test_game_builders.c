#include "test_util.h"
#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/buffer.h"
#include "openbc/movement.h"
#include "openbc/opcodes.h"
#include <string.h>
#include <math.h>

static i32 read_i32_le(const u8 *p)
{
    return (i32)((u32)p[0] |
                 ((u32)p[1] << 8) |
                 ((u32)p[2] << 16) |
                 ((u32)p[3] << 24));
}

static f32 read_f32_le(const u8 *p)
{
    f32 v = 0.0f;
    memcpy(&v, p, sizeof(v));
    return v;
}

/* === Object ID arithmetic === */

TEST(object_id_slot0)
{
    i32 id = bc_make_object_id(0, 0);
    ASSERT_EQ((u32)id, 0x3FFFFFFF);
    ASSERT_EQ_INT(bc_object_id_to_slot(id), 0);
}

TEST(object_id_slot2)
{
    i32 id = bc_make_object_id(2, 0);
    ASSERT_EQ((u32)id, 0x4007FFFF);
    ASSERT_EQ_INT(bc_object_id_to_slot(id), 2);
}

TEST(ship_id_slot1)
{
    i32 id = bc_make_ship_id(1);
    ASSERT_EQ((u32)id, 0x4003FFFF);
    ASSERT_EQ_INT(bc_object_id_to_slot(id), 1);
}

/* === ObjectCreateTeam === */

TEST(object_create_team_header)
{
    u8 ship_data[] = { 0xAA, 0xBB, 0xCC, 0xDD };
    u8 buf[32];
    int len = bc_build_object_create_team(buf, sizeof(buf), 2, 4,
                                           ship_data, sizeof(ship_data));

    ASSERT_EQ_INT(len, 7); /* 3 header + 4 data */
    ASSERT_EQ(buf[0], BC_OP_OBJ_CREATE_TEAM); /* 0x03 */
    ASSERT_EQ(buf[1], 2);  /* owner */
    ASSERT_EQ(buf[2], 4);  /* team */
    ASSERT_EQ(buf[3], 0xAA);
    ASSERT_EQ(buf[6], 0xDD);

    /* Verify header parses correctly */
    bc_object_create_header_t hdr;
    ASSERT(bc_parse_object_create_header(buf, len, &hdr));
    ASSERT_EQ(hdr.type_tag, 3);
    ASSERT_EQ(hdr.owner_slot, 2);
    ASSERT_EQ(hdr.team_id, 4);
    ASSERT(hdr.has_team);
}

/* === TorpedoFire === */

TEST(torpedo_fire_no_target)
{
    u8 buf[64];
    int len = bc_build_torpedo_fire(buf, sizeof(buf),
                                     bc_make_ship_id(0), 6,
                                     1.0f, 0.0f, 0.0f,
                                     false, 0, (bc_hull_point_t){ 0, 0, 0, 0 });

    ASSERT(len == 10); /* 1+4+1+1+3 */
    ASSERT_EQ(buf[0], BC_OP_TORPEDO_FIRE);
    ASSERT((buf[6] & 0x04) != 0);
}

TEST(torpedo_fire_with_target)
{
    u8 buf[64];
    int len = bc_build_torpedo_fire(buf, sizeof(buf),
                                     bc_make_ship_id(0), 6,
                                     0.0f, 0.0f, 1.0f,
                                     true, bc_make_ship_id(1),
                                     (bc_hull_point_t){ 0, -120, -40, 92 });

    ASSERT(len == 18); /* 10 + 4 + 4 */
    ASSERT_EQ(buf[0], BC_OP_TORPEDO_FIRE);
    ASSERT((buf[6] & 0x04) == 0); /* the bit that says "no target" */
}

TEST(torpedo_roundtrip)
{
    u8 buf[64];
    int len = bc_build_torpedo_fire(buf, sizeof(buf),
                                     bc_make_ship_id(0), 6,
                                     0.0f, 0.0f, 1.0f,
                                     true, bc_make_ship_id(2),
                                     (bc_hull_point_t){ 0, -120, -40, 92 });
    ASSERT(len > 0);

    bc_torpedo_event_t ev;
    ASSERT(bc_parse_torpedo_fire(buf, len, &ev));
    ASSERT_EQ_INT(bc_object_id_to_slot(ev.shooter_id), 0);
    ASSERT_EQ(ev.player_id, 6);
    ASSERT(ev.has_target);
    ASSERT_EQ_INT(bc_object_id_to_slot(ev.target_id), 2);
    ASSERT(fabsf(ev.vel_z - 1.0f) < 0.02f);
    ASSERT_EQ_INT(ev.aim.dir_y, -120);
    ASSERT_EQ(ev.aim.distance, 92);
}

/* === PulseFire === */

TEST(pulse_fire_no_target)
{
    u8 buf[64];
    int len = bc_build_pulse_fire(buf, sizeof(buf),
                                  bc_make_ship_id(0), 0x01,
                                  0.0f, 1.0f, 0.0f,
                                  false, 0);

    ASSERT(len == 10); /* 1+4+1+3+1 */
    ASSERT_EQ(buf[0], BC_OP_PULSE_FIRE);
}

TEST(pulse_fire_with_target)
{
    u8 buf[64];
    int len = bc_build_pulse_fire(buf, sizeof(buf),
                                  bc_make_ship_id(0), 0x01,
                                  1.0f, 0.0f, 0.0f,
                                  true, bc_make_ship_id(1));

    ASSERT(len == 14); /* 10 + 4 */
    ASSERT_EQ(buf[0], BC_OP_PULSE_FIRE);
}

TEST(beam_roundtrip)
{
    u8 buf[64];
    int len = bc_build_pulse_fire(buf, sizeof(buf),
                                  bc_make_ship_id(1), 0x03,
                                  0.0f, 0.0f, 1.0f,
                                  true, bc_make_ship_id(0));
    ASSERT(len > 0);

    bc_pulse_event_t ev;
    ASSERT(bc_parse_pulse_fire(buf, len, &ev));
    ASSERT_EQ_INT(bc_object_id_to_slot(ev.shooter_id), 1);
    ASSERT_EQ(ev.flags, 0x03);
    ASSERT(ev.has_target);
    ASSERT_EQ_INT(bc_object_id_to_slot(ev.target_id), 0);
}

/* === Explosion === */

TEST(explosion_14_bytes)
{
    u8 buf[64];
    int len = bc_build_explosion(buf, sizeof(buf),
                                  bc_make_ship_id(1),
                                  10.0f, 20.0f, 30.0f,
                                  150.0f, 45.0f);

    ASSERT(len == 14); /* 1+4+5+2+2 */
    ASSERT_EQ(buf[0], BC_OP_HULL_HOLE);
}

TEST(explosion_roundtrip)
{
    u8 buf[64];
    int len = bc_build_explosion(buf, sizeof(buf),
                                  bc_make_ship_id(2),
                                  50.0f, 30.0f, 10.0f,
                                  200.0f, 100.0f);
    ASSERT(len > 0);

    bc_explosion_event_t ev;
    ASSERT(bc_parse_explosion(buf, len, &ev));
    ASSERT_EQ_INT(bc_object_id_to_slot(ev.object_id), 2);
    ASSERT(fabsf(ev.damage - 200.0f) < 3.0f);
    ASSERT(fabsf(ev.radius - 100.0f) < 2.0f);
}

TEST(object_exploding_event_layout)
{
    u8 buf[32];
    i32 source_obj = bc_make_ship_id(1);
    i32 dest_obj = bc_make_ship_id(0);
    i32 killer_id = bc_make_ship_id(1);
    int len = bc_build_python_exploding_event(buf, sizeof(buf),
                                               source_obj, dest_obj,
                                               killer_id, 9.5f);

    ASSERT_EQ_INT(len, 25);
    ASSERT_EQ(buf[0], BC_OP_PYTHON_EVENT);
    ASSERT_EQ_INT(read_i32_le(buf + 1), BC_FACTORY_OBJECT_EXPLODING);
    ASSERT_EQ_INT(read_i32_le(buf + 5), BC_EVENT_OBJECT_EXPLODING);
    ASSERT_EQ_INT(read_i32_le(buf + 9), source_obj);
    ASSERT_EQ_INT(read_i32_le(buf + 13), dest_obj);
    ASSERT_EQ_INT(read_i32_le(buf + 17), killer_id);
    ASSERT(fabsf(read_f32_le(buf + 21) - 9.5f) < 0.001f);
}

TEST(object_exploding_event_too_small)
{
    u8 buf[24];
    int len = bc_build_python_exploding_event(buf, sizeof(buf),
                                               0, bc_make_ship_id(0),
                                               0, 9.5f);
    ASSERT_EQ_INT(len, -1);
}

/* === DestroyObject === */

TEST(destroy_obj_5_bytes)
{
    u8 buf[16];
    int len = bc_build_destroy_obj(buf, sizeof(buf), bc_make_ship_id(1));

    ASSERT(len == 5);
    ASSERT_EQ(buf[0], BC_OP_DESTROY_OBJ);

    bc_destroy_event_t ev;
    ASSERT(bc_parse_destroy_obj(buf, len, &ev));
    ASSERT_EQ_INT(bc_object_id_to_slot(ev.object_id), 1);
}

/* === ObjNotFound === */

TEST(verify_object_5_bytes)
{
    u8 buf[16];
    int len = bc_build_verify_object(buf, sizeof(buf), bc_make_ship_id(2));

    ASSERT(len == 5);
    ASSERT_EQ(buf[0], BC_OP_VERIFY_OBJECT);
    ASSERT_EQ_INT(read_i32_le(buf + 1), bc_make_ship_id(2));
}

TEST(verify_object_buffer_too_small)
{
    u8 buf[4];
    int len = bc_build_verify_object(buf, sizeof(buf), bc_make_ship_id(0));
    ASSERT_EQ_INT(len, -1);
}

/* === Chat === */

TEST(chat_all)
{
    u8 buf[128];
    int len = bc_build_chat(buf, sizeof(buf), 0, false, "gg");

    ASSERT(len == 9); /* 1+1+3+2+2 */
    ASSERT_EQ(buf[0], BC_MSG_CHAT);

    bc_chat_event_t ev;
    ASSERT(bc_parse_chat_message(buf, len, &ev));
    ASSERT_EQ(ev.sender_id, 0);
    ASSERT(strcmp(ev.message, "gg") == 0);
}

TEST(chat_team)
{
    u8 buf[128];
    int len = bc_build_chat(buf, sizeof(buf), 3, true, "help me");

    ASSERT(len > 0);
    ASSERT_EQ(buf[0], BC_MSG_TEAM_CHAT);

    bc_chat_event_t ev;
    ASSERT(bc_parse_chat_message(buf, len, &ev));
    ASSERT_EQ(ev.sender_id, 3);
    ASSERT(strcmp(ev.message, "help me") == 0);
}

/* === Score messages === */

TEST(score_message_single_player)
{
    u8 buf[32];
    int len = bc_build_score(buf, sizeof(buf), 2, 3, 1, 7);

    ASSERT_EQ_INT(len, 17);
    ASSERT_EQ(buf[0], BC_MSG_SCORE);
    ASSERT_EQ_INT(read_i32_le(buf + 1), 2);
    ASSERT_EQ_INT(read_i32_le(buf + 5), 3);
    ASSERT_EQ_INT(read_i32_le(buf + 9), 1);
    ASSERT_EQ_INT(read_i32_le(buf + 13), 7);
}

TEST(score_change_with_killer)
{
    u8 buf[64];
    int len = bc_build_score_change(buf, sizeof(buf),
                                     3, 4, 11,
                                     2, 5,
                                     NULL, 0);

    ASSERT_EQ_INT(len, 22);
    ASSERT_EQ(buf[0], BC_MSG_SCORE_CHANGE);
    ASSERT_EQ_INT(read_i32_le(buf + 1), 3);   /* killer_id */
    ASSERT_EQ_INT(read_i32_le(buf + 5), 4);   /* killer_kills */
    ASSERT_EQ_INT(read_i32_le(buf + 9), 11);  /* killer_score */
    ASSERT_EQ_INT(read_i32_le(buf + 13), 2);  /* victim_id */
    ASSERT_EQ_INT(read_i32_le(buf + 17), 5);  /* victim_deaths */
    ASSERT_EQ(buf[21], 0);                    /* update_count */
}

TEST(score_change_environmental_kill)
{
    u8 buf[64];
    int len = bc_build_score_change(buf, sizeof(buf),
                                     0, 0, 0,
                                     2, 6,
                                     NULL, 0);

    ASSERT_EQ_INT(len, 14);
    ASSERT_EQ(buf[0], BC_MSG_SCORE_CHANGE);
    ASSERT_EQ_INT(read_i32_le(buf + 1), 0);   /* killer_id=0 omits killer stats */
    ASSERT_EQ_INT(read_i32_le(buf + 5), 2);   /* victim_id */
    ASSERT_EQ_INT(read_i32_le(buf + 9), 6);   /* victim_deaths */
    ASSERT_EQ(buf[13], 0);                    /* update_count */
}

TEST(score_change_extra_entries)
{
    bc_score_entry_t extra[2];
    extra[0].player_id = 2;
    extra[0].score = 12;
    extra[1].player_id = 4;
    extra[1].score = 9;

    u8 buf[96];
    int len = bc_build_score_change(buf, sizeof(buf),
                                     3, 8, 20,
                                     2, 7,
                                     extra, 2);

    ASSERT_EQ_INT(len, 38);
    ASSERT_EQ(buf[0], BC_MSG_SCORE_CHANGE);
    ASSERT_EQ(buf[21], 2);                    /* update_count */
    ASSERT_EQ_INT(read_i32_le(buf + 22), 2);  /* extra[0].player_id */
    ASSERT_EQ_INT(read_i32_le(buf + 26), 12); /* extra[0].score */
    ASSERT_EQ_INT(read_i32_le(buf + 30), 4);  /* extra[1].player_id */
    ASSERT_EQ_INT(read_i32_le(buf + 34), 9);  /* extra[1].score */
}

TEST(score_init_team_sync)
{
    u8 buf[32];
    int len = bc_build_score_init(buf, sizeof(buf), 5, 2, 1, 17, 1);

    ASSERT_EQ_INT(len, 18);
    ASSERT_EQ(buf[0], BC_MSG_SCORE_INIT);
    ASSERT_EQ_INT(read_i32_le(buf + 1), 5);    /* player_id */
    ASSERT_EQ_INT(read_i32_le(buf + 5), 2);    /* kills */
    ASSERT_EQ_INT(read_i32_le(buf + 9), 1);    /* deaths */
    ASSERT_EQ_INT(read_i32_le(buf + 13), 17);  /* score */
    ASSERT_EQ(buf[17], 1);                     /* team */
}

TEST(team_score_update)
{
    u8 buf[32];
    int len = bc_build_team_score(buf, sizeof(buf), 0, 12, 4200);

    ASSERT_EQ_INT(len, 10);
    ASSERT_EQ(buf[0], BC_MSG_TEAM_SCORE);
    ASSERT_EQ(buf[1], 0);
    ASSERT_EQ_INT(read_i32_le(buf + 2), 12);   /* team kills */
    ASSERT_EQ_INT(read_i32_le(buf + 6), 4200); /* team score */
}

TEST(restart_game_message)
{
    u8 buf[8];
    int len = bc_build_restart_game(buf, sizeof(buf));
    ASSERT_EQ_INT(len, 1);
    ASSERT_EQ(buf[0], BC_MSG_RESTART);
}

/* A torpedo in flight, as an original server told a player who joined meanwhile. */
TEST(torpedo_object_as_the_original)
{
    static const u8 seen[68] = {
        0x02,0x00,0x09,0x80,0x00,0x00,0x3d,0x00,0x00,0x40,0x06,0x10,
        0xea,0x8d,0x40,0xf5,0xfa,0xa4,0xc1,0xdf,0x03,0xdf,0xbc,0x00,
        0x00,0x80,0x3f,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0xfb,0x82,0x00,0x07,0x16,0x20,0x41,0x00,0x06,
        0x4d,0x75,0x6c,0x74,0x69,0x33,0xff,0xff,0xff,0x3f,0xff,0xff,
        0x03,0x40,0x02,0x00,0x00,0x00,0x00,0x00 };
    /* The original's direction bytes, with what truncating takes from them. */
    const f32 x = -5.5f, y = -126.5f, speed = 10.005378f;
    const f32 k = speed / sqrtf(x * x + y * y);
    bc_torpedo_object_t t = {
        .id = 0x4000003d, .kind = 6, .velocity = { x * k, y * k, 0.0f },
        .system = (const u8 *)"Multi3", .system_len = 6,
        .shooter_ship = 0x3fffffff, .target = 0x4003ffff,
        .shooter_number = 2, .aim_bound = 4.0f };
    memcpy(&t.pos.x, seen + 11, 4);
    memcpy(&t.pos.y, seen + 15, 4);
    memcpy(&t.pos.z, seen + 19, 4);

    u8 buf[128];
    ASSERT_EQ_INT(bc_build_torpedo_object(buf, sizeof(buf), &t), (int)sizeof(seen));
    ASSERT(memcmp(buf, seen, 42) == 0);
    ASSERT(memcmp(buf + 46, seen + 46, sizeof(seen) - 46) == 0);
    f32 got;
    memcpy(&got, buf + 42, 4);
    ASSERT(fabsf(got - speed) < 0.001f);
}

TEST(a_pulse_bolt_object_is_turned_along_its_flight_and_a_torpedo_is_not)
{
    /* Two bolts the original's host sent a joiner: fired to the right, and back, left
     * and up. Its rotation, and the flight direction that goes with it. */
    static const f32 seen[2][4] = { { 0.6940f, 0.0043f, 0.0f, -0.7199f },
                                    { 0.4109f, 0.6983f, 0.0f, 0.5861f } };
    static const bc_vec3_t flight[2] = { { 0.9992f, -0.0367f, 0.0060f },
                                         { -0.4817f, -0.6630f, 0.5738f } };
    u8 buf[128];
    for (int i = 0; i < 3; i++) {
        bc_torpedo_object_t t = { .id = 0x4000003d, .kind = 1,
                                  .system = (const u8 *)"Multi3", .system_len = 6,
                                  .velocity = bc_vec3_scale(flight[i % 2], 43.0f),
                                  .pulse = i < 2 };
        ASSERT(bc_build_torpedo_object(buf, sizeof(buf), &t) > 0);
        f32 q[4];
        memcpy(q, buf + 23, sizeof(q));     /* after the position */
        for (int k = 0; k < 4; k++)
            ASSERT(fabsf(q[k] - (i < 2 ? seen[i][k] : k ? 0.0f : 1.0f)) < 0.002f);
    }
    bc_torpedo_object_t astern = { .id = 0x4000003d, .kind = 1, .velocity = { 0, -43, 0 },
                                   .system = (const u8 *)"Multi3", .system_len = 6,
                                   .pulse = true };
    ASSERT(bc_build_torpedo_object(buf, sizeof(buf), &astern) > 0);
    f32 q[4];
    memcpy(q, buf + 23, sizeof(q));
    ASSERT(q[0] == 0.0f && q[3] == 1.0f);
}

TEST(a_torpedo_object_carries_its_name_and_no_longer_one_than_fits)
{
    char name[257];
    memset(name, 'n', sizeof(name));
    bc_torpedo_object_t t = { .id = 0x4000003d, .kind = 6,
                              .system = (const u8 *)"Multi3", .system_len = 6 };
    u8 plain[512], named[512];
    const int without = bc_build_torpedo_object(plain, sizeof(plain), &t);

    t.name = "~1f";
    ASSERT_EQ_INT(bc_build_torpedo_object(named, sizeof(named), &t), without + 3);
    ASSERT_EQ_INT(named[46], 3);
    ASSERT(memcmp(named + 47, "~1f", 3) == 0);
    ASSERT(memcmp(named + 50, plain + 47, (size_t)(without - 47)) == 0);

    name[255] = '\0';
    t.name = name;
    ASSERT_EQ_INT(bc_build_torpedo_object(named, sizeof(named), &t), without + 255);
    name[255] = 'n';
    name[256] = '\0';
    ASSERT_EQ_INT(bc_build_torpedo_object(named, sizeof(named), &t), -1);
}

/* === StateUpdate === */

TEST(state_update_with_fields)
{
    u8 field_data[] = { 0x11, 0x22, 0x33, 0x44, 0x55 };
    u8 buf[64];
    int len = bc_build_state_update(buf, sizeof(buf),
                                     bc_make_ship_id(0), 10.5f, 0x1E,
                                     field_data, sizeof(field_data));

    ASSERT(len == 15); /* 1+4+4+1+5 */
    ASSERT_EQ(buf[0], BC_OP_STATE_UPDATE);
    ASSERT_EQ(buf[9], 0x1E); /* dirty flags */
    ASSERT_EQ(buf[10], 0x11); /* first field byte */
}

/* === EnterSet === */

TEST(enter_set_basic)
{
    u8 buf[32];
    int len = bc_build_enter_set(buf, sizeof(buf),
                                  bc_make_ship_id(1), "Multi1");

    ASSERT_EQ_INT(len, 16); /* 1+4+4+6+1 */
    ASSERT_EQ(buf[0], BC_OP_ENTER_SET);
    ASSERT_EQ_INT(read_i32_le(buf + 1), bc_make_ship_id(1));
    ASSERT_EQ_INT(read_i32_le(buf + 5), 7);  /* nameLength, the null counted */
    ASSERT(memcmp(buf + 9, "Multi1", 6) == 0);
    ASSERT_EQ(buf[15], 0x00); /* null terminator */
}

TEST(enter_set_empty_name)
{
    u8 buf[32];
    int len = bc_build_enter_set(buf, sizeof(buf),
                                  bc_make_ship_id(0), "");

    ASSERT_EQ_INT(len, 10); /* 1+4+4+0+1 */
    ASSERT_EQ(buf[0], BC_OP_ENTER_SET);
    ASSERT_EQ_INT(read_i32_le(buf + 5), 1);  /* nameLength: the null alone */
    ASSERT_EQ(buf[9], 0x00); /* null terminator */
}

TEST(enter_set_buffer_too_small)
{
    u8 buf[8]; /* too small for even the shortest EnterSet (10 bytes) */
    int len = bc_build_enter_set(buf, sizeof(buf),
                                  bc_make_ship_id(0), "");
    ASSERT_EQ_INT(len, -1);
}

/* === Event forward === */

TEST(event_forward_generic)
{
    u8 data[] = { 0xAA, 0xBB, 0xCC };
    u8 buf[32];
    int len = bc_build_event_forward(buf, sizeof(buf), BC_OP_START_FIRING, data, 3);

    ASSERT(len == 4);
    ASSERT_EQ(buf[0], BC_OP_START_FIRING);
    ASSERT_EQ(buf[1], 0xAA);
    ASSERT_EQ(buf[3], 0xCC);
}

TEST(event_forward_add_repair_list)
{
    u8 data[] = { 0xFF, 0xFF, 0xFF, 0x3F, 0x05, 0x00 };
    u8 buf[32];
    int len = bc_build_event_forward(buf, sizeof(buf),
                                      BC_OP_ADD_REPAIR_LIST, data, 6);

    ASSERT(len == 7);
    ASSERT_EQ(buf[0], BC_OP_ADD_REPAIR_LIST);
    ASSERT(memcmp(buf + 1, data, 6) == 0);
}

TEST(event_forward_repair_priority)
{
    u8 data[] = { 0xFF, 0xFF, 0xFF, 0x3F, 0x05, 0x01 };
    u8 buf[32];
    int len = bc_build_event_forward(buf, sizeof(buf),
                                      BC_OP_REPAIR_PRIORITY, data, 6);

    ASSERT(len == 7);
    ASSERT_EQ(buf[0], BC_OP_REPAIR_PRIORITY);
    ASSERT(memcmp(buf + 1, data, 6) == 0);
}

TEST(event_forward_buffer_overflow)
{
    u8 data[] = { 0xAA, 0xBB, 0xCC };
    u8 buf[3]; /* too small for opcode + 3 bytes */
    int len = bc_build_event_forward(buf, sizeof(buf),
                                      BC_OP_ADD_REPAIR_LIST, data, 3);
    ASSERT(len == -1);
}

/* === Run all tests === */

TEST_MAIN_BEGIN()
    /* Object ID */
    RUN(object_id_slot0);
    RUN(object_id_slot2);
    RUN(ship_id_slot1);

    /* ObjectCreateTeam */
    RUN(object_create_team_header);

    /* TorpedoFire */
    RUN(torpedo_fire_no_target);
    RUN(torpedo_fire_with_target);
    RUN(torpedo_roundtrip);

    /* PulseFire */
    RUN(pulse_fire_no_target);
    RUN(pulse_fire_with_target);
    RUN(beam_roundtrip);

    /* Explosion */
    RUN(explosion_14_bytes);
    RUN(explosion_roundtrip);
    RUN(object_exploding_event_layout);
    RUN(object_exploding_event_too_small);

    /* DestroyObject */
    RUN(destroy_obj_5_bytes);

    /* ObjNotFound */
    RUN(verify_object_5_bytes);
    RUN(verify_object_buffer_too_small);

    /* Chat */
    RUN(chat_all);
    RUN(chat_team);

    /* Score */
    RUN(score_message_single_player);
    RUN(score_change_with_killer);
    RUN(score_change_environmental_kill);
    RUN(score_change_extra_entries);
    RUN(score_init_team_sync);
    RUN(team_score_update);
    RUN(restart_game_message);
    RUN(torpedo_object_as_the_original);
    RUN(a_pulse_bolt_object_is_turned_along_its_flight_and_a_torpedo_is_not);
    RUN(a_torpedo_object_carries_its_name_and_no_longer_one_than_fits);

    /* StateUpdate */
    RUN(state_update_with_fields);

    /* EnterSet */
    RUN(enter_set_basic);
    RUN(enter_set_empty_name);
    RUN(enter_set_buffer_too_small);

    /* Event forward */
    RUN(event_forward_generic);
    RUN(event_forward_add_repair_list);
    RUN(event_forward_repair_priority);
    RUN(event_forward_buffer_overflow);

    /* Connect-event broadcast (#202) */
TEST_MAIN_END()
