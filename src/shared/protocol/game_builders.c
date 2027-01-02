#include "openbc/game_builders.h"
#include "openbc/buffer.h"
#include "openbc/opcodes.h"
#include <math.h>
#include <string.h>

/* Object ID formula:
 * base=0x3FFFFFFF, each slot owns 2^18 (0x40000) consecutive IDs.
 * sub_index selects within the slot's range (0 = primary ship). */
i32 bc_make_object_id(int player_slot, int sub_index)
{
    return (i32)(0x3FFFFFFF + (u32)player_slot * 0x40000 + (u32)sub_index);
}

i32 bc_make_ship_id(int player_slot)
{
    return bc_make_object_id(player_slot, 0);
}

i32 bc_ship_number(int seat, i32 first, int lives, i32 step)
{
    const i32 base = bc_make_ship_id(seat);
    i32 at = (first ? first - base : 0) + lives * step;
    /* Not to the very first again: the seat's ship of that number may still be there. */
    if (at >= BC_SHIP_NUMBERS_END) at = step + (at - step) % (BC_SHIP_NUMBERS_END - step);
    return base + at;
}

int bc_build_object_create_team(u8 *buf, int buf_size,
                                 u8 owner_slot, u8 team_id,
                                 const u8 *ship_data, int ship_data_len)
{
    /* Wire: [0x03][owner:u8][team:u8][ship_blob...] */
    int total = 3 + ship_data_len;
    if (ship_data_len < 0 || total > buf_size) return -1;

    buf[0] = BC_OP_OBJ_CREATE_TEAM;
    buf[1] = owner_slot;
    buf[2] = team_id;
    memcpy(buf + 3, ship_data, (size_t)ship_data_len);

    return total;
}

int bc_build_torpedo_fire(u8 *buf, int buf_size,
                           i32 tube_id, u8 player_id,
                           f32 vx, f32 vy, f32 vz,
                           bool has_target, i32 target_id,
                           bc_hull_point_t aim)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_TORPEDO_FIRE)) return -1;
    if (!bc_buf_write_i32(&b, tube_id)) return -1;
    if (!bc_buf_write_u8(&b, player_id)) return -1;

    /* Bit 0 is set in every torpedo captured from a stock client. */
    u8 flags = has_target ? 0x01 : 0x01 | BC_TORPEDO_NO_TARGET;
    if (!bc_buf_write_u8(&b, flags)) return -1;
    if (!bc_buf_write_cv3(&b, vx, vy, vz)) return -1;

    if (has_target) {
        if (!bc_buf_write_i32(&b, target_id)) return -1;
        if (!bc_buf_write_u8(&b, (u8)aim.dir_x)) return -1;
        if (!bc_buf_write_u8(&b, (u8)aim.dir_y)) return -1;
        if (!bc_buf_write_u8(&b, (u8)aim.dir_z)) return -1;
        if (!bc_buf_write_u8(&b, aim.distance)) return -1;
    }

    return (int)b.pos;
}

int bc_build_pulse_fire(u8 *buf, int buf_size,
                        i32 shooter_id, u8 flags,
                        f32 dx, f32 dy, f32 dz,
                        bool has_target, i32 target_id)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_PULSE_FIRE)) return -1;
    if (!bc_buf_write_i32(&b, shooter_id)) return -1;
    if (!bc_buf_write_u8(&b, flags)) return -1;
    if (!bc_buf_write_cv3(&b, dx, dy, dz)) return -1;

    /* bit 1 = hasSecondaryObject (extra i32 follows).
     * bit 0 = hasShieldEffect (visual only, caller controls via flags). */
    u8 more_flags = has_target ? 0x02 : 0x00;
    if (!bc_buf_write_u8(&b, more_flags)) return -1;

    if (has_target) {
        if (!bc_buf_write_i32(&b, target_id)) return -1;
    }

    return (int)b.pos;
}

int bc_build_explosion(u8 *buf, int buf_size,
                        i32 object_id,
                        f32 ix, f32 iy, f32 iz,
                        f32 damage, f32 radius)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_HULL_HOLE)) return -1;
    if (!bc_buf_write_i32(&b, object_id)) return -1;
    if (!bc_buf_write_cv4(&b, ix, iy, iz)) return -1;
    if (!bc_buf_write_cf16(&b, radius)) return -1;
    if (!bc_buf_write_cf16(&b, damage)) return -1;

    return (int)b.pos;
}

