#ifndef OPENBC_SERVER_ADMIN_H
#define OPENBC_SERVER_ADMIN_H

#include "openbc/types.h"

#include <stdbool.h>

/*
 * The owner's commands, one table for the console (--console) and the remote
 * administration (server_rcon.h). Nothing here touches ships, damage or scores.
 */

/* One line of an answer. */
typedef void (*bc_admin_out_fn)(void *ctx, const char *line);

/* Do one command line. False if it could not be done; the answer says why. */
bool bc_admin_do(const char *line, bc_admin_out_fn out, void *ctx);

/* What "status" calls this build. */
void bc_admin_set_build(const char *build);

/* Every tick, for the tick times in "status". */
void bc_admin_note_tick(u32 now_ms);

#endif /* OPENBC_SERVER_ADMIN_H */
