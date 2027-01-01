#ifdef _WIN32
#  include <winsock2.h>
#  include <windows.h>
#else
#  include <arpa/inet.h>
#  include <errno.h>
#  include <fcntl.h>
#  include <netinet/in.h>
#  include <sys/socket.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

#include "server_rcon.h"

#include "openbc/log.h"
#include "openbc/telemetry.h"
#include "script/script_files.h"
#include "server_random.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
typedef SOCKET sock_t;
#  define NO_SOCK        INVALID_SOCKET
#  define SHUT(s)        closesocket(s)
#  define WOULD_BLOCK()  (WSAGetLastError() == WSAEWOULDBLOCK)
#  define SEND_FLAGS     0
#else
typedef int sock_t;
#  define NO_SOCK        (-1)
#  define SHUT(s)        close(s)
#  define WOULD_BLOCK()  (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
#  ifdef MSG_NOSIGNAL
#    define SEND_FLAGS   MSG_NOSIGNAL
#  else
#    define SEND_FLAGS   0              /* macOS: the server ignores SIGPIPE */
#  endif
#endif

#define NONCE      32
#define PLACES     8                    /* addresses whose wrong tries are remembered */
#define OUT_MAX    (BC_RCON_ANSWER + 200)

typedef struct {
    sock_t sock;
    bool   used, known;                 /* known: has given a right command */
    u32    ip;
    char   who[24];
    u8     nonce[NONCE];
    char   in[BC_RCON_LINE];
    int    in_len;
    u32    since, line_since;           /* last answer; first byte of this line */
    char   out[OUT_MAX];
    int    out_len, out_at;
} conn_t;

static struct {
    bool          on;
    sock_t        listener;
    bc_rcon_do_fn run;
    u8            secret[BC_RCON_SECRET_MAX];
    int           secret_len;
    conn_t        conn[BC_RCON_CONNS];
    struct { u32 ip, until, wait; } wrong[PLACES];
    int           next_place;
} g_rcon;

/* --- MAC --- */

void bc_rcon_mac(const u8 *secret, int secret_len, char way,
                 const void *body, size_t len, u8 out[32])
{
    static const char TAG[] = "openbc-rcon/1 ";
    static u8 inner[64 + sizeof(TAG) + 2 * NONCE + 4 + BC_RCON_ANSWER];
    u8 key[64] = { 0 }, outer[64 + 32];
    if (len > 2 * NONCE + 4 + BC_RCON_ANSWER) len = 2 * NONCE + 4 + BC_RCON_ANSWER;
    if (secret_len > 64) script_sha256_raw(secret, (size_t)secret_len, key);
    else memcpy(key, secret, (size_t)secret_len);
    for (int i = 0; i < 64; i++) {
        inner[i] = key[i] ^ 0x36;
        outer[i] = key[i] ^ 0x5c;
    }
    size_t n = 64;
    memcpy(inner + n, TAG, sizeof(TAG) - 1);
    n += sizeof(TAG) - 1;
    inner[n++] = (u8)way;
    memcpy(inner + n, body, len);
    script_sha256_raw(inner, n + len, outer + 64);
    script_sha256_raw(outer, sizeof(outer), out);
}

static void hex(const u8 *from, int n, char *to)
{
    for (int i = 0; i < n; i++) snprintf(to + 2 * i, 3, "%02x", from[i]);
}

static int digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
         : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

