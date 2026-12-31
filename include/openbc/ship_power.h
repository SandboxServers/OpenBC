#ifndef OPENBC_SHIP_POWER_H
#define OPENBC_SHIP_POWER_H

#include "openbc/types.h"
#include "openbc/buffer.h"
#include "openbc/ship_state.h"
#include "openbc/ship_data.h"

/* Build a StateUpdate with dirty=0x20 for hierarchical subsystem health.
 * Uses the ship's serialization list (ser_list) with 10-byte budget round-robin.
 * start_idx is position in ser_list.entries[]. Writes subsystems starting there,
 * wrapping at list end, stopping after 10 bytes or a full cycle.
 * is_own_ship: true when sending to the ship's owner (has_power_data=false,
 *   no power_pct byte for Powered entries).  false for remote observers
 *   (has_power_data=true, includes power_pct byte).
 * Returns bytes written to buf, or 0 if nothing to send.
 * *next_idx is set to the next round-robin position for the caller to persist. */
int bc_ship_build_health_update(const bc_ship_state_t *ship,
                                 const bc_ship_class_t *cls,
                                 f32 game_time,
                                 u8 start_idx, u8 *next_idx,
                                 bool is_own_ship,
                                 u8 *buf, int buf_size);

/* The same block without a message around it, for an update that holds more. The bits
 * of a message share their bytes, so it must be written to the same buffer as the
 * rest. The class must have systems. */
bool bc_ship_write_health(bc_buffer_t *fb, const bc_ship_state_t *ship,
                          const bc_ship_class_t *cls,
                          u8 start_idx, u8 *next_idx, bool is_own_ship);

/* The part of a spawn message about the ship's systems: health, power, what is on.
 * ship is NULL for a new ship, with everything whole. Returns its length or -1. */
int bc_ship_build_spawn_health(const bc_ship_state_t *ship,
                               const bc_ship_class_t *cls, u8 *buf, int size);

/* Whether the state of a ship's systems, as a create carries it after the names, is
 * all there for this class and every setting in it is one the game has. */
bool bc_ship_spawn_state_is_sound(const bc_ship_class_t *cls, const u8 *state, int len);

/* The switch each system has in that state, by its place in the serialization list:
 * 1 on, 0 off, -1 none or not told. False if the state is not sound. */
bool bc_ship_spawn_switches(const bc_ship_class_t *cls, const u8 *state, int len,
                            i8 switches[BC_SS_MAX_ENTRIES]);

/* Tick the reactor/power simulation: generate power, distribute to consumers,
 * compute efficiency ratios. Call once per frame. */
/* What the reactor makes in one second as it is now: nothing when it is disabled. */
f32 bc_ship_power_made(const bc_ship_state_t *ship, const bc_ship_class_t *cls);

void bc_ship_power_tick(bc_ship_state_t *ship,
                        const bc_ship_class_t *cls,
                        f32 dt);

/* The same for a ship the caller flies, as a player's own game has it: a system gets
 * the part of its demand the conduits and batteries can still meet, and works at that. */
void bc_ship_power_own_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 dt);

/* Engines that are whole and switched on, but got no power this tick. */
bool bc_ship_engines_starved(const bc_ship_state_t *ship, const bc_ship_class_t *cls);

/* Apply remote power allocation values from an incoming StateUpdate (0x1C)
 * subsystem block (dirty flag 0x20) to server ship state.
 *
 * This reads only the power percentage of Powered entries; a system that is off is
 * announced by 0x0A instead.
 * Health bytes are consumed for stream alignment but not applied.
 *
 * Returns number of powered entries updated, or 0 if no applicable 0x20 block
 * is present/usable in the payload. */
int bc_ship_apply_remote_power_state(const u8 *state_update,
                                     int state_update_len,
                                     const bc_ship_class_t *cls,
                                     bc_ship_state_t *ship);

/* The power one subsystem gets, as a fraction of its normal power: what its system is
 * set to (up to 1.25) times how much of that the reactor supplies. 1 for one that
 * needs none. */
f32 bc_ship_power_to(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                     int subsystem);

/* What the impulse engines can give, as a fraction of the class's top speed and
 * accelerations: their power times the average condition of the engines, a disabled
 * one counting for nothing. 0 when the whole system is disabled. */
f32 bc_ship_engine_power(const bc_ship_state_t *ship, const bc_ship_class_t *cls);

/* Whether the system, or the part of one, with this place among the figures of health has
 * worn below its threshold, or is made of parts that all have. */
bool bc_ship_part_disabled(const bc_ship_state_t *ship, const bc_ship_class_t *cls, int hp);

/* The owner set a system (by its place in the serialization list) to so many percent.
 * False if it has no power setting. */
bool bc_ship_set_power(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                       int index, u8 percent);

/* Take power straight from the batteries, the main one first, whatever the conduits
 * carry. What they do not have is not missed: the host leaves no player's ship short. */
void bc_ship_take_power(bc_ship_state_t *ship, f32 amount);

/* Put power back: the main battery first, then the backup. */
void bc_ship_return_power(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 amount);

/* The owner switched the system with this object ID on or off: shields that are off
 * stop nothing, weapons that are off do not charge. Returns its place in the
 * serialization list, or -1 if the ship has no such system or it is the cloak, which
 * goes by the ship's own updates. */
int bc_ship_switch_system(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                          i32 system_id, bool on);

/* The message that puts a ship into the game as the original writes it: create player
 * object (0x03, with the team) for a player's ship, create object (0x02) for one the
 * server flies. Where it is and which way it faces come from the ship; `health` is the
 * ship again, or NULL for a new one with everything whole. Returns its length or -1. */
int bc_ship_build_create(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                         const bc_ship_state_t *health, bool player, const char *name,
                         const char *system, u8 *buf, int size);

#endif /* OPENBC_SHIP_POWER_H */
