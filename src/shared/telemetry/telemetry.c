/* The telemetry ring and the thread that empties it. See include/openbc/telemetry.h. */
#ifdef _WIN32
#  define _CRT_RAND_S
#endif

#include "openbc/telemetry.h"
#include "openbc/log.h"
#include "shared/telemetry/zstd/zstd.h"

#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#  include <sys/stat.h>
#  include <sys/statvfs.h>
#endif
#include <time.h>

#ifdef _WIN32
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  include <windows.h>
typedef SOCKET tel_socket_t;
#  define TEL_NO_SOCKET INVALID_SOCKET
#  define tel_close closesocket
#else
#  include <arpa/inet.h>
#  include <fcntl.h>
#  include <netdb.h>
#  include <netinet/in.h>
#  include <pthread.h>
#  include <sys/select.h>
#  include <sys/socket.h>
#  include <sys/time.h>
#  include <unistd.h>
typedef int tel_socket_t;
#  define TEL_NO_SOCKET (-1)
#  define tel_close close
#endif

#define RING_DEFAULT   (8u * 1024u * 1024u)
#define RECORD_MAX     (16u * 1024u)
#define TEXT_MAX       1024
#define BYTES_MAX      4096
#define FIELDS_MAX     64
#define BATCH_BYTES    (1024u * 1024u)
#define BATCH_MS       1000u
#define FILE_MS        100u    /* a killed program loses no more than this */
#define BEAT_MS        5000u
#define SOCKET_MS      3000
#define TRIES          5
#define SPOOL_RETRY_MS 5000     /* how often a store that did not answer is asked again */

typedef struct {
    u32         size;           /* of the whole record */
    i32         slot, other;
    u32         conn;
    u64         seq, mono_us, tick, trace, parent;
    u32         ship, ship_other, shot;
    double      game_time;
    const char *event;
} rec_head_t;

typedef struct {
    const char *key;
    double      num;
    i32         kind, len;      /* len bytes follow */
} rec_field_t;

bool bc_tel_on = false;

/* The ring: `head` is written by the telling thread only, `tail` by the sending one. */
static u8            *g_ring;
static u32            g_ring_size;
static atomic_size_t  g_head, g_tail;
static atomic_bool    g_stopping, g_done;
static atomic_ullong  g_dropped;
static atomic_ullong  g_undelivered;    /* given to the sender and not taken by the sink */
static atomic_ullong  g_delivered;      /* numbered rows the sink has taken */
static atomic_ullong  g_seq;
static atomic_size_t  g_ring_peak;      /* most bytes waiting, since the last heartbeat */

/* Which process this is: (proc, seq) names one event. Below 2^52, so that it survives
 * a reader that keeps numbers as doubles. */
static u64    g_proc;
static u64    g_batch;      /* the sender's: one number a batch, the same when sent again */
static u64    g_root_pending;
/* The event each recent trace began with: a shot resumes its trace for up to a minute. */
#define ROOTS 65536
static struct { u64 trace, seq; } g_roots[ROOTS];
static int    g_shot_slot = -1;
static u32    g_shot_ship;
#define SLOTS 96                /* past every ship there can be */
static u32    g_ship_of[SLOTS], g_next_ship, g_next_shot, g_shot;
static char   g_tags[512];

static u64    g_tick;
static double g_game_time;
static u64    g_trace, g_next_trace;
static u32    g_conn;

static bool     g_personal;
static bool     g_modded;       /* tagged mod=<name version>: numbers, not the mod's texts */
static u64      g_key0, g_key1;
static u64      g_start_wall_us, g_start_mono_us;
static u32      g_stop_limit_ms;

static char g_run[128], g_machine[64], g_scene[64], g_build[64], g_source[32];
static char g_user[64], g_password[256], g_host[128], g_port[8];
static FILE *g_file;
static bool g_file_packed;      /* its name ends in .zst: each batch is a frame */
static ZSTD_CCtx *g_zstd;       /* the sender's, used again for every batch */
static bool g_file_broken;      /* nothing more goes to it: see deliver */
static char g_file_path[512];
static u64  g_keep_free;        /* bytes the file's disk is left with */
static u64  g_file_most;        /* bytes the file may grow to, 0 = no limit */
static u64  g_file_size;        /* what it holds: what was there and what was added */
/* For a store: where rows go while it does not answer (OPENBC_TELEMETRY_SPOOL). Its name
 * is in g_file_path, and the two above count for it as for a file. */
static FILE *g_spool;
static bool g_spooling;         /* the store did not answer last time */
static u32  g_spool_asked;
static bool g_spool_said;       /* the warning was given: a paced store is often silent */
static atomic_ullong g_spooled;         /* rows written to the spool in all */
/* When the store first did not answer, in seconds since 1970; 0 while it always has. */
static atomic_ullong g_silent_since;

#ifdef _WIN32
static HANDLE g_thread;
static DWORD  g_teller;
#else
static pthread_t g_thread;
static pthread_t g_teller;
#endif

/* --- keyed hash (SipHash-2-4) ------------------------------------------- */

#define ROTL(x, b) (u64)(((x) << (b)) | ((x) >> (64 - (b))))
#define SIPROUND do { \
    v0 += v1; v1 = ROTL(v1, 13); v1 ^= v0; v0 = ROTL(v0, 32); \
    v2 += v3; v3 = ROTL(v3, 16); v3 ^= v2; \
    v0 += v3; v3 = ROTL(v3, 21); v3 ^= v0; \
    v2 += v1; v1 = ROTL(v1, 17); v1 ^= v2; v2 = ROTL(v2, 32); \
} while (0)

