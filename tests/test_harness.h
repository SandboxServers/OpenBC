#ifndef TEST_HARNESS_H
#define TEST_HARNESS_H

/*
 * Multi-client integration test harness.
 *
 * Spawns an OpenBC server as a subprocess, connects N headless clients,
 * and provides send/recv/assert helpers for protocol-level testing.
 *
 * Design:
 *   - Server as subprocess: CreateProcess on Windows, fork/exec on POSIX
 *   - Real UDP, real AlbyRules cipher, real transport framing
 *   - Probe-based startup: GameSpy query loop until server responds
 *   - Real checksum validation: manifest + directory scanning
 *   - Auto-ACK: recv_msg automatically ACKs reliable messages
 *   - Keepalive/ACK filtering: expect_opcode skips non-game messages
 *   - Timeout-based assertions: every expect has a timeout
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "die_with_us.h"    /* before windows.h: it takes winsock2.h first */
#ifdef _WIN32
#  include <windows.h>
#else
#  include <unistd.h>
#  include <signal.h>
#  include <sys/wait.h>
#  include <arpa/inet.h>   /* htonl, htons */
/* POSIX shims so test .c files can call Sleep(ms) and GetTickCount() */
#  define Sleep(ms)      usleep((unsigned)((ms) * 1000u))
#  define GetTickCount() bc_ms_now()
#endif

#include "openbc/types.h"

#ifndef TEST_UTIL_H      /* a suite with a runner of its own has no parts */
#define test_part_tag() ""
#endif
#include "openbc/net.h"
#include "openbc/transport.h"
#include "openbc/cipher.h"
#include "openbc/opcodes.h"
#include "openbc/client_transport.h"
#include "openbc/checksum.h"
#include "openbc/buffer.h"
#include "openbc/log.h"  /* bc_ms_now() */

/* --- Server process registry + atexit cleanup --- */

#define TEST_MAX_SERVERS 4

typedef struct {
#ifdef _WIN32
    PROCESS_INFORMATION pi;
#else
    pid_t pid;
#endif
    u16 port;
    bool running;
} bc_test_server_t;

/* Global registry of spawned server handles for atexit cleanup */
#ifdef _WIN32
static HANDLE g_server_handles[TEST_MAX_SERVERS];
#else
static pid_t  g_server_pids[TEST_MAX_SERVERS];
#endif
static int    g_server_count = 0;
static bool   g_atexit_registered = false;

/* Kill all tracked servers -- called via atexit on early exit / crash */
static void test_kill_all_servers(void)
{
#ifdef _WIN32
    for (int i = 0; i < g_server_count; i++) {
        if (g_server_handles[i] != NULL) {
            DWORD code = 0;
            if (GetExitCodeProcess(g_server_handles[i], &code) &&
                code == STILL_ACTIVE) {
                TerminateProcess(g_server_handles[i], 1);
                WaitForSingleObject(g_server_handles[i], 5000);
            }
            CloseHandle(g_server_handles[i]);
            g_server_handles[i] = NULL;
        }
    }
#else
    for (int i = 0; i < g_server_count; i++) {
        if (g_server_pids[i] > 0) {
            kill(g_server_pids[i], SIGKILL);
            waitpid(g_server_pids[i], NULL, 0);
            g_server_pids[i] = -1;
        }
    }
#endif
    g_server_count = 0;
}

/* Track a server handle/pid in the global registry */
#ifdef _WIN32
static void test_server_registry_add(HANDLE h)
{
    if (!g_atexit_registered) {
        atexit(test_kill_all_servers);
        g_atexit_registered = true;
    }
    if (g_server_count < TEST_MAX_SERVERS)
        g_server_handles[g_server_count++] = h;
}
static void test_server_registry_remove(HANDLE h)
{
    for (int i = 0; i < g_server_count; i++) {
        if (g_server_handles[i] == h) {
            g_server_handles[i] = NULL;
            break;
        }
    }
}
#else
static void test_server_registry_add(pid_t pid)
{
    if (!g_atexit_registered) {
        atexit(test_kill_all_servers);
        g_atexit_registered = true;
    }
    if (g_server_count < TEST_MAX_SERVERS)
        g_server_pids[g_server_count++] = pid;
}
static void test_server_registry_remove(pid_t pid)
{
    for (int i = 0; i < g_server_count; i++) {
        if (g_server_pids[i] == pid) {
            g_server_pids[i] = -1;
            break;
        }
    }
}
#endif

/* Forward declarations */
static void test_server_stop(bc_test_server_t *srv);

/* The mission the next servers play; NULL for the server's own choice. */
static const char *g_test_server_mission = NULL;

/* More arguments for the next servers, up to the first NULL. */
static const char *g_test_server_args[8];

/* The next servers open the LAN query socket. They do not by default: tests run
 * side by side, and there is one port 6500 on a machine. */
static bool g_test_server_lan = false;

