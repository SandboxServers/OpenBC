#ifndef OPENBC_SERVER_DISPATCH_H
#define OPENBC_SERVER_DISPATCH_H

#include "openbc/torpedo_tracker.h"
#include "openbc/types.h"
#include "openbc/net.h"
#include "openbc/ship_state.h"
#include "openbc/ship_data.h"
#include "openbc/combat.h"
#include "openbc/game_events.h"

/* Handle an incoming game packet (decrypt, parse transport, dispatch). */
void bc_handle_packet(const bc_addr_t *from, u8 *data, int len);

/* Handle one game message of a player's, already taken out of its packet. */
void bc_handle_payload(int peer_slot, u8 *payload, int len);

/* Handle a GameSpy query or master server challenge. */
/* What a server browser is told: counts, names, mode and map as things stand. */
void bc_refresh_query_info(void);
void bc_handle_gamespy(bc_socket_t *sock, const bc_addr_t *from,
                       const u8 *data, int len);

/* Find the peer that owns an object_id. Returns peer_slot or -1. */
int find_peer_by_object(i32 object_id);
/* The seat, the base's among them, whose ship in play or burning wreck has this very
 * number, or -1. */
int find_hit_ship(i32 object_id);

/* A system of a living ship was left damaged by something other than the hit itself: it goes
 * on the repair list and everybody is told, as after a hit. */
void bc_announce_damage(int slot, int hp_index);

/* Find the minimum efficiency among Powered ser_list entries whose children
 * include subsystems of the given type. Returns 1.0f if none found.
 * Used by the simulation tick in the main loop. */
f32 bc_powered_efficiency(const bc_ship_state_t *ship,
                          const bc_ship_class_t *cls,
                          const char *child_type);

/* Set what is left of a system of a player's ship, as the original's scripts can,
 * and tell the clients as of damage. `by` is kept as the cause if the ship is lost by it. */
void bc_set_condition(int slot, int hp_index, f32 value, const char *by);

/* The blast a ship of a mission's making ends in, when it has burned out: a tenth of its
 * hull, falling to nothing at twice its radius, shared over a ship's six shields first
 * (the original's loadspacehelper and ApplySplashDamage); a mod's data may say another
 * strength and reach. Players' ships have none. */
void bc_server_blast(int from_slot);

/* A ship the server flies fires a pulse from this cannon (its object id) at the target,
 * dir pointing to where the target will be: told to everybody and flown here. Says false
 * if it has no such cannon. */
bool bc_server_fire_pulse(int slot, i32 cannon_id, i32 target_id, bc_vec3_t dir);

/* Queue systems too damaged to work for repair, and tell the clients. */
/* Tell everyone what a repair tick finished or gave up on. */
void bc_send_repair_events(int slot, const bc_repair_event_t *events, int count);
void bc_queue_repairs(int slot);
/* Say what a wreck's repair list gets when its explosion ends. Every simulation tick. */
void bc_wrecks_burn_out(f32 dt);

/* Do dt worth of damage with the phasers a ship holds on its target, if any.
 * Called from the main loop's simulation tick: beams advance every frame. */
void bc_phaser_hold_step(int shooter_slot, f32 dt);

/* Switch the shields for a cloak, and tell everybody if that changed anything. */
void bc_cloak_switches_shields(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                               bool on);

/* One tick of a ship's cloaking device. Called from the main loop's simulation tick. */
void bc_cloak_run(int slot, const bc_ship_class_t *cls, f32 dt);

/* Turn a ship's held phasers on another target, -1 for none; the damage still due on the
 * old one is done. For the ships the server flies. */
void bc_phaser_aim_at(int slot, i32 target_id);

/* A ship the server flies fires a torpedo tube, by its place among the class's systems:
 * everybody is told, and the torpedo flies. The target's object number, 0 for none; aim is
 * a point in the target's own frame. Whether the tube is ready is the caller's to know.
 * False: nothing flew, as the ship has no such part or no torpedo to fire, or too
 * much is under way. That the part is a
 * tube is the caller's to know, too. */
bool bc_ship_fires_torpedo(int slot, int part, i32 target_id, bc_vec3_t aim);

