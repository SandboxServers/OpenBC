#include "bot/bot_client.h"

#include "openbc/cipher.h"
#include "openbc/checksum.h"
#include "openbc/client_fix.h"
#include "openbc/client_transport.h"
#include "openbc/handshake.h"
#include "openbc/log.h"
#include "openbc/opcodes.h"
#include "openbc/player_ids.h"
#include "openbc/track.h"
#include "openbc/telemetry.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#  include <winsock2.h>
#  include <ws2tcpip.h>
#else
#  include <sys/socket.h>
#  include <netinet/in.h>
#  include <netdb.h>
#  include <unistd.h>
#endif

#define CONNECT_RETRY_MS   1000
#define CONNECT_LIMIT_MS   30000
#define RESEND_MS          1000
#define RESEND_LIMIT       8
#define QUIET_LIMIT_MS     10000  /* say something before the host gives us up */
#define SILENCE_LIMIT_MS   45000

/* First checksum round's reference value: identifies game version 1.1 */
#define VERSION_1_1_HASH   0x7E0CE243u

const char *bot_state_name(bot_state_t s)
{
    switch (s) {
    case BOT_CONNECTING: return "connecting";
    case BOT_JOINING:    return "joining";
    case BOT_IN_GAME:    return "in game";
    case BOT_CLOSED:     return "closed";
    }
    return "?";
}

/* Signed, so a time taken a moment after `now` counts as "not yet". */
static bool elapsed(u32 now, u32 since, i32 ms)
{
    return (i32)(now - since) >= ms;
}

/* --- Addresses --- */

bool bot_resolve(const char *host_port, bc_addr_t *out)
{
    char host[256];
    char port[16];
    snprintf(port, sizeof(port), "%d", BC_DEFAULT_PORT);
    if (snprintf(host, sizeof(host), "%s", host_port) >= (int)sizeof(host))
        return false;

    char *colon = strrchr(host, ':');
    if (colon) {
        char *end;
        long n = strtol(colon + 1, &end, 10);
        if (*end != '\0' || n < 1 || n > 65535) return false;
        snprintf(port, sizeof(port), "%ld", n);
        *colon = '\0';
    }

    struct addrinfo hints, *found = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host, port, &hints, &found) != 0 || !found) return false;

    struct sockaddr_in sin;
    memcpy(&sin, found->ai_addr, sizeof(sin));
    freeaddrinfo(found);
    out->ip = sin.sin_addr.s_addr;
    out->port = sin.sin_port;
    return true;
}

/* The address this machine uses to reach the host. Connecting a UDP socket
 * picks the route without sending anything. */
static u32 local_ip_towards(const bc_addr_t *host)
{
    struct sockaddr_in sin;
    memset(&sin, 0, sizeof(sin));
    sin.sin_family = AF_INET;
    sin.sin_addr.s_addr = host->ip;
    sin.sin_port = host->port;

    u32 ip = 0;
#ifdef _WIN32
    int sin_len = (int)sizeof(sin);
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return 0;
#else
    socklen_t sin_len = sizeof(sin);
    int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == -1) return 0;
#endif
    if (connect(s, (struct sockaddr *)&sin, sizeof(sin)) == 0 &&
        getsockname(s, (struct sockaddr *)&sin, &sin_len) == 0)
        ip = sin.sin_addr.s_addr;
#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
    return ip;
}

/* --- File check answers --- */

bool bot_answers_load(bot_answers_t *out, const char *path)
{
    static char line[2 * BOT_ANSWER_SIZE + 16];
    FILE *f = fopen(path, "r");
    if (!f) return false;

    bool ok = true;
    memset(out, 0, sizeof(*out));
    while (ok && fgets(line, sizeof(line), f)) {
        unsigned v;
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
        if (out->count >= BOT_MAX_ANSWERS || sscanf(line, "%2x ", &v) != 1) {
            ok = false;
            break;
        }
        int i = out->count++;
        out->list[i].round = (u8)v;
        for (const char *h = line + 3; h[0] > ' ' && h[1] > ' '; h += 2) {
            if (out->list[i].len >= BOT_ANSWER_SIZE || sscanf(h, "%2x", &v) != 1) {
                ok = false;
                break;
            }
            out->list[i].data[out->list[i].len++] = (u8)v;
        }
        ok = ok && out->list[i].len > 0;
    }
    fclose(f);
    return ok && out->count > 0;
}