/* Start server with manifest for real checksum validation. */
static bool test_server_start(bc_test_server_t *srv, u16 port,
                               const char *manifest_path)
{
    bc_test_take_children_with_us();
    memset(srv, 0, sizeof(*srv));
    srv->port = port;

    /* A server of another test on this port would answer in ours' place. One that is
     * only just going is given two seconds. */
    bc_socket_t taken;
    int tries = 20;
    while (!bc_socket_open_at(&taken, htonl(0x7F000001), port)) {
        if (--tries == 0) {
            fprintf(stderr, "  HARNESS: port %u is in use, by another test?\n", port);
            return false;
        }
        Sleep(100);
    }
    bc_socket_close(&taken);

    /* Start each run from a clean per-port log. The server opens its log file in
     * append mode, so a second run of a test in the same folder would otherwise
     * keep the first run's lines -- a test that counts log lines (e.g. torpedo
     * hits) then reads a multiple of the real count. Removing it here makes every
     * integration test idempotent in a reused directory. */
    {
        char log_path[256];
        snprintf(log_path, sizeof(log_path), "server_test_%u%s.log", port,
                 test_part_tag());
        remove(log_path);
    }

#ifdef _WIN32
    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "build\\openbc-server.exe --manifest %s -vv --log-file server_test_%u%s.log"
             " --no-master --bind 127.0.0.1 -p %u%s%s%s",
             manifest_path, port, test_part_tag(), port,
             g_test_server_lan ? "" : " --no-lan",
             g_test_server_mission ? " -m " : "",
             g_test_server_mission ? g_test_server_mission : "");
    for (int i = 0; i < 8 && g_test_server_args[i]; i++) {
        size_t used = strlen(cmd);
        snprintf(cmd + used, sizeof(cmd) - used, " %s", g_test_server_args[i]);
    }

    STARTUPINFO si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);

    /* No console: nobody reads it, and writing every trace line to a hidden one took
     * 20 ms a line on a busy machine, so that the server fell seconds behind and its
     * clients gave it up. The log goes to the file all the same. */
    if (!CreateProcess(NULL, cmd, NULL, NULL, FALSE,
                       DETACHED_PROCESS, NULL, NULL, &si, &srv->pi)) {
        fprintf(stderr, "  HARNESS: CreateProcess failed (err=%lu)\n",
                GetLastError());
        return false;
    }

    srv->running = true;
    test_server_registry_add(srv->pi.hProcess);
#else
    char arg_logfile[256];
    char arg_port[32];
    snprintf(arg_logfile, sizeof(arg_logfile), "server_test_%u%s.log", port,
             test_part_tag());
    snprintf(arg_port, sizeof(arg_port), "%u", port);

    pid_t pid = fork();
    if (pid < 0) {
        fprintf(stderr, "  HARNESS: fork() failed\n");
        return false;
    }
    if (pid == 0) {
        /* Child: exec the server */
        const char *args[24] = { "build/openbc-server", "-vv", "--log-file", arg_logfile,
                                 "--no-master", "--bind", "127.0.0.1", "-p", arg_port };
        int n = 9;
        if (!g_test_server_lan) args[n++] = "--no-lan";
        if (manifest_path) {
            args[n++] = "--manifest";
            args[n++] = manifest_path;
        }
        if (g_test_server_mission) {
            args[n++] = "-m";
            args[n++] = g_test_server_mission;
        }
        for (int i = 0; i < 8 && g_test_server_args[i]; i++)
            args[n++] = g_test_server_args[i];
        execv(args[0], (char *const *)args);
        _exit(1);
    }

    bc_test_watch_child(pid);
    srv->pid = pid;
    srv->running = true;
    test_server_registry_add(srv->pid);
#endif

    /* Probe until server responds */
    bc_socket_t probe;
    if (!bc_socket_open(&probe, 0)) return false;

    bc_addr_t srv_addr;
    srv_addr.ip = htonl(0x7F000001);
    srv_addr.port = htons(port);

    const u8 query[] = "\\status\\";
    u8 resp[512];
    bc_addr_t from;

    bool ready = false;
    for (int attempt = 0; attempt < 300; attempt++) {
        bc_socket_send(&probe, &srv_addr, query, sizeof(query) - 1);
#ifdef _WIN32
        Sleep(100);
#else
        usleep(100000);
#endif
        /* Only the server's own answer. A socket gets whatever is sent to its port, and
         * ports come round again within minutes: a packet meant for whoever had it before
         * passed for the answer, the client's one Connect went out before the server
         * was listening, and was lost. */
        while (!ready && bc_socket_recv(&probe, &from, resp, sizeof(resp)) > 0)
            ready = from.ip == srv_addr.ip && from.port == srv_addr.port;
        if (ready) break;
    }
    bc_socket_close(&probe);

    if (!ready) {
        fprintf(stderr, "  HARNESS: server didn't respond to probe in 30s\n");
        test_server_stop(srv);
        return false;
    }
#ifdef _WIN32
    DWORD code = 0;
    bool ended = GetExitCodeProcess(srv->pi.hProcess, &code) && code != STILL_ACTIVE;
#else
    bool ended = waitpid(srv->pid, NULL, WNOHANG) == srv->pid;
    if (ended) {
        test_server_registry_remove(srv->pid);
        srv->pid = -1;
    }
#endif
    if (ended) {
        fprintf(stderr, "  HARNESS: the server on port %u ended, and another answers there\n",
                port);
        test_server_stop(srv);
        return false;
    }
    return true;
}

static void test_server_stop(bc_test_server_t *srv)
{
    if (!srv->running) return;

#ifdef _WIN32
    test_server_registry_remove(srv->pi.hProcess);

    DWORD code = 0;
    if (GetExitCodeProcess(srv->pi.hProcess, &code) &&
        code == STILL_ACTIVE) {
        TerminateProcess(srv->pi.hProcess, 0);
        WaitForSingleObject(srv->pi.hProcess, 5000);
    }
    CloseHandle(srv->pi.hProcess);
    CloseHandle(srv->pi.hThread);
    srv->pi.hProcess = NULL;
    srv->pi.hThread = NULL;
#else
    test_server_registry_remove(srv->pid);

    if (srv->pid > 0) {
        kill(srv->pid, SIGTERM);
        usleep(50000);
        kill(srv->pid, SIGTERM);    /* do not wait for clients that are gone */
        waitpid(srv->pid, NULL, 0);
        srv->pid = -1;
    }
#endif
    srv->running = false;
}

