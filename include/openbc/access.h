#ifndef OPENBC_ACCESS_H
#define OPENBC_ACCESS_H

#include "openbc/types.h"

/*
 * Who may come in at all, by the rules of the original: its ban list and its password.
 * Both are asked of a connect request, before anything else is.
 */

/* Is the address on the ban list? The file holds a dotted address or a host name to a
 * line; a 255 stands for any value of its part. A name is looked up when asked, as by
 * the original, which can hold the server up while the answer takes; lines that are
 * neither are passed over. ip is in network order. A file that is not there bans
 * nobody. On Windows the network has to be up (bc_net_init). */
bool bc_ban_listed(const char *path, u32 ip);

/* Is the password of a connect request the server's? given is the UTF-16 text the
 * request ends with, len its bytes. The case of letters does not matter. A server
 * without a password takes anything. */
bool bc_password_matches(const char *wanted, const u8 *given, int len);

#endif /* OPENBC_ACCESS_H */