static u64 siphash(u64 k0, u64 k1, const void *data, size_t len)
{
    u64 v0 = k0 ^ 0x736f6d6570736575ULL, v1 = k1 ^ 0x646f72616e646f6dULL;
    u64 v2 = k0 ^ 0x6c7967656e657261ULL, v3 = k1 ^ 0x7465646279746573ULL;
    const u8 *p = data;
    u64 m;
    size_t left = len;
    for (; left >= 8; left -= 8, p += 8) {
        m = 0;
        for (int i = 0; i < 8; i++) m |= (u64)p[i] << (8 * i);
        v3 ^= m; SIPROUND; SIPROUND; v0 ^= m;
    }
    m = (u64)len << 56;
    for (size_t i = 0; i < left; i++) m |= (u64)p[i] << (8 * i);
    v3 ^= m; SIPROUND; SIPROUND; v0 ^= m;
    v2 ^= 0xff;
    SIPROUND; SIPROUND; SIPROUND; SIPROUND;
    return v0 ^ v1 ^ v2 ^ v3;
}

static void random_key(void)
{
    u64 k[2] = { 0, 0 };
#ifdef _WIN32
    unsigned int *w = (unsigned int *)(void *)k;
    for (int i = 0; i < 4; i++) rand_s(&w[i]);
#else
    FILE *f = fopen("/dev/urandom", "rb");
    if (f) {
        if (fread(k, 1, sizeof(k), f) != sizeof(k)) k[0] = bc_us_now();
        fclose(f);
    }
#endif
    g_key0 = k[0] ^ 1;
    g_key1 = k[1];
}

/* --- the telling side ---------------------------------------------------- */

static bool on_teller(void)
{
#ifdef _WIN32
    return GetCurrentThreadId() == g_teller;
#else
    return pthread_equal(pthread_self(), g_teller) != 0;
#endif
}

static void ring_put(const u8 *data, u32 size)
{
    size_t head = atomic_load_explicit(&g_head, memory_order_relaxed);
    size_t tail = atomic_load_explicit(&g_tail, memory_order_acquire);
    if (size > g_ring_size - (u32)(head - tail)) {
        atomic_fetch_add_explicit(&g_dropped, 1, memory_order_relaxed);
        return;
    }
    u32 at = (u32)(head & (g_ring_size - 1));
    u32 first = g_ring_size - at < size ? g_ring_size - at : size;
    memcpy(g_ring + at, data, first);
    memcpy(g_ring, data + first, size - first);
    atomic_store_explicit(&g_head, head + size, memory_order_release);
    size_t waiting = head + size - tail;
    if (waiting > atomic_load_explicit(&g_ring_peak, memory_order_relaxed))
        atomic_store_explicit(&g_ring_peak, waiting, memory_order_relaxed);
}

void bc_tel_emit(const char *event, int slot, const bc_tel_field_t *fields, int count)
{
    static u8 rec[RECORD_MAX];
    if (!bc_tel_on || !on_teller()) return;

    rec_head_t h;
    memset(&h, 0, sizeof(h));
    h.event = event;
    h.slot = slot;
    h.other = -1;
    /* also counted when dropped: a hole shows the loss */
    h.seq = atomic_fetch_add_explicit(&g_seq, 1, memory_order_relaxed) + 1;
    h.mono_us = bc_us_now();
    h.tick = g_tick;
    h.game_time = g_game_time;
    h.trace = g_trace;
    h.conn = g_conn;
    if (g_trace && g_trace == g_root_pending) {
        g_roots[g_trace % ROOTS].trace = g_trace;
        g_roots[g_trace % ROOTS].seq = h.seq;
        g_root_pending = 0;
    } else if (g_trace && g_roots[g_trace % ROOTS].trace == g_trace) {
        h.parent = g_roots[g_trace % ROOTS].seq;
    }
    if (slot >= 0 && slot < SLOTS) h.ship = slot == g_shot_slot ? g_shot_ship : g_ship_of[slot];
    h.shot = g_shot;

    u32 size = sizeof(h);
    if (count > FIELDS_MAX) count = FIELDS_MAX;
    for (int i = 0; i < count; i++) {
        const bc_tel_field_t *f = &fields[i];
        if (f->kind == BC_TEL_OTHER) {
            h.other = (i32)f->num;
            if (h.other >= 0 && h.other < SLOTS)
                h.ship_other = h.other == g_shot_slot ? g_shot_ship : g_ship_of[h.other];
            continue;
        }
        if (f->kind == BC_TEL_SHIP) {
            h.ship = (u32)f->num;
            continue;
        }
        if (f->kind == BC_TEL_DATA && g_modded) continue;
        rec_field_t out;
        memset(&out, 0, sizeof(out));
        out.key = f->key;
        out.kind = f->kind == BC_TEL_DATA ? BC_TEL_STR : f->kind;
        out.num = f->num;
        const void *data = f->data;
        char hashed[24];
        size_t len = 0;
        if (f->kind != BC_TEL_NUM) {
            if (!data) continue;
            len = f->len < 0 ? strlen((const char *)data) : (size_t)f->len;
        }
        if (f->kind == BC_TEL_PERSON && !g_personal) {
            snprintf(hashed, sizeof(hashed), "#%016llx",
                     (unsigned long long)siphash(g_key0, g_key1, data, len));
            data = hashed;
            len = strlen(hashed);
            out.kind = BC_TEL_STR;
        } else if (f->kind == BC_TEL_BYTES && !g_personal) {
            /* The same bytes to two players hash alike; they cannot be read back. */
            snprintf(hashed, sizeof(hashed), "#%016llx",
                     (unsigned long long)siphash(g_key0, g_key1, data, len));
            data = hashed;
            len = strlen(hashed);
            out.kind = BC_TEL_STR;
        }
        size_t most = out.kind == BC_TEL_BYTES ? BYTES_MAX : TEXT_MAX;
        if (len > most) len = most;
        if (size + sizeof(out) + len > sizeof(rec)) break;
        out.len = (i32)len;
        memcpy(rec + size, &out, sizeof(out));
        size += sizeof(out);
        if (len) memcpy(rec + size, data, len);
        size += (u32)len;
    }
    h.size = size;
    memcpy(rec, &h, sizeof(h));
    ring_put(rec, size);
}

void bc_tel_at(u64 tick, f32 game_time)
{
    g_tick = tick;
    g_game_time = game_time;
}

void bc_tel_cause(u64 trace, u32 conn)
{
    g_trace = trace;
    g_conn = conn;
}

