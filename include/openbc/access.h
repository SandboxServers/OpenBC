#ifndef OPENBC_ACCESS_H
#define OPENBC_ACCESS_H

#include "openbc/types.h"

/*
 * Who may come in at all, by the rules of the original: its ban list and its password.
 * Both are asked of a connect request, before anything else is.
 */

/*
 * The ban list is a file with a dotted address or a host name to a line; in an address a
 * 255 stands for any value of its part. Empty lines, lines starting with # and lines
 * that cannot be a name are passed over.
 *
 * The original reads the file at every connect and looks each name up then. Looking a
 * name up can take seconds, the server has one thread, and anybody can send a connect:
 * so ours looks names up only when told it may, at the start and after the file has
 * changed while nobody was in. Addresses are read again each time. A name added while
 * players are in waits until the server is empty. A file that cannot be read leaves the
 * list of before in force, a deleted one included: the original bans nobody then, and
 * ours does not open the door because a file was being written. An empty file does.
 * On Windows the network has to be up (bc_net_init).
 */

/* Where the original looks for its list; most servers have none. */
#define BC_BANLIST_DEFAULT "banlist.txt"

/* Read the file again. may_look_up: nobody would be held up by a lookup now.
 * False if it could not be read whole; then the list is what it was. */
bool bc_ban_refresh(const char *path, bool may_look_up);

/* Whether a ban list line is an address, and which. */
bool bc_ban_address(const char *line, u8 part[4]);

/* Is the address (network order) on the list as last read? Never waits. */
bool bc_ban_listed(u32 ip);

/* How a name is looked up, for tests: NULL for the system's way. Forgets the list. */
typedef bool (*bc_ban_lookup_fn)(const char *name, u8 part[4]);
void bc_ban_set_lookup(bc_ban_lookup_fn fn);

/* How long a name that was not found is left before it is looked up again. */
#define BC_BAN_RETRY_MS 60000
void bc_ban_set_retry(u32 ms);          /* for tests */

/* Is the password of a connect request the server's? given is the UTF-16 text the
 * request ends with, len its bytes. The case of letters does not matter. A server
 * without a password takes anything. */
bool bc_password_matches(const char *wanted, const u8 *given, int len);

#endif /* OPENBC_ACCESS_H */
