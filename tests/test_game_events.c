#include "test_util.h"
#include "openbc/game_events.h"
#include "openbc/game_builders.h"
#include "openbc/handshake.h"
#include "openbc/buffer.h"
#include "openbc/opcodes.h"
#include <string.h>
#include <math.h>

/* === Object ID to slot mapping === */

TEST(object_id_slot0)
{
    /* Slot 0: base ID = 0x3FFFFFFF */
    ASSERT_EQ_INT(bc_object_id_to_slot(0x3FFFFFFF), 0);
    /* Slot 0 + offset within range */
    ASSERT_EQ_INT(bc_object_id_to_slot(0x3FFFFFFF + 100), 0);
}

TEST(object_id_slot1)
{
    /* Slot 1: base + (1 << 18) = 0x3FFFFFFF + 0x40000 */
    ASSERT_EQ_INT(bc_object_id_to_slot(0x3FFFFFFF + 0x40000), 1);
}

TEST(object_id_out_of_range)
{
    /* Below base */
    ASSERT_EQ_INT(bc_object_id_to_slot(0), -1);
    ASSERT_EQ_INT(bc_object_id_to_slot(0x3FFFFFFE), -1);
    ASSERT_EQ_INT(bc_object_id_to_slot(-1), -1);
    ASSERT_EQ_INT(bc_object_id_to_slot(INT32_MIN), -1);

    /* Beyond last valid slot (BC_MAX_PLAYERS - 1) */
    ASSERT_EQ_INT(bc_object_id_to_slot(0x3FFFFFFF + BC_MAX_PLAYERS * 0x40000), -1);
}

TEST(object_id_extremes_are_well_defined)
{
    /* The mapping is defined for every i32, with no overflow in the arithmetic. */
    ASSERT_EQ_INT(bc_object_id_to_slot(INT32_MIN), -1);
    ASSERT_EQ_INT(bc_object_id_to_slot(INT32_MAX), -1);
    ASSERT_EQ_INT(bc_object_id_to_slot(-1), -1);
    ASSERT_EQ_INT(bc_object_id_to_slot(0x3FFFFFFF), 0);    /* the base id is slot 0 */
    ASSERT_EQ_INT(bc_object_id_to_slot(0x40000000), 0);    /* base + 1 is still slot 0 */
    /* The last seat the server hands out and the one past it. */
    ASSERT_EQ_INT(bc_object_id_to_slot(0x3FFFFFFF + (BC_MAX_PLAYERS - 2) * 0x40000), BC_MAX_PLAYERS - 2);
    ASSERT_EQ_INT(bc_object_id_to_slot(0x3FFFFFFF + (BC_MAX_PLAYERS - 1) * 0x40000), -1);
}

/* === CompressedVector encoders: a magnitude that is not a number === */

TEST(direction_encode_non_finite_writes_zeros)
{
    u8 raw[8];
    bc_buffer_t b;
    const f32 nan = NAN, inf = INFINITY;

    /* CV3: a NaN component yields the zero-vector answer (0,0,0), not a junk byte. */
    bc_buf_init(&b, raw, sizeof(raw));
    ASSERT(bc_buf_write_cv3(&b, nan, nan, nan));
    ASSERT_EQ_INT(raw[0], 0); ASSERT_EQ_INT(raw[1], 0); ASSERT_EQ_INT(raw[2], 0);

    /* CV4: an infinite magnitude does the same (direction bytes zeroed). */
    bc_buf_init(&b, raw, sizeof(raw));
    ASSERT(bc_buf_write_cv4(&b, inf, 0.0f, 0.0f));
    ASSERT_EQ_INT(raw[0], 0); ASSERT_EQ_INT(raw[1], 0); ASSERT_EQ_INT(raw[2], 0);
}

/* === TorpedoFire parser === */

/* As a stock client sent them, with and without a target. Byte 5 is the player
 * who fired: ship 0 is player 2's and ship 3 is player 5's. */