/* --- Test client --- */

/* Called once for every fresh game message a client accepts, in arrival order,
 * including messages the connect and drain helpers would otherwise discard. */
typedef void (*tc_msg_hook_t)(void *ctx, const u8 *payload, int len);

/* Reliable counters are 8 bits on the wire, so the window must stay well under
 * 256 or a legitimately reused counter would look like a duplicate. */
#define TC_SEEN_WINDOW 64

typedef struct {
    bc_socket_t  sock;
    bc_addr_t    server_addr;
    u8           slot;
    u16          seq_out;    /* Next outgoing reliable seq counter */
    u16          seen_seq[TC_SEEN_WINDOW]; /* Recent incoming reliable seqs */
    int          seen_count; /* Total recorded; ring index is count % window */
    int          dup_count;  /* Retransmitted reliables ignored */
    /* Players the server has introduced, by wire slot (type 0x00 messages) */
    char         known[16][34];
    char         first_known[16][34];    /* the name it was first told */
    u8           known_ip[16][4];    /* the address each was told under */
    int          introductions[16];
    int          nothings;           /* the server's sign of life on a quiet line */
    int          goodbyes[16];     /* of other players, by number */
    u32          intro_seq[16], goodbye_seq[16];   /* of the last one, plus one */
    int          thrown_out[16];   /* other players sent away: the reason */
    u8           number;           /* ours, from the server */
    int          strangers;  /* 0x17 joins naming a player not yet introduced */
    bool         skip_game_acks, skip_identity_acks;
    int          boot_reason;      /* sent away: the reason, else 0 */
    char         name[34];
    u8           recv_buf[2048];
    int          recv_len;
    bool         connected;
    u32          sent_at;      /* when it last sent anything */
    /* Cached parsed packet for multi-message iteration */
    bc_packet_t  cached_pkt;
    int          cached_idx;   /* Next message index to check */
    bool         has_cached;
    tc_msg_hook_t on_msg;    /* Optional observer, see tc_msg_hook_t */
    void        *on_msg_ctx;
} bc_test_client_t;

/* Internal: send a raw packet (encrypt + send) */
static void tc_send_raw(bc_test_client_t *c, u8 *pkt, int len)
{
    alby_cipher_encrypt(pkt, (size_t)len);
    bc_socket_send(&c->sock, &c->server_addr, pkt, len);
    c->sent_at = bc_ms_now();
}

/* Internal: a game that has sent nothing for five seconds says that it is there. Without
 * it the server takes a client that only watches for gone. */
static void tc_keep_line_alive(bc_test_client_t *c)
{
    if (!c->connected || bc_ms_now() - c->sent_at < 5000) return;
    u8 pkt[3] = { (u8)(BC_DIR_CLIENT + c->slot), 1, BC_TRANSPORT_NOTHING };
    tc_send_raw(c, pkt, (int)sizeof(pkt));
}

/* How long a step of joining may take. A join that works returns as soon as the server
 * answers; this only bounds one that does not, on a machine with more to run than
 * processors to run it. */
#define TC_HANDSHAKE_MS 10000

/* The bits a client's NewPlayerInGame says; 0x21 is a player on a modem. */
static u8 tc_new_player_bits = 0x20;
/* A third byte after them, as a program that is not the original adds; 0: none. */
static u8 tc_ready_mark = 0;
/* When set, connect without sending the name, so the server has no identity when
 * the client says it is ready -- the client sends its name itself afterwards. */
static bool tc_skip_name = false;

/* Internal: receive and decrypt a packet from the server. Returns length, 0 if none.
 * What others send to this port is not for this client. */
static int tc_recv_raw(bc_test_client_t *c, int timeout_ms)
{
    u32 start = bc_ms_now();
    bc_addr_t from;

    tc_keep_line_alive(c);
    while ((int)(bc_ms_now() - start) < timeout_ms) {
        int got = bc_socket_recv(&c->sock, &from, c->recv_buf, sizeof(c->recv_buf));
        if (got > 0 && (from.ip != c->server_addr.ip || from.port != c->server_addr.port))
            continue;
        if (got > 0) {
            alby_cipher_decrypt(c->recv_buf, (size_t)got);
            c->recv_len = got;
            return got;
        }
#ifdef _WIN32
        Sleep(1);
#else
        usleep(1000);
#endif
    }
    return 0;
}

/* Internal: send ACK for a reliable message */
static void tc_send_ack(bc_test_client_t *c, u16 seq)
{
    u8 pkt[16];
    int len = bc_client_build_ack(pkt, sizeof(pkt), c->slot, seq, 0x80);
    if (len > 0) tc_send_raw(c, pkt, len);
}

/* Internal: ACK a message below type 0x32; those are counted separately. */
static void tc_send_low_ack(bc_test_client_t *c, u16 counter)
{
    u8 pkt[16];
    int len = bc_client_build_ack(pkt, sizeof(pkt), c->slot,
                                  counter, 0x02);
    if (len > 0) tc_send_raw(c, pkt, len);
}

