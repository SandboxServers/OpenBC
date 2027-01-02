#include "test_util.h"
#include "openbc/cipher.h"
#include "openbc/buffer.h"
#include "openbc/transport.h"
#include "openbc/inbox.h"
#include "openbc/reliable.h"
#include "openbc/manifest.h"
#include "openbc/handshake.h"
#include "openbc/opcodes.h"
#include "openbc/game_builders.h"
#include <string.h>
#include <math.h>

/* === AlbyRules stream cipher tests === */

TEST(cipher_round_trip)
{
    /* Encrypt then decrypt should recover the original plaintext.
     * Byte 0 (direction flag) is preserved unchanged. */
    u8 original[] = { 0x01, 0x01, 0x1C, 0x0F, 0x00, 0x00, 0x00,
                      0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF };
    u8 data[13];
    memcpy(data, original, 13);

    alby_cipher_encrypt(data, 13);

    /* Byte 0 (direction) should be unchanged */
    ASSERT_EQ(data[0], 0x01);

    /* Bytes 1+ should be different from original */
    ASSERT(memcmp(data + 1, original + 1, 12) != 0);

    /* Decrypt should recover original */
    alby_cipher_decrypt(data, 13);
    ASSERT(memcmp(data, original, 13) == 0);
}

TEST(cipher_byte0_preserved)
{
    /* Direction byte (0xFF for init, 0x01 for server, 0x02 for client)
     * must never be modified by encrypt or decrypt. */
    u8 pkt1[] = { 0xFF, 0x01, 0x03, 0x08 };
    alby_cipher_encrypt(pkt1, 4);
    ASSERT_EQ(pkt1[0], 0xFF);

    u8 pkt2[] = { 0x01, 0x01, 0x00, 0x02 };
    alby_cipher_encrypt(pkt2, 4);
    ASSERT_EQ(pkt2[0], 0x01);

    u8 pkt3[] = { 0x02, 0x01, 0x00, 0x02 };
    alby_cipher_encrypt(pkt3, 4);
    ASSERT_EQ(pkt3[0], 0x02);
}

TEST(cipher_not_simple_xor)
{
    /* The real cipher is a stream cipher with plaintext feedback.
     * Unlike a simple repeating XOR, the same plaintext byte at
     * different positions produces different ciphertext. */
    u8 data[12] = { 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
                    0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    alby_cipher_encrypt(data, 12);

    /* If it were simple XOR, bytes 1 and 11 would be the same
     * (both are 0x00 XOR'd with the same key position). With the
     * real stream cipher, plaintext feedback changes the keystream. */
    ASSERT(data[1] != data[11]);
}

TEST(cipher_short_packets)
{
    /* 0-byte and 1-byte packets should not crash */
    u8 d0[1] = { 0x42 };
    alby_cipher_encrypt(d0, 0);
    ASSERT_EQ(d0[0], 0x42);

    alby_cipher_encrypt(d0, 1);
    ASSERT_EQ(d0[0], 0x42);  /* 1-byte = only direction, no payload */

    /* 2-byte packet: byte 0 preserved, byte 1 encrypted */
    u8 d2[2] = { 0xFF, 0x00 };
    u8 orig = d2[1];
    alby_cipher_encrypt(d2, 2);
    ASSERT_EQ(d2[0], 0xFF);
    /* Decrypt to recover */
    alby_cipher_decrypt(d2, 2);
    ASSERT_EQ(d2[1], orig);
}

TEST(cipher_per_packet_reset)
{
    /* Each packet starts from fresh cipher state.
     * Encrypting the same plaintext twice should produce identical ciphertext. */
    u8 pkt1[] = { 0x01, 0x01, 0x03, 0x08, 0x01, 0x00 };
    u8 pkt2[] = { 0x01, 0x01, 0x03, 0x08, 0x01, 0x00 };

    alby_cipher_encrypt(pkt1, 6);
    alby_cipher_encrypt(pkt2, 6);

    ASSERT(memcmp(pkt1, pkt2, 6) == 0);
}

/* === Buffer stream tests === */

TEST(buffer_write_read_u8)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_u8(&buf, 0x42));
    ASSERT(bc_buf_write_u8(&buf, 0xFF));

    bc_buf_reset(&buf);

    u8 v1, v2;
    ASSERT(bc_buf_read_u8(&buf, &v1));
    ASSERT(bc_buf_read_u8(&buf, &v2));
    ASSERT_EQ(v1, 0x42);
    ASSERT_EQ(v2, 0xFF);
}

TEST(buffer_write_read_u16)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_u16(&buf, 0x5655));  /* BC default port */

    /* Verify little-endian in memory */
    ASSERT_EQ(mem[0], 0x55);
    ASSERT_EQ(mem[1], 0x56);

    bc_buf_reset(&buf);

    u16 v;
    ASSERT(bc_buf_read_u16(&buf, &v));
    ASSERT_EQ(v, 0x5655);
}

TEST(buffer_write_read_i32)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_i32(&buf, 0x3FFFFFFF));  /* Player 0 base ID */

    bc_buf_reset(&buf);

    i32 v;
    ASSERT(bc_buf_read_i32(&buf, &v));
    ASSERT_EQ((u32)v, 0x3FFFFFFF);
}

TEST(buffer_write_read_i32_negative)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_i32(&buf, -1));

    bc_buf_reset(&buf);

    i32 v;
    ASSERT(bc_buf_read_i32(&buf, &v));
    ASSERT_EQ_INT(v, -1);
}

TEST(buffer_write_read_f32)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_f32(&buf, 360.0f));  /* Reliable timeout */

    bc_buf_reset(&buf);

    f32 v;
    ASSERT(bc_buf_read_f32(&buf, &v));
    ASSERT(v == 360.0f);
}

TEST(buffer_write_read_bytes)
{
    u8 mem[32];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    u8 src[] = { 0xDE, 0xAD, 0xBE, 0xEF };
    ASSERT(bc_buf_write_bytes(&buf, src, 4));

    bc_buf_reset(&buf);

    u8 dst[4] = {0};
    ASSERT(bc_buf_read_bytes(&buf, dst, 4));
    ASSERT(memcmp(src, dst, 4) == 0);
}

TEST(buffer_overflow_protection)
{
    u8 mem[2];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_u8(&buf, 0x01));
    ASSERT(bc_buf_write_u8(&buf, 0x02));
    ASSERT(!bc_buf_write_u8(&buf, 0x03));  /* Should fail */
}

TEST(buffer_remaining)
{
    u8 mem[8];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT_EQ_INT((int)bc_buf_remaining(&buf), 8);
    bc_buf_write_u8(&buf, 0);
    ASSERT_EQ_INT((int)bc_buf_remaining(&buf), 7);
    bc_buf_write_i32(&buf, 0);
    ASSERT_EQ_INT((int)bc_buf_remaining(&buf), 3);
}

TEST(buffer_bit_packing_single)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_bit(&buf, true));

    /* Verify wire format: count=1, bit0=1 → 0x21 */
    ASSERT_EQ(mem[0], 0x21);

    bc_buf_reset(&buf);

    bool v;
    ASSERT(bc_buf_read_bit(&buf, &v));
    ASSERT(v == true);
}

TEST(buffer_bit_packing_single_false)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_bit(&buf, false));

    /* Verify wire format: count=1, bit0=0 → 0x20 */
    ASSERT_EQ(mem[0], 0x20);

    bc_buf_reset(&buf);

    bool v;
    ASSERT(bc_buf_read_bit(&buf, &v));
    ASSERT(v == false);
}

TEST(buffer_bit_packing_two_bits)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_bit(&buf, true));
    ASSERT(bc_buf_write_bit(&buf, false));

    /* Verify wire format: count=2, bit0=1, bit1=0 → 0x41 */
    ASSERT_EQ(mem[0], 0x41);

    bc_buf_reset(&buf);

    bool v1, v2;
    ASSERT(bc_buf_read_bit(&buf, &v1));
    ASSERT(bc_buf_read_bit(&buf, &v2));
    ASSERT(v1 == true);
    ASSERT(v2 == false);
}

TEST(buffer_settings_packet_bits)
{
    /* Simulate the Settings packet (0x00) bit fields:
     * collision_damage = true, friendly_fire = false */
    u8 mem[32];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    bc_buf_write_u8(&buf, 0x00);       /* opcode */
    bc_buf_write_f32(&buf, 120.5f);    /* game_time */
    bc_buf_write_bit(&buf, true);      /* collision_damage */
    bc_buf_write_bit(&buf, false);     /* friendly_fire */
    bc_buf_write_u8(&buf, 3);          /* player_slot */

    /* Verify bit byte wire format: count=2, bit0=1, bit1=0 → 0x41
     * (only 2 bits written before the u8, the 3rd bit (checksumFlag)
     * comes later after the map name -- that starts a new group). */
    ASSERT_EQ(mem[5], 0x41);

    bc_buf_reset(&buf);

    u8 opcode;
    f32 game_time;
    bool collision, friendly;
    u8 slot;

    ASSERT(bc_buf_read_u8(&buf, &opcode));
    ASSERT(bc_buf_read_f32(&buf, &game_time));
    ASSERT(bc_buf_read_bit(&buf, &collision));
    ASSERT(bc_buf_read_bit(&buf, &friendly));
    ASSERT(bc_buf_read_u8(&buf, &slot));

    ASSERT_EQ(opcode, 0x00);
    ASSERT(game_time == 120.5f);
    ASSERT(collision == true);
    ASSERT(friendly == false);
    ASSERT_EQ(slot, 3);
}

