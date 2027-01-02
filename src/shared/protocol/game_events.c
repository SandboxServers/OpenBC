#include "openbc/game_events.h"
#include "openbc/buffer.h"
#include "openbc/opcodes.h"
#include "openbc/game_builders.h"
#include "openbc/movement.h"
#include "openbc/ship_data.h"
#include <math.h>
#include <string.h>

/*
 * Object ID -> player slot mapping.
 *
 * BC assigns object IDs starting at base 0x3FFFFFFF.
 * Each player slot owns 2^18 (262144) consecutive IDs.
 *   Slot 0: 0x3FFFFFFF .. 0x4003FFFE
 *   Slot 1: 0x4003FFFF .. 0x4007FFFE
 *   etc.
 */
int bc_object_id_to_slot(i32 object_id)
{
    /* Done in unsigned throughout so the arithmetic is well defined for every
     * input; an id below the base or past the last seat still maps to -1. */
    const u32 id = (u32)object_id;
    if (id < 0x3FFFFFFFu) return -1;

    const u32 slot = (id - 0x3FFFFFFFu) >> 18;
    if (slot >= (u32)(BC_MAX_PLAYERS - 1)) return -1;   /* one seat is the server's own */

    return (int)slot;
}

/*
 * TorpedoFire (opcode 0x19)
 *
 * Wire format:
 *   [0x19][tube_id:i32][player_id:u8][flags:u8][velocity:cv3]
 *   unless flags bit 2: [target_id:i32][aim:s8 x3, u8]
 *
 * Without a target: 1+4+1+1+3 = 10 bytes
 * With one: 10+4+4 = 18 bytes
 */
static bool read_hull_point(bc_buffer_t *buf, bc_hull_point_t *out)
{
    u8 v[4];
    for (int i = 0; i < 4; i++)
        if (!bc_buf_read_u8(buf, &v[i])) return false;
    out->dir_x = (i8)v[0];
    out->dir_y = (i8)v[1];
    out->dir_z = (i8)v[2];
    out->distance = v[3];
    return true;
}

bool bc_parse_torpedo_fire(const u8 *payload, int len, bc_torpedo_event_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != BC_OP_TORPEDO_FIRE) return false;

    if (!bc_buf_read_i32(&buf, &out->shooter_id)) return false;
    if (!bc_buf_read_u8(&buf, &out->player_id)) return false;
    if (!bc_buf_read_u8(&buf, &out->flags)) return false;
    if (!bc_buf_read_cv3(&buf, &out->vel_x, &out->vel_y, &out->vel_z)) return false;

    out->has_target = (out->flags & BC_TORPEDO_NO_TARGET) == 0;
    if (out->has_target) {
        if (!bc_buf_read_i32(&buf, &out->target_id)) return false;
        if (!read_hull_point(&buf, &out->aim)) return false;
    }

    return true;
}

/*
 * StartFiring (opcode 0x07), 25 bytes, and StopFiring (0x08), 17 bytes
 *
 * Wire format:
 *   [opcode][class_id:i32][code:i32][source:i32=0][weapon_id:i32]
 *   StartFiring only: [target_id:i32][aim:s8 x3, u8]
 */
static bool read_firing(const u8 *payload, int len, u8 opcode,
                        bc_firing_event_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 op;
    i32 skip32;
    if (!bc_buf_read_u8(&buf, &op) || op != opcode) return false;
    for (int i = 0; i < 3; i++)
        if (!bc_buf_read_i32(&buf, &skip32)) return false;
    if (!bc_buf_read_i32(&buf, &out->weapon_id)) return false;
    if (opcode != BC_OP_START_FIRING) return true;
    return bc_buf_read_i32(&buf, &out->target_id) &&
           read_hull_point(&buf, &out->aim);
}

bool bc_parse_start_firing(const u8 *payload, int len, bc_firing_event_t *out)
{
    return read_firing(payload, len, BC_OP_START_FIRING, out);
}

bool bc_parse_stop_firing(const u8 *payload, int len, bc_firing_event_t *out)
{
    return read_firing(payload, len, BC_OP_STOP_FIRING, out);
}