void bc_tel_cause_get(u64 *trace, u32 *conn)
{
    if (trace) *trace = g_trace;
    if (conn) *conn = g_conn;
}

u64 bc_tel_new_trace(void)
{
    return g_root_pending = ++g_next_trace;
}

u64 bc_tel_told(void)
{
    return atomic_load(&g_seq);
}

u32 bc_tel_next_ship(void) { return ++g_next_ship; }
u32 bc_tel_next_shot(void) { return ++g_next_shot; }

void bc_tel_ship(int slot, u32 ship)
{
    if (slot >= 0 && slot < SLOTS) g_ship_of[slot] = ship;
}

void bc_tel_shot(u32 shot, int slot, u32 ship)
{
    g_shot = shot;
    g_shot_slot = shot ? slot : -1;
    g_shot_ship = ship;
}

u32 bc_tel_ship_of(int slot)
{
    return slot >= 0 && slot < SLOTS ? g_ship_of[slot] : 0;
}

/* A hash of the program that runs, so that a result can be tied to the very binary. */
static u64 binary_hash(void)
{
    char path[1024];
#ifdef _WIN32
    DWORD n = GetModuleFileNameA(NULL, path, sizeof(path));
    if (!n || n >= sizeof(path)) return 0;
#elif defined(__APPLE__)
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) != 0) return 0;
#else
    snprintf(path, sizeof(path), "/proc/self/exe");
#endif
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    u64 hash = 0;
    static u8 block[65536];
    size_t got;
    while ((got = fread(block, 1, sizeof(block), f)) > 0)
        hash = siphash(0x6f70656e6263ULL, hash, block, got);
    fclose(f);
    return hash;
}

/* The tag "mod=" with something behind it among the tags, NULL for none: empty is stock. */
static const char *mod_tag(const char *tags)
{
    for (const char *at = tags; at && (at = strstr(at, "mod=")) != NULL; at += 4)
        if ((at == tags || at[-1] == ',') && at[4] && at[4] != ',') return at;
    return NULL;
}

/* The first row of a process: what is the same for all its rows is told here, once. */
static void tell_producer(const char *tags)
{
    bc_tel_field_t fields[24];
    int count = 0;
    char binary[24];
    snprintf(binary, sizeof(binary), "%016llx", (unsigned long long)binary_hash());
    fields[count++] = (bc_tel_field_t)TEL_S("binary", binary);
    fields[count++] = (bc_tel_field_t)TEL_N("personal", g_personal);
    fields[count++] = (bc_tel_field_t)TEL_N("ring_bytes", g_ring_size);
    /* The keys stay in g_tags for as long as the ring may point at them. */
    const char *mod = mod_tag(tags);
    /* The mod goes first: neither the room for tags nor the count of fields cuts it off. */
    if (mod) snprintf(g_tags, sizeof(g_tags), "%.*s,%s", (int)strcspn(mod, ","), mod, tags);
    else snprintf(g_tags, sizeof(g_tags), "%s", tags ? tags : "");
    for (char *at = g_tags; *at && count < 24; ) {
        char *end = at + strcspn(at, ","), *value = at + strcspn(at, "=,");
        bool more = *end == ',';
        *end = '\0';
        /* told once: the one put in front */
        if (value < end && !(mod && at != g_tags && !strncmp(at, "mod=", 4))) {
            *value = '\0';
            fields[count++] = (bc_tel_field_t)TEL_S(at, value + 1);
        }
        at = more ? end + 1 : end;
    }
    bc_tel_emit("producer.start", -1, fields, count);
}

u64 bc_tel_dropped(void)
{
    /* After the stop, whatever was told and has not arrived is lost: in the ring, in a
     * batch, or in a send that is still waiting. */
    if (!bc_tel_on && atomic_load(&g_stopping))
        return atomic_load(&g_seq) - atomic_load(&g_delivered);
    return atomic_load(&g_dropped) + atomic_load(&g_undelivered);
}

/* Log lines. With personal off only the format is told: the text may name players. */
static void log_hook(bc_log_level_t level, const char *tag, const char *fmt, va_list args)
{
    char text[TEXT_MAX];
    text[0] = '\0';
    if (g_personal) vsnprintf(text, sizeof(text), fmt, args);
    TEL("log", -1, TEL_N("level", level), TEL_S("tag", tag), TEL_S("format", fmt),
        { "text", BC_TEL_STR, 0.0, g_personal ? text : NULL, -1 });
}

/* --- the sending side ---------------------------------------------------- */

typedef struct {
    char  *data;
    size_t len, size;
    u32    rows;
    u32    own;         /* of them, the program's own numbered rows */
    bool   cut;         /* no memory for a part of the row being written */
} buf_t;

static void put(buf_t *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->size) {
        size_t size = b->size ? b->size * 2 : BATCH_BYTES * 2;
        while (size < b->len + n + 1) size *= 2;
        char *data = realloc(b->data, size);
        if (!data) {
            b->cut = true;
            return;
        }
        b->data = data;
        b->size = size;
    }
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}

static void puts_(buf_t *b, const char *s) { put(b, s, strlen(s)); }

static void putf(buf_t *b, const char *fmt, ...)
{
    char tmp[1024];     /* the longest the callers make is the heartbeat, some 350 */
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, args);
    va_end(args);
    if (n > 0) put(b, tmp, (size_t)n < sizeof(tmp) ? (size_t)n : sizeof(tmp) - 1);
}

/* A JSON string. Bytes above 127 are told as the Latin-1 characters they are in the game. */
static void put_string(buf_t *b, const char *s, size_t n)
{
    put(b, "\"", 1);
    size_t plain = 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 0x20 && c < 0x7f && c != '"' && c != '\\') continue;
        put(b, s + plain, i - plain);
        plain = i + 1;
        if (c == '"') puts_(b, "\\\"");
        else if (c == '\\') puts_(b, "\\\\");
        else putf(b, "\\u%04x", c);
    }
    put(b, s + plain, n - plain);
    put(b, "\"", 1);
}

