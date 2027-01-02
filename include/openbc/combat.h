#ifndef OPENBC_COMBAT_H
#define OPENBC_COMBAT_H

#include "openbc/types.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/movement.h"

/* --- Weapon charge/cooldown ticks --- */

/* Weapon tick interval (seconds). Stock ticks WeaponSystem children at 3 Hz
 * (~0.33s), not per-frame. Per-frame ticking would advance phaser charge and
 * torpedo reload ~10x faster than stock (~30 Hz main loop). The simulation
 * loop accumulates dt and steps the charge/cooldown ticks at this interval,
 * mirroring the power-system 1 Hz gate (bc_ship_power_tick). */
#define BC_WEAPON_TICK_INTERVAL  (1.0f / 3.0f)  /* exactly 3 Hz (stock WeaponSystem cadence) */

/* Tick phaser/pulse weapon charge (recharge toward max_charge).
 * power_level: 0.0-1.0, affects recharge rate, as does the bank's health. A bank
 * whose group is disabled does not charge.
 * Stock charges the phaser banks of others a quarter faster than the player's own,
 * and to a dedicated server every ship is another's. Cannons get no such quarter. */
#define BC_RECHARGE_FACTOR 1.25f
void bc_combat_charge_tick(bc_ship_state_t *ship,
                           const bc_ship_class_t *cls,
                           f32 power_level, f32 dt);
/* As a server charges them, after the hold or idle tick of the same frame: a phaser bank
 * is charged by the clock that discharges it, so its first step comes a whole one after its
 * beam ends. The cannons get cannons_dt, which may be 0. */
void bc_combat_charge_step(bc_ship_state_t *ship,
                           const bc_ship_class_t *cls,
                           f32 power_level, f32 cannons_dt);
/* The same for the ship a client flies itself, as the bot does: no quarter. */
void bc_combat_charge_own_tick(bc_ship_state_t *ship,
                               const bc_ship_class_t *cls,
                               f32 power_level, f32 dt);

/* Tick torpedo tube cooldowns (count down toward 0). */
void bc_combat_torpedo_tick(bc_ship_state_t *ship,
                            const bc_ship_class_t *cls,
                            f32 dt);

/* --- Phaser / Pulse fire --- */

/* Check if phaser bank can fire (charge >= min, not cloaked, subsystem alive). */
bool bc_combat_can_fire_phaser(const bc_ship_state_t *ship,
                               const bc_ship_class_t *cls,
                               int bank_idx);

/* Fire phaser. Builds PulseFire packet. Resets charge to 0.
 * Returns bytes written to buf, or -1 on error / cannot fire. */
int bc_combat_fire_phaser(bc_ship_state_t *shooter,
                          const bc_ship_class_t *cls,
                          int bank_idx,
                          i32 target_id,
                          u8 *buf, int buf_size);

/* Is this object ID the ship's phaser group? A class without part
 * numbers in its data, as a mod's may be, cannot tell its groups apart, so any of
 * its own systems counts. */
bool bc_combat_is_phaser_group(const bc_ship_state_t *ship,
                               const bc_ship_class_t *cls, i32 weapon_id);

/* A beam charges, grows, and then stays on the target. It discharges the bank
 * from the time it grows, and does damage only once it is there, whenever it has
 * been on the target for longer than BC_BEAM_DAMAGE_SEC. */
#define BC_BEAM_CHARGE_SEC 0.35f
#define BC_BEAM_GROW_SEC   0.25f
#define BC_BEAM_DAMAGE_SEC 0.5f

/* Every weapon looks this often, by a clock of its own, whether it can open fire,
 * and by another it loses the charge of so much firing at once. A full bank of
 * 5 therefore fires for 4.95 to 5.28 s after it is charged up. */
#define BC_BEAM_STEP_SEC   0.33f
#define BC_GUN_FRAME_SEC   (1.0f / 64.0f)  /* a turn of the original host's loop */
/* A bank that is not firing opens up only on what is this near (PhaserBank's maximum
 * range, which no script of the game changes); one that fires goes on beyond it. */
#define BC_PHASER_MAX_RANGE 700.0f

/* A beam is that long, from where it leaves the bank to what it meets first: what is
 * farther takes nothing, though the bank goes on firing. */
bool bc_combat_beam_reaches(bc_vec3_t from, bc_vec3_t point);

/* Let the discharge clocks run while the phasers are not held. */
void bc_combat_phaser_idle_tick(bc_ship_state_t *ship, f32 dt);