/* --- Sending --- */

static void capture_line(bot_client_t *c, char dir, const u8 *data, int len)
{
    if (!c->capture) return;
    /* Put together here and queued: a slow disk holds up no bot. */
    static char fixed[8192];
    size_t need = 80 + 2 * (size_t)(len > 0 ? len : 0);
    char *line = need <= sizeof(fixed) ? fixed : malloc(need);
    if (!line) return;
    int at = snprintf(line, 80, "%llu %s %c ", (unsigned long long)bc_wall_ms(),
                      c->name, dir);
    for (int i = 0; i < len; i++) {
        line[at++] = "0123456789ABCDEF"[data[i] >> 4];
        line[at++] = "0123456789ABCDEF"[data[i] & 15];
    }
    line[at++] = '\n';
    bc_writer_put(c->capture, line, (size_t)at);
    if (line != fixed) free(line);
}

/* What this bot sent or received, told as the server tells its side of the line. */
static void tell_packet(const bot_client_t *c, bool out, const u8 *data, int len)
{
    static bc_packet_t pkt;
    if (!bc_tel_on || !bc_transport_parse(data, len, &pkt)) return;
    u64 trace;
    u32 conn;
    bc_tel_cause_get(&trace, &conn);
    bc_tel_cause(bc_tel_new_trace(), 0);
    TEL(out ? "net.packet.out" : "net.packet.in", c->slot, TEL_WHO("bot", c->name),
        TEL_N("len", len), TEL_N("msgs", pkt.msg_count), TEL_N("direction", pkt.direction),
        TEL_N("wire_slot", c->wire_slot));
    for (int i = 0; i < pkt.msg_count; i++)
        bc_tel_message(out ? "msg.out" : "msg.in", c->slot, &pkt.msgs[i]);
    if (out) bc_tel_cause(trace, conn);     /* what comes in is the cause of what follows */
}

/* Whole packets, before encryption, with directions of their own */
#define CAPTURE_PACKET_SENT     '}'
#define CAPTURE_PACKET_RECEIVED '{'

static void flush_packet(bot_client_t *c)
{
    if (c->out_count == 0) return;
    c->out[0] = c->state == BOT_CONNECTING ? BC_DIR_INIT : c->wire_slot;
    c->out[1] = (u8)c->out_count;
    capture_line(c, CAPTURE_PACKET_SENT, c->out, c->out_len);
    tell_packet(c, true, c->out, c->out_len);
    alby_cipher_encrypt(c->out, (size_t)c->out_len);
    bc_socket_send(&c->sock, &c->host, c->out, c->out_len);
    c->sent_ms = bc_ms_now();
    c->out_len = 2;
    c->out_count = 0;
}

static void put_message(bot_client_t *c, const u8 *msg, int len)
{
    /* The receiver parses at most 32 messages from one packet. */
    if (c->out_len + len > BC_MAX_PACKET_SIZE || c->out_count >= 32)
        flush_packet(c);
    memcpy(c->out + c->out_len, msg, (size_t)len);
    c->out_len += len;
    c->out_count++;
}

static bot_pending_t *new_pending(bot_client_t *c)
{
    for (int i = 0; i < BOT_MAX_PENDING; i++) {
        bot_pending_t *p = &c->pending[i];
        if (p->used) continue;
        memset(p, 0, sizeof(*p));
        p->used = true;
        p->fragment = -1;
        return p;
    }
    return NULL;
}

static void send_pending(bot_client_t *c, bot_pending_t *p, u32 now)
{
    put_message(c, p->data, p->len);
    p->sent_ms = now;
    p->tries++;
}

/* Types below 0x32: [type][total length][C0][counter:u16][body...] */
static bool send_low(bot_client_t *c, u8 type, const u8 *body, int len)
{
    bot_pending_t *p = new_pending(c);
    if (!p) return false;
    p->below32 = true;
    p->counter = c->low_counter++;
    p->data[0] = type;
    p->data[1] = (u8)(len + 5);
    p->data[2] = 0xC0;
    p->data[3] = (u8)(p->counter & 0xFF);
    p->data[4] = (u8)(p->counter >> 8);
    memcpy(p->data + 5, body, (size_t)len);
    p->len = len + 5;
    send_pending(c, p, bc_ms_now());
    return true;
}

