#ifndef OPENBC_SERVER_RCON_H
#define OPENBC_SERVER_RCON_H

#include "openbc/types.h"
#include "server_admin.h"

#include <stdbool.h>
#include <stddef.h>

/*
 * Remote administration: the owner's commands over TCP, off unless a port and a secret
 * are given. No encryption of its own: it listens on 127.0.0.1 and is reached through
 * ssh. docs/guides/remote-administration.md has the whole of it.
 *
 * The secret never goes over the line. The server says
 *     openbc-rcon/1 <nonce>\n
 * and the client one line of at most BC_RCON_LINE bytes:
 *     <mac> <command>\n
 * The answer is
 *     ok|no <length> <mac> <next nonce>\n  and <length> bytes of text.
 * A nonce is 32 bytes, a MAC is HMAC-SHA256, both written as 64 hex digits.
 *     command MAC: "openbc-rcon/1 c" nonce command
 *     answer MAC:  "openbc-rcon/1 s" nonce next-nonce "ok\n"|"no\n" text
 * (nonces as their 32 bytes). One nonce, one command.
 */

#define BC_RCON_LINE        1024        /* one command line, the newline too */
#define BC_RCON_CONNS       4
#define BC_RCON_SECRET_MIN  16
#define BC_RCON_SECRET_MAX  256
#define BC_RCON_ANSWER      8192
#define BC_RCON_HELLO_MS    10000       /* to the first command, and to finish any line */
#define BC_RCON_IDLE_MS     30000
#define BC_RCON_WAIT_MS     1000        /* after a wrong try, doubling to the next */
#define BC_RCON_WAIT_MAX_MS 30000

typedef bool (*bc_rcon_do_fn)(const char *line, bc_admin_out_fn out, void *ctx);

typedef struct {
    u32           bind_ip;              /* network order */
    u16           port;
    bool          allow_public;         /* or nothing but 127.0.0.1 is bound */
    const u8     *secret;
    int           secret_len;
    bc_rcon_do_fn run;
} bc_rcon_cfg_t;

/* The secret from a file (its line end left off) or, without a file, from the
 * environment variable OPENBC_RCON_SECRET, which is then taken out of the environment
 * so that no child gets it. NULL, or what is wrong; *len is 0 where none was given. */
const char *bc_rcon_secret(const char *file, u8 out[BC_RCON_SECRET_MAX + 2], int *len);

/* Listen. NULL, or what is wrong. */
const char *bc_rcon_start(const bc_rcon_cfg_t *cfg);

/* Every tick. Never waits, and does at most one command for each connection. */
void bc_rcon_tick(u32 now_ms);

void bc_rcon_stop(void);

/* A MAC as above: way is 'c' or 's'. */
void bc_rcon_mac(const u8 *secret, int secret_len, char way,
                 const void *body, size_t len, u8 out[32]);

#endif /* OPENBC_SERVER_RCON_H */