static bool unhex(const char *from, u8 out[32])
{
    for (int i = 0; i < 32; i++) {
        const int hi = digit(from[2 * i]), lo = digit(from[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = (u8)(hi << 4 | lo);
    }
    return true;
}

/* In the same time whatever differs. */
static bool same(const u8 a[32], const u8 b[32])
{
    volatile u8 differs = 0;
    for (int i = 0; i < 32; i++) differs = (u8)(differs | (a[i] ^ b[i]));
    return differs == 0;
}

/* --- Secret --- */

const char *bc_rcon_secret(const char *file, u8 out[BC_RCON_SECRET_MAX + 2], int *len)
{
    int n = 0;
    *len = 0;
    if (file && *file) {
        FILE *f = fopen(file, "rb");
        if (!f) return "the secret file cannot be read";
#ifndef _WIN32
        struct stat st;
        if (fstat(fileno(f), &st) == 0 && (st.st_mode & 077))
            LOG_WARN("rcon", "The secret file %s can be read by others than its owner", file);
#endif
        n = (int)fread(out, 1, BC_RCON_SECRET_MAX + 2, f);
        const bool more = n == BC_RCON_SECRET_MAX + 2 && fgetc(f) != EOF;
        const bool failed = ferror(f) != 0;
        fclose(f);
        if (failed) return "the secret file cannot be read";
        if (more) return "the secret file is too long";
        while (n && (out[n - 1] == '\n' || out[n - 1] == '\r')) n--;
        if (!n) return "the secret file is empty";
    } else {
        const char *env = getenv("OPENBC_RCON_SECRET");
        if (!env) return NULL;
        const size_t whole = strlen(env);
        n = whole > BC_RCON_SECRET_MAX ? BC_RCON_SECRET_MAX + 1 : (int)whole;
        memcpy(out, env, (size_t)n);
#ifdef _WIN32
        _putenv_s("OPENBC_RCON_SECRET", "");
#else
        unsetenv("OPENBC_RCON_SECRET");
#endif
        if (!n) return "OPENBC_RCON_SECRET is empty";
    }
    if (n < BC_RCON_SECRET_MIN) return "the secret is shorter than 16 bytes";
    if (n > BC_RCON_SECRET_MAX) return "the secret is longer than 256 bytes";
    *len = n;
    return NULL;
}

/* --- Sockets --- */

/* Never waited on, and no child's. */
static bool set_up(sock_t s)
{
#ifdef _WIN32
    u_long on = 1;
    SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);
    return ioctlsocket(s, (long)FIONBIO, &on) == 0;
#else
    const int flags = fcntl(s, F_GETFL, 0);
    return flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0 &&
           fcntl(s, F_SETFD, FD_CLOEXEC) == 0;
#endif
}

const char *bc_rcon_start(const bc_rcon_cfg_t *cfg)
{
    memset(&g_rcon, 0, sizeof(g_rcon));
    if (cfg->secret_len < BC_RCON_SECRET_MIN || cfg->secret_len > BC_RCON_SECRET_MAX)
        return "a secret of 16 to 256 bytes is needed";
    const bool local = cfg->bind_ip == htonl(INADDR_LOOPBACK);
    if (!local && !cfg->allow_public)
        return "only 127.0.0.1 is listened on unless --rcon-allow-public is given";
    sock_t s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == NO_SOCK) return "no socket";
    int on = 1;
#ifdef _WIN32
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&on, sizeof(on));
#else
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
#endif
    struct sockaddr_in at;
    memset(&at, 0, sizeof(at));
    at.sin_family = AF_INET;
    at.sin_port = htons(cfg->port);
    at.sin_addr.s_addr = cfg->bind_ip;
    if (bind(s, (struct sockaddr *)&at, sizeof(at)) != 0 || listen(s, BC_RCON_CONNS) != 0 ||
        !set_up(s)) {
        SHUT(s);
        return "the port cannot be listened on";
    }
    g_rcon.listener = s;
    g_rcon.run = cfg->run;
    memcpy(g_rcon.secret, cfg->secret, (size_t)cfg->secret_len);
    g_rcon.secret_len = cfg->secret_len;
    g_rcon.on = true;
    if (!local)
        LOG_WARN("rcon", "Listening for the whole network, without encryption: whoever "
                 "reaches the port can read the commands and try secrets");
    return NULL;
}

static void drop(conn_t *c)
{
    SHUT(c->sock);
    memset(c, 0, sizeof(*c));
}

void bc_rcon_stop(void)
{
    if (!g_rcon.on) return;
    for (int i = 0; i < BC_RCON_CONNS; i++)
        if (g_rcon.conn[i].used) drop(&g_rcon.conn[i]);
    SHUT(g_rcon.listener);
    memset(&g_rcon, 0, sizeof(g_rcon));
}

/* --- Wrong tries --- */

static int place_of(u32 ip)
{
    for (int i = 0; i < PLACES; i++)
        if (g_rcon.wrong[i].wait && g_rcon.wrong[i].ip == ip) return i;
    return -1;
}