bool bot_client_send(bot_client_t *c, const u8 *payload, int len, bool reliable)
{
    u8 msg[BC_MAX_PACKET_SIZE];
    if (len <= 0 || c->state == BOT_CLOSED) return false;

    if (!reliable) {
        if (len + 3 > BC_MAX_PACKET_SIZE - 2) return false;
        capture_line(c, '>', payload, len);
        msg[0] = BC_TRANSPORT_RELIABLE;
        msg[1] = (u8)((len + 3) & 0xFF);
        msg[2] = (u8)((len + 3) >> 8);
        memcpy(msg + 3, payload, (size_t)len);
        put_message(c, msg, len + 3);
        return true;
    }

    /* 480 is the longest message seen unfragmented from a stock client. */
    bool split = len + 5 > 480;
    /* A fragment's header is 6 bytes, and 7 in the first, which has the count. */
    int each = BOT_FRAGMENT_SIZE - 6;
    int parts = split ? (len + 1 + each - 1) / each : 1;
    int room = 0;
    for (int i = 0; i < BOT_MAX_PENDING; i++) room += c->pending[i].used ? 0 : 1;
    if (parts > BOT_MAX_FRAGMENTS || parts > room) return false;

    capture_line(c, '>', payload, len);
    u16 counter = c->game_counter++;
    for (int part = 0, from = 0, count; part < parts; part++, from += count) {
        bot_pending_t *p = new_pending(c);
        int n = 5;
        count = len - from;
        p->counter = counter;
        if (split) {
            p->fragment = part;
            p->data[n++] = (u8)part;
            if (part == 0) p->data[n++] = (u8)parts;
            if (count > BOT_FRAGMENT_SIZE - n) count = BOT_FRAGMENT_SIZE - n;
        }
        memcpy(p->data + n, payload + from, (size_t)count);
        p->len = n + count;
        /* Bit 15 reliable, bit 13 fragment, bits 0-12 the length */
        u16 flags_len = (u16)(0x8000 | (split ? 0x2000 : 0) | p->len);
        p->data[0] = BC_TRANSPORT_RELIABLE;
        p->data[1] = (u8)(flags_len & 0xFF);
        p->data[2] = (u8)(flags_len >> 8);
        p->data[3] = (u8)(counter & 0xFF);
        p->data[4] = (u8)(counter >> 8);
        send_pending(c, p, bc_ms_now());
    }
    return true;
}

static void send_ack(bot_client_t *c, u16 counter, u8 flags, int fragment)
{
    /* A test of the host: it goes on sending, and never acknowledges. */
    if (c->ack_for_ms && elapsed(bc_ms_now(), c->opened_ms, c->ack_for_ms)) return;

    u8 ack[5] = { BC_TRANSPORT_ACK, (u8)(counter & 0xFF), (u8)(counter >> 8), flags,
                  (u8)fragment };
    put_message(c, ack, (flags & 0x01) ? 5 : 4);
}

/* Who we are: [slot][ip:4][name utf-16]. A stock client says it once. */
static void send_identity(bot_client_t *c)
{
    u8 body[5 + 2 * sizeof(c->name)];
    int n = 0;
    body[n++] = c->wire_slot;
    memcpy(body + n, &c->local_ip, 4);
    n += 4;
    for (const char *s = c->name; *s; s++) {
        body[n++] = (u8)*s;
        body[n++] = 0x00;
    }
    body[n++] = 0x00;
    body[n++] = 0x00;
    send_low(c, BC_TRANSPORT_KEEPALIVE, body, n);
}

static void send_connect(bot_client_t *c, u32 now)
{
    u8 msg[15 + 2 * 64];
    int len = 15;
    memset(msg, 0, sizeof(msg));
    msg[0] = BC_TRANSPORT_CONNECT;
    msg[2] = 0xC0;                    /* reliable, counter 0 */
    memcpy(msg + 5, &c->local_ip, 4);
    memcpy(msg + 9, &c->connect_key, 4);
    /* [password utf-16, ends with a zero] from the 14th byte on */
    if (c->password)
        for (const char *p = c->password; *p && len < (int)sizeof(msg) - 1; p++, len += 2)
            msg[len - 2] = (u8)*p;
    msg[1] = (u8)len;
    put_message(c, msg, len);
    flush_packet(c);
    c->low_counter = 1;               /* this message was 0 */
    c->connect_ms = now;
}