int bc_build_destroy_obj(u8 *buf, int buf_size, i32 object_id)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_DESTROY_OBJ)) return -1;
    if (!bc_buf_write_i32(&b, object_id)) return -1;

    return (int)b.pos;
}

int bc_build_verify_object(u8 *buf, int buf_size, i32 object_id)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_VERIFY_OBJECT)) return -1;
    if (!bc_buf_write_i32(&b, object_id)) return -1;

    return (int)b.pos;
}

int bc_build_enter_set(u8 *buf, int buf_size, i32 object_id, const char *set_name)
{
    /* Wire: [0x1F][obj:i32][len:i32][name:bytes][0x00], len with the 0x00 counted */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    int name_len = (int)strlen(set_name);

    if (!bc_buf_write_u8(&b, BC_OP_ENTER_SET)) return -1;
    if (!bc_buf_write_i32(&b, object_id)) return -1;
    if (!bc_buf_write_i32(&b, (i32)name_len + 1)) return -1;
    if (name_len > 0) {
        if (!bc_buf_write_bytes(&b, (const u8 *)set_name, (size_t)name_len))
            return -1;
    }
    if (!bc_buf_write_u8(&b, 0x00)) return -1;

    return (int)b.pos;
}

int bc_build_chat(u8 *buf, int buf_size,
                   i32 sender_id, bool team, const char *message)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    u8 opcode = team ? BC_MSG_TEAM_CHAT : BC_MSG_CHAT;
    if (!bc_buf_write_u8(&b, opcode)) return -1;
    if (!bc_buf_write_i32(&b, sender_id)) return -1;
    if (!bc_buf_write_u16(&b, (u16)strlen(message))) return -1;
    if (!bc_buf_write_bytes(&b, (const u8 *)message, strlen(message)))
        return -1;

    return (int)b.pos;
}

int bc_build_score_change(u8 *buf, int buf_size,
                           i32 killer_id, i32 killer_kills, i32 killer_score,
                           i32 victim_id, i32 victim_deaths,
                           const bc_score_entry_t *extra, int extra_count)
{
    /* Wire format (from stock MissionShared.py SendScoreChangeMessage):
     *   [0x36][killer_id:i32]
     *   [if killer_id != 0: kills:i32, killer_score:i32]
     *   [victim_id:i32][deaths:i32]
     *   [update_count:u8][{player_id:i32, score:i32}...]
     * IDs are network player IDs (GetNetID()/wire_slot), not object IDs.
     */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_MSG_SCORE_CHANGE)) return -1;
    if (!bc_buf_write_i32(&b, killer_id)) return -1;

    if (killer_id != 0) {
        if (!bc_buf_write_i32(&b, killer_kills)) return -1;
        if (!bc_buf_write_i32(&b, killer_score)) return -1;
    }

    if (!bc_buf_write_i32(&b, victim_id)) return -1;
    if (!bc_buf_write_i32(&b, victim_deaths)) return -1;
    if (!bc_buf_write_u8(&b, (u8)extra_count)) return -1;

    for (int i = 0; i < extra_count; i++) {
        if (!bc_buf_write_i32(&b, extra[i].player_id)) return -1;
        if (!bc_buf_write_i32(&b, extra[i].score)) return -1;
    }

    return (int)b.pos;
}

int bc_build_team_message(u8 *buf, int buf_size, i32 player_id, u8 team_id)
{
    /* Wire: [0x41][player_id:i32][team_id:u8] */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_MSG_TEAM_MESSAGE)) return -1;
    if (!bc_buf_write_i32(&b, player_id)) return -1;
    if (!bc_buf_write_u8(&b, team_id)) return -1;

    return (int)b.pos;
}

int bc_build_end_game(u8 *buf, int buf_size, i32 reason)
{
    /* Wire format (from stock MissionShared.py ReceiveEndGameMessage):
     *   [0x38][reason:i32]
     * reason: 0=over, 1=time_up, 2=frag_limit, 3=score_limit */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_MSG_END_GAME)) return -1;
    if (!bc_buf_write_i32(&b, reason)) return -1;

    return (int)b.pos;
}

int bc_build_restart_game(u8 *buf, int buf_size)
{
    if (buf_size < 1) return -1;
    buf[0] = BC_MSG_RESTART;
    return 1;
}

