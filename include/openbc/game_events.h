#ifndef OPENBC_GAME_EVENTS_H
#define OPENBC_GAME_EVENTS_H

#include "openbc/types.h"

/*
 * Game event parsers -- read-only extraction of gameplay data from relay
 * payloads. Used for combat logging; original bytes are relayed untouched.
 *
 * Wire formats from docs/phase1-verified-protocol.md Section 7.
 */

/* Object ID -> player slot (pure arithmetic, verified from RE docs).
 * BC assigns object IDs as: base=0x3FFFFFFF, each slot owns 2^18 IDs.
 * Returns slot index (0-5), or -1 if out of range. */
int bc_object_id_to_slot(i32 object_id);

/* --- Parsed event structs --- */

/* A point on a ship, in that ship's own frame: a unit direction from its centre
 * (each axis /127, +Y forward, +Z up, +X right) and a distance as a fraction of
 * its radius (/255). Collision contacts and weapon aim points use it. */
typedef struct {
    i8   dir_x, dir_y, dir_z;
    u8   distance;
} bc_hull_point_t;

typedef struct {
    i32  shooter_id;    /* the launching tube, not the ship */
    u8   player_id;     /* who fired; the kind of torpedo is not sent */
    u8   flags;
    f32  vel_x, vel_y, vel_z;
    bool has_target;
    i32  target_id;
    bc_hull_point_t aim; /* on the target */
} bc_torpedo_event_t;

/* StartFiring (0x07) and StopFiring (0x08): a client holds a weapon group on a
 * target, or lets go. StopFiring has no target. */
typedef struct {
    i32  weapon_id;     /* the group: phasers or tractor beams */
    i32  target_id;     /* 0 = nobody */
    bc_hull_point_t aim;
} bc_firing_event_t;

typedef struct {
    i32  shooter_id;
    u8   flags;
    f32  dir_x, dir_y, dir_z;
    u8   more_flags;
    bool has_target;
    i32  target_id;
} bc_pulse_event_t;

typedef struct {
    i32  object_id;
    f32  impact_x, impact_y, impact_z;
    f32  damage;
    f32  radius;
} bc_explosion_event_t;

typedef struct {
    i32  object_id;
} bc_destroy_event_t;

/* Contacts kept per collision. Captures show 1-2; extra ones are skipped. */
#define BC_COLLISION_MAX_CONTACTS 8

/* CollisionEffect (0x15) -- client reports collision to host.
 * Wire: [0x15][class_id:i32][code:i32][source_obj:i32][target_obj:i32]
 *       [contact_count:u8][contacts:4*N][force:f32]
 * source_obj = 0 for environment collisions (asteroids). */
typedef struct {
    i32  source_object_id;  /* Other object (0 = environment) */
    i32  target_object_id;  /* Ship reporting the collision */
    u8   contact_count;     /* as sent; may exceed BC_COLLISION_MAX_CONTACTS */
    bc_hull_point_t contacts[BC_COLLISION_MAX_CONTACTS];
    f32  collision_force;   /* Impact force magnitude */
} bc_collision_event_t;

typedef struct {
    u8   type_tag;
    u8   owner_slot;
    u8   team_id;       /* Only valid if type_tag == 3 */
    bool has_team;
} bc_object_create_header_t;

typedef struct {
    i32  sender_id;     /* the player's number (player_ids.h) */
    char message[256];
    int  message_len;
} bc_chat_event_t;

/* Ship blob header -- extracted from ObjCreateTeam ship data.
 * Wire format (from packet captures):
 *   [prefix:4 bytes][object_id:i32][species_id:u8][pos:3xf32]... */
typedef struct {
    i32 object_id;
    u16 species_id;     /* read as u8 from wire, widened to u16 */
    f32 pos_x, pos_y, pos_z;
} bc_ship_blob_header_t;

/* The most power settings read from one update; a stock client sends three. */
#define BC_MAX_POWER_SETTINGS 16

/* Parsed StateUpdate -- position/orientation/speed fields */
typedef struct {
    i32 object_id;
    f32 game_time;
    u8  dirty;
    f32 pos_x, pos_y, pos_z;   /* valid when dirty & 0x01 */
    bool has_data_checksum;    /* a client's whole position carries one */
    u16  data_checksum;        /* of the figures of its ship's subsystems */
    f32 delta_x, delta_y, delta_z; /* valid when dirty & 0x02 */
    f32 fwd_x, fwd_y, fwd_z;   /* valid when dirty & 0x04 */
    f32 up_x,  up_y,  up_z;    /* valid when dirty & 0x08 */
    f32 speed;                  /* valid when dirty & 0x10 */
    bool has_cloak;             /* dirty & 0x40 */
    bool cloaked;               /* valid when has_cloak */
    int  power_count;           /* power settings, dirty & 0x80 */
    struct {
        u8 index;               /* place in the ship's serialization list */
        u8 percent;             /* 0-125 */
    } power[BC_MAX_POWER_SETTINGS];
} bc_state_update_t;

/* --- Parser functions ---
 * Each takes payload (starting at the opcode byte) and length.
 * Returns true on success, false if payload is truncated/malformed. */