static const u8 TORPEDO_NO_TARGET[] = {
    0x19, 0x29, 0x00, 0x00, 0x40, 0x02, 0x05, 0x2A, 0x77, 0x00
};
static const u8 TORPEDO_AT_BOT[] = {
    0x19, 0x06, 0x00, 0x0C, 0x40, 0x05, 0x01, 0x4F, 0xD0, 0x55,
    0xFF, 0xFF, 0xFF, 0x3F, 0x00, 0x88, 0xD8, 0x5C
};

TEST(torpedo_no_target)
{
    bc_torpedo_event_t ev;
    ASSERT(bc_parse_torpedo_fire(TORPEDO_NO_TARGET,
                                 (int)sizeof(TORPEDO_NO_TARGET), &ev));
    ASSERT_EQ((u32)ev.shooter_id, 0x40000029);
    ASSERT_EQ(ev.player_id, 2);
    ASSERT(!ev.has_target);
    ASSERT(fabsf(ev.vel_y - 0.937f) < 0.01f);
}

TEST(torpedo_with_target)
{
    bc_torpedo_event_t ev;
    ASSERT(bc_parse_torpedo_fire(TORPEDO_AT_BOT,
                                 (int)sizeof(TORPEDO_AT_BOT), &ev));
    ASSERT_EQ((u32)ev.shooter_id, 0x400C0006);
    ASSERT_EQ(ev.player_id, 5);
    ASSERT(ev.has_target);
    ASSERT_EQ((u32)ev.target_id, 0x3FFFFFFF);
    ASSERT(ev.vel_x > 0.6f && ev.vel_y < -0.35f && ev.vel_z > 0.65f);
    ASSERT_EQ_INT(ev.aim.dir_x, 0);
    ASSERT_EQ_INT(ev.aim.dir_y, -120);
    ASSERT_EQ_INT(ev.aim.dir_z, -40);
    ASSERT_EQ(ev.aim.distance, 92);

    /* Cut off inside the aim point */
    ASSERT(!bc_parse_torpedo_fire(TORPEDO_AT_BOT,
                                  (int)sizeof(TORPEDO_AT_BOT) - 1, &ev));
}

TEST(torpedo_truncated)
{
    bc_torpedo_event_t ev;
    /* Too short -- should fail */
    ASSERT(!bc_parse_torpedo_fire(TORPEDO_NO_TARGET, 5, &ev));
}

/* === StartFiring / StopFiring, as a stock client sent them === */

TEST(start_and_stop_firing)
{
    static const u8 start[] = {
        0x07, 0x28, 0x81, 0x00, 0x00, 0xD8, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x19, 0x00, 0x0C, 0x40, 0xFF, 0xFF, 0xFF, 0x3F, 0x00, 0x88, 0xD8,
        0x5C
    };
    static const u8 stop[] = {
        0x08, 0x01, 0x01, 0x00, 0x00, 0xDA, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x19, 0x00, 0x0C, 0x40
    };
    bc_firing_event_t ev;
    ASSERT(bc_parse_start_firing(start, (int)sizeof(start), &ev));
    ASSERT_EQ((u32)ev.weapon_id, 0x400C0019);
    ASSERT_EQ((u32)ev.target_id, 0x3FFFFFFF);
    ASSERT_EQ_INT(ev.aim.dir_y, -120);
    ASSERT_EQ(ev.aim.distance, 92);
    ASSERT(!bc_parse_start_firing(start, (int)sizeof(start) - 1, &ev));
    ASSERT(!bc_parse_start_firing(stop, (int)sizeof(stop), &ev));

    ASSERT(bc_parse_stop_firing(stop, (int)sizeof(stop), &ev));
    ASSERT_EQ((u32)ev.weapon_id, 0x400C0019);
    ASSERT_EQ_INT(ev.target_id, 0);
    ASSERT(!bc_parse_stop_firing(stop, (int)sizeof(stop) - 1, &ev));
}

/* === PulseFire parser === */