/* Internal: [flags][counter][00][wire slot][ip:4][name utf-16, zero ended] */
static void tc_note_identity(bc_test_client_t *c, const u8 *p, int len)
{
    int n = 0;
    if (len < 10 || p[3] >= 16) return;
    c->introductions[p[3]]++;
    memcpy(c->known_ip[p[3]], p + 4, 4);
    for (int i = 8; i + 1 < len && p[i] != 0 && n < 33; i += 2)
        c->known[p[3]][n++] = (char)p[i];
    c->known[p[3]][n] = '\0';
    if (c->introductions[p[3]] == 1) memcpy(c->first_known[p[3]], c->known[p[3]], 34);
}

/* Internal: is this a repeat of the last such message about that player? A server
 * held up between queuing a message and sending it sends it twice over, and a receiver
 * knows it by its number. A client that is leaving them unanswered counts every copy. */
static bool tc_repeat(const bc_test_client_t *c, u32 *last, const u8 *p)
{
    u32 seq = (u32)(p[1] | (p[2] << 8)) + 1;
    bool repeat = *last == seq && !c->skip_identity_acks;
    *last = seq;
    return repeat;
}

/* Internal: record an incoming reliable seq. Returns false if already seen. */
static bool tc_note_reliable(bc_test_client_t *c, u16 seq)
{
    int n = c->seen_count < TC_SEEN_WINDOW ? c->seen_count : TC_SEEN_WINDOW;
    for (int i = 0; i < n; i++) {
        if (c->seen_seq[i] == seq) {
            c->dup_count++;
            return false;
        }
    }
    c->seen_seq[c->seen_count % TC_SEEN_WINDOW] = seq;
    c->seen_count++;
    return true;
}

/* Internal: the single entry point for every received transport message.
 * ACKs reliables (repeats too: the first ACK may have been lost), drops
 * repeated reliables, and shows fresh game payloads to the observer.
 * Returns true if the message carries a fresh game payload. */
static bool tc_accept(bc_test_client_t *c, const bc_transport_msg_t *msg)
{
    if (msg->type == BC_TRANSPORT_RELIABLE && (msg->flags & 0x80)) {
        if (!c->skip_game_acks) tc_send_ack(c, msg->seq);
        if (!tc_note_reliable(c, msg->seq)) return false;
    }
    if (msg->type == BC_TRANSPORT_NOTHING) {
        c->nothings++;
        return false;
    }
    if (msg->type == BC_TRANSPORT_KEEPALIVE && msg->payload_len > 2) {
        if (!c->skip_identity_acks) tc_send_low_ack(c, (u16)(msg->payload[1] |
                                                       (msg->payload[2] << 8)));
        if (msg->payload_len >= 10 && msg->payload[3] < 16 &&
            tc_repeat(c, &c->intro_seq[msg->payload[3]], msg->payload)) return false;
        tc_note_identity(c, msg->payload, msg->payload_len);
        return false;
    }
    if (msg->type == BC_TRANSPORT_CONNECT || msg->type == BC_TRANSPORT_BOOT ||
        msg->type == BC_TRANSPORT_CONNECT_ACK) {
        if (msg->payload_len >= 3)
            tc_send_low_ack(c, (u16)(msg->payload[1] | (msg->payload[2] << 8)));
        if (msg->type == BC_TRANSPORT_CONNECT && msg->payload_len >= 4) {
            c->number = msg->payload[3];
            c->slot = (u8)(c->number - BC_DIR_CLIENT);      /* how packets begin */
        }
        if (msg->type == BC_TRANSPORT_BOOT && msg->payload_len >= 5) {
            if (msg->payload[4] == c->number) c->boot_reason = msg->payload[3];
            else if (msg->payload[4] < 16) c->thrown_out[msg->payload[4]] = msg->payload[3];
        }
        if (msg->type == BC_TRANSPORT_CONNECT_ACK && msg->payload_len >= 4 &&
            msg->payload[3] < 16 &&
            !tc_repeat(c, &c->goodbye_seq[msg->payload[3]], msg->payload))
            c->goodbyes[msg->payload[3]]++;
        return false;
    }
    if (msg->type == BC_TRANSPORT_RELIABLE && msg->payload_len >= 18 &&
        msg->payload[0] == BC_OP_DELETE_PLAYER_UI && msg->payload[5] == 0xF1 &&
        (msg->payload[17] >= 16 || c->introductions[msg->payload[17]] == 0))
        c->strangers++;
    if (msg->type == BC_TRANSPORT_ACK || msg->payload_len <= 0) return false;
    /* Keepalive with a small payload carries no game opcode */
    if (msg->type == BC_TRANSPORT_KEEPALIVE && msg->payload_len <= 2)
        return false;

    /* Only type 0x32 carries game messages, and the harness does not
     * reassemble fragments, so neither of the others reaches the observer. */
    if (c->on_msg && msg->type == BC_TRANSPORT_RELIABLE &&
        !(msg->flags & BC_RELIABLE_FLAG_FRAGMENT))
        c->on_msg(c->on_msg_ctx, msg->payload, msg->payload_len);
    return true;
}

/* Build a real checksum response from scanned directory data.
 * Handles rounds 0-3 (non-recursive and recursive). */
static int tc_build_real_checksum(u8 *buf, int buf_size, u8 round,
                                    const bc_client_dir_scan_t *scan)
{
    const u32 version = string_hash("60");    /* sent with round 0 */
    if (round == 2 && scan->subdir_count > 0) {
        return bc_client_build_checksum_resp_recursive(
            buf, buf_size, round,
            version, scan->dir_hash,
            scan->files, scan->file_count,
            scan->subdirs, scan->subdir_count);
    }
    return bc_client_build_checksum_resp(
        buf, buf_size, round,
        version, scan->dir_hash,
        scan->files, scan->file_count);
}