static void put_hex(buf_t *b, const u8 *p, size_t n)
{
    static const char digits[] = "0123456789abcdef";
    put(b, "\"", 1);
    for (size_t i = 0; i < n; i++) {
        char two[2] = { digits[p[i] >> 4], digits[p[i] & 15] };
        put(b, two, 2);
    }
    put(b, "\"", 1);
}

static void put_row_start(buf_t *b, u64 mono_us, u64 seq, const char *event)
{
    u64 wall = g_start_wall_us + (mono_us - g_start_mono_us);
    time_t secs = (time_t)(wall / 1000000u);
    struct tm tm;
#ifdef _WIN32
    gmtime_s(&tm, &secs);
#else
    gmtime_r(&secs, &tm);
#endif
    putf(b, "{\"ts\":\"%04d-%02d-%02d %02d:%02d:%02d.%06u\",\"proc\":%llu,\"server\":\"ours\",",
         tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min,
         tm.tm_sec, (unsigned)(wall % 1000000u), (unsigned long long)g_proc);
    const struct { const char *key, *value; } labels[] = {
        { "run", g_run }, { "machine", g_machine }, { "scene", g_scene },
        { "build", g_build }, { "source", g_source }, { "event", event },
    };
    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        putf(b, "\"%s\":", labels[i].key);
        put_string(b, labels[i].value, strlen(labels[i].value));
        put(b, ",", 1);
    }
    putf(b, "\"seq\":%llu", (unsigned long long)seq);
}

/* One record as one line. */
/* The row begun at `at` is whole, or gone again. */
static bool whole(buf_t *b, size_t at)
{
    if (!b->cut) return true;
    b->cut = false;
    b->len = at;
    if (b->data) b->data[at] = '\0';
    return false;
}

static bool put_record(buf_t *b, const u8 *rec)
{
    rec_head_t h;
    memcpy(&h, rec, sizeof(h));
    const size_t at = b->len;
    put_row_start(b, h.mono_us, h.seq, h.event);
    putf(b, ",\"tick\":%llu,\"game_time\":%.3f,\"slot\":%d,\"other\":%d",
         (unsigned long long)h.tick, h.game_time, (int)h.slot, (int)h.other);
    putf(b, ",\"conn\":%u,\"trace\":%llu", (unsigned)h.conn, (unsigned long long)h.trace);
    if (h.parent) putf(b, ",\"parent\":%llu", (unsigned long long)h.parent);
    if (h.ship) putf(b, ",\"ship\":%u", (unsigned)h.ship);
    if (h.ship_other) putf(b, ",\"ship_other\":%u", (unsigned)h.ship_other);
    if (h.shot) putf(b, ",\"shot\":%u", (unsigned)h.shot);

    /* The numbers first, then the texts. A number JSON cannot say goes with the texts. */
    for (int pass = 0; pass < 2; pass++) {
        puts_(b, pass ? ",\"s\":{" : ",\"n\":{");
        bool any = false;
        for (u32 at = sizeof(h); at + sizeof(rec_field_t) <= h.size; ) {
            rec_field_t f;
            memcpy(&f, rec + at, sizeof(f));
            at += sizeof(f);
            const u8 *data = rec + at;
            at += (u32)f.len;
            bool number = f.kind == BC_TEL_NUM && isfinite(f.num);
            if (number != (pass == 0)) continue;
            if (any) put(b, ",", 1);
            any = true;
            put_string(b, f.key, strlen(f.key));
            put(b, ":", 1);
            if (number) putf(b, "%.10g", f.num);
            else if (f.kind == BC_TEL_NUM)
                puts_(b, isnan(f.num) ? "\"nan\"" : "\"inf\"");
            else if (f.kind == BC_TEL_BYTES) put_hex(b, data, (size_t)f.len);
            else put_string(b, (const char *)data, (size_t)f.len);
        }
        put(b, "}", 1);
    }
    puts_(b, "}\n");
    if (!whole(b, at)) return false;
    b->rows++;
    b->own++;
    return true;
}

static bool ring_take(u8 *rec)
{
    size_t tail = atomic_load_explicit(&g_tail, memory_order_relaxed);
    size_t head = atomic_load_explicit(&g_head, memory_order_acquire);
    if (head == tail) return false;
    u32 size, at = (u32)(tail & (g_ring_size - 1));
    u8 four[4];
    for (int i = 0; i < 4; i++) four[i] = g_ring[(at + (u32)i) & (g_ring_size - 1)];
    memcpy(&size, four, 4);
    if (size < sizeof(rec_head_t) || size > RECORD_MAX) return false;
    u32 first = g_ring_size - at < size ? g_ring_size - at : size;
    memcpy(rec, g_ring + at, first);
    memcpy(rec + first, g_ring, size - first);
    atomic_store_explicit(&g_tail, tail + size, memory_order_release);
    return true;
}

static bool wait_socket(tel_socket_t s, bool for_write, int ms)
{
    fd_set set;
    FD_ZERO(&set);
#ifndef _WIN32
    if (s >= FD_SETSIZE) return false;
#endif
    FD_SET(s, &set);
    struct timeval tv = { ms / 1000, (ms % 1000) * 1000 };
    return select((int)s + 1, for_write ? NULL : &set, for_write ? &set : NULL,
                  NULL, &tv) > 0;
}

static tel_socket_t http_connect(void)
{
    struct addrinfo hints, *found = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(g_host, g_port, &hints, &found) != 0 || !found) return TEL_NO_SOCKET;
    tel_socket_t s = socket(found->ai_family, found->ai_socktype, found->ai_protocol);
    if (s == TEL_NO_SOCKET) {
        freeaddrinfo(found);
        return s;
    }
#ifdef _WIN32
    u_long on = 1;
    ioctlsocket(s, FIONBIO, &on);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
#ifdef SO_NOSIGPIPE
    int one = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
    (void)connect(s, found->ai_addr, (int)found->ai_addrlen);
    freeaddrinfo(found);
    int err = 0;
    socklen_t len = sizeof(err);
    if (!wait_socket(s, true, SOCKET_MS) ||
        getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&err, &len) != 0 || err != 0) {
        tel_close(s);
        return TEL_NO_SOCKET;
    }
    return s;
}

