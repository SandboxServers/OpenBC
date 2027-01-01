#include "openbc/protocol_module.h"

#include "openbc/buffer.h"
#include "openbc/game_builders.h"
#include "openbc/opcodes.h"

static u32 read_u32(const u8 *p)
{
    return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

static i32 read_i32(const u8 *p)
{
    const u32 value = read_u32(p);
    if (value <= INT32_MAX) return (i32)value;
    return -1 - (i32)(UINT32_MAX - value);
}

static bool read_event(const u8 *p, int len, obc_wire_event_t *out)
{
    if (len < 17) return false;
    out->factory_id = read_u32(p + 1);
    out->event_code = read_u32(p + 5);
    out->source_id = read_i32(p + 9);
    out->related_id = read_i32(p + 13);
    out->extension = (obc_wire_slice_t){ p + 17, len - 17 };
    return true;
}

static bool read_settings(const u8 *p, int len)
{
    if (len < 9) return false;
    const int bits = p[5] >> 5;
    const int map_len = p[7] | (int)p[8] << 8;
    if (map_len > len - 9) return false;

    /* Settings can end after the map or include the rename bit. The bit
     * belongs to the same packed byte as collision and slow host. */
    const int left = len - 9 - map_len;
    if (bits == 2 || (bits == 3 && !(p[5] & 4))) return left == 0;
    if (bits != 3 || left < 4 || (left - 4) % 2 != 0) return false;
    return read_u32(p + 9 + map_len) == (u32)((left - 4) / 2);
}

static bool read_object(const u8 *p, int len, obc_packet_t *pkt)
{
    if (!bc_parse_object_create_header(p, len, &pkt->data.obj_create.header))
        return false;

    const int offset = pkt->data.obj_create.header.has_team ? 3 : 2;
    if (len - offset < 8) return false;
    const u8 *body = p + offset;
    const int body_len = len - offset;
    pkt->data.obj_create.object = (obc_wire_slice_t){ body, body_len };
    pkt->data.obj_create.class_id = read_u32(body);
    pkt->data.obj_create.object_id = read_i32(body + 4);
    if (pkt->data.obj_create.class_id == 0x8008) {
        if (!bc_parse_ship_blob_header(body, body_len, &pkt->data.obj_create.ship))
            return false;
        if (pkt->data.obj_create.header.has_team) {
            if (!bc_message_is_whole(p, len)) return false;
            /* Both counted names were checked by bc_message_is_whole. */
            int at = offset + 44;
            at += 1 + p[at];
            at += 1 + p[at];
            pkt->data.obj_create.systems = (obc_wire_slice_t){p + at, len - at};
        }
        pkt->data.obj_create.has_ship = true;
    }
    return true;
}

static bool read_python(const u8 *p, int len, obc_packet_t *pkt)
{
    if (!read_event(p, len, &pkt->data.python_event.event)) return false;

    /* Unknown classes retain their bounded extension. */
    switch (pkt->data.python_event.event.factory_id) {
    case 0x0105:
        return len >= 18;
    case 0x010C:
        return len >= 21;
    case BC_FACTORY_OBJECT_EXPLODING:
        if (len < 25) return false;
        if (p[0] == BC_OP_PYTHON_EVENT) {
            pkt->data.python_event.has_exploding =
                bc_parse_python_exploding_event(p, len,
                                               &pkt->data.python_event.exploding);
            return pkt->data.python_event.has_exploding;
        }
        return true;
    default:
        return true;
    }
}

static bool read_warp(const u8 *p, int len, obc_packet_t *pkt)
{
    if (len < 34 || p[17] > 127 || len != 34 + p[17]) return false;
    if (!read_event(p, len, &pkt->data.start_warp.event)) return false;
    pkt->data.start_warp.set_name = (obc_wire_slice_t){ p + 18, p[17] };

    /* The shared buffer's read operations do not modify its backing bytes. */
    bc_buffer_t b;
    bc_buf_init(&b, (u8 *)(p + 18 + p[17]), 16);
    return bc_buf_read_f32(&b, &pkt->data.start_warp.x) &&
           bc_buf_read_f32(&b, &pkt->data.start_warp.y) &&
           bc_buf_read_f32(&b, &pkt->data.start_warp.z) &&
           bc_buf_read_f32(&b, &pkt->data.start_warp.time);
}

static bool read_enter_set(const u8 *p, int len, obc_packet_t *pkt)
{
    if (len < 9 || read_u32(p + 5) != (u32)(len - 9)) return false;
    if (len > 9 && p[len - 1] != 0) return false;
    pkt->data.enter_set.object_id = read_i32(p + 1);
    pkt->data.enter_set.set_name =
        (obc_wire_slice_t){ p + 9, len > 9 ? len - 10 : 0 };
    return true;
}

static bool read_score_change(const u8 *p, int len, obc_packet_t *pkt)
{
    if (len < 14) return false;
    pkt->data.score_change.killer_id = read_i32(p + 1);
    int at = 5;
    if (pkt->data.score_change.killer_id != 0) {
        if (len < 22) return false;
        pkt->data.score_change.killer_kills = read_i32(p + 5);
        pkt->data.score_change.killer_score = read_i32(p + 9);
        at = 13;
    }
    pkt->data.score_change.victim_id = read_i32(p + at);
    pkt->data.score_change.victim_deaths = read_i32(p + at + 4);
    const u8 count = p[at + 8];
    at += 9;
    if (len - at != 8 * count) return false;
    pkt->data.score_change.update_count = count;
    pkt->data.score_change.updates = (obc_wire_slice_t){ p + at, len - at };
    return true;
}

static const char *decode(const u8 *p, int len, obc_packet_t *pkt)
{
    switch (p[0]) {
    case BC_OP_SETTINGS:
        pkt->data.settings = (obc_wire_slice_t){ p + 1, len - 1 };
        return read_settings(p, len) ? "settings" : NULL;
    case BC_OP_GAME_INIT:
        return len == 1 ? "game_init" : NULL;
    case BC_OP_OBJ_CREATE:
    case BC_OP_OBJ_CREATE_TEAM:
        return read_object(p, len, pkt) ? "obj_create" : NULL;
    case BC_OP_PYTHON_EVENT:
    case BC_OP_PYTHON_EVENT2:
        return read_python(p, len, pkt) ? "python_event" : NULL;
    case BC_OP_START_FIRING:
        return bc_parse_start_firing(p, len, &pkt->data.start_firing)
            ? "start_firing" : NULL;
    case BC_OP_STOP_FIRING:
        return bc_parse_stop_firing(p, len, &pkt->data.stop_firing)
            ? "stop_firing" : NULL;
    case BC_OP_STOP_FIRING_AT:
        return len == 21 && read_event(p, len, &pkt->data.stop_firing_at)
            ? "stop_firing_at" : NULL;
    case BC_OP_SUBSYS_STATUS:
        return bc_parse_system_switch(p, len, &pkt->data.subsys_status.system_id,
                                      &pkt->data.subsys_status.on)
            ? "subsys_status" : NULL;
    case BC_OP_ADD_REPAIR_LIST:
        return read_event(p, len, &pkt->data.repair_request) ? "repair_request" : NULL;
    case BC_OP_CLIENT_EVENT:
        return read_event(p, len, &pkt->data.client_event) ? "client_event" : NULL;
    case BC_OP_START_CLOAK:
        return len == 17 && read_event(p, len, &pkt->data.start_cloak)
            ? "start_cloak" : NULL;
    case BC_OP_STOP_CLOAK:
        return len == 17 && read_event(p, len, &pkt->data.stop_cloak)
            ? "stop_cloak" : NULL;
    case BC_OP_START_WARP:
        return read_warp(p, len, pkt) ? "start_warp" : NULL;
    case BC_OP_REPAIR_PRIORITY:
        if (len != 21 || !read_event(p, len, &pkt->data.repair_priority.event))
            return NULL;
        pkt->data.repair_priority.system_id = read_i32(p + 17);
        return "repair_priority";
    case BC_OP_SET_PHASER_LEVEL:
        return bc_parse_set_phaser_level(p, len, &pkt->data.set_phaser_level)
            ? "set_phaser_level" : NULL;
    case BC_OP_HOST_MSG:
        return bc_parse_host_msg(p, len) ? "self_destruct_request" : NULL;
    case BC_OP_DESTROY_OBJ:
        return bc_parse_destroy_obj(p, len, &pkt->data.destroy_object)
            ? "destroy_object" : NULL;
    case BC_OP_COLLISION_EFFECT:
        return bc_parse_collision_effect(p, len, &pkt->data.collision_effect)
            ? "collision_effect" : NULL;
    case BC_OP_UI_SETTINGS:
        if (len != 2 || (p[1] >> 5) != 1) return NULL;
        pkt->data.ui_collision_enabled = (p[1] & 1) != 0;
        return "ui_settings";
    case BC_OP_DELETE_PLAYER_UI:
        return len == 18 && read_event(p, len, &pkt->data.delete_player_ui)
            ? "delete_player_ui" : NULL;
    case BC_OP_DELETE_PLAYER_ANIM:
        return len >= 5 && read_u32(p + 1) == (u32)(len - 5) &&
               bc_parse_delete_player_anim(p, len, &pkt->data.delete_player_anim)
            ? "delete_player_anim" : NULL;
    case BC_OP_TORPEDO_FIRE:
        return bc_parse_torpedo_fire(p, len, &pkt->data.torpedo_fire)
            ? "torpedo_fire" : NULL;
    case BC_OP_PULSE_FIRE:
        return bc_parse_pulse_fire(p, len, &pkt->data.pulse_fire) ? "pulse_fire" : NULL;
    case BC_OP_TORP_TYPE_CHANGE:
        return bc_parse_torpedo_type_change(p, len, &pkt->data.torp_type_change)
            ? "torp_type_change" : NULL;
    case BC_OP_STATE_UPDATE:
        return bc_parse_state_update(p, len, &pkt->data.state_update)
            ? "state_update" : NULL;
    case BC_OP_VERIFY_OBJECT:
        if (len != 5) return NULL;
        pkt->data.verify_object = read_i32(p + 1);
        return "verify_object";
    case BC_OP_REQUEST_OBJ:
        return bc_parse_request_obj(p, len, &pkt->data.request_obj) ? "request_obj" : NULL;
    case BC_OP_ENTER_SET:
        return read_enter_set(p, len, pkt) ? "enter_set" : NULL;
    case BC_OP_EXPLOSION:
        return bc_parse_explosion(p, len, &pkt->data.explosion) ? "explosion" : NULL;
    case BC_OP_NEW_PLAYER_IN_GAME:
        if (len < 2) return NULL;
        pkt->data.new_player_in_game.on_modem = (p[1] & 1) != 0;
        pkt->data.new_player_in_game.extension = (obc_wire_slice_t){ p + 2, len - 2 };
        return "new_player_in_game";
    case BC_MSG_CHAT:
    case BC_MSG_TEAM_CHAT:
        if (!bc_message_is_whole(p, len) ||
            !bc_parse_chat_message(p, len, &pkt->data.chat)) return NULL;
        return p[0] == BC_MSG_CHAT ? "chat" : "team_chat";
    case BC_MSG_MISSION_INIT:
        if (len < 5 || len != (p[3] == 0xFF ? 5 : 9)) return NULL;
        pkt->data.mission_init = (obc_wire_slice_t){ p + 1, len - 1 };
        return "mission_init";
    case BC_MSG_SCORE_CHANGE:
        return read_score_change(p, len, pkt) ? "score_change" : NULL;
    case BC_MSG_SCORE:
    case BC_MSG_SCORE_INIT:
        if (len != (p[0] == BC_MSG_SCORE ? 17 : 18)) return NULL;
        pkt->data.score.player_id = read_i32(p + 1);
        pkt->data.score.kills = read_i32(p + 5);
        pkt->data.score.deaths = read_i32(p + 9);
        pkt->data.score.score = read_i32(p + 13);
        if (p[0] == BC_MSG_SCORE_INIT) {
            pkt->data.score.team_id = p[17];
            return "score_init";
        }
        return "score";
    case BC_MSG_END_GAME:
        if (len != 5) return NULL;
        pkt->data.end_game = read_i32(p + 1);
        return "end_game";
    case BC_MSG_RESTART:
        return len == 1 ? "restart_game" : NULL;
    case BC_MSG_TEAM_SCORE:
        if (len != 10) return NULL;
        pkt->data.team_score.team_id = p[1];
        pkt->data.team_score.kills = read_i32(p + 2);
        pkt->data.team_score.score = read_i32(p + 6);
        return "team_score";
    case BC_MSG_TEAM_MESSAGE:
        if (!bc_message_is_whole(p, len)) return NULL;
        pkt->data.team_message.player_id = read_i32(p + 1);
        pkt->data.team_message.team_id = p[5];
        return "team_message";
    default:
        return NULL;
    }
}

#ifndef OBC_BUILTIN
OBC_MODULE_EXPORT
#endif
bool obc_protocol_decode(const u8 *payload, int len,
                                           obc_packet_t *out)
{
    if (!payload || len < 1 || !out) return false;
    obc_packet_t pkt = { .wire = payload, .len = len, .opcode = payload[0] };
    pkt.name = decode(payload, len, &pkt);
    if (!pkt.name) return false;
    *out = pkt;
    return true;
}

#ifndef OBC_BUILTIN
OBC_MODULE_EXPORT int obc_module_load(const obc_engine_api_t *api,
                                      obc_module_t *self)
{
    if (!api || !self || api->api_version < OBC_API_VERSION) return -1;
    self->user_data = NULL;
    self->shutdown = NULL;
    return 0;
}
#endif