/* Internal: find a reliable message with game payload in a parsed packet.
 * Auto-ACKs all reliable messages encountered.
 * Type 0x32 with flags & 0x80 = reliable; flags == 0x00 = unreliable (skip). */
static bc_transport_msg_t *tc_find_reliable_payload(bc_test_client_t *c,
                                                      bc_packet_t *parsed)
{
    bc_transport_msg_t *found = NULL;
    for (int i = 0; i < parsed->msg_count; i++) {
        bc_transport_msg_t *msg = &parsed->msgs[i];
        if (tc_accept(c, msg) && !found &&
            msg->type == BC_TRANSPORT_RELIABLE && (msg->flags & 0x80))
            found = msg;
    }
    return found;
}

/* Full handshake with wire-accurate checksums computed from a game directory.
 * Connect -> ConnectAck (batched with ChecksumReq round 0) -> keepalive name
 * -> 4 more checksum rounds -> receive Settings/GameInit -> send 0x2A ->
 * receive MissionInit. */
/* A stock client's connect carries a key of its own for each attempt; with 0 the test
 * client sends the short form, which has none. */
static u32 tc_connect_key;

static int tc_build_keyed_connect(u8 *out, u32 key)
{
    /* [dir][count][03][len][flags][number:u16][ip:4][key:4][empty password] */
    const u8 msg[] = { BC_DIR_INIT, 1, BC_TRANSPORT_CONNECT, 15, 0xC0, 0, 0, 127, 0, 0, 1,
                       (u8)key, (u8)(key >> 8), (u8)(key >> 16), (u8)(key >> 24), 0, 0 };
    memcpy(out, msg, sizeof(msg));
    return (int)sizeof(msg);
}