/* --- Closing --- */

static void close_client(bot_client_t *c, const char *why)
{
    if (c->state == BOT_CLOSED) return;
    if (c->sock_open) {
        flush_packet(c);
        bc_socket_close(&c->sock);
        c->sock_open = false;
    }
    c->state = BOT_CLOSED;
    snprintf(c->reason, sizeof(c->reason), "%s", why);
}

/* Say goodbye, as a stock client does also when it is sent away. */
static void leave(bot_client_t *c, const char *why)
{
    if (c->state == BOT_JOINING || c->state == BOT_IN_GAME) {
        /* Its number, then slot and address, as a stock client quits */
        u8 body[5];
        body[0] = c->wire_slot;
        memcpy(body + 1, &c->local_ip, 4);
        send_low(c, BC_TRANSPORT_CONNECT_ACK, body, (int)sizeof(body));
    }
    close_client(c, why);
}

void bot_client_leave(bot_client_t *c)
{
    bc_inbox_tell(&c->inbox, c->slot);
    leave(c, "left the game");
}

static const char *boot_reason(int reason)
{
    switch (reason) {
    case BC_BOOT_TIMED_OUT:      return "timed out";
    case BC_BOOT_WRONG_PASSWORD: return "wrong password";
    case BC_BOOT_SERVER_FULL:    return "too many players";
    case BC_BOOT_BY_HOST:        return "removed by the host";
    case BC_BOOT_BANNED:         return "banned";
    default:                     return "disconnected";
    }
}

/* --- Joining --- */

/* The host asks about its own file: the folder's files, ours among them or not. An
 * original game lists the others too, which the host passes over. */
static void answer_fix_check(bot_client_t *c)
{
    static u8 text[BC_CLIENT_FIX_MAX];
    const u32 parts = c->fix == BOT_FIX_HAVE ? BC_FIX_ALL : c->has_fix;
    int len = bc_client_fix_text(parts, text, (int)sizeof(text));
    bool has = parts != 0;
    bc_client_file_hash_t file = { 0, 0 };
    if (has && len >= 0) {
        file.name_hash = string_hash(BC_CLIENT_FIX_NAME);
        file.content_hash = file_hash(text, (size_t)len);
    }
    u8 resp[64];
    int n = bc_client_build_checksum_resp(resp, (int)sizeof(resp), BC_CLIENT_FIX_ROUND,
                                          0, 0, &file, has ? 1 : 0);
    if (len < 0 || n <= 0 || !bot_client_send(c, resp, n, true))
        close_client(c, "this bot cannot answer about the host's file");
}

/* The host sends its file: [opcode][path length:u16][path][content]. */
static void take_fix(bot_client_t *c, const u8 *p, int len)
{
    static u8 text[BC_CLIENT_FIX_MAX];
    int path = (int)strlen(BC_CLIENT_FIX_PATH);
    if (c->fix == BOT_FIX_REFUSE) {
        leave(c, "said no to the host's file");
        return;
    }
    /* Which of the ones it knows: every one holds the torpedo fix */
    u32 parts = 0;
    for (u32 v = BC_FIX_TORPEDO; v <= BC_FIX_ALL && !parts; v += 2) {
        int want = bc_client_fix_text(v, text, (int)sizeof(text));
        if (want >= 0 && len == 3 + path + want && p[1] + (p[2] << 8) == path &&
            memcmp(p + 3, BC_CLIENT_FIX_PATH, (size_t)path) == 0 &&
            memcmp(p + 3 + path, text, (size_t)want) == 0)
            parts = v;
    }
    if (!parts) {
        leave(c, "the host sent a file this bot does not know");
        return;
    }
    c->has_fix = parts;
    const u8 got = BC_OP_FILE_TRANSFER_ACK;
    bot_client_send(c, &got, 1, true);
}