/* Is there a bank that fires, or could, at the target? */
bool bc_combat_phasers_ready(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                             const bc_ship_state_t *target);

/* For each bank, how far from the beam's start it meets the target's bubble or hull: what
 * the damage falls off over. Call before the two below; without it they measure to the
 * point aimed at, as they do for a target whose hull is not known. */
void bc_combat_phaser_reaches(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                              const bc_ship_state_t *target,
                              const bc_ship_class_t *target_cls);

/* A bank's damage, worked out for the ship aimed at (aimed: how far that is, unless the
 * bank's reach is measured), as it is on another ship the beam meets first, met away. */
f32 bc_combat_phaser_carried(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                             int bank, f32 damage, f32 aimed, f32 met);

/* Advance the phasers a ship holds on target by dt, and return the damage they
 * do. A bank that works and points at the target fires until its charge is gone,
 * and starts again once it has min_firing_charge. Most ships fire one bank at a
 * time, the next one when it is spent; the others fire all of them. Damage per second is
 * max_damage by the health of the bank and its group, by half (a quarter at the
 * low setting, which discharges 0.35 a second and not 1), and less in proportion
 * beyond max_damage_distance.
 * Each bank's beam is a hit of its own: hits, if given, has room for
 * BC_MAX_PHASER_BANKS and gets the damage of each. */
f32 bc_combat_phaser_hold_tick(bc_ship_state_t *ship,
                               const bc_ship_class_t *cls,
                               const bc_ship_state_t *target,
                               f32 dt, f32 *hits);

/* The same for a ship that charges itself, as a player's own game and a computer captain
 * do (bc_combat_charge_own_tick): it fires and charges nothing here. */
f32 bc_combat_phaser_hold_own_tick(bc_ship_state_t *ship,
                                   const bc_ship_class_t *cls,
                                   const bc_ship_state_t *target, f32 dt);

/* What an atmosphere or a nebula does: every shield facing loses shields and, if the
 * shields are off or one of them is down after that, the hull loses hull. Says whether
 * the hull was hurt. */
/* A ship is lost with its hull or its first critical system: says so in its state. */
void bc_combat_check_lost(bc_ship_state_t *target, const bc_ship_class_t *cls);

bool bc_combat_apply_burn(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                          f32 shields, f32 hull);

/* Stop holding the phasers. Returns the damage for the time on target not yet
 * counted, by bank in hits as above; none without cls and target. */
f32 bc_combat_phaser_release(bc_ship_state_t *ship, const bc_ship_class_t *cls,
                             const bc_ship_state_t *target, f32 *hits);

/* --- Torpedo fire --- */

/* Check if torpedo tube can fire. */
bool bc_combat_can_fire_torpedo(const bc_ship_state_t *ship,
                                const bc_ship_class_t *cls,
                                int tube_idx);

/* Fire torpedo. Builds TorpedoFire packet. Sets cooldown.
 * direction = normalized velocity direction for the torpedo.
 * player_id = the firing player's number on the wire.
 * Returns bytes written, or -1. */
int bc_combat_fire_torpedo(bc_ship_state_t *shooter,
                           const bc_ship_class_t *cls,
                           int tube_idx,
                           i32 target_id,
                           bc_vec3_t direction,
                           u8 player_id,
                           u8 *buf, int buf_size);

/* Switch torpedo type. Imposes reload delay on all tubes. */
void bc_combat_switch_torpedo_type(bc_ship_state_t *ship,
                                   const bc_ship_class_t *cls,
                                   u8 new_type);

/* --- Damage --- */

/* Determine which shield facing an impact lands on.
 * impact_dir points OUTWARD, from the target's centre toward the impact (so
 * toward the attacker), in world space. Any length.
 * Returns shield index (0-5). */
int bc_combat_shield_facing(const bc_ship_state_t *target,
                            bc_vec3_t impact_dir);

/* Find the systems within damage_radius of an impact, measured from the edge of
 * each system's own sphere. The hull is left out, since it is hurt wherever the
 * ship is hit, and so are systems that cannot be targeted, as the weapon groups.
 * Pods and nacelles come with the number of their HP slot.
 * search_radius scales each system's own radius (1.0 = as in the data).
 * Returns the number of indices written to out_indices. */
int bc_combat_find_hit_subsystems(const bc_ship_class_t *cls,
                                  bc_vec3_t local_impact, f32 damage_radius,
                                  f32 search_radius,
                                  int *out_indices, int max_out);

