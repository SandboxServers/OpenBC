/*
 * test_stock_client_packets.c -- packets from real game clients, read back by
 * the reference decoder and by the server's own parsers.
 *
 * The reference decoder judges the server in test_world_convergence.c. Here
 * real traffic judges the decoder.
 */

#include "test_util.h"
#include "bot/world_view.h"
#include "stock_packets.h"
#include "openbc/buffer.h"
#include "openbc/game_events.h"

#include <math.h>

static f32 dist3(const f32 *a, const f32 *b)
{
    f32 x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

TEST(every_packet_decodes)
{
    static rc_world_t w;
    sp_packet_t p;
    bool bad = false;
    int updates = 0, session = 0;
    FILE *fp = fopen(SP_FILE, "r");
    ASSERT(fp != NULL);
    while (sp_next(fp, &p, &bad)) {
        if (p.session != session) {
            ASSERT_EQ_INT(w.malformed, 0);
            ASSERT_EQ_INT(w.orphan_updates, 0);
            memset(&w, 0, sizeof(w));
            session = p.session;
        }
        rc_on_message(&w, p.data, p.len);
        updates += p.data[0] == 0x1C;
    }
    fclose(fp);
    ASSERT(!bad);
    ASSERT_EQ_INT(w.malformed, 0);
    ASSERT_EQ_INT(w.orphan_updates, 0);
    ASSERT_EQ_INT(updates, 1071);
}

/* Shortly after an offset, the client sends its absolute position again. The two
 * must nearly agree. If offsets were added to each other instead of to the last
 * absolute position, the typical gap would be 15 units or more. */
TEST(offsets_lead_to_the_next_absolute_position)
{
    static rc_world_t w;
    sp_packet_t p;
    bool bad = false;
    int compared = 0, session = 0;
    f32 last_offset_time = 0.0f;
    i32 last_id = 0;
    f32 worst = 0.0f;
    FILE *fp = fopen(SP_FILE, "r");
    ASSERT(fp != NULL);
    while (sp_next(fp, &p, &bad)) {
        if (p.session != session) { memset(&w, 0, sizeof(w)); session = p.session; last_id = 0; }
        bc_state_update_t su;
        bool is_update = bc_parse_state_update(p.data, p.len, &su);
        f32 before[3] = { 0.0f, 0.0f, 0.0f };
        const rc_ship_t *s = is_update ? rc_find_ship(&w, su.object_id) : NULL;
        if (s) memcpy(before, s->pos, sizeof(before));
        rc_on_message(&w, p.data, p.len);
        if (!s) continue;
        if ((su.dirty & 0x01) && last_id == su.object_id &&
            su.game_time - last_offset_time < 0.5f) {
            f32 gap = dist3(before, s->pos);
            if (gap > worst) worst = gap;
            compared++;
        }
        if (su.dirty & 0x01) last_id = 0;
        else if (su.dirty & 0x02) { last_id = su.object_id; last_offset_time = su.game_time; }
    }
    fclose(fp);
    ASSERT(!bad);
    ASSERT(compared > 50);
    ASSERT(worst < 1.5f);
}

TEST(server_parser_agrees_with_reference)
{
    static rc_world_t w;
    sp_packet_t p;
    bool bad = false;
    int session = 0, hits = 0, shots = 0, cloak_bits = 0;
    FILE *fp = fopen(SP_FILE, "r");
    ASSERT(fp != NULL);
    while (sp_next(fp, &p, &bad)) {
        if (p.session != session) { memset(&w, 0, sizeof(w)); session = p.session; }
        rc_on_message(&w, p.data, p.len);
        if (p.data[0] == 0x15) {
            bc_collision_event_t ev;
            ASSERT(bc_parse_collision_effect(p.data, p.len, &ev));
            ASSERT(ev.contact_count >= 1 && ev.contact_count <= 2);
            ASSERT(rc_find_ship(&w, ev.target_object_id) != NULL);
            hits++;
        } else if (p.data[0] == 0x1A) {
            bc_pulse_event_t ev;
            ASSERT(bc_parse_pulse_fire(p.data, p.len, &ev));
            shots++;
        } else if (p.data[0] == 0x19) {
            bc_torpedo_event_t ev;
            ASSERT(bc_parse_torpedo_fire(p.data, p.len, &ev));
            ASSERT(ev.has_target == (p.len == 18));
            shots++;
        } else if (p.data[0] == 0x1C) {
            bc_state_update_t su;
            ASSERT(bc_parse_state_update(p.data, p.len, &su));
            const rc_ship_t *s = rc_find_ship(&w, su.object_id);
            ASSERT(s != NULL);
            f32 fwd[3] = { su.fwd_x, su.fwd_y, su.fwd_z };
            f32 up[3] = { su.up_x, su.up_y, su.up_z };
            f32 abs_pos[3] = { su.pos_x, su.pos_y, su.pos_z };
            f32 off_pos[3] = { s->base[0] + su.delta_x, s->base[1] + su.delta_y,
                               s->base[2] + su.delta_z };
            if (su.dirty & 0x01) ASSERT(dist3(abs_pos, s->pos) < 0.001f);
            if (su.dirty & 0x02) ASSERT(dist3(off_pos, s->pos) < 0.01f);
            if (su.dirty & 0x04) ASSERT(dist3(fwd, s->fwd) < 0.001f);
            if (su.dirty & 0x08) ASSERT(dist3(up, s->up) < 0.001f);
            if (su.dirty & 0x10) ASSERT(fabsf(su.speed - s->speed) < 0.01f);
            ASSERT(su.has_cloak == ((su.dirty & 0x40) != 0));
            if (su.has_cloak) {
                /* A Bird of Prey that never cloaked. */
                ASSERT_EQ_INT(s->species, 6);
                ASSERT(!su.cloaked);
                ASSERT_EQ_INT(s->cloak_bit, 0);
                cloak_bits++;
            }
        }
    }
    fclose(fp);
    ASSERT(!bad);
    ASSERT_EQ_INT(hits, 12);
    ASSERT_EQ_INT(shots, 19);
    ASSERT_EQ_INT(cloak_bits, 28);
}

/* The offset in a state update is only scaled by its length, not stretched. */
TEST(an_offset_is_not_stretched)
{
    static rc_world_t w;
    u8 msg[15] = { 0x1C, 7, 0, 0, 0, 0, 0, 0, 0, 0x02, 127, 127, 0, 0, 0 };
    bc_buffer_t buf;
    bc_buf_init(&buf, msg + 13, 2);
    ASSERT(bc_buf_write_cf16(&buf, 10.0f));
    w.ships[0].present = true;
    w.ships[0].id = 7;
    rc_on_message(&w, msg, sizeof(msg));
    ASSERT(fabsf(w.ships[0].pos[0] - 10.0f) < 0.01f);
    ASSERT(fabsf(w.ships[0].pos[1] - 10.0f) < 0.01f);
}

TEST_MAIN_BEGIN()
    RUN(an_offset_is_not_stretched);
    RUN(every_packet_decodes);
    RUN(offsets_lead_to_the_next_absolute_position);
    RUN(server_parser_agrees_with_reference);
TEST_MAIN_END()
