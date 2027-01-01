#include "openbc/gamespy.h"
#include "openbc/telemetry.h"
#include <stdio.h>
#include <string.h>
#include <stddef.h>

/* --- Name sanitization (security: GameSpy injection prevention) --- */

/* bc_gamespy_sanitize_name: copy src into dst, stripping GameSpy-unsafe bytes.
 *
 * QR1 key-value format:  \key\value\key\value\...
 * The backslash character (0x5C) is the sole delimiter.  Any backslash that
 * appears inside a value field splits it into a new key-value pair, which an
 * attacker can use to overwrite fields such as numplayers, hostname, or
 * mapname in the response parsed by LAN browsers and master servers.
 *
 * ASCII control characters (< 0x20) are also stripped because they can
 * confuse parsers that treat NUL or CR/LF as record terminators, and they
 * are never valid in display names anyway.
 *
 * The function guarantees:
 *   - dst is NUL-terminated even if src is longer than dst_size.
 *   - No byte that would alter QR1 key-value framing appears in dst.
 *   - If dst_size == 0, the function does nothing (safe no-op). */
void bc_gamespy_sanitize_name(char *dst, size_t dst_size, const char *src)
{
    if (dst_size == 0) return;

    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j < dst_size - 1; i++) {
        /* Skip the QR1 key-value delimiter and ASCII control characters.
         * Every other printable byte is safe to include verbatim. */
        if ((unsigned char)src[i] == '\\' || (unsigned char)src[i] < 0x20)
            continue;
        dst[j++] = src[i];
    }
    dst[j] = '\0';
}

bool bc_gamespy_is_query(const u8 *data, int len)
{
    return len > 0 && data[0] == '\\';
}

/* One-second windows. The ceilings (in gamespy.h) are generous: a browser refreshes a
 * server listing only every few seconds, so BC_GAMESPY_RATE_PER_IP leaves plenty of
 * room for several players behind one address, and BC_GAMESPY_RATE_GLOBAL for a full
 * public browse list, while still holding the server's worst-case reflected output to a
 * small, bounded rate. */
bool bc_gamespy_rate_allow(bc_gamespy_rate_t *r, u32 ip, u32 now_ms)
{
    /* This machine asking itself (a health check) is not limited and takes nothing from
     * what others get: a flood from outside must not make a server seem dead. A packet
     * from outside cannot bear such an address; the system drops it. ip is in network
     * order, so its first byte is the address's. */
    if (*(const u8 *)&ip == 127) return true;

    if (now_ms - r->global_win >= BC_GAMESPY_RATE_WINDOW_MS) {
        r->global_win = now_ms;
        r->global_count = 0;
    }
    if (r->global_count >= BC_GAMESPY_RATE_GLOBAL)
        return false;

    unsigned s = (unsigned)ip % BC_GAMESPY_RATE_SLOTS;
    if (r->ip[s].ip != ip || now_ms - r->ip[s].win >= BC_GAMESPY_RATE_WINDOW_MS) {
        r->ip[s].ip = ip;
        r->ip[s].win = now_ms;
        r->ip[s].count = 0;
    }
    if (r->ip[s].count >= BC_GAMESPY_RATE_PER_IP)
        return false;

    r->ip[s].count++;
    r->global_count++;
    return true;
}

/* The value of "\key\" in a query, if it is there: the key needs both backslashes. */
static const char *value_of(const u8 *query, int len, const char *key, int *value_len)
{
    const char *q = (const char *)query;
    int klen = (int)strlen(key);

    for (int i = 0; i + klen + 2 <= len; i++) {
        if (q[i] != '\\' || memcmp(q + i + 1, key, (size_t)klen) != 0 ||
            q[i + 1 + klen] != '\\')
            continue;
        int start = i + klen + 2, end = start;
        while (end < len && q[end] != '\\' && q[end] != '\0')
            end++;
        *value_len = end - start;
        return q + start;
    }
    return NULL;
}

const char *bc_gamespy_mission_name(const char *script, bool team)
{
    static const char *const stock[][2] = {
        { "Mission1", "DM" }, { "Mission2", "TDM" },
        { "Mission3", "UVN" }, { "Mission5", "DEF" },
    };
    const char *last = strrchr(script, '.');

    last = last ? last + 1 : script;
    for (size_t i = 0; i < sizeof(stock) / sizeof(stock[0]); i++)
        if (strcmp(last, stock[i][0]) == 0) return stock[i][1];
    return team ? "TDM" : "DM";
}

bool bc_gamespy_is_secure(const u8 *data, int len)
{
    int vlen = 0;
    return value_of(data, len, "secure", &vlen) != NULL;
}

/* True if the query asks for any part of the large server report. A bare secure challenge
 * (the master handshake) asks for none of these; only that tiny reply may skip the reply
 * rate limit. Keys mirror the ones bc_gamespy_answer builds a report from. */