/* Hash an install's files, for games whose files are not the original ones.
 * Returns the answer's length, or -1. */
static int hash_game_files(bot_client_t *c, const u8 *payload, int len,
                           u8 *resp, int size)
{
    /* Far too large for the stack of a 32-bit Windows program */
    static bc_client_dir_scan_t scan;
    bc_checksum_request_t req;
    if (!bc_client_parse_checksum_request(payload, len, &req)) return -1;

    memset(&scan, 0, sizeof(scan));
    bool found = req.round == 0xFF
        ? bc_client_scan_tree(c->game_dir, req.directory, req.filter, &scan)
        : bc_client_scan_directory(c->game_dir, req.directory, req.filter,
                                   req.recursive, &scan);
    if (!found) {
        LOG_WARN("bot", "%s: cannot read %s%s, or it holds more than an answer can", c->name, c->game_dir,
                 req.directory);
        return bc_client_build_checksum_final(resp, size, 0);
    }
    u32 ref = req.round == 0 ? VERSION_1_1_HASH : scan.dir_hash;
    if (req.recursive)
        return bc_client_build_checksum_resp_recursive(
            resp, size, req.round, ref, scan.dir_hash,
            scan.files, scan.file_count, scan.subdirs, scan.subdir_count);
    return bc_client_build_checksum_resp(
        resp, size, req.round, ref, scan.dir_hash,
        scan.files, scan.file_count);
}

static void answer_checksum(bot_client_t *c, const u8 *payload, int len)
{
    static u8 hashed[BOT_MAX_FRAGMENTS * BOT_FRAGMENT_SIZE / 2];
    const u8 *answer = NULL;
    int n = -1;

    if (len >= 2 && payload[1] == BC_CLIENT_FIX_ROUND) {
        answer_fix_check(c);
        return;
    }
    if (c->game_dir) {
        answer = hashed;
        n = hash_game_files(c, payload, len, hashed, (int)sizeof(hashed));
    } else if (c->answers && len >= 2) {
        for (int i = 0; i < c->answers->count; i++) {
            if (c->answers->list[i].round != payload[1]) continue;
            answer = c->answers->list[i].data;
            n = c->answers->list[i].len;
        }
    }
    if (n <= 0 || !bot_client_send(c, answer, n, true))
        close_client(c, "this bot has no answer to one of the host's file checks");
}

static void on_game_message(bot_client_t *c, const u8 *p, int len, u32 now)
{
    if (len < 1) return;
    capture_line(c, '<', p, len);
    TEL("game.in", c->slot, TEL_WHO("bot", c->name), TEL_N("opcode", p[0]),
        TEL_N("len", len), TEL_BYTES("bytes", p, len));

    switch (p[0]) {
    case BC_OP_CHECKSUM_REQ:
        answer_checksum(c, p, len);
        return;
    case BC_OP_FILE_TRANSFER:
        take_fix(c, p, len);
        return;
    case BC_OP_VERSION_MISMATCH:
    case BC_OP_SYS_CHECKSUM_FAIL: {
        /* [opcode][length:u16][our file, or the host's version] */
        int n = len >= 3 ? p[1] | (p[2] << 8) : 0;
        char why[sizeof(c->reason)];
        if (n > len - 3) n = len > 3 ? len - 3 : 0;
        if (n > 40) n = 40;
        if (p[0] == BC_OP_VERSION_MISMATCH)
            snprintf(why, sizeof(why), "refused: the host runs version %.*s",
                     n, (const char *)p + 3);
        else
            snprintf(why, sizeof(why), "refused: %.*s differs (try --game-dir)",
                     n, (const char *)p + 3);
        leave(c, why);
        return;
    }
    case BC_OP_SETTINGS:
        /* [00][time f32][collision bit][friendly fire bit][slot]... The two
         * bits share one byte. */
        if (len >= 7) {
            memcpy(&c->host_time, p + 1, 4);
            c->host_time_ms = now;
            c->slot = p[6];
        }
        break;
    case BC_MSG_CAPTAIN_NUMBERS:
        if (len >= 5) memcpy(&c->first_id, p + 1, 4);
        break;
    case BC_MSG_CAPTAIN_HOLD: {
        i32 id;
        if (len < 6) break;
        memcpy(&id, p + 1, 4);
        int at = -1;
        for (int i = 0; i < 16; i++) {
            if (c->held[i] == id) c->held[i] = 0;
            if (at < 0 && !c->held[i]) at = i;
        }
        if (p[5] && at >= 0) c->held[at] = id;
        break;
    }
    case BC_OP_GAME_INIT: {
        /* The third byte, which the game does not send, tells our server that this is
         * no game: it is shown every shot as it is (--named-shots-after). */
        const u8 ready[3] = { BC_OP_NEW_PLAYER_IN_GAME, 0x20, 'B' };
        c->set_up = true;
        if (!c->hold_ready) bot_client_send(c, ready, sizeof(ready), true);
        break;
    }
    case BC_OP_DELETE_PLAYER_UI:
        /* The real game stops when a player it was never introduced to is
         * added. We carry on, but say so. */
        if (len >= 18 && p[5] == 0xF1 && !c->introduced[p[17]])
            LOG_WARN("bot", "%s: the host added player %d without saying who "
                     "that is", c->name, p[17]);
        break;
    case BC_MSG_MISSION_INIT:
        if (len >= 3) c->system_index = p[2];
        c->state = BOT_IN_GAME;
        break;
    default:
        break;
    }
    if (c->on_message) c->on_message(c->ctx, p, len);
}