/*
 * SubsysStatus (opcode 0x0A), 18 bytes
 *
 * Wire format:
 *   [0x0A][class_id:i32][code:i32][source:i32=0][system_id:i32][on:u8]
 */
bool bc_parse_system_switch(const u8 *payload, int len, i32 *system_id, bool *on)
{
    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 value;
    i32 skip32;
    if (!bc_buf_read_u8(&buf, &value) || value != BC_OP_SUBSYS_STATUS) return false;
    for (int i = 0; i < 3; i++)
        if (!bc_buf_read_i32(&buf, &skip32)) return false;
    if (!bc_buf_read_i32(&buf, system_id) || !bc_buf_read_u8(&buf, &value)) return false;
    *on = value != 0;
    return true;
}

/*
 * PulseFire (opcode 0x1A)
 *
 * Wire format:
 *   [0x1A][weapon_id:i32][player number:u8][direction:cv3][flags:u8]
 *   if flags bit 1: [target_id:i32]
 *
 *   flags bit 0: play the sound
 *
 * Minimum: 1+4+1+3+1 = 10 bytes
 * With target: 10+4 = 14 bytes
 */
bool bc_parse_pulse_fire(const u8 *payload, int len, bc_pulse_event_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != BC_OP_PULSE_FIRE) return false;

    if (!bc_buf_read_i32(&buf, &out->shooter_id)) return false;
    if (!bc_buf_read_u8(&buf, &out->flags)) return false;
    if (!bc_buf_read_cv3(&buf, &out->dir_x, &out->dir_y, &out->dir_z)) return false;
    if (!bc_buf_read_u8(&buf, &out->more_flags)) return false;

    /* more_flags bit 1 = hasSecondaryObject (extra i32 follows).
     * bit 0 = hasShieldEffect (visual only, no extra data). */
    out->has_target = (out->more_flags & 0x02) != 0;
    if (out->has_target) {
        if (!bc_buf_read_i32(&buf, &out->target_id)) return false;
    }

    return true;
}

/*
 * Explosion (opcode 0x29)
 *
 * Wire format:
 *   [0x29][object_id:i32][impact:cv4][damage:cf16][radius:cf16]
 *
 * Total: 1+4+5+2+2 = 14 bytes
 */
bool bc_parse_explosion(const u8 *payload, int len, bc_explosion_event_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != BC_OP_HULL_HOLE) return false;

    if (!bc_buf_read_i32(&buf, &out->object_id)) return false;
    if (!bc_buf_read_cv4(&buf, &out->impact_x, &out->impact_y, &out->impact_z))
        return false;
    if (!bc_buf_read_cf16(&buf, &out->radius)) return false;
    if (!bc_buf_read_cf16(&buf, &out->damage)) return false;

    return true;
}

/*
 * DestroyObject (opcode 0x14)
 *
 * Wire format:
 *   [0x14][object_id:i32]
 *
 * Total: 5 bytes
 */
bool bc_parse_destroy_obj(const u8 *payload, int len, bc_destroy_event_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != BC_OP_DESTROY_OBJ) return false;

    if (!bc_buf_read_i32(&buf, &out->object_id)) return false;

    return true;
}

/*
 * ObjectCreate / ObjectCreateTeam (opcode 0x02 / 0x03)
 *
 * Wire format (header only -- we don't parse serialized object data):
 *   type_tag=2: [type_tag:u8][owner_slot:u8][serialized_data...]
 *   type_tag=3: [type_tag:u8][owner_slot:u8][team_id:u8][serialized_data...]
 */
bool bc_parse_object_create_header(const u8 *payload, int len,
                                   bc_object_create_header_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    if (!bc_buf_read_u8(&buf, &out->type_tag)) return false;
    if (out->type_tag != 2 && out->type_tag != 3) return false;

    if (!bc_buf_read_u8(&buf, &out->owner_slot)) return false;

    if (out->type_tag == 3) {
        if (!bc_buf_read_u8(&buf, &out->team_id)) return false;
        out->has_team = true;
    } else {
        out->has_team = false;
    }

    return true;
}