/* Apply damage to target with shield absorption.
 * impact = offset from the target's centre to the impact point, in world space.
 *   Its direction picks the shield facing; its position picks the subsystems.
 * area_effect: true = damage/6 per shield facing, false = single facing.
 * damage_radius: size of the hit (scaled by the target's
 *   damage_radius_multiplier; pass 0.0 to hurt the hull alone).
 * search_radius: scales each system's own radius; 1.0 = as in the data.
 * Shields absorb first. What gets through does its full damage to the hull and
 * to each working system hit; neither shields the other. The ship is lost with its hull
 * or its first critical system. */
void bc_combat_apply_damage(bc_ship_state_t *target,
                            const bc_ship_class_t *cls,
                            f32 damage, f32 damage_radius,
                            bc_vec3_t impact,
                            bool area_effect,
                            f32 search_radius);

/* Same, with the impact point already in the ship's own frame
 * (+X right, +Y forward, +Z up). */
void bc_combat_apply_damage_local(bc_ship_state_t *target,
                                  const bc_ship_class_t *cls,
                                  f32 damage, f32 damage_radius,
                                  bc_vec3_t local_impact,
                                  bool area_effect,
                                  f32 search_radius);

/* Apply one weapon hit. from_dir points from the target's centre toward the
 * shooter, in world space: it picks the shield facing. local_hit is the point
 * hit, in the ship's own frame: a client aims at a system's centre, which can be
 * on the far side of the ship. A facing below 10% stops nothing; from there to
 * 60% it lets part of the damage through, 60% of it falling to none. What gets
 * through does its full damage to the hull and to each system within
 * damage_radius. */
f32 bc_combat_apply_weapon(bc_ship_state_t *target,
                            const bc_ship_class_t *cls,
                            f32 damage, f32 damage_radius,
                            bc_vec3_t from_dir, bc_vec3_t local_hit);

/* The same for a torpedo, whose blast shrinks with the damage it has left. */
f32 bc_combat_apply_torpedo(bc_ship_state_t *target,
                             const bc_ship_class_t *cls,
                             f32 damage, f32 damage_radius,
                             bc_vec3_t from_dir, bc_vec3_t local_hit);

/* Where a shot from `from` (world space) at the point `aim` of a ship without a hull shape
 * hits it, in the ship's own frame: where it comes into the box around the middles of the
 * ship's systems, half as far off for the stock ships as one with their radii would be.
 * The point aimed at itself is inside the ship, and every shot would hit the same system. */
bc_vec3_t bc_combat_rough_hit(const bc_ship_state_t *target, const bc_ship_class_t *cls,
                              bc_vec3_t from, bc_vec3_t aim);

/* What a shot on its way from one point to another, in world space, meets of a ship
 * whose hull shape is known. A facing below 10% stops nothing. */
typedef enum { BC_STRIKE_NONE, BC_STRIKE_SHIELD, BC_STRIKE_HULL } bc_strike_t;
bc_strike_t bc_combat_strike(const bc_ship_state_t *target, const bc_ship_class_t *cls,
                             bc_vec3_t from, bc_vec3_t to, int *facing,
                             bc_vec3_t *local);

/* A shot traced to a ship whose hull shape is known: to the shields, and what they let
 * through on to the hull, where it hurts the systems around the point it hits. False if
 * it misses. */
typedef struct {
    f32 shields, hull;        /* strength of the hits, which is what earns points */
    f32 again, again_radius;  /* the part of hull that hit once more, and its blast:
                               * a hole of its own; 0 if nothing did */
    bc_vec3_t at;             /* where it came to the hull, or else to the shields,
                               * in the target's own frame */
    f32 radius;               /* of the blast at the hull; 0 if none got there */
    int facing;               /* the shield it met, -1 = none */
    f32 flies_on;             /* damage a torpedo still carries: it got through the
                               * shields and has yet to reach the hull */
} bc_hits_t;
typedef struct {
    bc_vec3_t from, to;       /* world space; to is past what is aimed at */
    f32       damage;
    f32       damage_radius;
    bool      shrinks;        /* a torpedo's blast shrinks with the damage it has left */
    bool      past_shields;   /* goes to the hull though the facing holds, see below */
} bc_shot_t;
bool bc_combat_apply_shot(bc_ship_state_t *target, const bc_ship_class_t *cls,
                          const bc_shot_t *shot, bc_hits_t *hits);

