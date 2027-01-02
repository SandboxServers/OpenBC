#ifndef OPENBC_GAME_BUILDERS_H
#define OPENBC_GAME_BUILDERS_H

#include "openbc/types.h"
#include "openbc/game_events.h"
#include "openbc/ship_data.h"   /* bc_vec3_t */

/*
 * Game message builders -- construct wire-format payloads for game opcodes.
 *
 * Two tiers:
 *   Tier 1 (proper): Full builders for parsed opcodes (torpedo, beam, etc.)
 *   Tier 2 (generic): Opcode + opaque data for server-relayed opcodes
 *
 * All functions write into a caller-provided buffer and return the number
 * of bytes written, or -1 on error.
 */

/* --- Object ID arithmetic (RE-verified) ---
 * Base = 0x3FFFFFFF, each slot owns 2^18 (0x40000) IDs.
 *   bc_make_object_id(0, 0) = 0x3FFFFFFF (slot 0, ship)
 *   bc_make_object_id(1, 0) = 0x4003FFFF (slot 1, ship)
 */
i32 bc_make_object_id(int player_slot, int sub_index);
i32 bc_make_ship_id(int player_slot);

/* A seat's ship numbers end here, counted from its first: late torpedoes are numbered
 * from here up. */
#define BC_SHIP_NUMBERS_END 0x30000

/* The number of a seat's ship so many lives after the one numbered first (0: the
 * seat's first), each step apart; at the end of the seat's numbers, round again. */
i32 bc_ship_number(int seat, i32 first, int lives, i32 step);

/* The numbers of the torpedoes a newcomer is given: those of the last of a client's 16
 * seats, where nobody sits on a server of up to 15 players. In a player's own range
 * they could meet that player's ships, or the starbase, and a client numbers its next
 * object after the last one it was given for its own seat. */
#define BC_CLIENT_SEATS       16
#define BC_LATE_TORPEDO_IDS   (0x3FFFFFFF + (BC_CLIENT_SEATS - 1) * 0x40000)

/* On a server of 16 players every range is somebody's. The torpedoes then go high up
 * in one that is not the newcomer's, where no ship's numbers reach: another seat's
 * next number is taken from the ship the client is told of. */
#define BC_LATE_TORPEDO_HIGH  0x30000
static inline i32 bc_late_torpedo_ids(int game_slot, bool every_seat_taken)
{
    if (!every_seat_taken) return BC_LATE_TORPEDO_IDS;
    const int range = game_slot == BC_CLIENT_SEATS - 1 ? BC_CLIENT_SEATS - 2
                                                       : BC_CLIENT_SEATS - 1;
    return 0x3FFFFFFF + range * 0x40000 + BC_LATE_TORPEDO_HIGH;
}

/* --- Tier 1: Proper builders --- */

/* ObjectCreateTeam: [0x03][owner:u8][team:u8][ship_blob...]
 * ship_data is the serialized ship blob (108-121 bytes from traces). */
int bc_build_object_create_team(u8 *buf, int buf_size,
                                 u8 owner_slot, u8 team_id,
                                 const u8 *ship_data, int ship_data_len);

/* TorpedoFire: [0x19][tube:i32][player:u8][flags:u8][vel:cv3]
 *   + [target:i32][aim:s8 x3, u8] unless flags has BC_TORPEDO_NO_TARGET.
 * player = the firing player's number, which stock clients credit the hit to. */
#define BC_TORPEDO_NO_TARGET 0x04
int bc_build_torpedo_fire(u8 *buf, int buf_size,
                           i32 tube_id, u8 player_id,
                           f32 vx, f32 vy, f32 vz,
                           bool has_target, i32 target_id,
                           bc_hull_point_t aim);

/* PulseFire: [0x1A][weapon:i32][player number:u8][dir:cv3][flags:u8]
 *   + optional [target:i32], when flags bit 1 is set. */
int bc_build_pulse_fire(u8 *buf, int buf_size,
                        i32 shooter_id, u8 flags,
                        f32 dx, f32 dy, f32 dz,
                        bool has_target, i32 target_id);

/* Explosion: [0x29][obj:i32][impact:cv4][damage:cf16][radius:cf16]
 * 14 bytes total. */
