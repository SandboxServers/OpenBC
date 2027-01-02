#ifndef OPENBC_MASTER_H
#define OPENBC_MASTER_H

#include "openbc/types.h"
#include "openbc/net.h"
#include "openbc/gamespy.h"

/*
 * Master server heartbeat -- registers with GameSpy-compatible master
 * servers for internet play discovery.
 *
 * Heartbeat format: \heartbeat\<port>\gamename\bcommander
 * Shutdown format:  \heartbeat\<port>\gamename\bcommander\statechanged\1
 *
 * Each master hears from us exactly as often as from an original host:
 *   - once at start
 *   - every 30 seconds while it has not answered and nobody has asked the server
 *     anything, at most 10 times
 *   - otherwise every 5 minutes
 *   - once when the server closes
 * Nothing is sent when players join or leave: masters and clients ask for the
 * player count themselves. These servers are run by volunteers, so don't add
 * messages the original doesn't send.
 *
 * Supports multiple master servers (333networks and affiliates by default).
 * At startup, probes all masters and reports which responded.
 * Continues heartbeating all enabled masters regardless of probe result.
 */

#define BC_MAX_MASTERS              16
#define BC_MASTER_HEARTBEAT_INTERVAL 300000 /* 5 minutes */
#define BC_MASTER_RETRY_INTERVAL     30000  /* 30 seconds, while unanswered */
#define BC_MASTER_MAX_RETRIES        10
#define BC_MASTER_PROBE_TIMEOUT_MS   3000   /* 3 second startup probe window */

typedef struct {
    bc_addr_t addr;              /* Resolved IP:port */
    char      hostname[128];     /* Original "host:port" for logging */
    u32       last_beat;         /* Timestamp of last heartbeat sent */
    bool      enabled;           /* DNS resolved, active */
    bool      verified;          /* Got response (secure or status query) */
    int       retries;           /* Early heartbeats repeated for want of an answer */
    u32       status_checks;     /* Number of \status\ queries received */
} bc_master_entry_t;

typedef struct {
    bc_master_entry_t entries[BC_MAX_MASTERS];
    int  count;
    u16  game_port;              /* Local port to advertise */
} bc_master_list_t;

/* Initialize with default master servers. Returns count of resolved entries. */
int bc_master_init_defaults(bc_master_list_t *ml, u16 game_port);

/* Add a single master server by "host:port". Returns true if DNS resolved. */
bool bc_master_add(bc_master_list_t *ml, const char *host_port, u16 game_port);

/* Maximum "host:port" entries collected from a masterserver.txt file. */
#define BC_MASTERSERVER_TXT_MAX  BC_MAX_MASTERS

/*
 * Parse a masterserver.txt-style file (one "host:port" per line).
 *
 * Format rules (matches the stock runtime-override mechanism):
 *   - One "host:port" entry per line.
 *   - Lines whose first non-whitespace character is '#' are comments (skipped).
 *   - Blank / whitespace-only lines are skipped.
 *   - Leading/trailing whitespace and trailing CR (\r) are trimmed.
 *   - Inline trailing comments after a '#' are stripped.
 *
 * Entries are appended to out[] (up to max_out) and the count is returned.
 * Order is preserved: the first non-comment line is out[0], so a caller that
 * only wants the older "first line wins" behaviour can use out[0].
 *
 * Returns the number of entries parsed (0 if the file is empty or all
 * comments), or -1 if the file cannot be opened (caller should fall back to
 * defaults). DNS resolution is NOT performed here -- this is a pure parser so
 * it can be unit-tested without a network; resolution happens in bc_master_add.
 */
int bc_master_parse_txt(const char *path,
                        char out[][128], int max_out);

/* Startup probe: heartbeat all masters, wait for responses, log results.
 * If info is non-NULL, responds to GameSpy queries received during probe. */
void bc_master_probe(bc_master_list_t *ml, bc_socket_t *sock,
                     const bc_server_info_t *info);

/* Check if a packet came from a known master address. */
bool bc_master_is_from_master(const bc_master_list_t *ml, const bc_addr_t *from);

/* Mark a master as verified (registered) if not already, when a validation reply to it
 * was built and sent. Returns the hostname if newly verified, NULL otherwise. */
const char *bc_master_mark_verified(bc_master_list_t *ml, const bc_addr_t *from,
                                    bool answered);

/* Record a \status\ query from a master. Increments status_checks counter.
 * Returns the hostname if this is the first status check (= master listed us),
 * NULL if not from a known master or already status-checked. */
const char *bc_master_record_status_check(bc_master_list_t *ml, const bc_addr_t *from);

/* Somebody asked the server something. As on an original host, any query ends the
 * 30 second repeats: every master hears us again in 5 minutes. */
void bc_master_note_query(bc_master_list_t *ml);

/* Periodic tick: send the heartbeats that are due (see the top of this file). */
void bc_master_tick(bc_master_list_t *ml, bc_socket_t *sock, u32 now_ms);

/* Shutdown: tell every master once that the server is going away. */
void bc_master_shutdown(bc_master_list_t *ml, bc_socket_t *sock);

#endif /* OPENBC_MASTER_H */