/*
 * CollisionEffect (opcode 0x15)
 *
 * Wire format (from docs/collision-effect-wire-format.md):
 *   [0x15][class_id:i32][code:i32][source_obj:i32][target_obj:i32]
 *   [contact_count:u8][contacts:4*N][force:f32]
 *
 * Minimum: 1+4+4+4+4+1+4 = 22 bytes (0 contacts)
 */
bool bc_parse_collision_effect(const u8 *payload, int len,
                                bc_collision_event_t *out)
{
    memset(out, 0, sizeof(*out));
    if (len < 22) return false;

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    i32 class_id, code;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != 0x15) return false;

    /* Skip constant header fields (event class + code) */
    if (!bc_buf_read_i32(&buf, &class_id)) return false;
    if (!bc_buf_read_i32(&buf, &code)) return false;

    if (!bc_buf_read_i32(&buf, &out->source_object_id)) return false;
    if (!bc_buf_read_i32(&buf, &out->target_object_id)) return false;

    if (!bc_buf_read_u8(&buf, &out->contact_count)) return false;

    /* Contact points: three signed direction bytes and a distance byte each.
     * Read every one so the force that follows is found; keep the first few. */
    for (int i = 0; i < (int)out->contact_count; i++) {
        u8 raw[4];
        for (int b = 0; b < 4; b++) {
            if (!bc_buf_read_u8(&buf, &raw[b])) return false;
        }
        if (i < BC_COLLISION_MAX_CONTACTS) {
            out->contacts[i].dir_x = (i8)raw[0];
            out->contacts[i].dir_y = (i8)raw[1];
            out->contacts[i].dir_z = (i8)raw[2];
            out->contacts[i].distance = raw[3];
        }
    }

    /* Last 4 bytes: collision force */
    if (!bc_buf_read_f32(&buf, &out->collision_force)) return false;

    return true;
}

bool bc_event_message_is_stock(const u8 *payload, int len)
{
    /* [op][class:4][event:4][source:4][dest:4][what the class adds] */
    u32 cls, event = 0;
    int size;
    if (len < 1) return false;
    switch (payload[0]) {
    case BC_OP_START_FIRING:     cls = 0x8128; size = 25; break;
    case BC_OP_STOP_FIRING:
    case BC_OP_START_CLOAK:
    case BC_OP_STOP_CLOAK:       cls = 0x0101; size = 17; break;
    case BC_OP_STOP_FIRING_AT:   cls = 0x010C; size = 21; break;
    case BC_OP_SUBSYS_STATUS:    cls = 0x0104; size = 18; break;
    /* A name with its length before it, then four floats. The receiver takes the length
     * for a signed number and trusts it. */
    case BC_OP_START_WARP:
        if (len < 18 || payload[17] > 127) return false;
        cls = 0x812A; size = 34 + payload[17]; break;
    /* The receiver keeps the sender's event number for these two */
    case BC_OP_REPAIR_PRIORITY:  cls = 0x010C; size = 21; event = 0x00800076; break;
    case BC_OP_SET_PHASER_LEVEL: cls = 0x0105; size = 18; event = 0x008000E0; break;
    case BC_OP_TORP_TYPE_CHANGE:
        if (len != 18 || payload[17] >= BC_MAX_AMMO_TYPES) return false;
        cls = 0x0105; size = 18; break;
    /* No stock client sends these: nothing in the original subscribes the two
     * senders, and only a host draws damage (0x29). */
    case BC_OP_ADD_REPAIR_LIST:
    case BC_OP_CLIENT_EVENT:
    case BC_OP_HULL_HOLE:        return false;
    default:                     return true;
    }
    if (len != size) return false;
    /* Where it comes out, and the time of the warp */
    if (payload[0] == BC_OP_START_WARP) {
        for (int i = 0; i < 4; i++) {
            f32 v;
            memcpy(&v, payload + 18 + payload[17] + 4 * i, 4);
            if (!(fabsf(v) < BC_POS_LIMIT)) return false;     /* nor what is no number */
        }
    }
    /* The last byte of these is a switch, 0 or 1, and a phaser setting, 0 to 2 */
    if (payload[0] == BC_OP_SUBSYS_STATUS && payload[17] > 1) return false;
    if (payload[0] == BC_OP_SET_PHASER_LEVEL && payload[17] > 2) return false;
    u32 has_cls = (u32)payload[1] | (u32)payload[2] << 8 |
                  (u32)payload[3] << 16 | (u32)payload[4] << 24;
    u32 has_event = (u32)payload[5] | (u32)payload[6] << 8 |
                    (u32)payload[7] << 16 | (u32)payload[8] << 24;
    return has_cls == cls && (event == 0 || has_event == event);
}