int bc_build_explosion(u8 *buf, int buf_size,
                        i32 object_id,
                        f32 ix, f32 iy, f32 iz,
                        f32 damage, f32 radius);

/* DestroyObject: [0x14][obj:i32]
 * 5 bytes total. */
int bc_build_destroy_obj(u8 *buf, int buf_size, i32 object_id);

/* ObjNotFound: [0x1D][obj:i32]
 * 5 bytes total. Server -> Client: object ID could not be resolved. */
int bc_build_verify_object(u8 *buf, int buf_size, i32 object_id);

/* EnterSet: [0x1F][objectID:i32][nameLength:i32][setName:ascii][null:u8]
 * nameLength counts the null. Total: 9 + nameLength bytes. S->C only. */
int bc_build_enter_set(u8 *buf, int buf_size, i32 object_id, const char *set_name);

/* Chat: [0x2C|0x2D][slot:u8][pad:3][len:u16][ascii...]
 * team=false -> 0x2C, team=true -> 0x2D. */
int bc_build_chat(u8 *buf, int buf_size,
                   i32 sender_id, bool team, const char *message);

/* A torpedo or pulse bolt that is in flight, for a player who joins meanwhile: the
 * original's host creates every such object for them.
 * [0x02][0][class:i32=0x8009][id:i32][kind:u8][position:3f][rotation:4f: w, x, y, z]
 * [velocity: 3 bytes of direction, speed f32][name: 0][star system: len, chars]
 * [shooter's ship:i32][target:i32][shooter's number:u8][seconds to homing:u8]
 * [point aimed at: 3 bytes of direction, length as a part of aim_bound] */
typedef struct {
    i32       id;
    u8        kind;
    bc_vec3_t pos, velocity;
    const u8 *system;
    int       system_len;
    i32       shooter_ship, target;     /* target -1: none */
    u8        shooter_number;
    bc_vec3_t aim;                      /* in the target's own frame */
    f32       aim_bound;                /* the target's radius */
    const char *name;               /* NULL: none */
    bool      pulse;                /* a bolt is turned along its flight, a torpedo is not */
} bc_torpedo_object_t;

int bc_build_torpedo_object(u8 *buf, int buf_size, const bc_torpedo_object_t *torpedo);

/* Score: [0x37][player_id:i32][kills:i32][deaths:i32][score:i32]
 * 17 bytes total. Sent once per player to a newly joining client.
 * player_id is the network player ID (GetNetID()/wire_slot), not object_id.
 * Stock BC sends one message per player (not batched). */
int bc_build_score(u8 *buf, int buf_size,
                    i32 player_id, i32 kills, i32 deaths, i32 score);

/* ScoreChange: [0x36][killer_id:i32][if killer!=0: kills:i32, killer_score:i32]
 *              [victim_id:i32][deaths:i32][update_count:u8]
 *              [{player_id:i32, score:i32}...]
 * Variable length. Sent when a kill occurs. killer_id=0 for environmental kills.
 * killer_id/victim_id/player_id use network player IDs (GetNetID()/wire_slot).
 * extra_scores is an array of {player_id, score} pairs for damage-share updates. */
typedef struct {
    i32 player_id;
    i32 score;
} bc_score_entry_t;

int bc_build_score_change(u8 *buf, int buf_size,
                           i32 killer_id, i32 killer_kills, i32 killer_score,
                           i32 victim_id, i32 victim_deaths,
                           const bc_score_entry_t *extra, int extra_count);

/* ScoreInit (team mode join sync):
 * [0x3F][player_id:i32][kills:i32][deaths:i32][score:i32][team_id:u8]
 * 18 bytes total.
 * team_id: 0/1, or 255 when no team assignment exists. */
int bc_build_score_init(u8 *buf, int buf_size,
                         i32 player_id, i32 kills, i32 deaths, i32 score,
                         u8 team_id);

/* TeamScore (team mode aggregate update):
 * [0x40][team_id:u8][team_kills:i32][team_score:i32]
 * 10 bytes total. */
int bc_build_team_score(u8 *buf, int buf_size,
                         u8 team_id, i32 team_kills, i32 team_score);

/* TeamMessage: [0x41][player_id:i32][team_id:u8]
 * 6 bytes total. Assigns a player to a team. */