/* What a hit on a ship without a hull shape counts for, from what it did: the shields lost
 * by it, whether anything behind them was hurt, and what hit again there, which is what
 * bc_combat_apply_weapon() and bc_combat_apply_torpedo() return. As for one with a shape,
 * in full. */
void bc_combat_count_hit(bc_hits_t *hits, f32 damage, f32 shields_lost, bool hurt, f32 again);

/* Which banks' last damage, on letting go, goes past the shields: a bit for each bank
 * that has a target but the first, even if it owes nothing just then. In the original the target holds which facing the line
 * test last found, the first damage done takes it and the next is a hull hit
 * (PhaserBank::ApplyDamage, ShipClass::HandleWeaponHit). Ask before letting go. */
void bc_combat_release_past_shields(const bc_ship_state_t *ship, bool past[BC_MAX_PHASER_BANKS]);

/* Of the weapon at this place among the class's systems: whether it, or its group, has lost so
 * much health that it stops working, and whether a bank's or a cannon's arc holds a point. */
bool bc_combat_weapon_disabled(const bc_ship_state_t *ship, const bc_ship_class_t *cls, int hp);
bool bc_combat_weapon_bears(const bc_ship_state_t *ship, const bc_ship_class_t *cls, int hp,
                            bc_vec3_t at);

/* The size of a hit by a phaser bank. */
f32 bc_combat_bank_hit_radius(const bc_ship_class_t *cls, int bank);

/* Where a beam at aim leaves the bank: the point of its arc that faces aim. */
bc_vec3_t bc_combat_beam_start(const bc_ship_state_t *ship, const bc_ship_class_t *cls,
                               int bank, bc_vec3_t aim);
/* Where a bank is, for what is asked of the bank and not of its beam: a planet or sun
 * in the way, sensors. A phaser bank stands at the centre its arc lies around. */
bc_vec3_t bc_combat_bank_position(const bc_ship_state_t *ship,
                                  const bc_ship_class_t *cls, int bank);

/* A point in a ship's own frame (+X right, +Y forward, +Z up) in world space. */
bc_vec3_t bc_combat_ship_to_world(const bc_ship_state_t *ship, bc_vec3_t local);

/* Where a torpedo leaves the ship, and how fast: the ship's velocity adds to the
 * launch speed. A tube_id that is not one of its tubes counts as one at the
 * centre, pointing forward. */
void bc_combat_torpedo_launch(const bc_ship_state_t *ship,
                              const bc_ship_class_t *cls, i32 tube_id,
                              f32 launch_speed,
                              bc_vec3_t *out_pos, f32 *out_speed);

/* Size of a phaser hit, in game units, for a bank whose data names none: the
 * game's default. The stock ships have 0.08 to 0.25. */
#define BC_PHASER_HIT_RADIUS 0.25f

/* Size of a collision contact, in game units. */
#define BC_COLLISION_CONTACT_RADIUS 1.5f

/* Apply one collision report to one ship. local_points holds the contact points
 * in the ship's frame. As a stock server does it:
 *   - shields play no part;
 *   - the force is shared out between the contacts, see path2 below;
 *   - a contact hurts the hull and each working system it reaches, all by the
 *     full amount;
 *   - the next contact does whatever damage those had no health left for, added
 *     up. A second contact does nothing unless the first destroyed something;
 *   - the ship is lost with its first critical system, not only the hull, but
 *     the remaining contacts still count.
 * Returns the damage of the first contact. */
f32 bc_combat_apply_collision(bc_ship_state_t *target,
                              const bc_ship_class_t *cls,
                              f32 collision_force,
                              const bc_vec3_t *local_points, int point_count);

/* Path 1 — Direct collision: raw * 0.1 + 0.1, cap 0.5 (fractional). */
f32 bc_combat_collision_damage_path1(f32 collision_energy, f32 ship_mass,
                                      int contact_count);

/* Path 2 — Collision effect handler: raw * 900 + 500 (absolute HP), where raw =
 * energy / mass / contacts. Up to 0.01 the raw value itself is the damage. */
f32 bc_combat_collision_damage_path2(f32 collision_energy, f32 ship_mass,
                                      int contact_count);

/* --- Shield recharge --- */

/* Part of the power the shields get that ends up in them. */
#define BC_SHIELD_CHARGE_EFFICIENCY 0.85f

/* Shields charge once in this many seconds: the original looks at them every 0.33 s
 * and charges them when at least half a second has gone by. */
#define BC_SHIELD_STEP 0.66f