static bool held_off(u32 ip, u32 now)
{
    const int i = place_of(ip);
    return i >= 0 && (i32)(now - g_rcon.wrong[i].until) < 0;
}

/* A wrong try closes, and every other connection from there with it: one guess a wait. */
static void wrong(conn_t *c, u32 now, const char *what)
{
    const u32 ip = c->ip;
    int i = place_of(ip);
    if (i < 0) {
        i = g_rcon.next_place++ % PLACES;
        g_rcon.wrong[i].ip = ip;
        g_rcon.wrong[i].wait = 0;
    }
    u32 wait = g_rcon.wrong[i].wait ? g_rcon.wrong[i].wait * 2 : BC_RCON_WAIT_MS;
    if (wait > BC_RCON_WAIT_MAX_MS) wait = BC_RCON_WAIT_MAX_MS;
    g_rcon.wrong[i].wait = wait;
    g_rcon.wrong[i].until = now + wait;
    LOG_WARN("rcon", "%s: %s; nothing from there for %u s", c->who, what,
             (unsigned)(wait / 1000));
    /* the address without the port, so that one caller hashes alike */
    TEL("rcon.refused", -1, TEL_S("why", what), TEL_N("wait_ms", wait),
        { "from", BC_TEL_PERSON, 0.0, c->who, (int)strcspn(c->who, ":") });
    for (int k = 0; k < BC_RCON_CONNS; k++)
        if (g_rcon.conn[k].used && g_rcon.conn[k].ip == ip) drop(&g_rcon.conn[k]);
}

/* --- Serving --- */

/* What waits to be sent, as much as goes now. */
static void flush(conn_t *c)
{
    while (c->out_at < c->out_len) {
        const int n = (int)send(c->sock, c->out + c->out_at, c->out_len - c->out_at,
                                SEND_FLAGS);
        if (n <= 0) {
            if (n < 0 && WOULD_BLOCK()) return;
            drop(c);
            return;
        }
        c->out_at += n;
    }
    c->out_len = c->out_at = 0;
}

static void greet(u32 now)
{
    struct sockaddr_in from;
#ifdef _WIN32
    int size = sizeof(from);
#else
    socklen_t size = sizeof(from);
#endif
    const sock_t s = accept(g_rcon.listener, (struct sockaddr *)&from, &size);
    if (s == NO_SOCK) return;
    const u32 ip = from.sin_addr.s_addr;
    int free_one = 0;
    while (free_one < BC_RCON_CONNS && g_rcon.conn[free_one].used) free_one++;
    conn_t *c = free_one < BC_RCON_CONNS ? &g_rcon.conn[free_one] : NULL;
    u8 nonce[NONCE];
    if (!c || held_off(ip, now) || !set_up(s) || !bc_random_bytes(nonce, NONCE)) {
        SHUT(s);
        return;
    }
    memset(c, 0, sizeof(*c));
    c->used = true;
    c->sock = s;
    c->ip = ip;
    snprintf(c->who, sizeof(c->who), "%s:%u", inet_ntoa(from.sin_addr),
             (unsigned)ntohs(from.sin_port));
    memcpy(c->nonce, nonce, NONCE);
    c->since = now;
    char digits[2 * NONCE + 1];
    hex(nonce, NONCE, digits);
    c->out_len = snprintf(c->out, sizeof(c->out), "openbc-rcon/1 %s\n", digits);
    flush(c);
}

typedef struct {
    char text[BC_RCON_ANSWER];
    size_t len;
} answer_t;

static void add_line(void *ctx, const char *line)
{
    answer_t *a = ctx;
    const size_t n = strlen(line);
    if (a->len + n + 1 > sizeof(a->text)) return;
    memcpy(a->text + a->len, line, n);
    a->len += n;
    a->text[a->len++] = '\n';
}