/* Whether a length and the name bytes it counts, at *at, lie within the message. */
static bool counted_name_fits(const u8 *payload, int len, int *at)
{
    if (*at >= len || payload[*at] > 127 || *at + 1 + payload[*at] > len) return false;
    *at += 1 + payload[*at];
    return true;
}

bool bc_message_is_whole(const u8 *payload, int len)
{
    if (len < 1) return false;
    switch (payload[0]) {
    case BC_MSG_CHAT:               /* [op][player:4][length:2][text] */
    case BC_MSG_TEAM_CHAT:
        return len >= 7 && len == 7 + ((int)payload[5] | (int)payload[6] << 8);
    case BC_MSG_TEAM_MESSAGE:       /* [op][player:4][team], one of two teams */
        return len == 6 && payload[5] <= 1;
    case BC_OP_OBJ_CREATE_TEAM: {
        /* [op][seat][player], then the ship: class, number, species, place (12),
         * turn (16) and speed (7); its name and its system's, each counted */
        int at = 3 + 44;
        return counted_name_fits(payload, len, &at) && counted_name_fits(payload, len, &at);
    }
    default:
        return true;
    }
}

/*
 * Ship blob header (inside ObjCreateTeam)
 *
 * Wire format (from packet captures of real BC 1.1 client):
 *   [prefix:4 bytes][object_id:i32][species_id:u8][pos:3xf32]...
 *
 * The 4-byte prefix (observed: 08 80 00 00) purpose is unknown.
 * species_id is a u8 (observed values 0x01, 0x05 matching registry indices 1-16).
 *
 * Minimum: 4+4+1+12 = 21 bytes
 */
bool bc_parse_ship_blob_header(const u8 *blob, int len,
                                bc_ship_blob_header_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)blob, (size_t)len);

    /* The object's class, a ship's: a game that gets another one, or one it does not
     * have, builds the wrong thing or nothing and uses it unchecked */
    i32 cls;
    if (!bc_buf_read_i32(&buf, &cls) || cls != 0x8008) return false;

    if (!bc_buf_read_i32(&buf, &out->object_id)) return false;

    /* species_id is a single byte on the wire */
    u8 species_u8;
    if (!bc_buf_read_u8(&buf, &species_u8)) return false;
    out->species_id = (u16)species_u8;

    if (!bc_buf_read_f32(&buf, &out->pos_x)) return false;
    if (!bc_buf_read_f32(&buf, &out->pos_y)) return false;
    if (!bc_buf_read_f32(&buf, &out->pos_z)) return false;

    return true;
}

/*
 * StateUpdate (opcode 0x1C)
 *
 * Wire format:
 *   [0x1C][object_id:i32][game_time:f32][dirty:u8][field_data...]
 *
 * Field data depends on dirty flags:
 *   0x01: [pos_x:f32][pos_y:f32][pos_z:f32]
 *   0x02: [delta:cv4] (compressed vector4)
 *   0x04: [fwd:cv3] (compressed vector3)
 *   0x08: [up:cv3]
 *   0x10: [speed:cf16]
 *   0x40: cloaked, a packed bit; it shares the 0x01 hash bit's byte
 *   0x20: [startIdx:u8][health_bytes...]
 *   0x80: [index:u8][power:u8]... to the end; 255 is a setting of 125%
 */
