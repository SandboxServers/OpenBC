#ifndef OPENBC_SERVER_ADMIN_H
#define OPENBC_SERVER_ADMIN_H

#include "openbc/types.h"

#include <stdbool.h>
#include <stddef.h>

/*
 * The owner's commands, one table for the console (--console) and the remote
 * administration (server_rcon.h). Nothing here touches ships, damage or scores.
 */

/* One line of an answer. */
typedef void (*bc_admin_out_fn)(void *ctx, const char *line);

/* Do one command line. False if it could not be done; the answer says why. */
bool bc_admin_do(const char *line, bc_admin_out_fn out, void *ctx);

/* A chat line of the server's, "SERVER: text", to one seat or (0) to everybody in the
 * game. False for no text, or if it could not be queued. */
bool bc_server_say(int seat, const char *text);

/* The line as it may go into a log: a password in it is left out. */
void bc_admin_logged(const char *line, char *out, size_t cap);

/* What "status" calls this build. */
void bc_admin_set_build(const char *build);

/* Every tick: the tick times in "status", and an announced shutdown's countdown, at
 * whose end g_running is false. */
void bc_admin_tick(u32 now_ms);

#endif /* OPENBC_SERVER_ADMIN_H */