/* Tell everybody that its torpedo system, by its place, loads the kind in this slot. */
void bc_ship_tells_torpedo_type(int slot, int system, u8 kind);

/* A ship the server flies has run into another: damage by the force of it, at a point in the
 * world. As on the original's host, which does that itself where no player's ship is in it.
 * again: they touched a tick ago already. */
void bc_ship_collided(int slot, f32 force, bc_vec3_t at, bool again);

/* A point of a ship's own frame as the fire messages tell it. */
bc_hull_point_t bc_hull_point_of(const bc_ship_class_t *cls, bc_vec3_t at);

/* End the phasers and the tractor beam a ship holds: its player is put out, and what
 * they send is no longer heard, their own word to stop included. */
void bc_let_go_beams(int slot);

/* What the planets, suns and nebulae of the map do to a ship in dt seconds. Returns
 * false if that was its end. */
bool bc_world_step(int slot, f32 dt);

/* A ship the server flies warps, of a campaign mission: to the set of `module`, in the place
 * `to` or, below 0, the one of the set's name, to arrive at `at` facing `fwd`. Beams from it and at it stop first. false: it cannot warp now. */
bool bc_server_warp_ship(int slot, const char *module, int to, bc_vec3_t at, bc_vec3_t fwd,
                         bc_vec3_t up, f32 seconds);
/* Steps that warp and its arrival. true while the ship is on its way. */
bool bc_server_warp_step(int slot, f32 dt);
/* A ship of the server's starts a beam: noted, to be stopped at a warp. false: one of the two
 * is in warp, and no game may be told of it. */
bool bc_server_beam(int slot, i32 system, i32 target_id);

/* A player leaves: the ship explodes, lost to nobody. The torpedoes on their way stay
 * the player number's. */
void bc_lose_leaving_ship(int slot);

/* Who gets a seat has not been told of any wreck; and once
 * they have passed the file checks, their seat's last wreck goes from the others' screens. */
void bc_forget_seat_wrecks(int slot);
void bc_clear_seat_wreck(int slot);
/* The viewer has been sent the ship the seat flies now. */
void bc_note_ship_held(int viewer, int slot);
/* No seat has flown anything: for a server that starts over. */
void bc_forget_ship_numbers(void);
/* How long the seat's last wreck may still burn on somebody's screen; 0 if it does not,
 * and with --keep-wrecks. A newcomer is not started in the seat meanwhile: the new ship
 * would have the wreck's number and its parts' numbers. */
f32 bc_seat_wreck_seconds(int slot);
void bc_game_clock_restarted(f32 dropped);
/* Once a tick: whoever had no room for a wreck's removal is sent it now. */
void bc_wrecks_tick(void);

/* Pull at the ship a player holds in a tractor beam, if any, for dt. */
void bc_tractor_hold_step(int slot, f32 dt);

/* Torpedo callbacks for bc_torpedo_tick() -- defined in server_dispatch.c,
 * called from the main loop's simulation tick. */
f32 bc_torpedo_hit(const bc_torpedo_t *torpedo, i32 ship_id, bc_vec3_t point,
                   void *user_data);
bool bc_torpedo_target(i32 target_id, bc_vec3_t aim, bc_torpedo_target_t *out,
                       void *user_data);
bool bc_torpedo_meet(int shooter_slot, i32 shooter_ship, u8 place, bc_vec3_t from, bc_vec3_t to,
                     i32 *out_id, bc_vec3_t *out_point, void *user_data);

/* End the round as time up, once, when its time has run out. */
void bc_check_time_limit(void);
/* Ends the round if somebody's points, or a team's, have reached the limit. */
void bc_check_score_limit(void);

/* End the round for everybody, with one of the BC_END_REASON_ numbers. */
void bc_end_round(i32 reason, const char *why);

/* The owner's: the round ends, if it has not, and the next begins at once. True if it
 * has to wait first, for a ship in warp. */
bool bc_restart_round(const char *why);

/* What the mission's script settles about the limit, whatever was asked for: Mission5
 * has no score limit. Call once the map is known; true if that changed the setting. */
bool bc_mission_limit_rules(void);

#endif /* OPENBC_SERVER_DISPATCH_H */
