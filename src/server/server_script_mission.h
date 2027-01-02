#ifndef OPENBC_SERVER_SCRIPT_MISSION_H
#define OPENBC_SERVER_SCRIPT_MISSION_H

/* A mission whose rules are its own script's, run here as the original's host runs it: the
 * script calls for the ships that are nobody's, keeps the score, tells the players and says
 * when the round is over. The server does everything else as in any other mission. Only for a
 * mode whose data says "by_script", and only with --scripts. */

#include "openbc/ship_data.h"
#include "openbc/types.h"

#include <stdbool.h>
#include <stddef.h>

/* Whether the mission is such a one. Everything below does nothing if not. */
bool bc_script_mission_on(void);

/* Its menu asks every ship that is deleted what it is, and fails on one that is gone
 * already (BC_FIX_MENUS in client_fix.h). */
bool bc_script_mission_menu_asks(void);

/* Before the server starts, for a mission whose host picks the ships nobody flies: those of a
 * side (0 or 1) by name, "Galaxy,Warbird"; NULL or empty: the usual ones. False: why says it. */
#define BC_SCRIPT_PICKED 16
bool bc_script_mission_pick(int side, const char *names, char *why, size_t room);

/* A new game of it: everything the script remembers is new, and it calls for its first
 * ships. Each round is one: the original's own host never starts a second round of a game
 * on a dedicated server, so there is nothing of a round before to be kept. */
void bc_script_mission_begin(void);

/* The first half of that, ahead of it: what players are told from now on is of the new game. */
void bc_script_mission_renew(void);
void bc_script_mission_tick(void);

/* Those the server flies that run into each other are pushed apart and hurt, as the original's
 * host does it. Each tick, after they have moved. Nothing without a script's ships. */
void bc_script_ships_collide(f32 dt);
/* The script hears of it: ship `to` was run into by ship `from`, so hard, at a point in the world. */
void bc_script_mission_collided(int from, int to, f32 force, bc_vec3_t at);

/* What the rules are and how the round stands, to one player. Returns what
 * bc_queue_reliable() does for the first message. With several maps it is said for each, so
 * whoever answers a player's message asks once before the first whether it is to be answered. */
bool bc_script_mission_may_ask(int slot);
bool bc_script_mission_tell(int slot, int system, int player_limit, int time_limit, i32 end_time);

/* A new game is only seconds old: a player's wish for another is not heard yet, since each
 * is a lot of work. */
bool bc_script_mission_rests(void);
/* This round has ships nobody flies that the host picked (team1_ships, team2_ships). */
bool bc_script_mission_has_picked(void);

/* A story that has ended stays ended: no next round comes of itself. */
bool bc_script_mission_is_story(void);
/* A story that began and has no captain left: it is to start over for the next. */
bool bc_script_mission_deserted(void);
/* --story-try: a campaign mission goes on without what its plot needs, for testing it */
void bc_script_mission_try(void);

/* What has happened. A player's number is 0 for nobody, a ship is named by its slot. A
 * player who causes this more often than anybody can mean it is not heard each time; of
 * such a player's ship the script knows, but its making is told later. */
void bc_script_mission_joined(i32 player);
void bc_script_mission_left(i32 player);
void bc_script_mission_seat_free(int slot);     /* the connection there is over */
void bc_script_mission_ship(int slot);
void bc_script_mission_team(int slot, const u8 *payload, int len);
/* A message of the mission's own from a player's game. False: it has none such. The mod's
 * script takes them from anybody about any ship; here a player speaks for the own one only. */
bool bc_script_mission_said(int slot, const u8 *payload, int len);
/* by: the player's number, 0 for a ship of the server's; from: the seat of the ship that fired. */
void bc_script_mission_hurt(i32 by, int from, int slot, f32 shields, f32 hull);
void bc_script_mission_lost(i32 by, int from, int slot, f32 burns);
void bc_script_mission_took_away(int slot);     /* nobody's loss */

/* Moves a ship its orders have flown, or that has blown up while they did. False: it is none. */
bool bc_script_mission_flies(int slot, f32 dt);

/* Whom a ship's orders are to fire at now: object numbers, how many. */
int bc_script_mission_enemies(i32 ship, i32 *out, int room);
bool bc_script_mission_station(int slot);           /* the server fires for it, at those */

#endif