/* Recharge the shields, each facing for itself. All of them are lost when the
 * generator is disabled. Shields that are off, lowered or by the cloak, charge too:
 * a second's worth each BC_SHIELD_STEP, straight from the batteries.
 * power_level: 0.0-1.0, scales the recharge rate of shields that are on. */
void bc_combat_shield_tick(bc_ship_state_t *ship,
                           const bc_ship_class_t *cls,
                           f32 power_level, f32 dt);

/* --- Cloaking device --- */

/* Default cloak transition time (seconds). */
#define BC_CLOAK_TRANSITION_TIME  5.0f

/* Cloak energy threshold: if the cloaking device's power efficiency
 * drops below this, the cloak fails and decloaking begins. */
#define BC_CLOAK_ENERGY_THRESHOLD 0.8f

/* How long after a decloak is over the shields come on again (Issue #192). As a cloak
 * starts they go off at once: the original's ShieldDelay delays the cloaking there. */
#define BC_CLOAK_SHIELD_DELAY 1.0f

/* One frame of a player's cloaking device. Returns what is to be done to the shield
 * generator now: -1 switch it off, 1 switch it on, 0 leave it. */
int bc_cloak_step(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 efficiency,
                  f32 dt);

/* Begin cloaking. Shields functionally disabled (stop absorbing/recharging)
 * but HP preserved. Weapons disabled.
 * Returns false if ship cannot cloak (no device, dead, already cloaking/cloaked). */
bool bc_cloak_start(bc_ship_state_t *ship, const bc_ship_class_t *cls);

/* The owner has switched the cloak on. As the original's host does it, a ship that is
 * not cloaked starts at its device's next tick (BC_CLOAK_TICK, at any phase:
 * bc_cloak_device_tick); one still decloaking goes up again at once. False if the
 * ship cannot cloak. */
bool bc_cloak_ask(bc_ship_state_t *ship, const bc_ship_class_t *cls);

/* Whether the cloaking device is destroyed or too damaged to cloak. */
bool bc_cloak_disabled(const bc_ship_state_t *ship, const bc_ship_class_t *cls);

/* Cloaks a ship whose owner asked while the device was disabled, once it no longer
 * is. True when the cloak starts now. */
bool bc_cloak_resume(bc_ship_state_t *ship, const bc_ship_class_t *cls);

/* The owner has switched the cloak off: stops it, and whatever was still to start. True
 * if the cloak asked for had started, so that the shields were lowered for it; if not, they
 * are as their owner left them. */
bool bc_cloak_cancel(bc_ship_state_t *ship);

/* Begin decloaking. Ship becomes visible but shields/weapons stay offline
 * until transition completes (vulnerability window).
 * Returns false if not cloaked/cloaking. */
bool bc_cloak_stop(bc_ship_state_t *ship);

/* The idle device's slow tick: call each tick, before bc_cloak_tick. True when a cloak
 * that was asked for starts now: the shields are down from here. */
bool bc_cloak_device_tick(bc_ship_state_t *ship, const bc_ship_class_t *cls, f32 dt);

/* Advance cloak state machine timer. Call each tick.
 * cloak_efficiency: 0.0-1.0 power efficiency for the cloaking device.
 *   If below BC_CLOAK_ENERGY_THRESHOLD while CLOAKED, auto-decloak begins.
 *   Pass 1.0f to disable the energy-failure check.
 * On DECLOAKING->DECLOAKED transition: any shield facing at 0 HP set to 1.0. */
void bc_cloak_tick(bc_ship_state_t *ship, f32 cloak_efficiency, f32 dt);

/* Can the ship fire, and be held in a beam? Not while it is fully cloaked. */
bool bc_cloak_can_fire(const bc_ship_state_t *ship);

/* Check if shields are active (only when fully DECLOAKED). */
bool bc_cloak_shields_active(const bc_ship_state_t *ship);

/* Whether the shield generator is switched on, by its owner or a cloak. */
bool bc_shields_switched_on(const bc_ship_state_t *ship, const bc_ship_class_t *cls);

/* --- Repair system --- */

/* Add a subsystem to the repair queue.
 * Returns true if added, false if queue full or already queued. */
bool bc_repair_add(bc_ship_state_t *ship, u8 subsys_idx);

/* A click in the repair list: a system a team is on goes to the end of the queue,
 * one that waits to the front. Nothing if it is not listed. */
void bc_repair_toggle(bc_ship_state_t *ship, const bc_ship_class_t *cls, u8 subsys_idx);