static int build_beam_no_target(u8 *buf, int buf_size)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    bc_buf_write_u8(&b, BC_OP_PULSE_FIRE);
    bc_buf_write_i32(&b, 0x3FFFFFFF);          /* shooter_id (slot 0) */
    bc_buf_write_u8(&b, 0x00);                 /* flags */
    bc_buf_write_cv3(&b, 0.0f, 1.0f, 0.0f);   /* target direction */
    bc_buf_write_u8(&b, 0x00);                 /* more_flags: no target */

    return (int)b.pos;
}

static int build_beam_with_target(u8 *buf, int buf_size)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    bc_buf_write_u8(&b, BC_OP_PULSE_FIRE);
    bc_buf_write_i32(&b, 0x3FFFFFFF);          /* shooter_id (slot 0) */
    bc_buf_write_u8(&b, 0x01);                 /* flags */
    bc_buf_write_cv3(&b, 1.0f, 0.0f, 0.0f);   /* target direction */
    bc_buf_write_u8(&b, 0x02);                 /* more_flags: bit 1 = hasSecondaryObject */
    bc_buf_write_i32(&b, 0x3FFFFFFF + 0x40000); /* target_id (slot 1) */

    return (int)b.pos;
}

TEST(beam_no_target)
{
    u8 buf[64];
    int len = build_beam_no_target(buf, sizeof(buf));

    bc_pulse_event_t ev;
    ASSERT(bc_parse_pulse_fire(buf, len, &ev));
    ASSERT_EQ_INT(bc_object_id_to_slot(ev.shooter_id), 0);
    ASSERT(!ev.has_target);
}

TEST(beam_with_target)
{
    u8 buf[64];
    int len = build_beam_with_target(buf, sizeof(buf));

    bc_pulse_event_t ev;
    ASSERT(bc_parse_pulse_fire(buf, len, &ev));
    ASSERT(ev.has_target);
    ASSERT_EQ_INT(bc_object_id_to_slot(ev.target_id), 1);
}

TEST(beam_shield_effect_only)
{
    /* Stock client sends more_flags=0x01 (hasShieldEffect=true, hasSecondaryObject=false).
     * This is a 10-byte message with no trailing object ID. */
    u8 buf[64];
    bc_buffer_t b;
    bc_buf_init(&b, buf, sizeof(buf));

    bc_buf_write_u8(&b, BC_OP_PULSE_FIRE);
    bc_buf_write_i32(&b, 0x3FFFFFFF);          /* target_id (slot 0) */
    bc_buf_write_u8(&b, 0x02);                 /* weapon_param */
    bc_buf_write_cv3(&b, 0.67f, 0.72f, 0.24f); /* hit direction */
    bc_buf_write_u8(&b, 0x01);                 /* flags: hasShieldEffect only */
    int len = (int)b.pos;

    ASSERT_EQ_INT(len, 10);

    bc_pulse_event_t ev;
    ASSERT(bc_parse_pulse_fire(buf, len, &ev));
    ASSERT(!ev.has_target);
    ASSERT_EQ(ev.more_flags, 0x01);
}

TEST(beam_truncated)
{
    u8 buf[64];
    build_beam_no_target(buf, sizeof(buf));

    bc_pulse_event_t ev;
    ASSERT(!bc_parse_pulse_fire(buf, 4, &ev));
}

/* === Explosion parser === */

static int build_explosion(u8 *buf, int buf_size)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    bc_buf_write_u8(&b, BC_OP_HULL_HOLE);
    bc_buf_write_i32(&b, 0x3FFFFFFF + 0x40000); /* object_id (slot 1) */
    bc_buf_write_cv4(&b, 10.0f, 20.0f, 30.0f);  /* impact position */
    bc_buf_write_cf16(&b, 45.0f);                /* radius */
    bc_buf_write_cf16(&b, 150.0f);               /* damage */

    return (int)b.pos;
}