TEST(buffer_settings_three_bits_wire_format)
{
    /* Verify that the full Settings bit byte matches stock dedi traces.
     * Stock dedi trace shows 0x61 = (3<<5) | 0x01 for:
     * collision=1, friendlyFire=0, checksumCorrection=0 */
    u8 mem[32];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    bc_buf_write_bit(&buf, true);   /* collision_damage */
    bc_buf_write_bit(&buf, false);  /* friendly_fire */
    bc_buf_write_bit(&buf, false);  /* checksum_correction */

    ASSERT_EQ(mem[0], 0x61);  /* count=3, bits=0b00001 */

    bc_buf_reset(&buf);

    bool v1, v2, v3;
    ASSERT(bc_buf_read_bit(&buf, &v1));
    ASSERT(bc_buf_read_bit(&buf, &v2));
    ASSERT(bc_buf_read_bit(&buf, &v3));
    ASSERT(v1 == true);
    ASSERT(v2 == false);
    ASSERT(v3 == false);
}

TEST(buffer_alloc_free)
{
    bc_buffer_t buf;
    ASSERT(bc_buf_alloc(&buf, 64));
    ASSERT(buf.data != NULL);
    ASSERT_EQ_INT((int)buf.capacity, 64);

    bc_buf_write_u8(&buf, 0x42);
    bc_buf_reset(&buf);

    u8 v;
    bc_buf_read_u8(&buf, &v);
    ASSERT_EQ(v, 0x42);

    bc_buf_free(&buf);
    ASSERT(buf.data == NULL);
}

/* === CompressedFloat16 tests === */

TEST(cf16_zero)
{
    u16 enc = bc_cf16_encode(0.0f);
    f32 dec = bc_cf16_decode(enc);
    ASSERT(fabsf(dec) < 1e-6f);
}

TEST(cf16_small_positive)
{
    /* 0.0005 should encode in scale 0 [0, 0.001) */
    u16 enc = bc_cf16_encode(0.0005f);
    f32 dec = bc_cf16_decode(enc);
    ASSERT(fabsf(dec - 0.0005f) < 0.0001f);
}

TEST(cf16_medium_value)
{
    /* 42.0 should encode in scale 5 [10, 100) */
    u16 enc = bc_cf16_encode(42.0f);
    f32 dec = bc_cf16_decode(enc);
    ASSERT(fabsf(dec - 42.0f) < 0.1f);
}

TEST(cf16_large_value)
{
    /* 5000 should encode in scale 7 [1000, 10000) */
    u16 enc = bc_cf16_encode(5000.0f);
    f32 dec = bc_cf16_decode(enc);
    ASSERT(fabsf(dec - 5000.0f) < 5.0f);
}

TEST(cf16_negative)
{
    u16 enc = bc_cf16_encode(-7.5f);
    f32 dec = bc_cf16_decode(enc);
    ASSERT(dec < 0.0f);
    ASSERT(fabsf(dec - (-7.5f)) < 0.05f);
}

TEST(cf16_sign_bit)
{
    /* Sign is in bit 15 */
    u16 pos = bc_cf16_encode(1.0f);
    u16 neg = bc_cf16_encode(-1.0f);
    ASSERT((pos & 0x8000) == 0);
    ASSERT((neg & 0x8000) != 0);
    /* Magnitude should be the same */
    ASSERT((pos & 0x7FFF) == (neg & 0x7FFF));
}

TEST(cf16_buffer_round_trip)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_cf16(&buf, 120.5f));
    bc_buf_reset(&buf);

    f32 v;
    ASSERT(bc_buf_read_cf16(&buf, &v));
    ASSERT(fabsf(v - 120.5f) < 0.5f);
}

/* === CompressedVector3 tests === */

TEST(cv3_unit_x)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_cv3(&buf, 1.0f, 0.0f, 0.0f));
    ASSERT_EQ_INT((int)buf.pos, 3);  /* 3 bytes */

    bc_buf_reset(&buf);

    f32 x, y, z;
    ASSERT(bc_buf_read_cv3(&buf, &x, &y, &z));
    ASSERT(fabsf(x - 1.0f) < 0.01f);
    ASSERT(fabsf(y) < 0.01f);
    ASSERT(fabsf(z) < 0.01f);
}

TEST(cv3_diagonal)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    /* Diagonal direction: (1,1,1) normalized = (0.577, 0.577, 0.577) */
    ASSERT(bc_buf_write_cv3(&buf, 5.0f, 5.0f, 5.0f));
    bc_buf_reset(&buf);

    f32 x, y, z;
    ASSERT(bc_buf_read_cv3(&buf, &x, &y, &z));
    /* All components should be roughly equal */
    ASSERT(fabsf(x - y) < 0.02f);
    ASSERT(fabsf(y - z) < 0.02f);
    ASSERT(fabsf(x - 0.577f) < 0.02f);
}

TEST(cv3_zero_vector)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_cv3(&buf, 0.0f, 0.0f, 0.0f));
    bc_buf_reset(&buf);

    f32 x, y, z;
    ASSERT(bc_buf_read_cv3(&buf, &x, &y, &z));
    ASSERT(fabsf(x) < 0.01f);
    ASSERT(fabsf(y) < 0.01f);
    ASSERT(fabsf(z) < 0.01f);
}

/* === CompressedVector4 tests === */

TEST(cv3_is_stretched_back_to_length_one)
{
    /* What a ram on the bow reports: a little to one side. In 127ths the three are
     * 0.993 long; the game makes them 1, which puts the point further out. */
    f32 x, y, z;
    bc_expand_direction(4, 126, 1, &x, &y, &z);
    ASSERT(fabsf(x * x + y * y + z * z - 1.0f) < 0.00001f);
    ASSERT(fabsf(x - 4.0f / 126.067442f) < 0.00001f);
}

TEST(cv4_is_not_stretched)
{
    /* A position offset of (1, 1, 0) times 10 in 127ths: the game takes it as
     * it stands, longer than 10, and does not make the three 1 long first. */
    u8 mem[] = { 127, 127, 0, 0, 0 };
    bc_buffer_t buf;
    bc_buf_init(&buf, mem + 3, 2);
    ASSERT(bc_buf_write_cf16(&buf, 10.0f));
    bc_buf_init(&buf, mem, sizeof(mem));
    f32 x, y, z;
    ASSERT(bc_buf_read_cv4(&buf, &x, &y, &z));
    ASSERT(fabsf(x - 10.0f) < 0.01f && fabsf(y - 10.0f) < 0.01f && z == 0.0f);
}

TEST(cv4_simple)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    /* (100, 0, 0) -> direction (1,0,0), magnitude 100 */
    ASSERT(bc_buf_write_cv4(&buf, 100.0f, 0.0f, 0.0f));
    ASSERT_EQ_INT((int)buf.pos, 5);  /* 3 dir bytes + 2 CF16 bytes */

    bc_buf_reset(&buf);

    f32 x, y, z;
    ASSERT(bc_buf_read_cv4(&buf, &x, &y, &z));
    ASSERT(fabsf(x - 100.0f) < 1.0f);
    ASSERT(fabsf(y) < 1.0f);
    ASSERT(fabsf(z) < 1.0f);
}

TEST(cv4_diagonal)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    /* (30, 40, 0) -> magnitude 50 */
    ASSERT(bc_buf_write_cv4(&buf, 30.0f, 40.0f, 0.0f));
    bc_buf_reset(&buf);

    f32 x, y, z;
    ASSERT(bc_buf_read_cv4(&buf, &x, &y, &z));
    ASSERT(fabsf(x - 30.0f) < 1.5f);
    ASSERT(fabsf(y - 40.0f) < 1.5f);
    ASSERT(fabsf(z) < 1.0f);
}

TEST(cv4_zero)
{
    u8 mem[16];
    bc_buffer_t buf;
    bc_buf_init(&buf, mem, sizeof(mem));

    ASSERT(bc_buf_write_cv4(&buf, 0.0f, 0.0f, 0.0f));
    bc_buf_reset(&buf);

    f32 x, y, z;
    ASSERT(bc_buf_read_cv4(&buf, &x, &y, &z));
    ASSERT(fabsf(x) < 0.01f);
    ASSERT(fabsf(y) < 0.01f);
    ASSERT(fabsf(z) < 0.01f);
}

/* === Handshake / Checksum request tests === */

TEST(checksum_request_round0)
{
    u8 buf[256];
    int len = bc_checksum_request_build(buf, sizeof(buf), 0);
    ASSERT(len > 0);

    /* Parse it back */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)len);

    u8 opcode;
    ASSERT(bc_buf_read_u8(&b, &opcode));
    ASSERT_EQ(opcode, BC_OP_CHECKSUM_REQ);

    u8 idx;
    ASSERT(bc_buf_read_u8(&b, &idx));
    ASSERT_EQ(idx, 0);

    /* Directory: "scripts/" */
    u16 dir_len;
    ASSERT(bc_buf_read_u16(&b, &dir_len));
    ASSERT_EQ_INT(dir_len, 8);
    u8 dir[64];
    ASSERT(bc_buf_read_bytes(&b, dir, dir_len));
    ASSERT(memcmp(dir, "scripts/", 8) == 0);

    /* Filter: "App.pyc" */
    u16 filt_len;
    ASSERT(bc_buf_read_u16(&b, &filt_len));
    ASSERT_EQ_INT(filt_len, 7);
    u8 filt[64];
    ASSERT(bc_buf_read_bytes(&b, filt, filt_len));
    ASSERT(memcmp(filt, "App.pyc", 7) == 0);

    /* Recursive: false */
    bool recursive;
    ASSERT(bc_buf_read_bit(&b, &recursive));
    ASSERT(recursive == false);
}

