#ifndef OPENBC_PROTOCOL_MODULE_H
#define OPENBC_PROTOCOL_MODULE_H

#include "openbc/game_events.h"
#include "openbc/module_api.h"

typedef struct {
    const u8 *bytes;
    int len;
} obc_wire_slice_t;

typedef struct {
    u32 factory_id;
    u32 event_code;
    i32 source_id;
    i32 related_id;
    obc_wire_slice_t extension;
} obc_wire_event_t;

typedef struct {
    const char *name;
    const u8 *wire;
    int len;
    u8 opcode;
    union {
        obc_wire_slice_t settings;
        struct {
            bc_object_create_header_t header;
            obc_wire_slice_t object;
            u32 class_id;
            i32 object_id;
            bool has_ship;
            bc_ship_blob_header_t ship;
            obc_wire_slice_t systems;
        } obj_create;
        struct {
            obc_wire_event_t event;
            bool has_exploding;
            bc_exploding_event_t exploding;
        } python_event;
        bc_firing_event_t start_firing;
        bc_firing_event_t stop_firing;
        obc_wire_event_t stop_firing_at;
        struct { i32 system_id; bool on; } subsys_status;
        obc_wire_event_t repair_request;
        obc_wire_event_t client_event;
        obc_wire_event_t start_cloak;
        obc_wire_event_t stop_cloak;
        struct {
            obc_wire_event_t event;
            obc_wire_slice_t set_name;
            f32 x, y, z, time;
        } start_warp;
        struct { obc_wire_event_t event; i32 system_id; } repair_priority;
        bc_phaser_level_event_t set_phaser_level;
        bc_destroy_event_t destroy_object;
        bc_collision_event_t collision_effect;
        bool ui_collision_enabled;
        obc_wire_event_t delete_player_ui;
        bc_delete_player_anim_event_t delete_player_anim;
        bc_torpedo_event_t torpedo_fire;
        bc_pulse_event_t pulse_fire;
        u8 torp_type_change;
        bc_state_update_t state_update;
        i32 verify_object;
        i32 request_obj;
        struct { i32 object_id; obc_wire_slice_t set_name; } enter_set;
        bc_explosion_event_t explosion;
        struct { bool on_modem; obc_wire_slice_t extension; } new_player_in_game;
        bc_chat_event_t chat;
        obc_wire_slice_t mission_init;
        struct {
            i32 killer_id, killer_kills, killer_score;
            i32 victim_id, victim_deaths;
            u8 update_count;
            obc_wire_slice_t updates; /* Pairs of LE i32 player ID and score. */
        } score_change;
        struct { i32 player_id, kills, deaths, score; u8 team_id; } score;
        i32 end_game;
        struct { u8 team_id; i32 kills, score; } team_score;
        struct { i32 player_id; u8 team_id; } team_message;
    } data;
} obc_packet_t;

/* The caller owns the input and output. Keep the wire, packet, and module
 * alive for synchronous dispatch. Slices borrow the input. On failure the
 * output is unchanged. Opcode-only messages use no union member. */
typedef bool (*obc_decoder_fn)(const u8 *, int, obc_packet_t *);
bool obc_protocol_decode(const u8 *payload, int len,
                                           obc_packet_t *out);


#endif