static bool tc_connect(bc_test_client_t *c, u16 port,
                       const char *name, u8 slot,
                       const char *game_dir,
                       tc_msg_hook_t on_msg, void *ctx)
{
    memset(c, 0, sizeof(*c));
    c->sock.fd = -1;            /* 0 would be somebody else's to close */
    c->on_msg = on_msg;
    c->on_msg_ctx = ctx;
    c->slot = slot;
    c->seq_out = 0;
    strncpy(c->name, name, sizeof(c->name) - 1);

    c->server_addr.ip = htonl(0x7F000001);
    c->server_addr.port = htons(port);

    if (!bc_socket_open(&c->sock, 0)) {
        fprintf(stderr, "  CLIENT %s: socket open failed\n", name);
        return false;
    }

    /* 1. Send Connect packet */
    u8 pkt[512];
    int len = bc_client_build_connect(pkt, sizeof(pkt), htonl(0x7F000001));
    if (tc_connect_key) len = tc_build_keyed_connect(pkt, tc_connect_key);
    if (len <= 0) return false;
    tc_send_raw(c, pkt, len);

    /* 2. Wait for ConnectAck + ChecksumReq round 0 (batched in one packet) */
    if (tc_recv_raw(c, TC_HANDSHAKE_MS) <= 0) {
        fprintf(stderr, "  CLIENT %s: no ConnectAck\n", name);
        return false;
    }

    /* Parse the batched Connect+ChecksumReq packet */
    bc_packet_t first_pkt, parsed;      /* the messages looked at point into these */
    if (!bc_transport_parse(c->recv_buf, c->recv_len, &first_pkt)) {
        fprintf(stderr, "  CLIENT %s: failed to parse ConnectAck packet\n", name);
        return false;
    }

    /* ACK any reliables and find the ChecksumReq (round 0) */
    bc_transport_msg_t *round0_msg = tc_find_reliable_payload(c, &first_pkt);
    if (!round0_msg) {
        fprintf(stderr, "  CLIENT %s: no checksum request in ConnectAck packet\n", name);
        return false;
    }

    /* 3. Send keepalive with name (unless the test drives the name itself later) */
    if (!tc_skip_name) {
        len = bc_client_build_keepalive_name(pkt, sizeof(pkt), c->slot,
                                              htonl(0x7F000001), name);
        if (len > 0) tc_send_raw(c, pkt, len);
    }

    /* 4. Handle checksum rounds with real hashes.
     * Round 0 is already parsed from the batched packet above.
     * Rounds 1-3 and the final round arrive in separate packets. */
    for (int round = 0; round < 5; round++) {
        bc_transport_msg_t *msg;

        if (round == 0 && round0_msg) {
            /* Round 0 was in the batched ConnectAck packet */
            msg = round0_msg;
            round0_msg = NULL;
        } else {
            /* Receive a new packet for rounds 1-4.
             * May need multiple recv calls since server can send ACK-only
             * packets (keepalives, retransmit ACKs) between rounds. */
            msg = NULL;
            int dbg_pkts = 0, dbg_parse_fail = 0, dbg_no_reliable = 0;
            u32 round_start = bc_ms_now();
            while ((int)(bc_ms_now() - round_start) < TC_HANDSHAKE_MS) {
                int got = tc_recv_raw(c, 200);
                if (got <= 0) continue;
                dbg_pkts++;

                if (!bc_transport_parse(c->recv_buf, c->recv_len, &parsed)) {
                    dbg_parse_fail++;
                    fprintf(stderr, "  CLIENT %s: round %d recv'd %d bytes, parse FAILED, hex: ",
                            name, round, got);
                    for (int z = 0; z < (got < 32 ? got : 32); z++)
                        fprintf(stderr, "%02X ", c->recv_buf[z]);
                    fprintf(stderr, "\n");
                    continue;
                }

                fprintf(stderr, "  CLIENT %s: round %d recv'd pkt: dir=0x%02X msgs=%d\n",
                        name, round, parsed.direction, parsed.msg_count);
                for (int z = 0; z < parsed.msg_count; z++) {
                    bc_transport_msg_t *m = &parsed.msgs[z];
                    fprintf(stderr, "    msg[%d] type=0x%02X flags=0x%02X seq=0x%04X plen=%d",
                            z, m->type, m->flags, m->seq, m->payload_len);
                    if (m->payload_len > 0)
                        fprintf(stderr, " op=0x%02X", m->payload[0]);
                    fprintf(stderr, "\n");
                }

                msg = tc_find_reliable_payload(c, &parsed);
                if (msg) break;
                dbg_no_reliable++;
            }
            if (!msg) {
                fprintf(stderr, "  CLIENT %s: no checksum request round %d "
                        "(pkts=%d parse_fail=%d no_reliable=%d)\n",
                        name, round, dbg_pkts, dbg_parse_fail, dbg_no_reliable);
                return false;
            }
        }

        u8 resp[4096];
        int resp_len;

        /* The server's own file, asked about ahead of the game's files: this client
         * has none, and the first round follows. */
        if (msg->payload_len >= 2 && msg->payload[0] == BC_OP_CHECKSUM_REQ &&
            msg->payload[1] == 4) {
            bc_client_file_hash_t none = { 0, 0 };
            resp_len = bc_client_build_checksum_resp(resp, sizeof(resp), 4, 0, 0,
                                                     &none, 0);
            u8 out[64];
            int n = bc_client_build_reliable(out, sizeof(out), slot, resp, resp_len,
                                             c->seq_out++);
            if (resp_len <= 0 || n <= 0) return false;
            tc_send_raw(c, out, n);
            round--;
            continue;
        }

        if (round < 4) {
            bc_checksum_request_t req;
            if (!bc_client_parse_checksum_request(msg->payload, msg->payload_len, &req)) {
                fprintf(stderr, "  CLIENT %s: failed to parse checksum request round %d\n",
                        name, round);
                fprintf(stderr, "    message of %d bytes:", msg->payload_len);
                for (int z = 0; z < msg->payload_len; z++)
                    fprintf(stderr, " %02X", msg->payload[z]);
                fprintf(stderr, "\n");
                return false;
            }

            static bc_client_dir_scan_t scan;
            if (!bc_client_scan_directory(game_dir, req.directory,
                                           req.filter, req.recursive, &scan)) {
                fprintf(stderr, "  CLIENT %s: failed to scan %s%s\n",
                        name, game_dir, req.directory);
                return false;
            }

            resp_len = tc_build_real_checksum(resp, sizeof(resp),
                                               req.round, &scan);
        } else {
            /* Final round: the multiplayer scripts, with the folders inside folders */
            static bc_client_dir_scan_t scan;
            bc_checksum_request_t req;
            if (!bc_client_parse_checksum_request(msg->payload, msg->payload_len, &req) ||
                !bc_client_scan_tree(game_dir, req.directory, req.filter, &scan))
                return false;
            resp_len = bc_client_build_checksum_resp_recursive(
                resp, sizeof(resp), 0xFF, 0, scan.dir_hash,
                scan.files, scan.file_count, scan.subdirs, scan.subdir_count);
        }
        if (resp_len <= 0) return false;

        u8 out[4096];
        int out_len = bc_client_build_reliable(out, sizeof(out), slot,
                                                resp, resp_len, c->seq_out++);
        if (out_len > 0) tc_send_raw(c, out, out_len);
    }

    /* 5. Drain 0x28 + Settings + GameInit, then send NewPlayerInGame,
     *    then receive MissionInit. */
    u32 drain_start = bc_ms_now();
    bool got_settings = false;
    bool got_gameinit = false;

    while ((int)(bc_ms_now() - drain_start) < 3000) {
        if (tc_recv_raw(c, 200) <= 0) {
            if (got_settings && got_gameinit) break;
            continue;
        }

        bc_packet_t parsed;
        if (!bc_transport_parse(c->recv_buf, c->recv_len, &parsed))
            continue;

        for (int i = 0; i < parsed.msg_count; i++) {
            bc_transport_msg_t *msg = &parsed.msgs[i];
            if (tc_accept(c, msg) &&
                msg->type == BC_TRANSPORT_RELIABLE && (msg->flags & 0x80)) {
                u8 op = msg->payload[0];
                if (op == BC_OP_SETTINGS) got_settings = true;
                if (op == BC_OP_GAME_INIT) got_gameinit = true;
            }
        }
        if (got_settings && got_gameinit) break;
    }

    if (!got_settings || !got_gameinit) {
        fprintf(stderr, "  CLIENT %s: handshake incomplete (settings=%d gameinit=%d)\n",
                name, got_settings, got_gameinit);
        return false;
    }

    /* 6. Send NewPlayerInGame (client -> server) */
    u8 npig[3] = { BC_OP_NEW_PLAYER_IN_GAME, tc_new_player_bits, tc_ready_mark };
    u8 npig_pkt[64];
    int npig_len = bc_client_build_reliable(npig_pkt, sizeof(npig_pkt), slot,
                                              npig, tc_ready_mark ? 3 : 2,
                                              c->seq_out++);
    if (npig_len > 0) tc_send_raw(c, npig_pkt, npig_len);

    /* 7. Wait for MissionInit (0x35) response */
    bool got_mission = false;
    u32 mi_start = bc_ms_now();
    while ((int)(bc_ms_now() - mi_start) < TC_HANDSHAKE_MS) {
        if (tc_recv_raw(c, 200) <= 0) continue;

        bc_packet_t parsed;
        if (!bc_transport_parse(c->recv_buf, c->recv_len, &parsed))
            continue;

        for (int i = 0; i < parsed.msg_count; i++) {
            bc_transport_msg_t *msg = &parsed.msgs[i];
            if (tc_accept(c, msg) &&
                msg->type == BC_TRANSPORT_RELIABLE && (msg->flags & 0x80) &&
                msg->payload[0] == BC_MSG_MISSION_INIT)
                got_mission = true;
        }
        if (got_mission) break;
    }

    if (!got_mission) {
        fprintf(stderr, "  CLIENT %s: no MissionInit after NewPlayerInGame\n", name);
        return false;
    }

    c->connected = true;
    return true;
}