TEST(checksum_request_round2_recursive)
{
    u8 buf[256];
    int len = bc_checksum_request_build(buf, sizeof(buf), 2);
    ASSERT(len > 0);

    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)len);

    u8 opcode, idx;
    ASSERT(bc_buf_read_u8(&b, &opcode));
    ASSERT(bc_buf_read_u8(&b, &idx));
    ASSERT_EQ(opcode, BC_OP_CHECKSUM_REQ);
    ASSERT_EQ(idx, 2);

    /* Directory: "scripts/ships" (no trailing slash per trace) */
    u16 dir_len;
    ASSERT(bc_buf_read_u16(&b, &dir_len));
    ASSERT_EQ_INT(dir_len, 13);
    u8 dir[64];
    ASSERT(bc_buf_read_bytes(&b, dir, dir_len));
    ASSERT(memcmp(dir, "scripts/ships", 13) == 0);

    /* Filter: "*.pyc" */
    u16 filt_len;
    ASSERT(bc_buf_read_u16(&b, &filt_len));
    ASSERT_EQ_INT(filt_len, 5);
    u8 filt[64];
    ASSERT(bc_buf_read_bytes(&b, filt, filt_len));
    ASSERT(memcmp(filt, "*.pyc", 5) == 0);

    /* Recursive: true */
    bool recursive;
    ASSERT(bc_buf_read_bit(&b, &recursive));
    ASSERT(recursive == true);
}

TEST(checksum_request_invalid_round)
{
    u8 buf[256];
    ASSERT_EQ_INT(bc_checksum_request_build(buf, sizeof(buf), -1), -1);
    ASSERT_EQ_INT(bc_checksum_request_build(buf, sizeof(buf), 4), -1);
}

TEST(checksum_request_all_rounds)
{
    /* All 4 rounds should build successfully */
    u8 buf[256];
    for (int i = 0; i < BC_CHECKSUM_ROUNDS; i++) {
        int len = bc_checksum_request_build(buf, sizeof(buf), i);
        ASSERT(len > 0);
        ASSERT_EQ(buf[0], BC_OP_CHECKSUM_REQ);
        ASSERT_EQ(buf[1], (u8)i);
    }
}

/* === Settings packet tests === */

TEST(settings_build_basic)
{
    u8 buf[256];
    int len = bc_settings_build(buf, sizeof(buf),
                                120.5f, true, false, 3,
                                "Multiplayer.Episode.Mission1.Mission1", NULL);
    ASSERT(len > 0);

    /* Parse it back */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)len);

    u8 opcode;
    ASSERT(bc_buf_read_u8(&b, &opcode));
    ASSERT_EQ(opcode, BC_OP_SETTINGS);

    f32 game_time;
    ASSERT(bc_buf_read_f32(&b, &game_time));
    ASSERT(game_time == 120.5f);

    bool collision, friendly;
    ASSERT(bc_buf_read_bit(&b, &collision));
    ASSERT(bc_buf_read_bit(&b, &friendly));
    ASSERT(collision == true);
    ASSERT(friendly == false);

    u8 slot;
    ASSERT(bc_buf_read_u8(&b, &slot));
    ASSERT_EQ(slot, 3);

    u16 map_len;
    ASSERT(bc_buf_read_u16(&b, &map_len));
    ASSERT_EQ_INT(map_len, 37);  /* "Multiplayer.Episode.Mission1.Mission1" */

    u8 map[64];
    ASSERT(bc_buf_read_bytes(&b, map, map_len));
    ASSERT(memcmp(map, "Multiplayer.Episode.Mission1.Mission1", 37) == 0);

    bool checksum_flag;
    ASSERT(bc_buf_read_bit(&b, &checksum_flag));
    ASSERT(checksum_flag == false);
}

TEST(settings_build_different_values)
{
    u8 buf[256];
    int len = bc_settings_build(buf, sizeof(buf),
                                0.0f, false, true, 0, "TestMap", "Rook1");
    ASSERT(len > 0);

    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)len);

    u8 opcode;
    bc_buf_read_u8(&b, &opcode);
    ASSERT_EQ(opcode, BC_OP_SETTINGS);

    f32 game_time;
    bc_buf_read_f32(&b, &game_time);
    ASSERT(game_time == 0.0f);

    bool collision, friendly;
    bc_buf_read_bit(&b, &collision);
    bc_buf_read_bit(&b, &friendly);
    ASSERT(collision == false);
    ASSERT(friendly == true);

    u8 slot;
    bc_buf_read_u8(&b, &slot);
    ASSERT_EQ(slot, 0);

    u16 map_len;
    u8 map[16];
    bool renamed;
    i32 name_len;
    ASSERT(bc_buf_read_u16(&b, &map_len));
    ASSERT_EQ_INT(map_len, 7);
    ASSERT(bc_buf_read_bytes(&b, map, map_len));
    ASSERT(bc_buf_read_bit(&b, &renamed));
    ASSERT(renamed);
    ASSERT(bc_buf_read_i32(&b, &name_len));
    ASSERT_EQ_INT(name_len, 5);
    for (int i = 0; i < 5; i++) {
        u16 letter;
        ASSERT(bc_buf_read_u16(&b, &letter));
        ASSERT_EQ_INT(letter, "Rook1"[i]);
    }
    ASSERT_EQ_INT((int)b.pos, len);
}

/* === GameInit packet tests === */

TEST(gameinit_build)
{
    u8 buf[16];
    int len = bc_gameinit_build(buf, sizeof(buf));
    ASSERT_EQ_INT(len, 1);
    ASSERT_EQ(buf[0], BC_OP_GAME_INIT);
}

TEST(gameinit_build_too_small)
{
    u8 buf[1];
    int len = bc_gameinit_build(buf, 0);
    ASSERT_EQ_INT(len, -1);
}

/* === MissionInit packet tests === */

TEST(mission_init_no_limits)
{
    u8 buf[32];
    int len = bc_mission_init_build(buf, sizeof(buf), 3, 6, -1, 0, -1);
    ASSERT(len > 0);

    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)len);

    u8 opcode;
    ASSERT(bc_buf_read_u8(&b, &opcode));
    ASSERT_EQ(opcode, BC_MSG_MISSION_INIT);

    u8 current_player_count;
    ASSERT(bc_buf_read_u8(&b, &current_player_count));
    ASSERT_EQ(current_player_count, 6);

    u8 system_index;
    ASSERT(bc_buf_read_u8(&b, &system_index));
    ASSERT_EQ(system_index, 3);

    u8 time_limit;
    ASSERT(bc_buf_read_u8(&b, &time_limit));
    ASSERT_EQ(time_limit, 0xFF);  /* no limit */

    u8 frag_limit;
    ASSERT(bc_buf_read_u8(&b, &frag_limit));
    ASSERT_EQ(frag_limit, 0xFF);  /* no limit */

    /* Should be exactly 5 bytes with no limits */
    ASSERT_EQ_INT(len, 5);
}

TEST(mission_init_with_limits)
{
    u8 buf[32];
    int len = bc_mission_init_build(buf, sizeof(buf), 8, 4, 10, 1234, 25);
    ASSERT(len > 0);

    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)len);

    u8 opcode;
    ASSERT(bc_buf_read_u8(&b, &opcode));
    ASSERT_EQ(opcode, BC_MSG_MISSION_INIT);

    u8 current_player_count;
    ASSERT(bc_buf_read_u8(&b, &current_player_count));
    ASSERT_EQ(current_player_count, 4);

    u8 system_index;
    ASSERT(bc_buf_read_u8(&b, &system_index));
    ASSERT_EQ(system_index, 8);  /* Albirea */

    u8 time_limit;
    ASSERT(bc_buf_read_u8(&b, &time_limit));
    ASSERT_EQ(time_limit, 10);

    /* end_time i32 follows when time_limit != 255 */
    i32 end_time;
    ASSERT(bc_buf_read_i32(&b, &end_time));
    ASSERT_EQ_INT(end_time, 1234);

    u8 frag_limit;
    ASSERT(bc_buf_read_u8(&b, &frag_limit));
    ASSERT_EQ(frag_limit, 25);

    /* 1+1+1+1+4+1 = 9 bytes with both limits */
    ASSERT_EQ_INT(len, 9);
}

TEST(mission_init_too_small)
{
    u8 buf[2];
    int len = bc_mission_init_build(buf, sizeof(buf), 1, 6, -1, 0, -1);
    ASSERT_EQ_INT(len, -1);
}

/* === Checksum response tests === */

/* Helper: build a minimal checksum response for round 0 (scripts/, App.pyc) */
static int build_round0_response(u8 *buf, int buf_size,
                                  u32 dir_hash, u32 name_hash, u32 content_hash)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    bc_buf_write_u8(&b, BC_OP_CHECKSUM_RESP);  /* opcode */
    bc_buf_write_u8(&b, 0);                     /* round index */
    bc_buf_write_u32(&b, 0x12345678);           /* ref_hash */
    bc_buf_write_u32(&b, dir_hash);             /* dir_hash */
    bc_buf_write_u16(&b, 1);                    /* file_count */
    bc_buf_write_u32(&b, name_hash);            /* file name_hash */
    bc_buf_write_u32(&b, content_hash);         /* file content_hash */
    bc_buf_write_u8(&b, 0);                     /* subdir_count = 0 */

    return (int)b.pos;
}

TEST(checksum_resp_parse_round0)
{
    u8 buf[256];
    int len = build_round0_response(buf, sizeof(buf),
                                     0x4DAFCB2F, 0x373EB677, 0xF8A0A768);

    static bc_checksum_resp_t resp;
    ASSERT(bc_checksum_response_parse(&resp, buf, len));
    ASSERT_EQ(resp.round_index, 0);
    ASSERT_EQ(resp.dir_hash, 0x4DAFCB2F);
    ASSERT_EQ_INT(resp.file_count, 1);
    ASSERT_EQ(resp.files[0].name_hash, 0x373EB677);
    ASSERT_EQ(resp.files[0].content_hash, 0xF8A0A768);
}

TEST(checksum_resp_validate_ok)
{
    /* Build a manifest dir matching round 0 */
    bc_manifest_dir_t dir;
    memset(&dir, 0, sizeof(dir));
    dir.dir_name_hash = 0x4DAFCB2F;
    dir.file_count = 1;
    dir.files[0].name_hash = 0x373EB677;
    dir.files[0].content_hash = 0xF8A0A768;

    u8 buf[256];
    int len = build_round0_response(buf, sizeof(buf),
                                     0x4DAFCB2F, 0x373EB677, 0xF8A0A768);
    static bc_checksum_resp_t resp;
    ASSERT(bc_checksum_response_parse(&resp, buf, len));
    ASSERT_EQ_INT(bc_checksum_response_validate(&resp, &dir), CHECKSUM_OK);
}