int bc_build_python_subsystem_event(u8 *buf, int buf_size,
                                     i32 event_type,
                                     i32 source_obj_id,
                                     i32 dest_obj_id)
{
    /* Wire: [0x06][factory=0x101:i32][event_type:i32][source:i32][dest:i32]
     * 17 bytes total. */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_PYTHON_EVENT)) return -1;
    if (!bc_buf_write_i32(&b, BC_FACTORY_SUBSYSTEM_EVENT)) return -1;
    if (!bc_buf_write_i32(&b, event_type)) return -1;
    if (!bc_buf_write_i32(&b, source_obj_id)) return -1;
    if (!bc_buf_write_i32(&b, dest_obj_id)) return -1;

    return (int)b.pos;
}

int bc_build_system_switch(u8 *buf, int buf_size, i32 system_id, bool on)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_SUBSYS_STATUS)) return -1;
    if (!bc_buf_write_i32(&b, BC_FACTORY_SUBSYSTEM_CONTROL_EVENT)) return -1;
    if (!bc_buf_write_i32(&b, BC_EVENT_SUBSYSTEM_STATE_CHANGED)) return -1;
    if (!bc_buf_write_i32(&b, 0)) return -1;
    if (!bc_buf_write_i32(&b, system_id)) return -1;
    if (!bc_buf_write_u8(&b, on ? 1 : 0)) return -1;

    return (int)b.pos;
}

int bc_build_start_firing(u8 *buf, int buf_size, i32 weapon_id, i32 target_id)
{
    return bc_build_start_firing_at(buf, buf_size, weapon_id, target_id, (bc_hull_point_t){ 0, 0, 0, 0 });
}

int bc_build_start_firing_at(u8 *buf, int buf_size, i32 weapon_id, i32 target_id, bc_hull_point_t aim)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_START_FIRING)) return -1;
    if (!bc_buf_write_i32(&b, BC_FACTORY_START_FIRING_EVENT)) return -1;
    if (!bc_buf_write_i32(&b, BC_EVENT_START_FIRING_NOTIFY)) return -1;
    if (!bc_buf_write_i32(&b, 0)) return -1;
    if (!bc_buf_write_i32(&b, weapon_id)) return -1;
    if (!bc_buf_write_i32(&b, target_id)) return -1;
    if (!bc_buf_write_u8(&b, (u8)aim.dir_x)) return -1;
    if (!bc_buf_write_u8(&b, (u8)aim.dir_y)) return -1;
    if (!bc_buf_write_u8(&b, (u8)aim.dir_z)) return -1;
    if (!bc_buf_write_u8(&b, aim.distance)) return -1;

    return (int)b.pos;
}

int bc_build_torpedo_type(u8 *buf, int buf_size, i32 system_id, u8 slot)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_TORP_TYPE_CHANGE)) return -1;
    if (!bc_buf_write_i32(&b, BC_FACTORY_CHAR_EVENT)) return -1;
    if (!bc_buf_write_i32(&b, BC_EVENT_TORP_TYPE_CHANGE)) return -1;
    if (!bc_buf_write_i32(&b, system_id)) return -1;
    if (!bc_buf_write_i32(&b, system_id)) return -1;
    if (!bc_buf_write_u8(&b, slot)) return -1;

    return (int)b.pos;
}

int bc_build_stop_firing(u8 *buf, int buf_size, i32 weapon_id)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_STOP_FIRING)) return -1;
    if (!bc_buf_write_i32(&b, BC_FACTORY_SUBSYSTEM_EVENT)) return -1;
    if (!bc_buf_write_i32(&b, BC_EVENT_STOP_FIRING_NOTIFY)) return -1;
    if (!bc_buf_write_i32(&b, 0)) return -1;
    if (!bc_buf_write_i32(&b, weapon_id)) return -1;

    return (int)b.pos;
}

int bc_build_python_obj_ptr_event(u8 *buf, int buf_size,
                                   i32 event_type,
                                   i32 source_obj_id,
                                   i32 dest_obj_id,
                                   i32 obj_ptr)
{
    /* Wire: [0x06][factory=0x010C:i32][event_type:i32][source:i32][dest:i32][obj_ptr:i32]
     * 21 bytes total. obj_ptr is a third network object reference (e.g. the weapon). */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_PYTHON_EVENT)) return -1;
    if (!bc_buf_write_i32(&b, BC_FACTORY_OBJ_PTR_EVENT)) return -1;
    if (!bc_buf_write_i32(&b, event_type)) return -1;
    if (!bc_buf_write_i32(&b, source_obj_id)) return -1;
    if (!bc_buf_write_i32(&b, dest_obj_id)) return -1;
    if (!bc_buf_write_i32(&b, obj_ptr)) return -1;

    return (int)b.pos;
}