bool bc_parse_state_update(const u8 *payload, int len,
                            bc_state_update_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != BC_OP_STATE_UPDATE) return false;

    if (!bc_buf_read_i32(&buf, &out->object_id)) return false;
    if (!bc_buf_read_f32(&buf, &out->game_time)) return false;
    if (!bc_buf_read_u8(&buf, &out->dirty)) return false;

    /* Parse fields in order of dirty flag bits */
    if (out->dirty & 0x01) {
        if (!bc_buf_read_f32(&buf, &out->pos_x)) return false;
        if (!bc_buf_read_f32(&buf, &out->pos_y)) return false;
        if (!bc_buf_read_f32(&buf, &out->pos_z)) return false;
        if (!bc_buf_read_bit(&buf, &out->has_data_checksum)) return false;
        if (out->has_data_checksum) {
            if (!bc_buf_read_u16(&buf, &out->data_checksum)) return false;
        }
    }
    if (out->dirty & 0x02) {
        if (!bc_buf_read_cv4(&buf, &out->delta_x, &out->delta_y, &out->delta_z))
            return false;
    }
    if (out->dirty & 0x04) {
        if (!bc_buf_read_cv3(&buf, &out->fwd_x, &out->fwd_y, &out->fwd_z))
            return false;
    }
    if (out->dirty & 0x08) {
        if (!bc_buf_read_cv3(&buf, &out->up_x, &out->up_y, &out->up_z))
            return false;
    }
    if (out->dirty & 0x10) {
        if (!bc_buf_read_cf16(&buf, &out->speed)) return false;
    }
    if (out->dirty & 0x40) {        /* comes before the 0x20 block */
        if (!bc_buf_read_bit(&buf, &out->cloaked)) return false;
        out->has_cloak = true;
    }
    if (out->dirty & 0x20) return true;     /* runs to the end; not needed here */
    while ((out->dirty & 0x80) && buf.pos < (size_t)len &&
           out->power_count < BC_MAX_POWER_SETTINGS) {
        u8 index, power;
        if (!bc_buf_read_u8(&buf, &index)) return false;
        if (!bc_buf_read_u8(&buf, &power)) return false;
        out->power[out->power_count].index = index;
        out->power[out->power_count].percent = (u8)(power * 125 / 255);
        out->power_count++;
    }

    return true;
}

/*
 * SetPhaserLevel (opcode 0x12)
 *
 * Wire format (18 bytes fixed):
 *   [0x12][class_id:i32=0x105][code:i32=0x8000E0]
 *   [source_obj:i32][related_obj:i32][level:u8]
 */
bool bc_parse_set_phaser_level(const u8 *payload, int len,
                                bc_phaser_level_event_t *out)
{
    memset(out, 0, sizeof(*out));
    if (len < 18) return false;

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != BC_OP_SET_PHASER_LEVEL) return false;

    /* Skip event_class_id (4) + event_code (4) */
    i32 skip32;
    if (!bc_buf_read_i32(&buf, &skip32)) return false;
    if (!bc_buf_read_i32(&buf, &skip32)) return false;

    if (!bc_buf_read_i32(&buf, &out->source_object_id)) return false;

    /* Skip related_object_id */
    if (!bc_buf_read_i32(&buf, &skip32)) return false;

    if (!bc_buf_read_u8(&buf, &out->phaser_level)) return false;

    return true;
}

/*
 * TorpTypeChange (opcode 0x1B), 18 bytes
 *
 * Wire format:
 *   [0x1B][class_id:i32][code:i32][system_id:i32][system_id:i32][slot:u8]
 */
bool bc_parse_torpedo_type_change(const u8 *payload, int len, u8 *slot)
{
    if (len < 18 || payload[0] != BC_OP_TORP_TYPE_CHANGE) return false;
    *slot = payload[17];
    return true;
}

/*
 * HostMsg (opcode 0x13) -- self-destruct
 *
 * Wire format: [0x13]  (1 byte, no payload)
 *
 * The sender's identity is derived from the transport envelope's connection
 * ID, not from this message body.  This function only validates the opcode.
 */
bool bc_parse_host_msg(const u8 *payload, int len)
{
    if (len < 1) return false;
    return payload[0] == BC_OP_SELF_DESTRUCT;
}

/*
 * RequestObj (opcode 0x1E)
 *
 * Wire format:
 *   [0x1E][object_id:i32]
 *
 * Total: 5 bytes
 */