TEST(checksum_resp_validate_content_mismatch)
{
    bc_manifest_dir_t dir;
    memset(&dir, 0, sizeof(dir));
    dir.dir_name_hash = 0x4DAFCB2F;
    dir.file_count = 1;
    dir.files[0].name_hash = 0x373EB677;
    dir.files[0].content_hash = 0xF8A0A768;

    /* Send wrong content hash */
    u8 buf[256];
    int len = build_round0_response(buf, sizeof(buf),
                                     0x4DAFCB2F, 0x373EB677, 0xDEADBEEF);
    static bc_checksum_resp_t resp;
    ASSERT(bc_checksum_response_parse(&resp, buf, len));
    ASSERT_EQ_INT(bc_checksum_response_validate(&resp, &dir), CHECKSUM_FILE_MISMATCH);
}

TEST(checksum_resp_validate_dir_mismatch)
{
    bc_manifest_dir_t dir;
    memset(&dir, 0, sizeof(dir));
    dir.dir_name_hash = 0x4DAFCB2F;
    dir.file_count = 1;
    dir.files[0].name_hash = 0x373EB677;
    dir.files[0].content_hash = 0xF8A0A768;

    /* Send wrong dir hash */
    u8 buf[256];
    int len = build_round0_response(buf, sizeof(buf),
                                     0xBADBAD00, 0x373EB677, 0xF8A0A768);
    static bc_checksum_resp_t resp;
    ASSERT(bc_checksum_response_parse(&resp, buf, len));
    ASSERT_EQ_INT(bc_checksum_response_validate(&resp, &dir), CHECKSUM_DIR_MISMATCH);
}

TEST(checksum_resp_validate_file_missing)
{
    bc_manifest_dir_t dir;
    memset(&dir, 0, sizeof(dir));
    dir.dir_name_hash = 0x4DAFCB2F;
    dir.file_count = 1;
    dir.files[0].name_hash = 0x373EB677;
    dir.files[0].content_hash = 0xF8A0A768;

    /* Send response with no files */
    u8 buf[256];
    bc_buffer_t b;
    bc_buf_init(&b, buf, sizeof(buf));
    bc_buf_write_u8(&b, BC_OP_CHECKSUM_RESP);
    bc_buf_write_u8(&b, 0);
    bc_buf_write_u32(&b, 0x12345678);
    bc_buf_write_u32(&b, 0x4DAFCB2F);
    bc_buf_write_u16(&b, 0);  /* 0 files */
    bc_buf_write_u8(&b, 0);   /* 0 subdirs */

    static bc_checksum_resp_t resp;
    ASSERT(bc_checksum_response_parse(&resp, buf, (int)b.pos));
    ASSERT_EQ_INT(bc_checksum_response_validate(&resp, &dir), CHECKSUM_FILE_MISSING);
}

TEST(checksum_resp_parse_depth_limit)
{
    /* Build a crafted payload with 18 nesting levels (beyond BC_MAX_TREE_DEPTH=16).
     * Wire format per level with 0 files and 1 subdir:
     *   [file_count:u16=0][subdir_count:u8=1][name_hash:u32]
     * Each level is 7 bytes; 18 levels = 126 bytes of tree data.
     * depth=17 (>16) triggers the guard and parse must return false. */
    u8 buf[256];
    bc_buffer_t b;
    bc_buf_init(&b, buf, sizeof(buf));

    /* Header: opcode, round=0, ref_hash, dir_hash */
    bc_buf_write_u8(&b, BC_OP_CHECKSUM_RESP);
    bc_buf_write_u8(&b, 0);          /* round 0 */
    bc_buf_write_u32(&b, 0x11111111); /* ref_hash */
    bc_buf_write_u32(&b, 0x22222222); /* dir_hash */

    /* 18 nested levels, each: file_count=0, subdir_count=1, name_hash */
    for (int i = 0; i < 18; i++) {
        bc_buf_write_u16(&b, 0);         /* file_count = 0 */
        bc_buf_write_u8(&b, 1);          /* subdir_count = 1 */
        bc_buf_write_u32(&b, 0xDEAD0000 + (u32)i); /* name_hash */
    }
    /* Leaf level that would follow if depth were not limited */
    bc_buf_write_u16(&b, 0); /* file_count = 0 */
    bc_buf_write_u8(&b, 0);  /* subdir_count = 0 */

    static bc_checksum_resp_t resp;
    ASSERT(!bc_checksum_response_parse(&resp, buf, (int)b.pos));
}

/* === UICollisionSetting tests === */

TEST(ui_collision_build)
{
    u8 buf[16];
    int len = bc_ui_collision_build(buf, sizeof(buf), true);
    ASSERT(len > 0);
    ASSERT_EQ(buf[0], BC_OP_COLLISION_SETTING);

    /* Parse back */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)len);

    u8 opcode;
    ASSERT(bc_buf_read_u8(&b, &opcode));
    ASSERT_EQ(opcode, BC_OP_COLLISION_SETTING);

    bool collision;
    ASSERT(bc_buf_read_bit(&b, &collision));
    ASSERT(collision == true);
}

/* === BootPlayer and disconnect tests === */

TEST(file_refusals_name_the_file_or_the_version)
{
    u8 buf[32];
    const u8 file[] = { 0x22, 5, 0, 'a', '/', 'b', '.', 'c' };
    const u8 version[] = { 0x23, 2, 0, '6', '0' };
    ASSERT_EQ_INT(bc_file_refusal_build(buf, sizeof(buf), BC_OP_SYS_CHECKSUM_FAIL,
                                        "a/b.c"), (int)sizeof(file));
    ASSERT(memcmp(buf, file, sizeof(file)) == 0);
    ASSERT_EQ_INT(bc_file_refusal_build(buf, sizeof(buf), BC_OP_VERSION_MISMATCH, "60"),
                  (int)sizeof(version));
    ASSERT(memcmp(buf, version, sizeof(version)) == 0);
    ASSERT_EQ_INT(bc_file_refusal_build(buf, 4, BC_OP_SYS_CHECKSUM_FAIL, "a/b.c"), -1);
}

TEST(delete_player_build)
{
    u8 buf[64];
    int len;

    /* DeletePlayerUI: 18-byte event format
     * [0x17][factory=0x866:i32][event_code:i32][src:i32][tgt:i32][wire_peer:u8] */
    i32 ship_id = bc_make_ship_id(2);
    len = bc_delete_player_ui_build(buf, sizeof(buf),
                                     BC_EVENT_NEW_PLAYER, 0, ship_id, 2);
    ASSERT_EQ_INT(len, 18);
    ASSERT_EQ(buf[0], BC_OP_PLAYER_JOINED);
    /* Factory 0x00000866 LE */
    ASSERT_EQ(buf[1], 0x66);
    ASSERT_EQ(buf[2], 0x08);
    ASSERT_EQ(buf[3], 0x00);
    ASSERT_EQ(buf[4], 0x00);
    /* Event code 0x008000F1 LE */
    ASSERT_EQ(buf[5], 0xF1);
    ASSERT_EQ(buf[6], 0x00);
    ASSERT_EQ(buf[7], 0x80);
    ASSERT_EQ(buf[8], 0x00);
    /* src_obj_id = 0 */
    ASSERT_EQ(buf[9],  0x00);
    ASSERT_EQ(buf[10], 0x00);
    ASSERT_EQ(buf[11], 0x00);
    ASSERT_EQ(buf[12], 0x00);
    /* tgt_obj_id = ship_id (LE) */
    ASSERT_EQ(buf[13], (u8)(ship_id & 0xFF));
    ASSERT_EQ(buf[14], (u8)((ship_id >> 8) & 0xFF));
    ASSERT_EQ(buf[15], (u8)((ship_id >> 16) & 0xFF));
    ASSERT_EQ(buf[16], (u8)((ship_id >> 24) & 0xFF));
    /* wire_peer_id */
    ASSERT_EQ(buf[17], 2);

    /* Disconnect event code */
    len = bc_delete_player_ui_build(buf, sizeof(buf),
                                     BC_EVENT_PLAYER_REMOVED,
                                     ship_id, ship_id, 2);
    ASSERT_EQ_INT(len, 18);
    /* Event code 0x00060005 LE */
    ASSERT_EQ(buf[5], 0x05);
    ASSERT_EQ(buf[6], 0x00);
    ASSERT_EQ(buf[7], 0x06);
    ASSERT_EQ(buf[8], 0x00);

    /* DeletePlayerAnim: [0x18][name_len:u32][name:bytes] */
    len = bc_delete_player_anim_build(buf, sizeof(buf), "Nova");
    ASSERT_EQ_INT(len, 9);  /* 1 + 4 + 4 */
    ASSERT_EQ(buf[0], BC_OP_PLAYER_LEFT);
    ASSERT_EQ(buf[1], 4);  /* name_len, four bytes */
    ASSERT_EQ(buf[2] | buf[3] | buf[4], 0);
    ASSERT_EQ(buf[5], 'N');
}

/* === Reliable delivery tests === */

TEST(reliable_queue_outlasts_a_silent_player)
{
    /* 45 seconds without an answer, with far more messages than a fight has. */
    static bc_reliable_queue_t q;
    bc_reliable_init(&q);
    u8 payload[40] = {0x06};
    for (int i = 0; i < 45 * 60; i++)
        ASSERT(bc_reliable_add(&q, 0x32, payload, (int)sizeof(payload), 1000));
    ASSERT_EQ_INT(q.count, 45 * 60);
    bc_reliable_clear(&q);
    ASSERT_EQ_INT(q.count, 0);
    ASSERT(q.first == NULL);
}