bool bc_gamespy_asks_report(const u8 *data, int len)
{
    static const char *const keys[] = { "basic", "info", "rules", "players",
                                        "status", "packets", "echo" };
    int vlen = 0;
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
        if (value_of(data, len, keys[i], &vlen) != NULL) return true;
    return false;
}

int bc_gamespy_extract_secure(const u8 *data, int len,
                               char *out, int out_size)
{
    int clen = 0;
    const char *challenge = value_of(data, len, "secure", &clen);

    if (!challenge || clen == 0 || clen >= out_size) return 0;
    memcpy(out, challenge, (size_t)clen);
    out[clen] = '\0';
    return clen;
}

bool bc_gamespy_validates(const u8 *query, int query_len)
{
    char challenge[BC_GAMESPY_CHALLENGE_MAX];
    return bc_gamespy_extract_secure(query, query_len, challenge, sizeof(challenge)) > 0;
}

/* --- The answer, in datagrams of the size the stock server keeps to --- */

#define GS_DATA_SIZE 1400   /* its buffer; 50 are kept for the number */

typedef struct {
    char               data[GS_DATA_SIZE + 64];
    int                len;
    int                packet;
    u32                query;
    bc_gamespy_send_fn send;
    void              *ctx;
} gs_answer_t;

static void gs_flush(gs_answer_t *a)
{
    if (a->len == 0) return;
    a->packet++;
    a->len += snprintf(a->data + a->len, sizeof(a->data) - (size_t)a->len,
                       "\\queryid\\%u.%d", (unsigned)a->query, a->packet);
    a->send(a->ctx, (const u8 *)a->data, a->len);
    TEL("net.query.out", -1, TEL_N("len", a->len), TEL_N("query", a->query),
        TEL_N("packet", a->packet));
    a->len = 0;
}

/* Add a part that goes into one datagram, sending what is there if it would not. */
static void gs_add(gs_answer_t *a, const char *part)
{
    int n = (int)strlen(part);

    if (n > GS_DATA_SIZE - 50) return;
    if (a->len + n >= GS_DATA_SIZE - 50) gs_flush(a);
    memcpy(a->data + a->len, part, (size_t)n);
    a->len += n;
}

static void gs_basic(gs_answer_t *a)
{
    /* "60" is what the stock server calls its version here. */
    gs_add(a, "\\gamename\\bcommander\\gamever\\60\\location\\1");
}

/* The mode in words, from the short name the original's own list shows. */
static const char *mode_in_words(const char *short_name)
{
    static const char *const words[][2] = {
        { "DM", "Deathmatch" }, { "TDM", "Team Deathmatch" },
        { "UVN", "UFP vs Non-UFP" }, { "DEF", "Defend the Starbase" },
    };
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++)
        if (strcmp(short_name, words[i][0]) == 0) return words[i][1];
    return short_name;
}

static void gs_info(gs_answer_t *a, const bc_server_info_t *info)
{
    char part[768], title[sizeof(info->maptitle)];
    snprintf(part, sizeof(part),
             "\\hostname\\%s%s\\missionscript\\%s\\mapname\\%s"
             "\\numplayers\\%d\\maxplayers\\%d\\gamemode\\%s"
             "\\gametype\\%s",
             info->password ? "*" : "", info->hostname, info->missionscript, info->mapname,
             info->numplayers, info->maxplayers, info->gamemode,
             mode_in_words(info->mapname));
    gs_add(a, part);
    /* For list sites, which show it as the map; the original's list reads neither this
     * nor gametype, and takes mapname for the type as before. */
    bc_gamespy_sanitize_name(title, sizeof(title), info->maptitle);
    if (title[0]) {
        snprintf(part, sizeof(part), "\\maptitle\\%s", title);
        gs_add(a, part);
    }
}

static void gs_rules(gs_answer_t *a, const bc_server_info_t *info)
{
    char part[256];
    snprintf(part, sizeof(part),
             "\\timelimit\\%d\\fraglimit\\%d\\system\\%s\\password\\%d",
             info->timelimit, info->fraglimit, info->system, info->password);
    gs_add(a, part);
}

static void gs_players(gs_answer_t *a, const bc_server_info_t *info)
{
    char part[BC_MAX_PLAYERS * 48];
    int used = 0;

    part[0] = '\0';
    for (int i = 0; i < info->player_count && i < BC_MAX_PLAYERS; i++) {
        /* A player picks their own name; a backslash in it would otherwise split the
         * QR1 reply and let them forge fields like numplayers or hostname. Strip the
         * delimiter and control bytes only -- accents, colour codes and the rest of a
         * normal name come through byte for byte. */
        char safe[sizeof(info->player_names[0])];
        bc_gamespy_sanitize_name(safe, sizeof(safe), info->player_names[i]);
        int n = snprintf(part + used, sizeof(part) - (size_t)used,
                         "\\player_%d\\%s", i, safe);
        if (n < 0 || used + n >= (int)sizeof(part)) break;
        used += n;
    }
    gs_add(a, part);
}