static bool send_all(tel_socket_t s, const char *p, size_t n)
{
#ifdef MSG_NOSIGNAL
    const int flags = MSG_NOSIGNAL;
#else
    const int flags = 0;
#endif
    while (n > 0) {
        if (!wait_socket(s, true, SOCKET_MS)) return false;
        int sent = (int)send(s, p, (int)(n > 65536 ? 65536 : n), flags);
        if (sent <= 0) return false;
        p += sent;
        n -= (size_t)sent;
    }
    return true;
}

/* The batch as one zstd frame at level 1. NULL without memory: it then goes as it is. */
static const char *pack(const buf_t *b, size_t *len)
{
    static char *frame;
    static size_t size;
    const size_t need = ZSTD_compressBound(b->len);
    if (need > size) {
        char *more = realloc(frame, need);
        if (!more) return NULL;
        frame = more;
        size = need;
    }
    if (!g_zstd) g_zstd = ZSTD_createCCtx();
    if (!g_zstd) return NULL;
    const size_t made = ZSTD_compressCCtx(g_zstd, frame, size, b->data, b->len, 1);
    if (ZSTD_isError(made)) return NULL;
    *len = made;
    return frame;
}

static bool http_post(const buf_t *b)
{
    tel_socket_t s = http_connect();
    if (s == TEL_NO_SOCKET) return false;
    size_t len = 0;
    const char *body = pack(b, &len);
    const char *encoding = body ? "Content-Encoding: zstd\r\n" : "";
    if (!body) {
        body = b->data;
        len = b->len;
    }
    char head[1024];
    int n = snprintf(head, sizeof(head),
        "POST /?query=INSERT%%20INTO%%20openbc.events%%20FORMAT%%20JSONEachRow"
        "&input_format_skip_unknown_fields=1&async_insert=1&wait_for_async_insert=1"
        "&async_insert_deduplicate=1&deduplicate_blocks_in_dependent_materialized_views=1"
        "&insert_deduplication_token=%llu-%llu HTTP/1.1\r\n"
        "Host: %s:%s\r\nX-ClickHouse-User: %s\r\nX-ClickHouse-Key: %s\r\n"
        "Content-Type: application/x-ndjson\r\n%sContent-Length: %lu\r\n"
        "Connection: close\r\n\r\n",
        (unsigned long long)g_proc, (unsigned long long)g_batch,
        g_host, g_port, g_user[0] ? g_user : "default", g_password,
        encoding, (unsigned long)len);
    bool ok = n > 0 && (size_t)n < sizeof(head) && send_all(s, head, (size_t)n) &&
              send_all(s, body, len);
    if (ok) {
        char reply[64];
        int got = 0;
        while (got < 12 && wait_socket(s, false, SOCKET_MS * 3)) {
            int r = (int)recv(s, reply + got, (int)sizeof(reply) - 1 - got, 0);
            if (r <= 0) break;
            got += r;
        }
        ok = got >= 12 && memcmp(reply + 9, "200", 3) == 0;
    }
    tel_close(s);
    return ok;
}

/* What the disk that holds the file still takes; all there could be if that is not told. */
static u64 room_for_file(void)
{
#ifdef _WIN32
    char folder[sizeof(g_file_path)];
    memcpy(folder, g_file_path, sizeof(folder));
    size_t n = strlen(folder);
    while (n && folder[n - 1] != '\\' && folder[n - 1] != '/') n--;
    folder[n] = '\0';
    ULARGE_INTEGER room;
    return GetDiskFreeSpaceExA(n ? folder : NULL, &room, NULL, NULL) ? room.QuadPart
                                                                     : UINT64_MAX;
#else
    struct statvfs disk;
    return statvfs(g_file_path, &disk) == 0 ? (u64)disk.f_bavail * disk.f_frsize : UINT64_MAX;
#endif
}

/* What a file holds already; nothing if there is none. */
static u64 size_of(const char *path)
{
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA file;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &file)) return 0;
    return (u64)file.nFileSizeHigh << 32 | file.nFileSizeLow;
#else
    struct stat file;
    return stat(path, &file) == 0 ? (u64)file.st_size : 0;
#endif
}

/* What the sender has to say, on its own thread and to stderr. Not through bc_log(): that
 * is the telling thread's, which a full pipe or a slow disk would then stop for the sake of
 * telemetry, and its file is closed under a sender that is still running. */
static void say(const char *fmt, ...)
{
    char line[768];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    fprintf(stderr, "[telemetry] %s\n", line);
    fflush(stderr);
}

/* A packed file that can take no more, said once. */
static bool broken(void)
{
    g_file_broken = true;
    say("Cannot write %s: nothing more is told to it", g_file_path);
    return false;
}

/* Whether the file may take this many bytes more; said once if not. */
static bool within_size(size_t more)
{
    if (!g_file_most || g_file_size + more <= g_file_most) return true;
    g_file_broken = true;
    say("TELEMETRY STOPPED: %s has reached %llu MB, the most it may grow to "
        "(OPENBC_TELEMETRY_MAX_MB, 0 for no limit); nothing is deleted", g_file_path,
        (unsigned long long)(g_file_most >> 20));
    return false;
}

static bool write_batch(FILE *f, const buf_t *b, bool packed)
{
    if (g_file_broken) return false;
    if (room_for_file() < g_keep_free) {
        g_file_broken = true;
        say("TELEMETRY STOPPED: the disk of %s has less than %llu MB left", g_file_path,
            (unsigned long long)(g_keep_free >> 20));
        return false;
    }
    if (!packed) {
        if (!within_size(b->len)) return false;
        bool ok = fwrite(b->data, 1, b->len, f) == b->len;
        g_file_size += b->len;
        return fflush(f) == 0 && ok;
    }
    size_t len = 0;
    const char *frame = pack(b, &len);
    if (!frame) return broken();
    if (!within_size(len)) return false;
    bool ok = fwrite(frame, 1, len, f) == len;
    g_file_size += len;
    if (fflush(f) == 0 && ok) return true;
    return broken();
}