TEST(reliable_queue_full_uses_no_number)
{
    static bc_reliable_queue_t q;
    bc_reliable_init(&q);
    u8 small[2] = {0x20}, big[400] = {0x20};
    int n = 0;
    while (n <= BC_RELIABLE_MAX_ENTRIES && bc_reliable_add(&q, 0x32, small, 2, 1000)) n++;
    ASSERT_EQ_INT(n, BC_RELIABLE_MAX_ENTRIES);
    ASSERT_EQ(q.next_seq, BC_RELIABLE_MAX_ENTRIES);
    ASSERT(bc_reliable_ack(&q, 7, -1));
    const bc_reliable_entry_t *e = bc_reliable_add(&q, 0x32, small, 2, 1000);
    ASSERT(e != NULL);
    ASSERT_EQ(e->seq, BC_RELIABLE_MAX_ENTRIES);
    bc_reliable_clear(&q);

    bc_reliable_init(&q);
    while (bc_reliable_add(&q, 0x32, big, (int)sizeof(big), 1000)) { }
    ASSERT(q.bytes <= BC_RELIABLE_MAX_BYTES);
    ASSERT_EQ_INT(q.count, q.next_seq);
    bc_reliable_clear(&q);
}

/* What a stock client makes of a message in parts, through our copy of its rules. */
TEST(reliable_long_message_goes_in_parts)
{
    static bc_reliable_queue_t q;
    static bc_inbox_t inbox;
    static u8 msg[2000];
    static const int lengths[] = { 0, 250, 251, 407, 408, 811, 812, 1217, 1218, 2000 };
    static const int parts[]   = { 1,   1,   1,   1,   2,   2,   3,    3,    4,    5 };
    for (int i = 0; i < (int)sizeof(msg); i++) msg[i] = (u8)(i * 7 + 1);
    bc_reliable_init(&q);
    memset(&inbox, 0, sizeof(inbox));

    for (int c = 1; c < (int)(sizeof(lengths) / sizeof(lengths[0])); c++) {
        inbox.next = q.next_seq;
        const bc_reliable_entry_t *e =
            bc_reliable_add(&q, 0x32, msg, lengths[c], 1000);
        ASSERT(e != NULL);
        ASSERT_EQ_INT(q.count, parts[c]);
        int part = 0;
        for (; e; e = e->next, part++) {
            u8 pkt[BC_MAX_PACKET_SIZE];
            bc_packet_t parsed;
            bc_outbox_t outbox;
            bc_outbox_init(&outbox);
            ASSERT(e->len <= 412);
            ASSERT_EQ_INT(e->part, parts[c] > 1 ? part : -1);
            ASSERT(bc_outbox_add_message(&outbox, e->data, e->len));
            int n = bc_outbox_flush_to_buf(&outbox, pkt, sizeof(pkt));
            ASSERT(bc_transport_parse(pkt, n, &parsed));
            ASSERT_EQ_INT(parsed.msg_count, 1);
            ASSERT_EQ((parsed.msgs[0].flags & 0x20) != 0, parts[c] > 1);
            if (parts[c] > 1) {
                ASSERT_EQ(parsed.msgs[0].payload[0], part);
                if (part == 0) ASSERT_EQ(parsed.msgs[0].payload[1], parts[c]);
            }
            ASSERT(bc_inbox_put(&inbox, &parsed.msgs[0]));
        }
        int len = 0;
        const u8 *whole = bc_inbox_next(&inbox, &len);
        ASSERT(whole != NULL);
        ASSERT_EQ_INT(len, lengths[c]);
        ASSERT(memcmp(whole, msg, (size_t)len) == 0);

        /* Each part is acknowledged on its own. */
        for (int p = 0; parts[c] > 1 && p < parts[c]; p++)
            ASSERT(bc_reliable_ack(&q, (u16)(inbox.next - 1), p));
        if (parts[c] == 1) ASSERT(bc_reliable_ack(&q, (u16)(inbox.next - 1), -1));
        ASSERT_EQ_INT(q.count, 0);
        ASSERT(q.last == NULL);
    }
}

TEST(reliable_add_and_ack)
{
    static bc_reliable_queue_t q;
    bc_reliable_init(&q);

    u8 payload[] = { 0x20, 0x01 };  /* Checksum request */
    const u8 wire[] = { 0x32, 0x07, 0x80, 0x00, 0x00, 0x20, 0x01 };
    const bc_reliable_entry_t *e = bc_reliable_add(&q, 0x32, payload, 2, 1000);
    ASSERT(e != NULL);
    ASSERT_EQ_INT(e->len, (int)sizeof(wire));
    ASSERT(memcmp(e->data, wire, sizeof(wire)) == 0);
    ASSERT_EQ_INT(q.count, 1);

    ASSERT(!bc_reliable_ack(&q, 0, 0));    /* a part of it: no */
    ASSERT(bc_reliable_ack(&q, 0, -1));
    ASSERT_EQ_INT(q.count, 0);
    ASSERT(!bc_reliable_ack(&q, 0, -1));   /* twice */
}

/* A boot as the original's: [04][length|C000:u16][number:u16][reason][player]. */
TEST(boot_message_format)
{
    static bc_reliable_queue_t q;
    bc_reliable_init(&q);
    const u8 body[2] = { BC_BOOT_SERVER_FULL, 9 };
    const u8 wire[] = { 0x04, 0x07, 0xC0, 0x01, 0x00, 3, 9 };
    bc_reliable_add(&q, BC_TRANSPORT_CONNECT, body, 1, 1000);
    const bc_reliable_entry_t *e = bc_reliable_add(&q, BC_TRANSPORT_BOOT, body, 2, 1000);
    ASSERT(e != NULL);
    ASSERT_EQ_INT(e->len, (int)sizeof(wire));
    ASSERT(memcmp(e->data, wire, sizeof(wire)) == 0);
    bc_reliable_clear(&q);
}

/* Sent again after 1 s, then 2, 3, 4 and 5 more, then 1 again; gone after 360 s. */
TEST(reliable_retransmit_spacing)
{
    static bc_reliable_queue_t q;
    static const int waits[] = { 1, 2, 3, 4, 5, 1, 2 };
    bc_reliable_init(&q);
    u8 payload[] = { 0x20, 0x00 };
    u32 t = 0xFFFFF000u;    /* across the end of the clock */
    u32 start = t;
    ASSERT(bc_reliable_add(&q, 0x32, payload, 2, t) != NULL);

    ASSERT(bc_reliable_due(&q, NULL, t - 5) == NULL);
    for (int i = 0; i < (int)(sizeof(waits) / sizeof(waits[0])); i++) {
        t += (u32)waits[i] * 1000;
        ASSERT(bc_reliable_due(&q, NULL, t - 1) == NULL);
        bc_reliable_entry_t *e = bc_reliable_due(&q, NULL, t);
        ASSERT(e != NULL);
        bc_reliable_resent(e, t);
    }
    ASSERT_EQ_INT(bc_reliable_give_up(&q, start + 360000), 0);
    ASSERT_EQ_INT(bc_reliable_give_up(&q, start + 360001), 1);
    ASSERT_EQ_INT(q.count, 0);
}

/* === Fragment reassembly error-path tests === */

/* A reliable message as the parser gives it, one byte long: the low byte of its
 * number. With part >= 0 it is a part of a message in three. */
static bc_transport_msg_t numbered(u8 *data, int seq, int part)
{
    bc_transport_msg_t m;
    int n = 0;
    memset(&m, 0, sizeof(m));
    if (part >= 0) data[n++] = (u8)part;
    if (part == 0) data[n++] = 3;
    data[n++] = (u8)(part >= 0 ? 'a' + part : seq);
    m.type = BC_TRANSPORT_RELIABLE;
    m.flags = (u8)(0x80 | (part >= 0 ? BC_RELIABLE_FLAG_FRAGMENT : 0));
    m.seq = (u16)seq;
    m.payload = data;
    m.payload_len = n;
    return m;
}

TEST(inbox_gives_each_message_once_and_in_order)
{
    static bc_inbox_t in;
    u8 data[4];
    int len;
    memset(&in, 0, sizeof(in));

    /* Past 256, where only the second byte tells the numbers apart, and past 65536.
     * Of every three the first comes last, and all of them twice. */
    for (int first = 0; first < 70000; first += 3) {
        for (int again = 0; again < 2; again++) {
            for (int k = 2; k >= 0; k--) {
                bc_transport_msg_t m = numbered(data, first + k, -1);
                ASSERT(bc_inbox_put(&in, &m));
                if (k > 0 || again) ASSERT(bc_inbox_next(&in, &len) == NULL);
            }
            for (int k = 0; k < 3 && !again; k++) {
                const u8 *got = bc_inbox_next(&in, &len);
                ASSERT(got != NULL);
                ASSERT_EQ_INT(1, len);
                ASSERT_EQ_INT((u8)(first + k), got[0]);
            }
        }
    }
}

TEST(inbox_puts_parts_together)
{
    static const int order[] = { 1, 2, 1, 0 };
    static bc_inbox_t in;
    u8 data[4];
    int len;
    memset(&in, 0, sizeof(in));

    bc_transport_msg_t m = numbered(data, 1, -1);
    ASSERT(bc_inbox_put(&in, &m));
    for (int i = 0; i < 4; i++) {
        ASSERT(bc_inbox_next(&in, &len) == NULL);
        m = numbered(data, 0, order[i]);
        ASSERT(bc_inbox_put(&in, &m));
    }
    const u8 *got = bc_inbox_next(&in, &len);
    ASSERT(got != NULL);
    ASSERT_EQ_INT(3, len);
    ASSERT(memcmp(got, "abc", 3) == 0);
    got = bc_inbox_next(&in, &len);
    ASSERT(got != NULL && len == 1 && got[0] == 1);
    ASSERT(bc_inbox_next(&in, &len) == NULL);
}

