#ifndef OPENBC_SERVER_CAPTAINS_H
#define OPENBC_SERVER_CAPTAINS_H

#include "openbc/ship_data.h"
#include "openbc/types.h"

#include <stdbool.h>

/* The server's own computer captains: seats beside those of people, taken by an
 * openbc-bot that the server runs itself. It knows them by a secret made anew at each
 * start and handed to that program alone, and takes it from this computer only. */

/* Make the secret, and set it where a program started from here reads it. */
bool bc_captains_prepare(int seats);

/* Whether this connect is one of them: the password field as the connect has it
 * (UTF-16LE), from this address (network order); bound is the address the server
 * listens on, 0 for all. */
bool bc_captains_knows(const u8 *password, int len, u32 from_ip, u32 bound);

int  bc_captains_seats(void);

/* The ships they are to fly, "Galaxy,Warbird"; empty for all. False, with why, for one
 * that is not there or cannot fight, and where a side of the mission would have none. */
bool bc_captains_ships(const bc_game_registry_t *reg, const char *names, bool teams,
                       const char *side0, char *why, size_t room);

/* Another number of them while the server runs, 0 for none: the program is ended at once
 * and started anew. The caller takes the captains that are in out of their seats. False if
 * it cannot be started, or bc_captains_start was never reached. */
bool bc_captains_change(int seats);

/* Run the captains' program, against the server on this port. exe_of: the server's
 * own path, beside which the program is; data: the ship data's folder, or NULL; side0:
 * the faction side 0 flies, NULL or empty for any; a name with a quote or a backslash
 * cannot be handed on, and no captains start then. seed: of their ways, 0 to take one
 * from the clock at each start. */
bool bc_captains_start(const char *exe_of, u32 bound, u16 port, const char *data,
                       bool teams, const char *side0, u32 seed);

/* The captains' program: openbc-bot beside the server's own file. */
void bc_captains_program(const char *exe_of, char *out, size_t cap);

/* Start it again if it has ended. True once when it is found ended: the captains it
 * flew are then nobody's, and their seats wanted for the next ones. */
bool bc_captains_tick(u32 now_ms);

void bc_captains_stop(void);

#endif /* OPENBC_SERVER_CAPTAINS_H */