/* Whether frames may be added to what is there: nothing yet, or frames. A file from before
 * zstd (LZ4) with them behind it could not be read at all. */
static bool may_add_frames(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return true;
    u8 head[4];
    const size_t n = fread(head, 1, sizeof(head), f);
    fclose(f);
    return n == 0 || (n == 4 && !memcmp(head, "\x28\xb5\x2f\xfd", 4));
}

/* A batch the store did not take, kept on this disk to be loaded later. */
static bool spool(const buf_t *b)
{
    if (g_file || !g_file_path[0]) return false;
    if (!g_spool && !g_file_broken) {
        if (!may_add_frames(g_file_path)) return broken();
        g_file_size = size_of(g_file_path);
        g_spool = fopen(g_file_path, "ab");
    }
    if (!g_spool || !write_batch(g_spool, b, true)) return false;
    if (!g_spool_said)
        say("The store does not answer: until it does, telemetry goes to %s (said once)",
            g_file_path);
    g_spool_said = g_spooling = true;
    atomic_fetch_add(&g_spooled, b->rows);
    g_spool_asked = bc_ms_now();
    return true;
}

static bool deliver(const buf_t *b)
{
    if (g_file) return write_batch(g_file, b, g_file_packed);
    if (!http_post(b)) {
        if (!atomic_load(&g_silent_since))
            atomic_store(&g_silent_since,
                         (g_start_wall_us + (bc_us_now() - g_start_mono_us)) / 1000000u);
        return false;
    }
    g_spooling = false;
    return true;
}

static void sleep_ms(u32 ms)
{
#ifdef _WIN32
    Sleep(ms);
#else
    usleep(ms * 1000u);
#endif
}

#ifdef _WIN32
static DWORD WINAPI sender(LPVOID unused)
#else
static void *sender(void *unused)
#endif
{
    (void)unused;
    static u8 rec[RECORD_MAX];
    buf_t b = { NULL, 0, 0, 0, 0, false };
    u32 began = 0, stop_began = 0;
    u64 reported = 0, lost_rows = 0;
    int tries = 0;
    bool said_end = false, silent_at_end = false;
    g_batch = 0;
    u32 beat = bc_ms_now();
    u64 sent_rows = 0, sent_bytes = 0, lag_us = 0;

    for (;;) {
        bool stopping = atomic_load(&g_stopping);
        u32 now = bc_ms_now();
        if (stopping && !stop_began) stop_began = now;
        /* A batch that could not be sent is sent again before more is taken. */
        if (!tries) {
            while (b.len < BATCH_BYTES && ring_take(rec)) {
                if (!b.len) began = now;
                if (!put_record(&b, rec)) {
                    lost_rows++;
                    atomic_fetch_add(&g_undelivered, 1);
                }
                rec_head_t h;
                memcpy(&h, rec, sizeof(h));
                u64 age = bc_us_now() - h.mono_us;
                if (age > lag_us) lag_us = age;
            }
            u64 dropped = atomic_load(&g_dropped) + lost_rows;
            if (dropped != reported) {
                if (!b.len) began = now;
                const size_t at = b.len;
                put_row_start(&b, bc_us_now(), 0, "telemetry.lost");
                putf(&b, ",\"n\":{\"rows\":%llu,\"in_all\":%llu}}\n",
                     (unsigned long long)(dropped - reported), (unsigned long long)dropped);
                if (whole(&b, at)) b.rows++;
                reported = dropped;
            }
        }
        /* How the telling itself goes. seq 0: not one of the program's own rows. */
        if (!tries && now - beat >= BEAT_MS) {
            if (!b.len) began = now;
            const size_t at = b.len;
            put_row_start(&b, bc_us_now(), 0, "telemetry.heartbeat");
            putf(&b, ",\"n\":{\"told\":%llu,\"lost\":%llu,\"ring\":%llu,\"ring_peak\":%llu,"
                     "\"ring_size\":%u,\"lag_ms\":%.3f,\"sent_rows\":%llu,\"sent_bytes\":%llu,"
                     "\"spooled_in_all\":%llu,\"seconds\":%.3f}}\n",
                 (unsigned long long)atomic_load(&g_seq), (unsigned long long)reported,
                 (unsigned long long)(atomic_load(&g_head) - atomic_load(&g_tail)),
                 (unsigned long long)atomic_exchange(&g_ring_peak, 0), (unsigned)g_ring_size,
                 (double)lag_us / 1000.0, (unsigned long long)sent_rows,
                 (unsigned long long)sent_bytes, (unsigned long long)atomic_load(&g_spooled),
                 (now - beat) / 1000.0);
            if (whole(&b, at)) b.rows++;
            beat = now;
            lag_us = 0;
            sent_rows = sent_bytes = 0;     /* of each interval, as "seconds" is */
        }
        bool empty = atomic_load(&g_head) == atomic_load(&g_tail);
        if (stopping && empty && !said_end && !tries) {
            if (!b.len) began = now;
            const size_t at = b.len;
            put_row_start(&b, bc_us_now(), 0, "telemetry.end");
            putf(&b, ",\"n\":{\"told\":%llu,\"lost\":%llu}}\n",
                 (unsigned long long)atomic_load(&g_seq), (unsigned long long)reported);
            if (whole(&b, at)) b.rows++;
            said_end = true;
        }
        if (b.len && (tries || stopping || b.len >= BATCH_BYTES || now - began >= (g_file ? FILE_MS : BATCH_MS))) {
            if (!tries) g_batch++;
            /* A store that was silent a moment ago is not asked again yet. */
            /* At the end it is asked once more, not for every batch: each no takes
             * seconds, and the limit would pass with rows still not in the spool. */
            const bool resting = g_spooling && (stopping ? silent_at_end :
                                 bc_ms_now() - g_spool_asked < SPOOL_RETRY_MS);
            bool done = false;
            if (resting) {
                const u32 asked = g_spool_asked;
                done = spool(&b);
                g_spool_asked = asked;
            } else {
                done = deliver(&b);
                if (!done && stopping) silent_at_end = true;
                /* With a spool nothing is gained by trying again, and the ring fills
                 * meanwhile: what the store did not take goes there at once. */
                if (!done && !g_file) done = spool(&b);
            }
            if (done) {
                sent_rows += b.rows;
                atomic_fetch_add(&g_delivered, b.own);
                b.own = 0;
                sent_bytes += b.len;
                b.len = 0;
                b.rows = 0;
                tries = 0;
            } else if (g_file || resting || ++tries >= TRIES) {
                if (g_file && !g_file_packed && !g_file_broken) {
                    /* part of it may be there: end that line */
                    clearerr(g_file);
                    fputc('\n', g_file);
                }
                lost_rows += b.own;
                atomic_fetch_add(&g_undelivered, b.own);
                b.len = 0;
                b.rows = 0;
                b.own = 0;
                tries = 0;
            } else {
                sleep_ms(stopping ? 50 : 500);
            }
        }
        if (stopping && ((empty && !b.len && said_end) || now - stop_began >= g_stop_limit_ms))
            break;
        if (atomic_load(&g_head) == atomic_load(&g_tail)) sleep_ms(stopping ? 5 : 20);
    }
    free(b.data);
    atomic_store(&g_done, true);
#ifdef _WIN32
    return 0;
#else
    return NULL;
#endif
}