/* As tc_connect; one that fails leaves no socket open. */
static bool test_client_connect_observed(bc_test_client_t *c, u16 port,
                                         const char *name, u8 slot,
                                         const char *game_dir,
                                         tc_msg_hook_t on_msg, void *ctx)
{
    if (tc_connect(c, port, name, slot, game_dir, on_msg, ctx)) return true;
    bc_socket_close(&c->sock);
    return false;
}

/* Connect without observing messages. */
static bool __attribute__((unused)) test_client_connect(bc_test_client_t *c,
                                 u16 port, const char *name, u8 slot,
                                 const char *game_dir)
{
    return test_client_connect_observed(c, port, name, slot, game_dir,
                                        NULL, NULL);
}

/* Send a reliable game payload (wrap in client transport, encrypt, send). */
static bool __attribute__((unused)) test_client_send_reliable(bc_test_client_t *c,
                                       const u8 *payload, int len)
{
    u8 pkt[512];
    int pkt_len = bc_client_build_reliable(pkt, sizeof(pkt), c->slot,
                                            payload, len, c->seq_out++);
    if (pkt_len <= 0) return false;
    tc_send_raw(c, pkt, pkt_len);
    return true;
}

/* Send an unreliable game payload. */
static bool __attribute__((unused)) test_client_send_unreliable(bc_test_client_t *c,
                                         const u8 *payload, int len)
{
    u8 pkt[512];
    int pkt_len = bc_client_build_unreliable(pkt, sizeof(pkt), c->slot,
                                              payload, len);
    if (pkt_len <= 0) return false;
    tc_send_raw(c, pkt, pkt_len);
    return true;
}

/* Internal: scan cached_pkt from cached_idx for the next game message.
 * Auto-ACKs reliables as it scans. Returns game payload or NULL. */
static const u8 *tc_scan_cached(bc_test_client_t *c, int *out_len)
{
    while (c->cached_idx < c->cached_pkt.msg_count) {
        bc_transport_msg_t *msg = &c->cached_pkt.msgs[c->cached_idx++];

        if (!tc_accept(c, msg)) continue;

        /* Return this game message */
        *out_len = msg->payload_len;
        return msg->payload;
    }
    c->has_cached = false;
    return NULL;
}

/* Receive the next game message (auto-ACKs reliables, skips keepalives/ACKs).
 * Returns pointer to the game payload (within recv_buf), and sets *out_len.
 * Returns NULL on timeout. */
static const u8 *test_client_recv_msg(bc_test_client_t *c, int *out_len,
                                       int timeout_ms)
{
    /* First check if there are remaining messages in the cached packet */
    if (c->has_cached) {
        const u8 *result = tc_scan_cached(c, out_len);
        if (result) return result;
    }

    u32 start = bc_ms_now();

    while ((int)(bc_ms_now() - start) < timeout_ms) {
        int remaining = timeout_ms - (int)(bc_ms_now() - start);
        if (remaining <= 0) break;

        if (tc_recv_raw(c, remaining) <= 0)
            return NULL;

        if (!bc_transport_parse(c->recv_buf, c->recv_len, &c->cached_pkt))
            continue;

        c->cached_idx = 0;
        c->has_cached = true;

        const u8 *result = tc_scan_cached(c, out_len);
        if (result) return result;
    }

    return NULL;
}

/* Drain all pending messages (auto-ACKs reliables), including any still
 * unread in the cached packet. */
__attribute__((unused))
static void test_client_drain(bc_test_client_t *c, int timeout_ms)
{
    if (c->has_cached) {
        int ignored = 0;
        while (tc_scan_cached(c, &ignored)) { }
    }

    u32 start = bc_ms_now();
    while ((int)(bc_ms_now() - start) < timeout_ms) {
        if (tc_recv_raw(c, 50) <= 0) continue;

        bc_packet_t parsed;
        if (!bc_transport_parse(c->recv_buf, c->recv_len, &parsed))
            continue;

        for (int i = 0; i < parsed.msg_count; i++)
            tc_accept(c, &parsed.msgs[i]);
    }
}

/* Wait for a specific opcode. Skips other messages.
 * Returns pointer to full payload (starts with opcode byte), sets *out_len.
 * Returns NULL on timeout. */