int bc_build_python_exploding_event(u8 *buf, int buf_size,
                                     i32 source_obj_id,
                                     i32 dest_obj_id,
                                     i32 firing_player_id,
                                     f32 lifetime)
{
    /* Wire: [0x06][factory=0x8129:i32][event_type=0x4E:i32]
     *   [source:i32][dest:i32][killer_id:i32][lifetime:f32]
     * 25 bytes total. */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_PYTHON_EVENT)) return -1;
    if (!bc_buf_write_i32(&b, BC_FACTORY_OBJECT_EXPLODING)) return -1;
    if (!bc_buf_write_i32(&b, BC_EVENT_OBJECT_EXPLODING)) return -1;
    if (!bc_buf_write_i32(&b, source_obj_id)) return -1;
    if (!bc_buf_write_i32(&b, dest_obj_id)) return -1;
    if (!bc_buf_write_i32(&b, firing_player_id)) return -1;
    if (!bc_buf_write_f32(&b, lifetime)) return -1;

    return (int)b.pos;
}

int bc_build_state_update(u8 *buf, int buf_size,
                           i32 object_id, f32 game_time, u8 dirty_flags,
                           const u8 *field_data, int field_data_len)
{
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_OP_STATE_UPDATE)) return -1;
    if (!bc_buf_write_i32(&b, object_id)) return -1;
    if (!bc_buf_write_f32(&b, game_time)) return -1;
    if (!bc_buf_write_u8(&b, dirty_flags)) return -1;
    if (field_data_len > 0) {
        if (!bc_buf_write_bytes(&b, field_data, (size_t)field_data_len))
            return -1;
    }

    return (int)b.pos;
}

static f32 length_of(bc_vec3_t v)
{
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

/* The original's pulse bolt carries the shortest turn that takes straight ahead (+Y) onto
 * its flight (recorded bolts fired to the side and up and back). A torpedo carries none,
 * whichever way it flies. */
static void bolt_rotation(bc_vec3_t v, f32 q[4])
{
    const f32 length = length_of(v);
    q[0] = 1.0f;
    q[1] = q[2] = q[3] = 0.0f;
    if (length <= 0.0f) return;
    const f32 w = 1.0f + v.y / length, x = v.z / length, z = -v.x / length;
    const f32 n = sqrtf(w * w + x * x + z * z);
    if (n < 1e-6f) {                    /* straight astern: half a turn about up */
        q[0] = 0.0f;
        q[3] = 1.0f;
        return;
    }
    q[0] = w / n;
    q[1] = x / n;
    q[3] = z / n;
}

int bc_build_torpedo_object(u8 *buf, int buf_size, const bc_torpedo_object_t *t)
{
    enum { TORPEDO_CLASS = 0x8009 };
    const u8 seat = (u8)(((u32)t->id - 0x3FFFFFFFu) / 0x40000);  /* whose range the id is in */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);
    if (t->name && strlen(t->name) > 255) return -1;    /* its length is one byte */
    f32 q[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    if (t->pulse) bolt_rotation(t->velocity, q);

    bool ok = bc_buf_write_u8(&b, BC_OP_OBJ_CREATE)
           && bc_buf_write_u8(&b, seat)
           && bc_buf_write_i32(&b, TORPEDO_CLASS)
           && bc_buf_write_i32(&b, t->id)
           && bc_buf_write_u8(&b, t->kind)
           && bc_buf_write_f32(&b, t->pos.x) && bc_buf_write_f32(&b, t->pos.y)
           && bc_buf_write_f32(&b, t->pos.z)
           && bc_buf_write_f32(&b, q[0]) && bc_buf_write_f32(&b, q[1])
           && bc_buf_write_f32(&b, q[2]) && bc_buf_write_f32(&b, q[3])
           && bc_buf_write_cv3(&b, t->velocity.x, t->velocity.y, t->velocity.z)
           && bc_buf_write_f32(&b, length_of(t->velocity))
           && bc_buf_write_u8(&b, t->name ? (u8)strlen(t->name) : 0)
           && (!t->name || bc_buf_write_bytes(&b, (const u8 *)t->name, strlen(t->name)))
           && bc_buf_write_u8(&b, (u8)t->system_len)
           && bc_buf_write_bytes(&b, t->system, (size_t)t->system_len)
           && bc_buf_write_i32(&b, t->shooter_ship)
           && bc_buf_write_i32(&b, t->target)
           && bc_buf_write_u8(&b, t->shooter_number)
           && bc_buf_write_u8(&b, 0);               /* it homes already */

    f32 length = length_of(t->aim);
    f32 bound = t->aim_bound > 0.0f ? t->aim_bound : length;
    f32 part = bound > 0.0f ? (length < bound ? length / bound : 1.0f) : 0.0f;
    ok = ok && bc_buf_write_cv3(&b, t->aim.x, t->aim.y, t->aim.z)
            && bc_buf_write_u8(&b, (u8)(part * 255.0f));
    return ok ? (int)b.pos : -1;
}

int bc_build_score(u8 *buf, int buf_size,
                    i32 player_id, i32 kills, i32 deaths, i32 score)
{
    /* Wire format (from stock Mission1.py SendScoreMessage):
     *   [0x37][player_id:i32][kills:i32][deaths:i32][score:i32]
     * 17 bytes total. One message per player.
     * player_id is the network player ID (GetNetID()/wire_slot). */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_MSG_SCORE)) return -1;
    if (!bc_buf_write_i32(&b, player_id)) return -1;
    if (!bc_buf_write_i32(&b, kills)) return -1;
    if (!bc_buf_write_i32(&b, deaths)) return -1;
    if (!bc_buf_write_i32(&b, score)) return -1;

    return (int)b.pos;
}