/* --- Receiving --- */

static void on_ack(bot_client_t *c, const bc_transport_msg_t *m)
{
    bool below32 = (m->flags & 0x02) != 0;
    int fragment = m->payload_len > 0 ? m->payload[0] : -1;
    for (int i = 0; i < BOT_MAX_PENDING; i++) {
        bot_pending_t *p = &c->pending[i];
        if (p->used && p->below32 == below32 &&
            p->counter == m->seq && p->fragment == fragment)
            p->used = false;
    }
}

static void on_transport_message(bot_client_t *c, const bc_transport_msg_t *m,
                                 u32 now)
{
    if (m->type == BC_TRANSPORT_ACK) { on_ack(c, m); return; }

    if (m->type == BC_TRANSPORT_RELIABLE) {
        c->came_reliably = (m->flags & 0x80) != 0;
        if (!c->came_reliably) {
            on_game_message(c, m->payload, m->payload_len, now);
            return;
        }
        c->inbox.takes_files = true;     /* the file for players comes this way */
        if (!bc_inbox_put(&c->inbox, m)) return;
        bool fragment = (m->flags & BC_RELIABLE_FLAG_FRAGMENT) &&
                        m->payload_len >= 1;
        send_ack(c, m->seq, fragment ? 0x01 : 0x00, fragment ? m->payload[0] : 0);
        const u8 *whole;
        int len;
        while (c->state != BOT_CLOSED && (whole = bc_inbox_next(&c->inbox, &len)) != NULL)
            on_game_message(c, whole, len, now);
        return;
    }

    c->came_reliably = false;

    /* Below 0x32: payload is [flags][counter:u16][body...] */
    if (m->payload_len >= 3 && (m->payload[0] & 0x80))
        send_ack(c, (u16)(m->payload[1] | (m->payload[2] << 8)), 0x02, 0);

    /* Who a player is: [flags][counter][00][wire slot][ip:4][name utf-16] */
    if (m->type == BC_TRANSPORT_KEEPALIVE && m->payload_len >= 10)
        c->introduced[m->payload[3]] = true;

    if (m->type == BC_TRANSPORT_CONNECT && c->state == BOT_CONNECTING &&
        m->payload_len >= 4) {
        c->wire_slot = m->payload[3];
        c->state = BOT_JOINING;
        send_identity(c);
    } else if (m->type == BC_TRANSPORT_BOOT && m->payload_len >= 5) {
        /* [flags][counter:u16][reason][player] */
        if (m->payload[4] == c->wire_slot) {
            char why[64];
            snprintf(why, sizeof(why), "refused: %s", boot_reason(m->payload[3]));
            leave(c, why);
        }
    } else if (m->type == BC_TRANSPORT_CONNECT_ACK && m->payload_len >= 4 &&
               m->payload[3] != BC_HOST_PLAYER_ID && m->payload[3] != c->wire_slot) {
        c->introduced[m->payload[3]] = false;       /* another player has left */
    } else if (m->type == BC_TRANSPORT_DISCONNECT ||
               m->type == BC_TRANSPORT_CONNECT_ACK) {
        close_client(c, "the host closed the connection");
    }
}