TEST(explosion_happy_path)
{
    u8 buf[64];
    int len = build_explosion(buf, sizeof(buf));

    bc_explosion_event_t ev;
    ASSERT(bc_parse_explosion(buf, len, &ev));
    ASSERT_EQ_INT(bc_object_id_to_slot(ev.object_id), 1);
    ASSERT(fabsf(ev.damage - 150.0f) < 2.0f);
    ASSERT(fabsf(ev.radius - 45.0f) < 1.0f);
}

TEST(explosion_truncated)
{
    u8 buf[64];
    build_explosion(buf, sizeof(buf));

    bc_explosion_event_t ev;
    ASSERT(!bc_parse_explosion(buf, 8, &ev));
}

/* === DestroyObject parser === */

TEST(destroy_happy_path)
{
    u8 buf[8];
    bc_buffer_t b;
    bc_buf_init(&b, buf, sizeof(buf));
    bc_buf_write_u8(&b, BC_OP_DESTROY_OBJ);
    bc_buf_write_i32(&b, 0x3FFFFFFF + 0x40000);

    bc_destroy_event_t ev;
    ASSERT(bc_parse_destroy_obj(buf, (int)b.pos, &ev));
    ASSERT_EQ_INT(bc_object_id_to_slot(ev.object_id), 1);
}

TEST(destroy_truncated)
{
    u8 buf[2] = { BC_OP_DESTROY_OBJ, 0x00 };

    bc_destroy_event_t ev;
    ASSERT(!bc_parse_destroy_obj(buf, 2, &ev));
}

/* === ObjectCreate header parser === */

TEST(object_create_team)
{
    u8 buf[8] = { 3, 2, 1 };  /* type_tag=3, owner_slot=2, team_id=1 */

    bc_object_create_header_t hdr;
    ASSERT(bc_parse_object_create_header(buf, 3, &hdr));
    ASSERT_EQ(hdr.type_tag, 3);
    ASSERT_EQ(hdr.owner_slot, 2);
    ASSERT_EQ(hdr.team_id, 1);
    ASSERT(hdr.has_team);
}

TEST(object_create_no_team)
{
    u8 buf[8] = { 2, 0 };  /* type_tag=2, owner_slot=0 */

    bc_object_create_header_t hdr;
    ASSERT(bc_parse_object_create_header(buf, 2, &hdr));
    ASSERT_EQ(hdr.type_tag, 2);
    ASSERT_EQ(hdr.owner_slot, 0);
    ASSERT(!hdr.has_team);
}

/* === RequestObj parser === */

TEST(request_obj_happy_path)
{
    u8 buf[8];
    bc_buffer_t b;
    bc_buf_init(&b, buf, sizeof(buf));
    bc_buf_write_u8(&b, BC_OP_REQUEST_OBJ);
    bc_buf_write_i32(&b, 0x3FFFFFFF + 0x40000);  /* slot 1 ship */

    i32 object_id = 0;
    ASSERT(bc_parse_request_obj(buf, (int)b.pos, &object_id));
    ASSERT_EQ_INT(bc_object_id_to_slot(object_id), 1);
}

TEST(request_obj_truncated)
{
    u8 buf[2] = { BC_OP_REQUEST_OBJ, 0x00 };

    i32 object_id = 0;
    ASSERT(!bc_parse_request_obj(buf, 2, &object_id));
}

TEST(request_obj_wrong_opcode)
{
    u8 buf[8];
    bc_buffer_t b;
    bc_buf_init(&b, buf, sizeof(buf));
    bc_buf_write_u8(&b, BC_OP_VERIFY_OBJECT);  /* wrong opcode */
    bc_buf_write_i32(&b, 0x3FFFFFFF);

    i32 object_id = 0;
    ASSERT(!bc_parse_request_obj(buf, (int)b.pos, &object_id));
}

/* === Chat parser === */

static int build_chat(u8 *buf, int buf_size, u8 opcode, u8 slot,
                      const char *msg)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    bc_buf_write_u8(&b, opcode);
    bc_buf_write_u8(&b, slot);
    bc_buf_write_u8(&b, 0x00);  /* pad */
    bc_buf_write_u8(&b, 0x00);  /* pad */
    bc_buf_write_u8(&b, 0x00);  /* pad */
    bc_buf_write_u16(&b, (u16)strlen(msg));
    bc_buf_write_bytes(&b, (const u8 *)msg, strlen(msg));

    return (int)b.pos;
}