/* --- start and stop ------------------------------------------------------ */

static void copy(char *to, size_t size, const char *from)
{
    snprintf(to, size, "%s", from ? from : "");
}

/* The connection is not encrypted. */
static bool this_machine(const char *host)
{
    if (!strcmp(host, "localhost") || !strcmp(host, "::1") || !strcmp(host, "[::1]"))
        return true;
    return !strncmp(host, "127.", 4) && strspn(host, "0123456789.") == strlen(host);
}

static bool open_sink(const char *sink)
{
    g_file_broken = g_spooling = g_spool_said = false;
    atomic_store(&g_spooled, 0);
    atomic_store(&g_silent_since, 0);
    const char *floor_mb = getenv("OPENBC_TELEMETRY_KEEP_FREE_MB");
    g_keep_free = (u64)(floor_mb ? strtoull(floor_mb, NULL, 10) : 1024u) << 20;
    const char *most_mb = getenv("OPENBC_TELEMETRY_MAX_MB");
    g_file_most = (u64)(most_mb && most_mb[0] ? strtoull(most_mb, NULL, 10) : 4096u) << 20;
    g_file_size = 0;
    if (strncmp(sink, "file:", 5) == 0) {
        const size_t n = strlen(sink);
        /* .lz4: runners from before zstd; the loader tells a file by its content. */
        g_file_packed = n > 4 && (!strcmp(sink + n - 4, ".zst") || !strcmp(sink + n - 4, ".lz4"));
        copy(g_file_path, sizeof(g_file_path), sink + 5);
        if (g_file_packed && !may_add_frames(sink + 5)) {
            LOG_ERROR("telemetry", "%s holds something else than zstd frames: name another file",
                      sink + 5);
            return false;
        }
        g_file_size = size_of(sink + 5);
        g_file = fopen(sink + 5, "ab");
        if (!g_file) LOG_ERROR("telemetry", "Cannot write %s", sink + 5);
        return g_file != NULL;
    }
    if (strncmp(sink, "http://", 7) == 0) {
        const char *host = sink + 7, *colon = strrchr(host, ':');
        if (strchr(host, '@')) {    /* not printed: it may hold a password */
            LOG_ERROR("telemetry", "No user or password in the address: --telemetry-user, "
                                   "and OPENBC_TELEMETRY_PASSWORD");
            return false;
        }
        if (colon && colon > host && (size_t)(colon - host) < sizeof(g_host) &&
            colon[1] >= '0' && colon[1] <= '9') {
            memcpy(g_host, host, (size_t)(colon - host));
            g_host[colon - host] = '\0';
            copy(g_port, sizeof(g_port), colon + 1);
            g_port[strcspn(g_port, "/")] = '\0';
            copy(g_file_path, sizeof(g_file_path), getenv("OPENBC_TELEMETRY_SPOOL"));
            return true;
        }
    }
    LOG_ERROR("telemetry", "Telemetry goes to file:<path> or http://<host>:<port>");
    return false;
}

/* The sender has ended: its thread, its sink and its buffer go. */
static void reap(void)
{
#ifdef _WIN32
    WaitForSingleObject(g_thread, INFINITE);
    CloseHandle(g_thread);
    if (!g_file) WSACleanup();
#else
    pthread_join(g_thread, NULL);
#endif
    if (g_file) {
        fclose(g_file);
        g_file = NULL;
    }
    if (g_spool) {
        fclose(g_spool);
        g_spool = NULL;
    }
    ZSTD_freeCCtx(g_zstd);
    g_zstd = NULL;
    free(g_ring);
    g_ring = NULL;
}

void bc_tel_add_tag(char *tags, size_t size, const char *tag)
{
    const size_t have = strlen(tags), more = strlen(tag);
    if (!size) return;
    if (strncmp(tag, "mod=", 4) != 0) {
        snprintf(tags + have, size - have, "%s%s", have ? "," : "", tag);
        return;
    }
    const size_t front = more < size - 1 ? more : size - 1;
    const size_t comma = have && front + 1 < size ? 1 : 0;
    const size_t room = size - 1 - front - comma;
    const size_t kept = have < room ? have : room;
    memmove(tags + front + comma, tags, kept);
    memcpy(tags, tag, front);
    if (comma) tags[front] = ',';
    tags[front + comma + kept] = '\0';
}

static u32 g_senders;

u32 bc_tel_senders(void) { return g_senders; }

bool bc_tel_modded(void)
{
    return g_modded;
}