int bc_build_team_message(u8 *buf, int buf_size, i32 player_id, u8 team_id);

/* EndGame: [0x38][reason:i32]
 * 5 bytes total. Sent when frag/time limit reached.
 * Reason codes: 0=over, 1=time_up, 2=frag_limit, 3=score_limit,
 *               4=starbase_dead, 5=borg_dead, 6=enterprise_dead */
#define BC_END_REASON_OVER          0
#define BC_END_REASON_TIME_UP       1
#define BC_END_REASON_FRAG_LIMIT    2
#define BC_END_REASON_SCORE_LIMIT   3
#define BC_END_REASON_STARBASE_DEAD 4
int bc_build_end_game(u8 *buf, int buf_size, i32 reason);

/* RestartGame: [0x39]
 * 1 byte total. */
int bc_build_restart_game(u8 *buf, int buf_size);

/* --- PythonEvent (0x06) builders --- */

/* PythonEvent factory IDs */
#define BC_FACTORY_SUBSYSTEM_EVENT  0x00000101
#define BC_FACTORY_OBJ_PTR_EVENT    0x0000010C
#define BC_FACTORY_OBJECT_EXPLODING 0x00008129
#define BC_FACTORY_SUBSYSTEM_CONTROL_EVENT  0x00000104  /* SubsysStatus (0x0A): +1 byte */
#define BC_FACTORY_CHAR_EVENT               0x00000105  /* SetPhaserLevel (0x12), TorpTypeChange (0x1B): +1 byte */
#define BC_FACTORY_START_FIRING_EVENT       0x00008128  /* StartFiring (0x07): +8 bytes, always duplicate pair */
#define BC_FACTORY_START_WARP_EVENT         0x0000812A  /* StartWarp (0x10): +string +4×f32 */

/* PythonEvent type constants */
#define BC_EVENT_ADD_TO_REPAIR      0x008000DF
#define BC_EVENT_REPAIR_COMPLETED   0x00800074
#define BC_EVENT_REPAIR_CANNOT      0x00800075
#define BC_EVENT_OBJECT_EXPLODING   0x0080004E
#define BC_EVENT_MISSION_START      0x00800015

/* ObjPtrEvent network event types (factory BC_FACTORY_OBJ_PTR_EVENT).
 * Account for ~45% of combat PythonEvent traffic (see pythonevent-wire-format.md).
 * obj_ptr meaning varies by event type (target ID, subsystem ID, etc.).
 * Phaser/tractor fire each generate two events: start-specific + WEAPON_FIRED. */
#define BC_EVENT_WEAPON_FIRED       0x0080007C  /* obj_ptr = target ID or 0 */
#define BC_EVENT_PHASER_STARTED     0x00800081  /* obj_ptr = target ID */
#define BC_EVENT_PHASER_STOPPED     0x00800083  /* obj_ptr = target ID */
#define BC_EVENT_TRACTOR_STARTED    0x0080007D  /* obj_ptr = target ID */
#define BC_EVENT_TRACTOR_STOPPED    0x0080007F  /* obj_ptr = target ID */
#define BC_EVENT_REPAIR_PRIORITY    0x00800076  /* obj_ptr = subsystem ID */
#define BC_EVENT_STOP_AT_TARGET     0x008000DC  /* obj_ptr = target ID or 0; host-only (opcode 0x09) */
#define BC_EVENT_SUBSYS_STATUS      0x0080006C  /* SubsysStatus (0x0A) receiver override */
#define BC_EVENT_START_FIRING       0x008000D7  /* StartFiring (0x07) receiver override */
#define BC_EVENT_STOP_FIRING        0x008000D9  /* StopFiring (0x08) receiver override */
#define BC_EVENT_SUBSYSTEM_STATE_CHANGED  0x008000DD
#define BC_EVENT_START_FIRING_NOTIFY 0x008000D8 /* what StartFiring (0x07) carries */
#define BC_EVENT_STOP_FIRING_NOTIFY 0x008000DA /* what StopFiring (0x08) carries on the wire */
#define BC_EVENT_SET_PHASER_LEVEL   0x008000E0  /* SetPhaserLevel (0x12) pass-through */
#define BC_EVENT_START_WARP         0x008000ED  /* StartWarp (0x10) receiver override */
#define BC_EVENT_TORP_TYPE_CHANGE   0x008000FE  /* TorpTypeChange (0x1B): the sender's notify number */