static const u8 *test_client_expect_opcode(bc_test_client_t *c, u8 opcode,
                                             int *out_len, int timeout_ms)
{
    u32 start = bc_ms_now();

    while ((int)(bc_ms_now() - start) < timeout_ms) {
        int remaining = timeout_ms - (int)(bc_ms_now() - start);
        if (remaining <= 0) break;

        int msg_len = 0;
        const u8 *msg = test_client_recv_msg(c, &msg_len, remaining);
        if (!msg) break;

        if (msg_len > 0 && msg[0] == opcode) {
            *out_len = msg_len;
            return msg;
        }
        /* Not the opcode we want -- continue waiting */
    }

    fprintf(stderr, "  EXPECT: timed out waiting for opcode 0x%02X (%s)\n",
            opcode, bc_opcode_name(opcode) ? bc_opcode_name(opcode) : "?");
    return NULL;
}

/* Assert: specific opcode arrives with exact payload bytes.
 * Returns true if matched. */
__attribute__((unused))
static bool test_client_expect_bytes(bc_test_client_t *c, u8 opcode,
                                      const u8 *expected, int expected_len,
                                      int timeout_ms)
{
    int msg_len = 0;
    const u8 *msg = test_client_expect_opcode(c, opcode, &msg_len, timeout_ms);
    if (!msg) return false;

    if (msg_len != expected_len) {
        fprintf(stderr, "  EXPECT: opcode 0x%02X length mismatch: got %d, expected %d\n",
                opcode, msg_len, expected_len);
        return false;
    }

    if (memcmp(msg, expected, (size_t)expected_len) != 0) {
        fprintf(stderr, "  EXPECT: opcode 0x%02X payload mismatch\n", opcode);
        for (int i = 0; i < expected_len; i++) {
            if (msg[i] != expected[i]) {
                fprintf(stderr, "%d (got 0x%02X, expected 0x%02X)\n",
                        i, msg[i], expected[i]);
                break;
            }
        }
        return false;
    }

    return true;
}

__attribute__((unused))
static void test_client_disconnect(bc_test_client_t *c)
{
    if (c->connected) {
        /* Send a disconnect transport message */
        u8 pkt[8];
        pkt[0] = BC_DIR_CLIENT + c->slot;
        pkt[1] = 1;
        pkt[2] = BC_TRANSPORT_DISCONNECT;
        pkt[3] = 2; /* totalLen */
        alby_cipher_encrypt(pkt, 4);
        bc_socket_send(&c->sock, &c->server_addr, pkt, 4);
        c->connected = false;
    }
    /* Always close socket (even if connect failed partway) */
    bc_socket_close(&c->sock);
}

/* ======================================================================
 * Packet Trace Logger
 *
 * Binary trace format per record:
 *   [4 bytes: tick as u32 LE]
 *   [1 byte: 'S'=sent / 'R'=received]
 *   [1 byte: client slot]
 *   [2 bytes: payload length as u16 LE]
 *   [N bytes: raw game payload (starts with opcode byte)]
 *
 * File header: 8-byte magic "OBCTRACE"
 * ====================================================================== */

typedef struct {
    FILE *fp;
    bool enabled;
} bc_packet_log_t;

/* Global log pointer -- set by test to enable logging in send/recv helpers */
__attribute__((unused))
static bc_packet_log_t *g_packet_log = NULL;

__attribute__((unused))
static bool packet_log_open(bc_packet_log_t *log, const char *path)
{
    memset(log, 0, sizeof(*log));
    log->fp = fopen(path, "wb");
    if (!log->fp) return false;
    fwrite("OBCTRACE", 1, 8, log->fp);
    log->enabled = true;
    return true;
}

__attribute__((unused))
static void packet_log_write(bc_packet_log_t *log, u32 tick,
                              char dir, u8 slot,
                              const u8 *payload, u16 len)
{
    if (!log || !log->enabled || !log->fp) return;
    fwrite(&tick, 4, 1, log->fp);
    fwrite(&dir, 1, 1, log->fp);
    fwrite(&slot, 1, 1, log->fp);
    fwrite(&len, 2, 1, log->fp);
    fwrite(payload, 1, len, log->fp);
}

__attribute__((unused))
static void packet_log_close(bc_packet_log_t *log)
{
    if (!log) return;
    if (log->fp) { fclose(log->fp); log->fp = NULL; }
    log->enabled = false;
}

/* Dump a binary trace file to stdout in human-readable form */
__attribute__((unused))
static void packet_log_dump(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) { fprintf(stderr, "Cannot open %s\n", path); return; }

    /* Verify header */
    char hdr[8];
    if (fread(hdr, 1, 8, fp) != 8 || memcmp(hdr, "OBCTRACE", 8) != 0) {
        fprintf(stderr, "Bad trace header\n");
        fclose(fp);
        return;
    }

    int records = 0;
    while (!feof(fp)) {
        u32 tick; char dir; u8 slot; u16 len;
        if (fread(&tick, 4, 1, fp) != 1) break;
        if (fread(&dir, 1, 1, fp) != 1) break;
        if (fread(&slot, 1, 1, fp) != 1) break;
        if (fread(&len, 2, 1, fp) != 1) break;

        u8 payload[4096];
        if (len > sizeof(payload)) break;
        if (fread(payload, 1, len, fp) != len) break;

        const char *opname = (len > 0) ? bc_opcode_name(payload[0]) : "?";
        if (!opname) opname = "?";

        printf("[tick %4u] %c slot=%d op=0x%02X (%-20s) len=%d  ",
               tick, dir, slot, len > 0 ? payload[0] : 0, opname, len);
        int show = len < 24 ? len : 24;
        for (int i = 0; i < show; i++) printf("%02X ", payload[i]);
        if (len > 24) printf("...");
        printf("\n");
        records++;
    }
    printf("Total: %d records\n", records);
    fclose(fp);
}

#endif /* TEST_HARNESS_H */