int bc_build_score_init(u8 *buf, int buf_size,
                         i32 player_id, i32 kills, i32 deaths, i32 score,
                         u8 team_id)
{
    /* Wire format:
     *   [0x3F][player_id:i32][kills:i32][deaths:i32][score:i32][team_id:u8] */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_MSG_SCORE_INIT)) return -1;
    if (!bc_buf_write_i32(&b, player_id)) return -1;
    if (!bc_buf_write_i32(&b, kills)) return -1;
    if (!bc_buf_write_i32(&b, deaths)) return -1;
    if (!bc_buf_write_i32(&b, score)) return -1;
    if (!bc_buf_write_u8(&b, team_id)) return -1;

    return (int)b.pos;
}

int bc_build_team_score(u8 *buf, int buf_size,
                         u8 team_id, i32 team_kills, i32 team_score)
{
    /* Wire format:
     *   [0x40][team_id:u8][team_kills:i32][team_score:i32] */
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);

    if (!bc_buf_write_u8(&b, BC_MSG_TEAM_SCORE)) return -1;
    if (!bc_buf_write_u8(&b, team_id)) return -1;
    if (!bc_buf_write_i32(&b, team_kills)) return -1;
    if (!bc_buf_write_i32(&b, team_score)) return -1;

    return (int)b.pos;
}

int bc_build_event_forward(u8 *buf, int buf_size,
                            u8 opcode, const u8 *data, int data_len)
{
    int total = 1 + data_len;
    if (total > buf_size) return -1;

    buf[0] = opcode;
    if (data_len > 0) {
        memcpy(buf + 1, data, (size_t)data_len);
    }

    return total;
}

int bc_build_start_warp(u8 *buf, int buf_size, i32 object_id, const char *module,
                        bc_vec3_t out, f32 seconds)
{
    const size_t name = strlen(module);
    if (name == 0 || name > 127) return 0;
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)buf_size);
    const bool ok = bc_buf_write_u8(&b, BC_OP_START_WARP) &&
        bc_buf_write_i32(&b, BC_FACTORY_START_WARP_EVENT) &&
        bc_buf_write_i32(&b, BC_EVENT_START_WARP) &&
        bc_buf_write_i32(&b, 0) && bc_buf_write_i32(&b, object_id) &&
        bc_buf_write_u8(&b, (u8)name) && bc_buf_write_bytes(&b, (const u8 *)module, name) &&
        bc_buf_write_f32(&b, out.x) && bc_buf_write_f32(&b, out.y) &&
        bc_buf_write_f32(&b, out.z) && bc_buf_write_f32(&b, seconds);
    return ok ? (int)b.pos : 0;
}