TEST(chat_happy_path)
{
    u8 buf[128];
    int len = build_chat(buf, sizeof(buf), BC_MSG_CHAT, 0, "gg");

    bc_chat_event_t ev;
    ASSERT(bc_parse_chat_message(buf, len, &ev));
    ASSERT_EQ(ev.sender_id, 0);
    ASSERT_EQ_INT(ev.message_len, 2);
    ASSERT(strcmp(ev.message, "gg") == 0);
}

TEST(chat_team)
{
    u8 buf[128];
    int len = build_chat(buf, sizeof(buf), BC_MSG_TEAM_CHAT, 3, "help");

    bc_chat_event_t ev;
    ASSERT(bc_parse_chat_message(buf, len, &ev));
    ASSERT_EQ(ev.sender_id, 3);
    ASSERT_EQ_INT(ev.message_len, 4);
    ASSERT(strcmp(ev.message, "help") == 0);
}

TEST(chat_truncated)
{
    u8 buf[128];
    build_chat(buf, sizeof(buf), BC_MSG_CHAT, 0, "hello");

    bc_chat_event_t ev;
    /* Too short to have padding + str_len */
    ASSERT(!bc_parse_chat_message(buf, 3, &ev));
}

/* === HostMsg (self-destruct, 0x13) parser === */

TEST(host_msg_happy_path)
{
    /* Single-byte wire message: just the opcode */
    u8 buf[1] = { BC_OP_SELF_DESTRUCT };
    ASSERT(bc_parse_host_msg(buf, 1));
}

TEST(host_msg_wrong_opcode)
{
    /* A different opcode byte must be rejected */
    u8 buf[1] = { 0x14 };
    ASSERT(!bc_parse_host_msg(buf, 1));
}

TEST(host_msg_empty)
{
    /* Zero-length payload must be rejected */
    u8 buf[1] = { BC_OP_SELF_DESTRUCT };
    ASSERT(!bc_parse_host_msg(buf, 0));
}

TEST(host_msg_extra_bytes)
{
    /* Extra trailing bytes are tolerated (not an error -- forward compat) */
    u8 buf[4] = { BC_OP_SELF_DESTRUCT, 0x00, 0x00, 0x00 };
    ASSERT(bc_parse_host_msg(buf, 4));
}

/* === DeletePlayerAnim (0x18) parser === */

TEST(delete_player_anim_happy_path)
{
    /* As the original sends it: [0x18][len:u32 LE]["Nova"] */
    u8 buf[] = { 0x18, 0x04, 0x00, 0x00, 0x00, 'N', 'o', 'v', 'a' };
    bc_delete_player_anim_event_t ev;
    ASSERT(bc_parse_delete_player_anim(buf, sizeof(buf), &ev));
    ASSERT_EQ_INT(ev.name_len, 4);
    ASSERT(memcmp(ev.player_name, "Nova", 4) == 0);
    ASSERT_EQ(ev.player_name[4], '\0');  /* null-terminated */
}

TEST(delete_player_anim_long_name)
{
    /* 16-char name */
    u8 buf[5 + 16] = { 0x18, 16 };
    memcpy(buf + 5, "SixteenCharName!", 16);
    bc_delete_player_anim_event_t ev;
    ASSERT(bc_parse_delete_player_anim(buf, sizeof(buf), &ev));
    ASSERT_EQ_INT(ev.name_len, 16);
    ASSERT(memcmp(ev.player_name, "SixteenCharName!", 16) == 0);
}

TEST(delete_player_anim_truncated)
{
    /* Name length says 4 but only 2 bytes available */
    u8 buf[] = { 0x18, 0x04, 0x00, 0x00, 0x00, 'A', 'B' };
    bc_delete_player_anim_event_t ev;
    ASSERT(!bc_parse_delete_player_anim(buf, sizeof(buf), &ev));
}