bool bc_parse_torpedo_fire(const u8 *payload, int len, bc_torpedo_event_t *out);
/* TorpTypeChange (0x1B): slot is a place in the ship's own ammunition list. */
bool bc_parse_torpedo_type_change(const u8 *payload, int len, u8 *slot);
bool bc_parse_pulse_fire(const u8 *payload, int len, bc_pulse_event_t *out);
bool bc_parse_start_firing(const u8 *payload, int len, bc_firing_event_t *out);
bool bc_parse_stop_firing(const u8 *payload, int len, bc_firing_event_t *out);
/* SubsysStatus (0x0A): a player switched the system with this object ID on or off. */
bool bc_parse_system_switch(const u8 *payload, int len, i32 *system_id, bool *on);
bool bc_parse_explosion(const u8 *payload, int len, bc_explosion_event_t *out);
bool bc_parse_destroy_obj(const u8 *payload, int len, bc_destroy_event_t *out);
bool bc_parse_object_create_header(const u8 *payload, int len,
                                   bc_object_create_header_t *out);
bool bc_parse_chat_message(const u8 *payload, int len, bc_chat_event_t *out);

/* Parse CollisionEffect (0x15).
 * Extracts source/target object IDs, contact points, and collision force. */
bool bc_parse_collision_effect(const u8 *payload, int len,
                                bc_collision_event_t *out);

/* Whether a client's message is shaped as a stock game sends it. The original makes an
 * object of whatever class an event message names and uses it unchecked, so one player's
 * bad message would crash every game it is passed on to. True for messages that carry no
 * event; false for kinds a stock client never sends. */
bool bc_event_message_is_stock(const u8 *payload, int len);

/* Whether a chat message, a team choice or a ship's create holds all it says it does.
 * True for any other message. */
bool bc_message_is_whole(const u8 *payload, int len);

/* Parse ship blob header from ObjCreateTeam payload.
 * blob points to the serialized data AFTER [opcode][owner][team].
 * Extracts object_id, species_id, and initial position. */
bool bc_parse_ship_blob_header(const u8 *blob, int len,
                                bc_ship_blob_header_t *out);

/* Parse StateUpdate payload to extract position, orientation, speed.
 * Only parses dirty flags 0x01-0x10 (client-authoritative fields). */
bool bc_parse_state_update(const u8 *payload, int len,
                            bc_state_update_t *out);

/* SetPhaserLevel (0x12) -- 18-byte fixed message.
 * Carries phaser intensity toggle (LOW=0, MED=1, HIGH=2). */
typedef struct {
    i32  source_object_id;
    u8   phaser_level;       /* 0=LOW, 1=MED, 2=HIGH */
} bc_phaser_level_event_t;

/* Parse SetPhaserLevel (opcode 0x12).
 * Extracts source ship object ID and phaser level byte. */
bool bc_parse_set_phaser_level(const u8 *payload, int len,
                                bc_phaser_level_event_t *out);

/* HostMsg (0x13) -- self-destruct request (C->S only, 1 byte, no payload).
 * Sender identity comes from the transport envelope (peer_slot), not this
 * message body.  Returns true iff the single opcode byte is 0x13. */
bool bc_parse_host_msg(const u8 *payload, int len);

/* RequestObj (0x1E) -- client requests object data.
 * Wire: [0x1E][object_id:i32], 5 bytes total.
 * Extracts the requested object_id into *out. */
bool bc_parse_request_obj(const u8 *payload, int len, i32 *out);

/* DeletePlayerAnim (0x18) -- player join/leave floating notification.
 * Wire: [0x18][name_len:i32 LE][name:bytes]
 * Extracts the player name (not null-terminated in wire format). */
typedef struct {
    char player_name[64];
    int  name_len;
} bc_delete_player_anim_event_t;

bool bc_parse_delete_player_anim(const u8 *payload, int len,
                                  bc_delete_player_anim_event_t *out);

/* ObjectExplodingEvent -- the canonical ship-death wire signal, carried as a
 * PythonEvent (opcode 0x06).  A dying ship's client emits this on death; the
 * host observes it to attribute the kill and broadcast SCORE_CHANGE (0x36).
 *
 * Wire: [0x06][factory:i32=0x8129][event_type:i32=0x4E]
 *       [source_obj:i32][dest_obj:i32][killer_id:i32][lifetime:f32]
 * 25 bytes total.
 *
 *   dest_obj   = the dying ship's object ID
 *   source_obj = the killer's ship object ID, or 0 for self-destruct / env
 *   killer_id  = player number (slot + 2) of who did it, 0 = nobody
 *   lifetime   = wreckage visual lifetime in seconds */
typedef struct {
    i32  source_object_id;   /* killer ship object ID (0 = none) */
    i32  dest_object_id;     /* dying ship object ID */
    i32  killer_id;          /* firing player's number on the wire (0 = none) */
    f32  lifetime;           /* wreckage lifetime seconds */
} bc_exploding_event_t;

/* Parse a PythonEvent payload as an ObjectExplodingEvent.
 * Returns true only if the opcode is 0x06 AND the factory ID identifies the
 * exploding-event factory; returns false for any other PythonEvent so callers
 * can cheaply test inbound 0x06 traffic for the kill signal. */
bool bc_parse_python_exploding_event(const u8 *payload, int len,
                                     bc_exploding_event_t *out);

#endif /* OPENBC_GAME_EVENTS_H */