/* A message is sent when a packet has it as a message, not when its bytes turn up in
 * another message's body. */
TEST(only_a_message_of_its_own_counts_as_sent)
{
    static bc_reliable_queue_t q;
    const u8 payload[2] = { 0x2C, 7 };
    const bc_reliable_entry_t *e = bc_reliable_add(&q, BC_TRANSPORT_RELIABLE, payload, 2, 0);
    ASSERT(e != NULL);

    /* [direction][count], then an unreliable message that holds the whole of e */
    u8 pkt[64] = { 0x01, 1, BC_TRANSPORT_RELIABLE, 0, 0 };
    pkt[3] = (u8)(3 + e->len);
    memcpy(pkt + 5, e->data, (size_t)e->len);
    bc_reliable_on_wire(&q, pkt, 5 + e->len, 100);
    ASSERT(q.first->unsent);

    memcpy(pkt + 2, e->data, (size_t)e->len);
    bc_reliable_on_wire(&q, pkt, 2 + e->len, 200);
    ASSERT(!q.first->unsent);
    ASSERT_EQ_INT(200, (int)q.first->sent_ms);
    bc_reliable_clear(&q);
}

TEST(inbox_is_not_blocked_by_nonsense_or_by_being_full)
{
    static bc_inbox_t in;
    u8 data[4];
    int len, kept = 0;
    memset(&in, 0, sizeof(in));

    bc_transport_msg_t m = numbered(data, 0, 0);
    data[1] = 200;                          /* more parts than there can be */
    ASSERT(bc_inbox_put(&in, &m));
    ASSERT(bc_inbox_next(&in, &len) == NULL);
    ASSERT_EQ_INT(1, in.next);

    for (int seq = 2; seq < 2 * BC_INBOX_HELD; seq++) {
        m = numbered(data, seq, -1);
        if (bc_inbox_put(&in, &m)) kept++;
    }
    ASSERT_EQ_INT(BC_INBOX_HELD - BC_INBOX_RESERVED, kept);
    m = numbered(data, 1, -1);
    ASSERT(bc_inbox_put(&in, &m));
    for (int i = 0; i < kept + 1; i++) ASSERT(bc_inbox_next(&in, &len) != NULL);
    ASSERT(bc_inbox_next(&in, &len) == NULL);
}

/* The longest message still comes in when the store is as full as others may make it. */
TEST(inbox_takes_every_part_of_the_one_due_when_full)
{
    static bc_inbox_t in;
    u8 data[4];
    int len;
    memset(&in, 0, sizeof(in));

    bc_transport_msg_t m;
    for (int seq = 1; seq < BC_INBOX_HELD; seq++) {
        m = numbered(data, seq, -1);
        bc_inbox_put(&in, &m);
    }
    for (int part = 0; part < BC_INBOX_MAX_PARTS; part++) {
        m = numbered(data, 0, part);
        if (part == 0) data[1] = BC_INBOX_MAX_PARTS;
        ASSERT(bc_inbox_put(&in, &m));
    }
    ASSERT(bc_inbox_next(&in, &len) != NULL);
    ASSERT_EQ_INT(BC_INBOX_MAX_PARTS, len);
    ASSERT(bc_inbox_next(&in, &len) != NULL);
}

TEST(inbox_holds_what_piles_up_behind_a_lost_message)
{
    static bc_inbox_t in;
    u8 data[4];
    int len;
    memset(&in, 0, sizeof(in));

    /* A sender under loss was seen 313 ahead; the original holds them all. */
    for (int seq = 1; seq <= 400; seq++) {
        bc_transport_msg_t m = numbered(data, seq, -1);
        ASSERT(bc_inbox_put(&in, &m));
    }
    ASSERT(bc_inbox_next(&in, &len) == NULL);
    bc_transport_msg_t first = numbered(data, 0, -1);
    ASSERT(bc_inbox_put(&in, &first));
    for (int seq = 0; seq <= 400; seq++) {
        const u8 *got = bc_inbox_next(&in, &len);
        ASSERT(got != NULL);
        ASSERT_EQ((u8)seq, got[0]);
    }
    ASSERT(bc_inbox_next(&in, &len) == NULL);
}

/* A mod may keep its ships in many folders: all that a list can hold are looked at. */
TEST(as_many_folders_are_checked_as_the_list_can_hold)
{
    static bc_checksum_resp_t resp;
    static bc_manifest_dir_t dir;
    static bc_manifest_file_t files[BC_MANIFEST_MAX_SUBDIRS];
    static u8 buf[2000];
    memset(&dir, 0, sizeof(dir));
    dir.dir_name_hash = 0x55;
    dir.subdir_count = BC_MANIFEST_MAX_SUBDIRS;
    bc_buffer_t b;
    bc_buf_init(&b, buf, sizeof(buf));
    bc_buf_write_u8(&b, BC_OP_CHECKSUM_RESP);
    bc_buf_write_u8(&b, 2);
    bc_buf_write_u32(&b, 0x55);
    bc_buf_write_u16(&b, 0);
    bc_buf_write_u8(&b, BC_MANIFEST_MAX_SUBDIRS);
    for (u32 i = 0; i < BC_MANIFEST_MAX_SUBDIRS; i++) {
        files[i].name_hash = 1000 + i;
        files[i].content_hash = 2000 + i;
        dir.subdirs[i].name_hash = 100 + i;
        dir.subdirs[i].files = &files[i];
        dir.subdirs[i].file_count = 1;
        bc_buf_write_u32(&b, 100 + i);
    }
    for (u32 i = 0; i < BC_MANIFEST_MAX_SUBDIRS; i++) {
        bc_buf_write_u16(&b, 1);
        bc_buf_write_u32(&b, 1000 + i);
        bc_buf_write_u32(&b, 2000 + i);
        ASSERT(bc_buf_write_u8(&b, 0));
    }
    ASSERT(bc_checksum_response_parse(&resp, buf, (int)b.pos));
    ASSERT_EQ_INT(bc_checksum_response_validate(&resp, &dir), CHECKSUM_OK);
    files[BC_MANIFEST_MAX_SUBDIRS - 1].content_hash++;
    ASSERT_EQ_INT(bc_checksum_response_validate(&resp, &dir), CHECKSUM_FILE_MISMATCH);
}

/* With some 900 ship files a client's list is 7 KB, in 18 parts of the original's size. */
TEST(a_large_mods_list_of_files_comes_through)
{
    static bc_inbox_t in;
    static bc_checksum_resp_t resp;
    static u8 list[8000], part[18][420];
    int n = 0, len;
#define LIST_U32(v) do { u32 v_ = (v); memcpy(list + n, &v_, 4); n += 4; } while (0)
    list[n++] = BC_OP_CHECKSUM_RESP;
    list[n++] = 2;
    LIST_U32(0x1234);
    for (int folder = 0; folder < 2; folder++) {
        u16 files = folder ? 444 : 451;
        memcpy(list + n, &files, 2);
        n += 2;
        for (u32 i = 0; i < files; i++) { LIST_U32(i + 1); LIST_U32(i * 3); }
        list[n++] = folder ? 0 : 1;
        if (!folder) LIST_U32(0x77);
    }
#undef LIST_U32
    memset(&in, 0, sizeof(in));
    for (int i = 0, at = 0; i < 18; i++) {
        int head = i ? 1 : 2, room = 411 - head;
        if (room > n - at) room = n - at;
        bc_transport_msg_t m = numbered(part[i], 0, i);
        part[i][0] = (u8)i;
        if (!i) part[i][1] = 18;
        memcpy(part[i] + head, list + at, (size_t)room);
        at += room;
        m.payload_len = head + room;
        ASSERT(bc_inbox_put(&in, &m));
        ASSERT(i < 17 || at == n);
    }
    const u8 *got = bc_inbox_next(&in, &len);
    ASSERT(got != NULL);
    ASSERT_EQ_INT(len, n);
    ASSERT(memcmp(got, list, (size_t)n) == 0);
    ASSERT(bc_checksum_response_parse(&resp, got, len));
    ASSERT_EQ_INT(resp.file_count, 451);
    ASSERT_EQ_INT(resp.subdirs[0].data.file_count, 444);
    ASSERT_EQ(resp.subdirs[0].data.files[443].content_hash, 443 * 3);
}

TEST(inbox_of_a_sender_of_nonsense_stays_small_and_recovers)
{
    static bc_inbox_t in;
    u8 data[4];
    int len;
    memset(&in, 0, sizeof(in));

    /* Every part there can be and more, of one number that never gets its first. */
    for (int round = 0; round < 3; round++)
        for (int part = 1; part < 256; part++) {
            bc_transport_msg_t m = numbered(data, 0, part);
            data[0] = (u8)part;
            ASSERT(bc_inbox_put(&in, &m));
        }
    ASSERT_EQ_INT(BC_INBOX_MAX_PARTS - 1, in.used);

    /* Numbers taken and given back many times over, across the 16 bit wrap. */
    memset(&in, 0, sizeof(in));
    in.next = 65000;
    for (int round = 0; round < 10; round++) {
        u16 due = in.next;
        for (int i = 1; i < 2 * BC_INBOX_HELD; i++) {
            bc_transport_msg_t m = numbered(data, (u16)(due + i), -1);
            bc_inbox_put(&in, &m);
        }
        ASSERT_EQ_INT(BC_INBOX_HELD - BC_INBOX_RESERVED, in.used);
        bc_transport_msg_t m = numbered(data, due, -1);
        ASSERT(bc_inbox_put(&in, &m));
        int given = 0;
        while (bc_inbox_next(&in, &len)) given++;
        ASSERT_EQ_INT(BC_INBOX_HELD - BC_INBOX_RESERVED + 1, given);
        ASSERT_EQ_INT(0, in.used);
    }
}

/* === Transport wire format tests === */