TEST(delete_player_anim_wrong_opcode)
{
    u8 buf[] = { 0x14, 0x02, 0x00, 'A', 'B' };
    bc_delete_player_anim_event_t ev;
    ASSERT(!bc_parse_delete_player_anim(buf, sizeof(buf), &ev));
}

TEST(delete_player_anim_too_short)
{
    /* Just the opcode byte -- missing name_len */
    u8 buf[] = { 0x18 };
    bc_delete_player_anim_event_t ev;
    ASSERT(!bc_parse_delete_player_anim(buf, 1, &ev));
}

TEST(delete_player_anim_roundtrip)
{
    /* Build with bc_delete_player_anim_build, parse with bc_parse_delete_player_anim */
    u8 wire[128];
    int wire_len = bc_delete_player_anim_build(wire, sizeof(wire), "TestPlayer");
    ASSERT(wire_len > 0);

    bc_delete_player_anim_event_t ev;
    ASSERT(bc_parse_delete_player_anim(wire, wire_len, &ev));
    ASSERT_EQ_INT(ev.name_len, 10);
    ASSERT(strcmp(ev.player_name, "TestPlayer") == 0);
}

/* === ObjectExplodingEvent parser (kill signal, PythonEvent factory 0x8129) === */

TEST(exploding_event_weapon_kill)
{
    /* Killer (slot 0 ship) destroys victim (slot 1 ship). */
    i32 killer_id = bc_make_ship_id(0);
    i32 victim_id = bc_make_ship_id(1);

    u8 wire[64];
    int wire_len = bc_build_python_exploding_event(wire, sizeof(wire),
                                                   killer_id, victim_id,
                                                   killer_id, 9.5f);
    ASSERT(wire_len == 25);

    bc_exploding_event_t ev;
    ASSERT(bc_parse_python_exploding_event(wire, wire_len, &ev));
    ASSERT_EQ((u32)ev.source_object_id, (u32)killer_id);
    ASSERT_EQ((u32)ev.dest_object_id, (u32)victim_id);
    ASSERT_EQ((u32)ev.killer_id, (u32)killer_id);
    ASSERT(ev.lifetime > 9.49f && ev.lifetime < 9.51f);
}

TEST(exploding_event_self_destruct)
{
    /* Self-destruct: no killer (source/killer = 0). */
    i32 victim_id = bc_make_ship_id(2);

    u8 wire[64];
    int wire_len = bc_build_python_exploding_event(wire, sizeof(wire),
                                                   0, victim_id, 0, 9.5f);
    ASSERT(wire_len == 25);

    bc_exploding_event_t ev;
    ASSERT(bc_parse_python_exploding_event(wire, wire_len, &ev));
    ASSERT_EQ_INT(ev.source_object_id, 0);
    ASSERT_EQ((u32)ev.dest_object_id, (u32)victim_id);
    ASSERT_EQ_INT(ev.killer_id, 0);
}

TEST(exploding_event_rejects_other_factory)
{
    /* A non-exploding PythonEvent (e.g. a subsystem event, factory 0x101)
     * must be rejected so callers can use the parser as a discriminator. */
    u8 wire[64];
    int wire_len = bc_build_python_subsystem_event(wire, sizeof(wire),
                                                   BC_EVENT_ADD_TO_REPAIR,
                                                   bc_make_ship_id(0),
                                                   bc_make_ship_id(1));
    ASSERT(wire_len > 0);

    bc_exploding_event_t ev;
    ASSERT(!bc_parse_python_exploding_event(wire, wire_len, &ev));
}

TEST(exploding_event_rejects_wrong_opcode)
{
    /* Not a PythonEvent at all. */
    u8 wire[8];
    int wire_len = bc_build_destroy_obj(wire, sizeof(wire), bc_make_ship_id(0));
    ASSERT(wire_len > 0);

    bc_exploding_event_t ev;
    ASSERT(!bc_parse_python_exploding_event(wire, wire_len, &ev));
}