int bc_gamespy_answer(const bc_server_info_t *info, const u8 *query, int query_len,
                      bc_gamespy_send_fn send, void *ctx)
{
    static u32 queries = 1;     /* as the stock server's: the first answered is 2 */
    gs_answer_t a;
    int vlen = 0;
    char challenge[BC_GAMESPY_CHALLENGE_MAX], part[GS_DATA_SIZE];

    a.len = 0;
    a.packet = 0;
    a.query = ++queries;
    a.send = send;
    a.ctx = ctx;

#define ASKED(key) (value_of(query, query_len, key, &vlen) != NULL)
    if (ASKED("basic")) gs_basic(&a);
    if (ASKED("info")) gs_info(&a, info);
    if (ASKED("rules")) gs_rules(&a, info);
    if (ASKED("players")) gs_players(&a, info);
    if (ASKED("status")) {
        gs_basic(&a);
        gs_info(&a, info);
        gs_rules(&a, info);
        gs_players(&a, info);
    }
    if (ASKED("packets")) {
        gs_basic(&a);
        gs_flush(&a);
        gs_info(&a, info);
        gs_flush(&a);
        gs_rules(&a, info);
        gs_flush(&a);
        gs_players(&a, info);
    }
#undef ASKED
    const char *echo = value_of(query, query_len, "echo", &vlen);
    if (echo && vlen <= GS_DATA_SIZE - 50) {
        snprintf(part, sizeof(part), "\\echo\\%.*s", vlen, echo);
        gs_add(&a, part);
    }
    if (bc_gamespy_extract_secure(query, query_len, challenge, sizeof(challenge)) > 0) {
        char validate[89];
        bc_gsmsalg(validate, challenge, BC_GAMESPY_SECRET_KEY, 0);
        snprintf(part, sizeof(part), "\\validate\\%s", validate);
        gs_add(&a, part);
    }
    gs_add(&a, "\\final\\");
    gs_flush(&a);
    return a.packet;
}

/* --- GameSpy Master Server Algorithm (gsmsalg) --- */

static u8 gsvalfunc(int reg)
{
    if (reg < 26) return (u8)(reg + 'A');
    if (reg < 52) return (u8)(reg + 'G');  /* 'a' - 26 + 'G' = 'a' */
    if (reg < 62) return (u8)(reg - 4);    /* '0' = 48, 52 - 4 = 48 */
    if (reg == 62) return '+';
    if (reg == 63) return '/';
    return 0;
}

void bc_gsmsalg(char *dst, const char *challenge,
                const char *secret_key, int enctype)
{
    u8 enctmp[256];
    u8 tmp[66];
    int size, keysz;
    u8 x, y, z, a, b;
    char *p;

    size = (int)strlen(challenge);
    if (size < 1 || size > 65) {
        dst[0] = '\0';
        return;
    }
    keysz = (int)strlen(secret_key);

    /* RC4-style key scheduling */
    for (int i = 0; i < 256; i++)
        enctmp[i] = (u8)i;

    a = 0;
    for (int i = 0; i < 256; i++) {
        a = (u8)(a + enctmp[i] + (u8)secret_key[i % keysz]);
        x = enctmp[a];
        enctmp[a] = enctmp[i];
        enctmp[i] = x;
    }

    /* Stream cipher */
    a = 0;
    b = 0;
    int i;
    for (i = 0; challenge[i]; i++) {
        a = (u8)(a + (u8)challenge[i] + 1);
        x = enctmp[a];
        b = (u8)(b + x);
        y = enctmp[b];
        enctmp[b] = x;
        enctmp[a] = y;
        tmp[i] = (u8)((u8)challenge[i] ^ enctmp[(u8)(x + y)]);
    }
    /* Pad to multiple of 3 */
    for (size = i; size % 3; size++)
        tmp[size] = 0;

    /* Enctype 1 or 2 transforms (BC uses enctype 0, so this is rarely needed) */
    (void)enctype;

    /* Base64-style encoding */
    p = dst;
    for (i = 0; i < size; i += 3) {
        x = tmp[i];
        y = tmp[i + 1];
        z = tmp[i + 2];
        *p++ = (char)gsvalfunc(x >> 2);
        *p++ = (char)gsvalfunc(((x & 3) << 4) | (y >> 4));
        *p++ = (char)gsvalfunc(((y & 15) << 2) | (z >> 6));
        *p++ = (char)gsvalfunc(z & 63);
    }
    *p = '\0';
}