TEST(transport_reliable_seq_wire_format)
{
    u8 pkt[64];
    u8 payload[] = { 0x20, 0x00 };  /* Checksum request round 0 */

    static const u16 numbers[] = { 0, 1, 255, 256, 0x1234, 0xFFFF };
    for (int i = 0; i < 6; i++) {
        int len = bc_transport_build_reliable(pkt, sizeof(pkt), payload, 2, numbers[i]);
        ASSERT(len > 0);
        ASSERT_EQ(pkt[0], BC_DIR_SERVER);
        ASSERT_EQ(pkt[1], 1);
        ASSERT_EQ(pkt[2], BC_TRANSPORT_RELIABLE);
        ASSERT_EQ(pkt[4], 0x80);  /* flags */
        ASSERT_EQ(pkt[5], numbers[i] & 0xFF);
        ASSERT_EQ(pkt[6], numbers[i] >> 8);

        ASSERT_EQ_INT(6, bc_transport_build_ack(pkt, sizeof(pkt), numbers[i], 0));
        ASSERT_EQ(pkt[3], numbers[i] & 0xFF);
        ASSERT_EQ(pkt[4], numbers[i] >> 8);
    }
}

TEST(transport_reliable_parse_round_trip)
{
    u8 pkt[64];
    u8 payload[] = { 0x21, 0x00 };  /* Checksum response */

    int len = bc_transport_build_reliable(pkt, sizeof(pkt), payload, 2, 0x0302);
    ASSERT(len > 0);

    /* Parse it back */
    bc_packet_t parsed;
    ASSERT(bc_transport_parse(pkt, len, &parsed));
    ASSERT_EQ_INT(parsed.msg_count, 1);
    ASSERT_EQ(parsed.msgs[0].type, BC_TRANSPORT_RELIABLE);
    ASSERT_EQ_INT(parsed.msgs[0].seq, 0x0302);
    ASSERT_EQ_INT(parsed.msgs[0].payload_len, 2);
    ASSERT_EQ(parsed.msgs[0].payload[0], 0x21);
}

TEST(transport_ack_round_trip)
{
    u8 pkt[16];

    int len = bc_transport_build_ack(pkt, sizeof(pkt), 0x0302, 0x00);
    ASSERT_EQ_INT(len, 6);

    /* Parse it back */
    bc_packet_t parsed;
    ASSERT(bc_transport_parse(pkt, len, &parsed));
    ASSERT_EQ_INT(parsed.msg_count, 1);
    ASSERT_EQ(parsed.msgs[0].type, BC_TRANSPORT_ACK);
    ASSERT_EQ_INT(parsed.msgs[0].seq, 0x0302);
}

/* === Outbox tests === */

TEST(outbox_single_unreliable)
{
    bc_outbox_t outbox;
    bc_outbox_init(&outbox);

    u8 payload[] = { 0x1C, 0x01, 0x02 };  /* StateUpdate */
    ASSERT(bc_outbox_add_unreliable(&outbox, payload, 3));
    ASSERT(bc_outbox_pending(&outbox));

    u8 pkt[BC_MAX_PACKET_SIZE];
    int len = bc_outbox_flush_to_buf(&outbox, pkt, sizeof(pkt));
    ASSERT(len > 0);

    /* Parse back */
    bc_packet_t parsed;
    ASSERT(bc_transport_parse(pkt, len, &parsed));
    ASSERT_EQ(parsed.direction, BC_DIR_SERVER);
    ASSERT_EQ_INT(parsed.msg_count, 1);
    ASSERT_EQ(parsed.msgs[0].type, BC_TRANSPORT_RELIABLE);  /* 0x32 with flags=0x00 = unreliable */
    ASSERT_EQ(parsed.msgs[0].flags, 0x00);
    ASSERT_EQ_INT(parsed.msgs[0].payload_len, 3);
    ASSERT_EQ(parsed.msgs[0].payload[0], 0x1C);
}

TEST(outbox_multi_message)
{
    bc_outbox_t outbox;
    bc_outbox_init(&outbox);

    /* Add unreliable */
    u8 unreliable[] = { 0x1C, 0xAA };
    ASSERT(bc_outbox_add_unreliable(&outbox, unreliable, 2));

    /* Add reliable */
    u8 reliable[] = { 0x00, 0x01 };
    ASSERT(bc_outbox_add_reliable(&outbox, reliable, 2, 5));

    /* Add ACK (stock dedi uses flags=0x00 for standard ACKs) */
    ASSERT(bc_outbox_add_ack(&outbox, 0x0300, 0x00));

    u8 pkt[BC_MAX_PACKET_SIZE];
    int len = bc_outbox_flush_to_buf(&outbox, pkt, sizeof(pkt));
    ASSERT(len > 0);

    /* Parse back */
    bc_packet_t parsed;
    ASSERT(bc_transport_parse(pkt, len, &parsed));
    ASSERT_EQ_INT(parsed.msg_count, 3);

    /* Message 0: unreliable (type 0x32 flags=0x00) */
    ASSERT_EQ(parsed.msgs[0].type, BC_TRANSPORT_RELIABLE);
    ASSERT_EQ(parsed.msgs[0].flags, 0x00);
    ASSERT_EQ_INT(parsed.msgs[0].payload_len, 2);

    /* Message 1: reliable with seq=5 */
    ASSERT_EQ(parsed.msgs[1].type, BC_TRANSPORT_RELIABLE);
    ASSERT_EQ_INT(parsed.msgs[1].payload_len, 2);
    ASSERT_EQ(parsed.msgs[1].payload[0], 0x00);
    ASSERT_EQ_INT(parsed.msgs[1].seq, 5);

    /* Message 2: ACK */
    ASSERT_EQ(parsed.msgs[2].type, BC_TRANSPORT_ACK);
    ASSERT_EQ_INT(parsed.msgs[2].seq, 0x0300);
    ASSERT_EQ(parsed.msgs[2].flags, 0x00);
}

TEST(outbox_overflow)
{
    bc_outbox_t outbox;
    bc_outbox_init(&outbox);

    /* Fill outbox with large unreliable messages until it's full */
    u8 big_payload[200];
    memset(big_payload, 0xAA, sizeof(big_payload));

    /* 200 + 3 header = 203 per message. With 2 byte packet header, ~2.5 messages fit */
    ASSERT(bc_outbox_add_unreliable(&outbox, big_payload, 200));
    ASSERT(bc_outbox_add_unreliable(&outbox, big_payload, 200));
    /* Third should fail (2 + 203 + 203 + 203 = 611 > 512) */
    ASSERT(!bc_outbox_add_unreliable(&outbox, big_payload, 200));

    /* But a small one should still fit */
    u8 small[] = { 0x01 };
    ASSERT(bc_outbox_add_unreliable(&outbox, small, 1));
}

TEST(outbox_flush_resets_for_retry)
{
    /* After bc_outbox_flush_to_buf the outbox is empty and a fresh add
     * succeeds -- this is the flush-and-retry contract that bc_queue_reliable
     * and bc_queue_unreliable depend on */
    bc_outbox_t outbox;
    bc_outbox_init(&outbox);

    /* Fill outbox with two large messages */
    u8 payload[200];
    memset(payload, 0xAA, sizeof(payload));
    ASSERT(bc_outbox_add_unreliable(&outbox, payload, 200));
    ASSERT(bc_outbox_add_unreliable(&outbox, payload, 200));
    ASSERT(!bc_outbox_add_unreliable(&outbox, payload, 200));  /* now full */

    /* Flush */
    u8 pkt[BC_MAX_PACKET_SIZE];
    int len = bc_outbox_flush_to_buf(&outbox, pkt, sizeof(pkt));
    ASSERT(len > 0);
    ASSERT(!bc_outbox_pending(&outbox));  /* outbox is now empty */

    /* Retry add must now succeed */
    ASSERT(bc_outbox_add_unreliable(&outbox, payload, 200));
}

TEST(outbox_message_over_255_bytes)
{
    /* The length takes 13 bits. Only the packet, 512 bytes, sets a limit. */
    bc_outbox_t outbox;
    u8 big[512], pkt[BC_MAX_PACKET_SIZE];
    bc_packet_t parsed;
    memset(big, 0xBB, sizeof(big));

    bc_outbox_init(&outbox);
    ASSERT(!bc_outbox_add_unreliable(&outbox, big, 508));
    ASSERT(bc_outbox_add_unreliable(&outbox, big, 507));
    int n = bc_outbox_flush_to_buf(&outbox, pkt, sizeof(pkt));
    ASSERT(bc_transport_parse(pkt, n, &parsed));
    ASSERT_EQ_INT(parsed.msgs[0].payload_len, 507);
    ASSERT_EQ(parsed.msgs[0].flags & 0x80, 0);

    ASSERT(!bc_outbox_add_reliable(&outbox, big, 506, 0));
    ASSERT(bc_outbox_add_reliable(&outbox, big, 253, 0x0102));
    n = bc_outbox_flush_to_buf(&outbox, pkt, sizeof(pkt));
    ASSERT(bc_transport_parse(pkt, n, &parsed));
    ASSERT_EQ_INT(parsed.msgs[0].payload_len, 253);
    ASSERT_EQ(parsed.msgs[0].seq, 0x0102);
}

TEST(outbox_empty_flush)
{
    bc_outbox_t outbox;
    bc_outbox_init(&outbox);

    u8 pkt[BC_MAX_PACKET_SIZE];
    int len = bc_outbox_flush_to_buf(&outbox, pkt, sizeof(pkt));
    ASSERT_EQ_INT(len, 0);
    ASSERT(!bc_outbox_pending(&outbox));
}