/* One line: MAC, space, command. */
static void do_line(conn_t *c, int len, u32 now)
{
    static answer_t a;
    static u8 body[2 * NONCE + 4 + BC_RCON_ANSWER];
    u8 given[32], right[32], next[NONCE];
    char *line = c->in;
    if (len && line[len - 1] == '\r') len--;
    line[len] = '\0';
    if (len < 66 || line[64] != ' ' || !unhex(line, given)) {
        wrong(c, now, "not a command line");
        return;
    }
    const char *command = line + 65;
    const size_t command_len = (size_t)(len - 65);
    memcpy(body, c->nonce, NONCE);
    memcpy(body + NONCE, command, command_len);
    bc_rcon_mac(g_rcon.secret, g_rcon.secret_len, 'c', body, NONCE + command_len, right);
    if (!same(given, right)) {
        wrong(c, now, "wrong secret, or a command said before");
        return;
    }
    const int place = place_of(c->ip);
    if (place >= 0) g_rcon.wrong[place].wait = 0;

    char shown[BC_RCON_LINE];
    size_t k = 0;
    bool clean = strlen(command) == command_len;
    for (size_t i = 0; i < command_len; i++) {
        const unsigned char ch = (unsigned char)command[i];
        if (ch < 0x20 || ch == 0x7f) clean = false;
        else shown[k++] = (char)ch;
    }
    shown[k] = '\0';
    char logged[BC_RCON_LINE];
    bc_admin_logged(shown, logged, sizeof(logged));
    bc_log_say("rcon", "%s: %s%s", c->who, logged, clean ? "" : " (refused: control bytes)");
    a.len = 0;
    bool done = false;
    if (clean) done = g_rcon.run(command, add_line, &a);
    else add_line(&a, "control bytes in the command");
    if (!done) bc_log_say("rcon", "%s: not done", c->who);
    TEL("rcon.order", -1, TEL_N("done", done),
        { "from", BC_TEL_PERSON, 0.0, c->who, (int)strcspn(c->who, ":") });

    if (!bc_random_bytes(next, NONCE)) {
        drop(c);
        return;
    }
    const char *verdict = done ? "ok" : "no";
    memcpy(body, c->nonce, NONCE);
    memcpy(body + NONCE, next, NONCE);
    memcpy(body + 2 * NONCE, verdict, 2);
    body[2 * NONCE + 2] = '\n';
    memcpy(body + 2 * NONCE + 3, a.text, a.len);
    bc_rcon_mac(g_rcon.secret, g_rcon.secret_len, 's', body, 2 * NONCE + 3 + a.len, right);
    char mac[65], nonce[2 * NONCE + 1];
    hex(right, 32, mac);
    hex(next, NONCE, nonce);
    c->out_len = snprintf(c->out, sizeof(c->out), "%s %u %s %s\n", verdict, (unsigned)a.len,
                          mac, nonce);
    memcpy(c->out + c->out_len, a.text, a.len);
    c->out_len += (int)a.len;
    memcpy(c->nonce, next, NONCE);
    c->known = true;
    c->since = now;
    flush(c);
}

static void serve(conn_t *c, u32 now)
{
    if (c->out_len) {                   /* nothing more is read until that is taken */
        if (now - c->since > BC_RCON_HELLO_MS) drop(c);
        else flush(c);
        return;
    }
    const int got = (int)recv(c->sock, c->in + c->in_len,
                              (int)sizeof(c->in) - c->in_len, 0);
    if (got == 0 || (got < 0 && !WOULD_BLOCK())) {
        drop(c);
        return;
    }
    if (got > 0) {
        if (!c->in_len) c->line_since = now;
        c->in_len += got;
    }
    const char *end = memchr(c->in, '\n', (size_t)c->in_len);
    if (end) {
        const int len = (int)(end - c->in);
        const int rest = c->in_len - len - 1;
        do_line(c, len, now);
        if (!c->used) return;
        memmove(c->in, c->in + len + 1, (size_t)rest);
        c->in_len = rest;
        c->line_since = now;
        return;
    }
    if (c->in_len == (int)sizeof(c->in)) {
        wrong(c, now, "a line too long");
        return;
    }
    if ((!c->known && now - c->since > BC_RCON_HELLO_MS) ||
        (c->in_len && now - c->line_since > BC_RCON_HELLO_MS) ||
        now - c->since > BC_RCON_IDLE_MS)
        drop(c);
}

void bc_rcon_tick(u32 now_ms)
{
    if (!g_rcon.on) return;
    greet(now_ms);
    for (int i = 0; i < BC_RCON_CONNS; i++)
        if (g_rcon.conn[i].used) serve(&g_rcon.conn[i], now_ms);
}