/* A stock client sends a fresh random number with every connect, never 0.  A host
 * takes a connect from the same address with the same number for the old connection,
 * and does not answer a player who comes back before that one is gone. */
static u32 new_connect_key(const bot_client_t *c)
{
    static u32 made;
    u32 x = (u32)time(NULL) * 0x9E3779B1u ^ bc_ms_now() * 0x85EBCA6Bu ^
            c->local_ip ^ ++made * 0xC2B2AE35u;
    x = (x ^ (x >> 16)) * 0x45D9F3Bu;
    x = (x ^ (x >> 16)) & 0x7FFFFFFu;
    return x ? x : 1;
}

bool bot_client_holds(const bot_client_t *c, i32 object_id)
{
    for (int i = 0; i < 16; i++)
        if (object_id && c->held[i] == object_id) return true;
    return false;
}

bool bot_client_open(bot_client_t *c, const bc_addr_t *host)
{
    memset(c->held, 0, sizeof(c->held));
    c->host = *host;
    c->local_ip = c->from_ip ? c->from_ip : local_ip_towards(host);
    if (!bc_socket_open_at(&c->sock, c->from_ip, 0)) return false;
    c->sock_open = true;
    c->state = BOT_CONNECTING;
    c->reason[0] = '\0';
    c->out_len = 2;
    c->out_count = 0;
    c->opened_ms = c->heard_ms = bc_ms_now();
    c->connect_key = c->say_key ? c->say_key : new_connect_key(c);
    send_connect(c, c->opened_ms);
    return true;
}

void bot_client_update(bot_client_t *c, u32 now)
{
    u8 buf[2048];
    bc_addr_t from;
    int got;

    if (now - c->odd_told_ms >= 1000u) {
        c->odd_told_ms = now;
        bc_inbox_tell(&c->inbox, c->slot);
    }

    while (c->state != BOT_CLOSED &&
           (got = bc_socket_recv(&c->sock, &from, buf, sizeof(buf))) > 0) {
        bc_packet_t pkt;
        if (!bc_addr_equal(&from, &c->host)) continue;
        alby_cipher_decrypt(buf, (size_t)got);
        capture_line(c, CAPTURE_PACKET_RECEIVED, buf, got);
        tell_packet(c, false, buf, got);
        if (!bc_transport_parse(buf, got, &pkt)) {
            char hex[3 * 48 + 1] = "";
            for (int i = 0; i < got && i < 48; i++)
                snprintf(hex + 3 * i, 4, "%02X ", buf[i]);
            LOG_WARN("bot", "%s: unreadable packet, %d bytes: %s", c->name, got, hex);
            continue;
        }
        c->heard_ms = now;
        for (int i = 0; i < pkt.msg_count && c->state != BOT_CLOSED; i++)
            on_transport_message(c, &pkt.msgs[i], now);
    }
    if (c->state == BOT_CLOSED) return;

    if (c->state == BOT_CONNECTING) {
        if (elapsed(now, c->opened_ms, CONNECT_LIMIT_MS))
            close_client(c, "no answer from the host");
        else if (elapsed(now, c->connect_ms, CONNECT_RETRY_MS))
            send_connect(c, now);
        return;
    }

    if (elapsed(now, c->heard_ms, SILENCE_LIMIT_MS)) {
        close_client(c, "the host went silent");
        return;
    }
    for (int i = 0; i < BOT_MAX_PENDING; i++) {
        bot_pending_t *p = &c->pending[i];
        if (!p->used || !elapsed(now, p->sent_ms, RESEND_MS)) continue;
        if (p->tries > RESEND_LIMIT) {
            close_client(c, "the host stopped acknowledging messages");
            return;
        }
        send_pending(c, p, now);
    }
    flush_packet(c);
    if (elapsed(now, c->sent_ms, QUIET_LIMIT_MS)) {
        const u8 quiet = BC_TRANSPORT_NOTHING;
        put_message(c, &quiet, 1);
        flush_packet(c);
    }
}