/* The player event (0x17): factory and event numbers.
 * Wire format: [0x17][factory:i32][event_code:i32][src:i32][tgt:i32][wire_peer:u8]
 * 18 bytes total. */
#define BC_FACTORY_DELETE_PLAYER_UI  0x00000866
#define BC_EVENT_NEW_PLAYER          0x008000F1  /* adds player to engine player list */
#define BC_EVENT_PLAYER_REMOVED      0x00060005  /* not sent for a leaver: that is 0x18 */

/* SubsystemEvent: [0x06][factory=0x101:i32][event_type:i32][source:i32][dest:i32]
 * 17 bytes total. Used for ADD_TO_REPAIR_LIST, REPAIR_COMPLETED, etc. */
int bc_build_python_subsystem_event(u8 *buf, int buf_size,
                                     i32 event_type,
                                     i32 source_obj_id,
                                     i32 dest_obj_id);

/* SubsysStatus: [0x0A][factory=0x104:i32][event_type=0x008000DD:i32][source=0:i32]
 *   [system id:i32][on:u8]
 * 18 bytes. A system of a ship was switched on or off. */
int bc_build_system_switch(u8 *buf, int buf_size, i32 system_id, bool on);

/* ObjPtrEvent: [0x06][factory=0x010C:i32][event_type:i32][source:i32][dest:i32][obj_ptr:i32]
 * 21 bytes total. Carries weapon-fire and tractor/repair-priority events.
 * obj_ptr is the network object ID of a third referenced object (e.g. the weapon). */
int bc_build_python_obj_ptr_event(u8 *buf, int buf_size,
                                   i32 event_type,
                                   i32 source_obj_id,
                                   i32 dest_obj_id,
                                   i32 obj_ptr);

/* ObjectExplodingEvent: [0x06][factory=0x8129:i32][event_type=0x4E:i32]
 *   [source:i32][dest:i32][killer_id:i32][lifetime:f32]
 * 25 bytes total. */
int bc_build_python_exploding_event(u8 *buf, int buf_size,
                                     i32 source_obj_id,
                                     i32 dest_obj_id,
                                     i32 firing_player_id,
                                     f32 lifetime);

/* --- Tier 2: Generic builders --- */

/* StateUpdate: [0x1C][obj:i32][time:f32][dirty:u8][field_data...] */
int bc_build_state_update(u8 *buf, int buf_size,
                           i32 object_id, f32 game_time, u8 dirty_flags,
                           const u8 *field_data, int field_data_len);

/* StopFiring: [0x08][factory=0x101:i32][event_type:i32][source:i32=0][weapon_id:i32]
 * 17 bytes total. weapon_id is the system that lets go: phasers or tractor beams. */
int bc_build_stop_firing(u8 *buf, int buf_size, i32 weapon_id);

/* StartWarp (0x10): the ship warps to the set of this module ("Systems.Biranu.Biranu1"),
 * to arrive at `out`, `seconds` later. 0: too long a name, or no room. */
int bc_build_start_warp(u8 *buf, int buf_size, i32 object_id, const char *module,
                        bc_vec3_t out, f32 seconds);

/* StartFiring (0x07) of a weapon system at a ship, aimed at its middle. */
int bc_build_start_firing(u8 *buf, int buf_size, i32 weapon_id, i32 target_id);
/* The same at a point of its hull */
int bc_build_start_firing_at(u8 *buf, int buf_size, i32 weapon_id, i32 target_id, bc_hull_point_t aim);

/* TorpTypeChange (0x1B): the ship's torpedo system loads the kind in this slot. */
int bc_build_torpedo_type(u8 *buf, int buf_size, i32 system_id, u8 slot);

/* Generic event: [opcode][extra_data...]
 * Covers 0x07,0x08,0x09,0x0A,0x0B,0x0C,0x0E,0x0F,0x10,0x11,0x12,0x15,0x1B */
int bc_build_event_forward(u8 *buf, int buf_size,
                            u8 opcode, const u8 *data, int data_len);

#endif /* OPENBC_GAME_BUILDERS_H */