bool bc_tel_start(const bc_tel_config_t *c)
{
    if (!bc_tel_on && g_ring && atomic_load(&g_done)) reap();   /* it ended late */
    /* g_ring still there: a stop gave up on a stuck sender, which still owns it. */
    if (bc_tel_on || g_ring || !c || !c->sink || !c->sink[0]) return false;
    if (!open_sink(c->sink)) return false;
    const char *plain = getenv("OPENBC_TELEMETRY_PLAIN_PASSWORD");
    if (!g_file && c->password && c->password[0] && !this_machine(g_host) &&
        !(plain && !strcmp(plain, "1"))) {
        LOG_ERROR("telemetry", "The password would cross the network unencrypted: go through "
                               "a tunnel to 127.0.0.1, or set OPENBC_TELEMETRY_PLAIN_PASSWORD=1");
        return false;
    }

    u32 want = c->ring_bytes ? c->ring_bytes : RING_DEFAULT;
    g_ring_size = 4096;
    while (g_ring_size < want && g_ring_size < (1u << 30)) g_ring_size *= 2;
    g_ring = malloc(g_ring_size);
    if (!g_ring) goto fail;

    /* A mod's names and messages hold its texts, so a modded process tells none. */
    g_modded = mod_tag(c->tags) != NULL;
    g_personal = c->personal && !g_modded;
    if (c->key && c->key[0]) {
        g_key0 = siphash(0x6f70656e6263ULL, 1, c->key, strlen(c->key));
        g_key1 = siphash(0x6f70656e6263ULL, 2, c->key, strlen(c->key));
    } else {
        random_key();
    }

    g_start_mono_us = bc_us_now();
#ifdef _WIN32
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    u64 t = ((u64)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    g_start_wall_us = t / 10u - 11644473600000000ULL;
#else
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    g_start_wall_us = (u64)ts.tv_sec * 1000000u + (u64)ts.tv_nsec / 1000u;
#endif

    if (c->run && c->run[0]) copy(g_run, sizeof(g_run), c->run);
    else snprintf(g_run, sizeof(g_run), "run-%llu-%04x",
                  (unsigned long long)(g_start_wall_us / 1000000u),
                  (unsigned)(siphash(1, 2, &g_start_mono_us, 8) & 0xffff));
    copy(g_machine, sizeof(g_machine), c->machine);
    copy(g_scene, sizeof(g_scene), c->scene);
    copy(g_build, sizeof(g_build), c->build);
    copy(g_source, sizeof(g_source), c->source);
    copy(g_user, sizeof(g_user), c->user);
    copy(g_password, sizeof(g_password), c->password);

    atomic_store(&g_head, 0);
    atomic_store(&g_tail, 0);
    atomic_store(&g_stopping, false);
    atomic_store(&g_done, false);
    atomic_store(&g_dropped, 0);
    atomic_store(&g_undelivered, 0);
    atomic_store(&g_delivered, 0);
    atomic_store(&g_seq, 0);
    atomic_store(&g_ring_peak, 0);
    g_trace = 0;
    g_conn = 0;
    g_root_pending = 0;
    memset(g_roots, 0, sizeof(g_roots));
    g_shot = 0;
    g_shot_slot = -1;
    const u64 which[3] = { g_start_wall_us, g_start_mono_us,
#ifdef _WIN32
        GetCurrentProcessId()
#else
        (u64)getpid()
#endif
    };
    g_proc = siphash(g_key0, g_key1, which, sizeof(which)) & 0xfffffffffffffULL;

#ifdef _WIN32
    g_teller = GetCurrentThreadId();
    WSADATA wsa;
    if (!g_file && WSAStartup(MAKEWORD(2, 2), &wsa) != 0) goto fail;
    g_thread = CreateThread(NULL, 0, sender, NULL, 0, NULL);
    if (!g_thread) {
        if (!g_file) WSACleanup();
        goto fail;
    }
    SetThreadPriority(g_thread, THREAD_PRIORITY_BELOW_NORMAL);
#else
    g_teller = pthread_self();
    if (pthread_create(&g_thread, NULL, sender, NULL) != 0) goto fail;
#endif
    g_senders++;
    bc_tel_on = true;
    tell_producer(c->tags);
    bc_log_set_hook(log_hook, LOG_DEBUG);
    return true;
fail:
    free(g_ring);
    g_ring = NULL;
    if (g_file) {
        fclose(g_file);
        g_file = NULL;
    }
    return false;
}

/* One line for whoever reads only the program's log, if the telling did not all go well.
 * On the telling thread, at the end: there a write may wait. */
static void sum_up(void)
{
    const u64 since = atomic_load(&g_silent_since), lost = bc_tel_dropped(),
              kept = atomic_load(&g_spooled);
    if (!since && !lost && !kept && !g_file_broken) return;
    char silent[64] = "";
    if (since) {
        const time_t when = (time_t)since;
        const struct tm *utc = gmtime(&when);
        if (utc)
            strftime(silent, sizeof(silent), ", the store silent first at %Y-%m-%d %H:%M:%S UTC",
                     utc);
    }
    LOG_WARN("telemetry", "Telemetry: %llu rows lost, %llu rows kept in %s%s%s",
             (unsigned long long)lost, (unsigned long long)kept,
             kept ? g_file_path : "no file", silent,
             g_file_broken ? ", the file could not be written" : "");
}

void bc_tel_stop(u32 limit_ms)
{
    if (!bc_tel_on) return;
    bc_log_set_hook(NULL, LOG_QUIET);
    bc_tel_on = false;
    g_stop_limit_ms = limit_ms;
    atomic_store(&g_stopping, true);
#ifdef _WIN32
    /* Below normal the sender gets next to no processor on a full machine, and the last
     * rows would be left behind at the limit. The game is over now: it need not yield. */
    SetThreadPriority(g_thread, THREAD_PRIORITY_NORMAL);
#endif
    /* The sender ends itself by the limit; a send it is stuck in may take longer. */
    u32 began = bc_ms_now();
    const u32 grace = limit_ms ? 1000u : 100u;     /* 0: there is no time to give */
    while (!atomic_load(&g_done) && bc_ms_now() - began < limit_ms + grace) sleep_ms(5);
    sum_up();
    if (!atomic_load(&g_done)) return;      /* left running; the program is ending */
    reap();
}