/* Remove a subsystem from the repair queue. */
void bc_repair_remove(bc_ship_state_t *ship, u8 subsys_idx);

/* Repair-tick outcome kinds reported via bc_repair_tick()'s out-parameter.
 * The simulation layer is network-agnostic; the server translates these into
 * the matching PythonEvent (0x06) wire emissions (REPAIR_COMPLETED /
 * REPAIR_CANNOT_BE_COMPLETED). */
#define BC_REPAIR_EVT_COMPLETED  0  /* subsystem reached max condition */
#define BC_REPAIR_EVT_CANNOT     1  /* subsystem destroyed (0 HP) while queued */

typedef struct {
    u8  subsys_index;  /* flat subsystem index (into ship->subsystem_hp[]) */
    u8  kind;          /* BC_REPAIR_EVT_COMPLETED or BC_REPAIR_EVT_CANNOT */
} bc_repair_event_t;

bool bc_repair_listed(const bc_ship_state_t *ship, u8 subsys_idx);

/* A system destroyed while on the repair list cannot be repaired: take every such
 * system off it, with an event for each. bc_repair_tick does this first. */
void bc_repair_drop_destroyed(bc_ship_state_t *ship, bc_repair_event_t *out_events,
                              int out_cap, int *out_count);

/* Tick repair: heal up to num_repair_teams subsystems simultaneously.
 * raw_repair = max_repair_points * repair_system_health_pct * dt
 * per_sub = raw_repair / min(queue_count, num_repair_teams)
 * Destroyed systems take no team.
 * condition_gain = per_sub / repair_complexity
 *
 * Queue transitions are reported through the optional out_events array (caller
 * supplies storage, capacity = out_cap). *out_count is set to the number of
 * events written (0..out_cap). When a queued subsystem reaches max condition a
 * BC_REPAIR_EVT_COMPLETED entry is emitted and the entry is removed; when a
 * queued subsystem is found at 0 HP a BC_REPAIR_EVT_CANNOT entry is emitted and
 * the entry is removed. Pass out_events=NULL / out_count=NULL to ignore. */
/* Whether the teams work at all: alive, a repair system there, on and not destroyed. */
bool bc_repair_working(const bc_ship_state_t *ship, const bc_ship_class_t *cls);

void bc_repair_tick(bc_ship_state_t *ship,
                    const bc_ship_class_t *cls,
                    f32 dt,
                    bc_repair_event_t *out_events, int out_cap,
                    int *out_count);

/* Put every system that is damaged but not destroyed on the repair list. */
void bc_repair_auto_queue(bc_ship_state_t *ship,
                           const bc_ship_class_t *cls);

/* --- Friendly-fire tracking (Issue #203) --- */

/* Friendly-fire tracking mode.
 *  PERMISSIVE: no tracking, no warnings (legacy OpenBC behavior).
 *  WARNING:    track + warn at warning_points threshold; never end game (stock
 *              default — mission startup typically warns at 100 points).
 *  STRICT:     track + warn + end game once tolerance is exceeded. */
typedef enum {
    BC_FF_MODE_PERMISSIVE = 0,
    BC_FF_MODE_WARNING    = 1,
    BC_FF_MODE_STRICT     = 2
} bc_ff_mode_t;

/* Per-server friendly-fire accumulator state. Mirrors the stock three-float
 * model (tolerance / current / warning_points) plus the game-over toggle. */
typedef struct {
    bc_ff_mode_t mode;
    f32  tolerance;              /* cumulative FF damage that crosses threshold */
    f32  current;               /* running FF damage accumulator */
    f32  warning_points;        /* threshold at which a warning fires */
    bool game_over_on_threshold;/* end game when current >= tolerance */
    bool warned;                /* one-shot latch: warning already emitted */
} bc_friendly_fire_t;

/* Outcome flags from a single FF accumulation step (bc_ff_step). */
typedef struct {
    bool warned;     /* warning threshold crossed on THIS step (one-shot) */
    bool game_over;  /* tolerance exceeded AND game_over_on_threshold set */
} bc_ff_outcome_t;

/* Pure FF accumulation/decision step (no I/O, no globals).
 * Mutates ff->current and ff->warned; returns what reactions are due so the
 * caller can perform the wire-side emits. No-op (zero outcome) in PERMISSIVE
 * mode or for non-positive damage. Unit-testable in isolation. */
bc_ff_outcome_t bc_ff_step(bc_friendly_fire_t *ff, f32 damage_amount);

#endif /* OPENBC_COMBAT_H */