TEST(outbox_reliable_seq_format)
{
    bc_outbox_t outbox;
    bc_outbox_init(&outbox);

    u8 payload[] = { 0x20, 0x00 };  /* Checksum request */
    ASSERT(bc_outbox_add_reliable(&outbox, payload, 2, 7));

    u8 pkt[BC_MAX_PACKET_SIZE];
    int len = bc_outbox_flush_to_buf(&outbox, pkt, sizeof(pkt));
    ASSERT(len > 0);

    /* Parse and verify seq wire format */
    bc_packet_t parsed;
    ASSERT(bc_transport_parse(pkt, len, &parsed));
    ASSERT_EQ_INT(parsed.msg_count, 1);
    ASSERT_EQ(parsed.msgs[0].type, BC_TRANSPORT_RELIABLE);
    ASSERT_EQ_INT(parsed.msgs[0].seq, 7);
    ASSERT_EQ(parsed.msgs[0].flags, 0x80);
    ASSERT_EQ_INT(parsed.msgs[0].payload_len, 2);
    ASSERT_EQ(parsed.msgs[0].payload[0], 0x20);
}

TEST(outbox_keepalive)
{
    bc_outbox_t outbox;
    bc_outbox_init(&outbox);

    ASSERT(bc_outbox_add_keepalive(&outbox));

    u8 pkt[BC_MAX_PACKET_SIZE];
    int len = bc_outbox_flush_to_buf(&outbox, pkt, sizeof(pkt));
    ASSERT(len > 0);

    /* One byte, as an original game sends. A bare [0x00][0x02] crashes one. */
    ASSERT_EQ_INT(len, 3);
    bc_packet_t parsed;
    ASSERT(bc_transport_parse(pkt, len, &parsed));
    ASSERT_EQ_INT(parsed.msg_count, 1);
    ASSERT_EQ(parsed.msgs[0].type, BC_TRANSPORT_NOTHING);
    ASSERT_EQ_INT(parsed.msgs[0].payload_len, 0);
}

TEST(outbox_keepalive_echo)
{
    /* Simulate the stock dedi behavior: echo the client's 20-byte identity
     * payload back as a type 0x00 keepalive.  The payload contains
     * [flags:1][?:2][slot:1][ip:4][name_utf16le:12] = 20 bytes.
     * On the wire: [0x00][totalLen=22][payload...]. */
    u8 client_payload[20] = {
        0x00,                   /* flags */
        0x00, 0x00,             /* unknown */
        0x02,                   /* slot */
        0xC0, 0xA8, 0x01, 0x64, /* IP 192.168.1.100 */
        'T', 0, 'e', 0, 's', 0, 't', 0, 0, 0, 0, 0  /* "Test" UTF-16LE + null */
    };

    bc_outbox_t outbox;
    bc_outbox_init(&outbox);

    ASSERT(bc_outbox_add_keepalive_data(&outbox, client_payload, 20));

    u8 pkt[BC_MAX_PACKET_SIZE];
    int len = bc_outbox_flush_to_buf(&outbox, pkt, sizeof(pkt));
    ASSERT(len == 24);  /* 2 pkt header + 2 keepalive header + 20 payload */

    /* Parse back: should be a single type 0x00 message with the payload */
    bc_packet_t parsed;
    ASSERT(bc_transport_parse(pkt, len, &parsed));
    ASSERT_EQ_INT(parsed.msg_count, 1);
    ASSERT_EQ(parsed.msgs[0].type, BC_TRANSPORT_KEEPALIVE);
    ASSERT_EQ_INT(parsed.msgs[0].payload_len, 20);

    /* Verify the payload matches what the client sent */
    ASSERT(memcmp(parsed.msgs[0].payload, client_payload, 20) == 0);
}

/* === Direction byte tests === */

TEST(direction_byte_client_encoding)
{
    /* Client direction byte = BC_DIR_CLIENT + slot_index */
    ASSERT_EQ(BC_DIR_CLIENT + 0, 0x02);
    ASSERT_EQ(BC_DIR_CLIENT + 1, 0x03);
    ASSERT_EQ(BC_DIR_CLIENT + 2, 0x04);
    ASSERT_EQ(BC_DIR_CLIENT + 3, 0x05);
    ASSERT_EQ(BC_DIR_CLIENT + 4, 0x06);
    ASSERT_EQ(BC_DIR_CLIENT + 5, 0x07);
}

/* === 5th checksum round tests === */

TEST(checksum_round_0xff_build)
{
    u8 buf[64];
    int len = bc_checksum_request_final_build(buf, sizeof(buf));
    ASSERT(len > 2);  /* Full request, not minimal */

    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)len);

    u8 opcode;
    ASSERT(bc_buf_read_u8(&b, &opcode));
    ASSERT_EQ(opcode, BC_OP_CHECKSUM_REQ);

    u8 idx;
    ASSERT(bc_buf_read_u8(&b, &idx));
    ASSERT_EQ(idx, 0xFF);

    /* Directory: "Scripts/Multiplayer" (capital S) */
    u16 dir_len;
    ASSERT(bc_buf_read_u16(&b, &dir_len));
    ASSERT_EQ_INT(dir_len, 19);
    u8 dir[64];
    ASSERT(bc_buf_read_bytes(&b, dir, dir_len));
    ASSERT(memcmp(dir, "Scripts/Multiplayer", 19) == 0);

    /* Filter: "*.pyc" */
    u16 filt_len;
    ASSERT(bc_buf_read_u16(&b, &filt_len));
    ASSERT_EQ_INT(filt_len, 5);
    u8 filt[64];
    ASSERT(bc_buf_read_bytes(&b, filt, filt_len));
    ASSERT(memcmp(filt, "*.pyc", 5) == 0);

    /* Recursive: true */
    bool recursive;
    ASSERT(bc_buf_read_bit(&b, &recursive));
    ASSERT(recursive == true);
}

/* === Run all tests === */

TEST_MAIN_BEGIN()
    /* Cipher */
    RUN(cipher_round_trip);
    RUN(cipher_byte0_preserved);
    RUN(cipher_not_simple_xor);
    RUN(cipher_short_packets);
    RUN(cipher_per_packet_reset);

    /* Buffer */
    RUN(buffer_write_read_u8);
    RUN(buffer_write_read_u16);
    RUN(buffer_write_read_i32);
    RUN(buffer_write_read_i32_negative);
    RUN(buffer_write_read_f32);
    RUN(buffer_write_read_bytes);
    RUN(buffer_overflow_protection);
    RUN(buffer_remaining);
    RUN(buffer_bit_packing_single);
    RUN(buffer_bit_packing_single_false);
    RUN(buffer_bit_packing_two_bits);
    RUN(buffer_settings_packet_bits);
    RUN(buffer_settings_three_bits_wire_format);
    RUN(buffer_alloc_free);

    /* CompressedFloat16 */
    RUN(cf16_zero);
    RUN(cf16_small_positive);
    RUN(cf16_medium_value);
    RUN(cf16_large_value);
    RUN(cf16_negative);
    RUN(cf16_sign_bit);
    RUN(cf16_buffer_round_trip);

    /* CompressedVector3 */
    RUN(cv3_unit_x);
    RUN(cv3_diagonal);
    RUN(cv3_zero_vector);

    /* CompressedVector4 */
    RUN(cv3_is_stretched_back_to_length_one);
    RUN(cv4_is_not_stretched);
    RUN(cv4_simple);
    RUN(cv4_diagonal);
    RUN(cv4_zero);

    /* Handshake: Checksum requests */
    RUN(checksum_request_round0);
    RUN(checksum_request_round2_recursive);
    RUN(checksum_request_invalid_round);
    RUN(checksum_request_all_rounds);

    /* Handshake: Settings */
    RUN(settings_build_basic);
    RUN(settings_build_different_values);

    /* Handshake: GameInit */
    RUN(gameinit_build);
    RUN(gameinit_build_too_small);

    /* MissionInit */
    RUN(mission_init_no_limits);
    RUN(mission_init_with_limits);
    RUN(mission_init_too_small);

    /* Checksum response */
    RUN(checksum_resp_parse_round0);
    RUN(checksum_resp_validate_ok);
    RUN(checksum_resp_validate_content_mismatch);
    RUN(checksum_resp_validate_dir_mismatch);
    RUN(checksum_resp_validate_file_missing);
    RUN(checksum_resp_parse_depth_limit);

    /* Fragment reassembly -- error paths */
    RUN(inbox_gives_each_message_once_and_in_order);
    RUN(inbox_puts_parts_together);
    RUN(only_a_message_of_its_own_counts_as_sent);
    RUN(inbox_is_not_blocked_by_nonsense_or_by_being_full);
    RUN(inbox_takes_every_part_of_the_one_due_when_full);
    RUN(inbox_holds_what_piles_up_behind_a_lost_message);
    RUN(as_many_folders_are_checked_as_the_list_can_hold);
    RUN(a_large_mods_list_of_files_comes_through);
    RUN(inbox_of_a_sender_of_nonsense_stays_small_and_recovers);

    /* UICollisionSetting */
    RUN(ui_collision_build);

    /* BootPlayer and disconnect */
    RUN(file_refusals_name_the_file_or_the_version);
    RUN(delete_player_build);

    /* Reliable delivery */
    RUN(reliable_queue_outlasts_a_silent_player);
    RUN(reliable_queue_full_uses_no_number);
    RUN(reliable_long_message_goes_in_parts);
    RUN(reliable_add_and_ack);
    RUN(boot_message_format);
    RUN(reliable_retransmit_spacing);

    /* Transport wire format */
    RUN(transport_reliable_seq_wire_format);
    RUN(transport_reliable_parse_round_trip);
    RUN(transport_ack_round_trip);

    /* Outbox */
    RUN(outbox_single_unreliable);
    RUN(outbox_multi_message);
    RUN(outbox_overflow);
    RUN(outbox_flush_resets_for_retry);
    RUN(outbox_message_over_255_bytes);
    RUN(outbox_empty_flush);
    RUN(outbox_reliable_seq_format);
    RUN(outbox_keepalive);
    RUN(outbox_keepalive_echo);

    /* Shutdown notify */

    /* Direction byte */
    RUN(direction_byte_client_encoding);

    /* 5th checksum round */
    RUN(checksum_round_0xff_build);
TEST_MAIN_END()
