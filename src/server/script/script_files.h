#ifndef OPENBC_SCRIPT_FILES_H
#define OPENBC_SCRIPT_FILES_H

/* Which files of a game the script runner gets to see.
 *
 * Every file a script can reach is read once, when the server starts, and checked against
 * a list of known ones; what is run later are those very bytes. The disk is not looked at
 * again. By default a file that is not on the list stops the server from starting. */

#include "pyrun.h"

typedef struct script_files script_files;

/* Reads the modules named (as "Tactical.Projectiles.Pebble") and all they import, from the
 * game's scripts folder. `list` is the file of known ones. With `any`, unknown files are
 * taken too, and script_unknown() tells of them. NULL: it must not start, and `why` says
 * which file it is about and what to do. */
script_files *script_files_open(const char *folder, const char *list, const char *const *modules,
                                int count, bool any, char *why, size_t room);
void script_files_close(script_files *f);

const char *script_files_name(const script_files *f);   /* the mod and version, "" if none */
int         script_files_count(const script_files *f);
int         script_files_unknown(const script_files *f);
const char *script_unknown(const script_files *f, int i);   /* its path */

/* Fills in how the runner gets its files. Lives as long as f. */
void script_files_host(script_files *f, py_host *host);

void script_sha256(const void *data, size_t len, char hex[65]);
void script_sha256_raw(const void *data, size_t len, u8 out[32]);

#endif