bool bc_parse_request_obj(const u8 *payload, int len, i32 *out)
{
    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != BC_OP_REQUEST_OBJ) return false;

    if (!bc_buf_read_i32(&buf, out)) return false;

    return true;
}

/*
 * Chat / Team Chat (opcode 0x2C / 0x2D)
 *
 * Wire format:
 *   [opcode:u8][sender_slot:u8][pad:3bytes][str_len:u16][ascii_text:N]
 *
 * Minimum: 7 bytes (empty message)
 */
bool bc_parse_chat_message(const u8 *payload, int len, bc_chat_event_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != BC_MSG_CHAT && opcode != BC_MSG_TEAM_CHAT) return false;

    if (!bc_buf_read_i32(&buf, &out->sender_id)) return false;

    u16 str_len;
    if (!bc_buf_read_u16(&buf, &str_len)) return false;

    /* Clamp to buffer size */
    int copy_len = (int)str_len;
    if (copy_len > 255) copy_len = 255;
    if ((size_t)copy_len > bc_buf_remaining(&buf))
        copy_len = (int)bc_buf_remaining(&buf);

    if (copy_len > 0) {
        if (!bc_buf_read_bytes(&buf, (u8 *)out->message, (size_t)copy_len))
            return false;
    }
    out->message[copy_len] = '\0';
    out->message_len = copy_len;

    return true;
}

/*
 * DeletePlayerAnim (opcode 0x18)
 *
 * Wire format:
 *   [0x18][name_len:i32 LE][name:bytes]
 *
 * Minimum: 5 bytes (empty name, though builder rejects empty names)
 */
bool bc_parse_delete_player_anim(const u8 *payload, int len,
                                  bc_delete_player_anim_event_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != BC_OP_PLAYER_LEFT) return false;

    i32 name_len;
    if (!bc_buf_read_i32(&buf, &name_len) || name_len < 0) return false;

    /* Clamp to output buffer size (leave room for null terminator) */
    int copy_len = name_len;
    if (copy_len > (int)sizeof(out->player_name) - 1)
        copy_len = (int)sizeof(out->player_name) - 1;
    if ((size_t)copy_len > bc_buf_remaining(&buf))
        return false;  /* Truncated payload */

    if (copy_len > 0) {
        if (!bc_buf_read_bytes(&buf, (u8 *)out->player_name, (size_t)copy_len))
            return false;
    }
    out->player_name[copy_len] = '\0';
    out->name_len = copy_len;

    return true;
}

/*
 * ObjectExplodingEvent (PythonEvent 0x06, factory 0x8129)
 *
 * Wire format:
 *   [0x06][factory:i32=0x8129][event_type:i32=0x4E]
 *   [source_obj:i32][dest_obj:i32][killer_id:i32][lifetime:f32]
 * 25 bytes total.
 *
 * Returns false (without error) for any PythonEvent whose factory ID is not
 * the exploding-event factory, so a caller can pass every inbound 0x06 payload
 * here as a cheap discriminator.
 */
bool bc_parse_python_exploding_event(const u8 *payload, int len,
                                     bc_exploding_event_t *out)
{
    memset(out, 0, sizeof(*out));

    bc_buffer_t buf;
    bc_buf_init(&buf, (u8 *)payload, (size_t)len);

    u8 opcode;
    if (!bc_buf_read_u8(&buf, &opcode)) return false;
    if (opcode != BC_OP_PYTHON_EVENT) return false;

    i32 factory;
    if (!bc_buf_read_i32(&buf, &factory)) return false;
    if (factory != BC_FACTORY_OBJECT_EXPLODING) return false;

    i32 event_type;
    if (!bc_buf_read_i32(&buf, &event_type)) return false;
    /* event_type is expected to be BC_EVENT_OBJECT_EXPLODING, but we do not
     * reject other values: the factory ID alone identifies the kill signal. */

    if (!bc_buf_read_i32(&buf, &out->source_object_id)) return false;
    if (!bc_buf_read_i32(&buf, &out->dest_object_id)) return false;
    if (!bc_buf_read_i32(&buf, &out->killer_id)) return false;
    if (!bc_buf_read_f32(&buf, &out->lifetime)) return false;

    return true;
}