TEST(exploding_event_truncated)
{
    i32 victim_id = bc_make_ship_id(1);
    u8 wire[64];
    int wire_len = bc_build_python_exploding_event(wire, sizeof(wire),
                                                   bc_make_ship_id(0),
                                                   victim_id,
                                                   bc_make_ship_id(0), 9.5f);
    ASSERT(wire_len == 25);

    /* Drop the trailing lifetime float -> truncated. */
    bc_exploding_event_t ev;
    ASSERT(!bc_parse_python_exploding_event(wire, wire_len - 1, &ev));
}

TEST(exploding_event_permissive_type)
{
    /* The parser identifies the kill signal by factory ID alone and must NOT
     * reject a non-0x4E event_type field. Build a valid event, overwrite the
     * event_type (offset 5..8, after the opcode byte + factory i32) with a
     * bogus value, and confirm it still parses with fields intact. */
    i32 killer_id = bc_make_ship_id(0);
    i32 victim_id = bc_make_ship_id(1);

    u8 wire[64];
    int wire_len = bc_build_python_exploding_event(wire, sizeof(wire),
                                                   killer_id, victim_id,
                                                   killer_id, 9.5f);
    ASSERT(wire_len == 25);

    wire[5] = 0x99; wire[6] = 0x99; wire[7] = 0x99; wire[8] = 0x99;

    bc_exploding_event_t ev;
    ASSERT(bc_parse_python_exploding_event(wire, wire_len, &ev));
    ASSERT_EQ((u32)ev.source_object_id, (u32)killer_id);
    ASSERT_EQ((u32)ev.dest_object_id, (u32)victim_id);
    ASSERT_EQ((u32)ev.killer_id, (u32)killer_id);
}

/* === Run all tests === */

TEST_MAIN_BEGIN()
    /* Object ID mapping */
    RUN(object_id_slot0);
    RUN(object_id_slot1);
    RUN(object_id_out_of_range);
    RUN(object_id_extremes_are_well_defined);
    RUN(direction_encode_non_finite_writes_zeros);

    /* TorpedoFire */
    RUN(torpedo_no_target);
    RUN(torpedo_with_target);
    RUN(torpedo_truncated);
    RUN(start_and_stop_firing);

    /* PulseFire */
    RUN(beam_no_target);
    RUN(beam_with_target);
    RUN(beam_shield_effect_only);
    RUN(beam_truncated);

    /* Explosion */
    RUN(explosion_happy_path);
    RUN(explosion_truncated);

    /* DestroyObject */
    RUN(destroy_happy_path);
    RUN(destroy_truncated);

    /* ObjectCreate */
    RUN(object_create_team);
    RUN(object_create_no_team);

    /* RequestObj */
    RUN(request_obj_happy_path);
    RUN(request_obj_truncated);
    RUN(request_obj_wrong_opcode);

    /* Chat */
    RUN(chat_happy_path);
    RUN(chat_team);
    RUN(chat_truncated);

    /* HostMsg (self-destruct 0x13) */
    RUN(host_msg_happy_path);
    RUN(host_msg_wrong_opcode);
    RUN(host_msg_empty);
    RUN(host_msg_extra_bytes);

    /* DeletePlayerAnim (0x18) */
    RUN(delete_player_anim_happy_path);
    RUN(delete_player_anim_long_name);
    RUN(delete_player_anim_truncated);
    RUN(delete_player_anim_wrong_opcode);
    RUN(delete_player_anim_too_short);
    RUN(delete_player_anim_roundtrip);

    /* ObjectExplodingEvent (kill signal, PythonEvent factory 0x8129) */
    RUN(exploding_event_weapon_kill);
    RUN(exploding_event_self_destruct);
    RUN(exploding_event_rejects_other_factory);
    RUN(exploding_event_rejects_wrong_opcode);
    RUN(exploding_event_truncated);
    RUN(exploding_event_permissive_type);
TEST_MAIN_END()
