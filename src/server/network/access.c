#include "openbc/access.h"
#include "openbc/log.h"
#include "openbc/telemetry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  include <winsock2.h>
#  include <ws2tcpip.h>
#else
#  include <sys/socket.h>
#  include <netinet/in.h>
#  include <netdb.h>
#endif

#define NAME_MAX_LEN 253

typedef struct {
    u8   part[4];
    bool known;                         /* part holds an address */
    char name[NAME_MAX_LEN + 1];        /* "" for a line that was an address */
} ban_t;

static ban_t *g_bans;
static int    g_ban_count, g_ban_room;
static u32   g_looked;                  /* the file whose names were last looked up */
static bool  g_unread;                  /* said once that the file cannot be read */
static u32   g_retry_ms = BC_BAN_RETRY_MS;
static u32   g_missed_at;               /* when a name was last not found */

static bool look_up(const char *name, u8 part[4])
{
    struct addrinfo hints, *found = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(name, NULL, &hints, &found) != 0) return false;
    struct sockaddr_in first;
    memcpy(&first, found->ai_addr, sizeof(first));
    memcpy(part, &first.sin_addr, 4);
    freeaddrinfo(found);
    return true;
}

static bc_ban_lookup_fn g_look_up = look_up;

void bc_ban_set_lookup(bc_ban_lookup_fn fn)
{
    g_look_up = fn ? fn : look_up;
    g_looked = 0;
    g_ban_count = 0;
}

void bc_ban_set_retry(u32 ms)
{
    g_retry_ms = ms;
}

bool bc_ban_address(const char *line, u8 part[4])
{
    unsigned n[4];
    char rest;
    if (sscanf(line, "%u.%u.%u.%u%c", &n[0], &n[1], &n[2], &n[3], &rest) != 4 ||
        n[0] > 255 || n[1] > 255 || n[2] > 255 || n[3] > 255)
        return false;
    for (int i = 0; i < 4; i++) part[i] = (u8)n[i];
    return true;
}

/* Could it be the name of a host? A comment or a note must not be sent to a name server. */
static bool host_name(const char *line)
{
    size_t len = strlen(line);
    if (len == 0 || len > NAME_MAX_LEN || line[0] == '-' || line[0] == '.') return false;
    return strspn(line, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
                        "0123456789.-_") == len;
}

/* The line without its end and the blanks around it; NULL once the file is read. */
static char *next_line(FILE *f, char *line, int size)
{
    if (!fgets(line, size, f)) return NULL;
    while (*line == ' ' || *line == '\t') line++;
    size_t len = strlen(line);
    while (len > 0 && strchr(" \t\r\n", line[len - 1])) line[--len] = '\0';
    return line;
}

static void unread(const char *path)
{
    if (!g_unread && (g_ban_count > 0 || strcmp(path, BC_BANLIST_DEFAULT) != 0))
        TEL("ban.unread", -1, TEL_N("entries", g_ban_count));
    if (g_ban_count > 0 && !g_unread)
        LOG_WARN("net", "Ban list: cannot read %s, the %d entries of before stay", path,
                 g_ban_count);
    else if (!g_unread && strcmp(path, BC_BANLIST_DEFAULT) != 0)
        LOG_WARN("net", "Ban list: cannot read %s, nobody is banned", path);
    g_unread = true;
}

/* A list that cannot be read, for a moment or for good, leaves the one of before in
 * force: only a file that is there and empty bans nobody. The original bans nobody
 * when its file is gone. */
bool bc_ban_refresh(const char *path, bool may_look_up)
{
    if (!path) return false;
    FILE *f = fopen(path, "r");
    if (!f) {
        unread(path);
        return false;
    }
    ban_t *before = g_bans;
    int had = g_ban_count, had_room = g_ban_room;
    g_bans = NULL;
    g_ban_count = g_ban_room = 0;
    bool pending = false, whole = true;     /* a name not yet looked up; all read */

    char buf[NAME_MAX_LEN + 8], *line;
    u32 mark = 2166136261u;             /* FNV-1a of the lines: has the file changed? */
    while ((line = next_line(f, buf, sizeof(buf))) != NULL)
        for (const char *c = line;; c++) {
            mark = (mark ^ (u8)*c) * 16777619u;
            if (!*c) break;
        }
    bool look = may_look_up && mark != g_looked;
    bool again = bc_ms_now() - g_missed_at >= g_retry_ms;   /* names not found so far */

    rewind(f);
    while ((line = next_line(f, buf, sizeof(buf))) != NULL) {
        if (g_ban_count == g_ban_room) {
            int room = g_ban_room ? g_ban_room * 2 : 64;
            ban_t *grown = realloc(g_bans, sizeof(*grown) * (size_t)room);
            if (!grown) {
                LOG_ERROR("net", "Ban list: no memory past %d entries", g_ban_count);
                whole = false;
                break;
            }
            g_bans = grown;
            g_ban_room = room;
        }
        ban_t *ban = &g_bans[g_ban_count];
        memset(ban, 0, sizeof(*ban));
        if (bc_ban_address(line, ban->part)) {
            ban->known = true;
        } else if (host_name(line)) {
            snprintf(ban->name, sizeof(ban->name), "%s", line);
            const ban_t *old = NULL;
            for (int i = 0; i < had && !old; i++)
                if (strcmp(before[i].name, ban->name) == 0) old = &before[i];
            if (look || (may_look_up && (!old || (again && !old->known)))) {
                const u32 asked = bc_ms_now();
                ban->known = g_look_up(ban->name, ban->part);
                TEL("ban.lookup", -1, TEL_WHO("name", ban->name), TEL_N("ok", ban->known),
                    TEL_N("ms", bc_ms_now() - asked));
                if (!ban->known) g_missed_at = bc_ms_now();
                if (!ban->known && old && old->known) {
                    LOG_WARN("net", "Ban list: no address found for %s, the one of before "
                             "stays", ban->name);
                    *ban = *old;
                } else if (!ban->known) {
                    LOG_WARN("net", "Ban list: no address found for %s", ban->name);
                }
            } else if (old) {
                *ban = *old;
            } else {
                pending = true;
            }
        } else {
            continue;                   /* empty, a comment, or no name of anything */
        }
        g_ban_count++;
    }
    if (ferror(f)) whole = false;
    fclose(f);
    if (!whole) {
        free(g_bans);
        g_bans = before;
        g_ban_count = had;
        g_ban_room = had_room;
        unread(path);
        return false;
    }
    free(before);
    g_unread = false;
    TEL("ban.list", -1, TEL_N("entries", g_ban_count), TEL_N("was", had),
        TEL_N("unresolved", pending), TEL_N("looked_up", look));
    if (pending) g_looked = 0;          /* look them up as soon as it may be done */
    else if (look) g_looked = mark;
    return true;
}

bool bc_ban_listed(u32 ip)
{
    u8 who[4];
    memcpy(who, &ip, sizeof(who));      /* network order: the first part first */

    for (int b = 0; b < g_ban_count; b++) {
        if (!g_bans[b].known) continue;
        int i = 0;
        while (i < 4 && (g_bans[b].part[i] == 255 || g_bans[b].part[i] == who[i])) i++;
        if (i == 4) {
            char text[16];
            snprintf(text, sizeof(text), "%u.%u.%u.%u", who[0], who[1], who[2], who[3]);
            TEL("ban.hit", -1, TEL_WHO("from", text), TEL_N("line", b));
            return true;
        }
    }
    return false;
}

static unsigned lower(unsigned c)
{
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

/* The next character of the configured password as UTF-16 units. Bytes that are no
 * UTF-8 are taken one for one, as a Windows command line gives its letters. */
static int next_units(const u8 **at, unsigned unit[2])
{
    const u8 *s = *at;
    unsigned c = s[0];
    int more = c >= 0xF0 && c <= 0xF4 ? 3 : c >= 0xE0 && c <= 0xEF ? 2
               : c >= 0xC2 && c <= 0xDF ? 1 : 0;
    int got = 0;
    unsigned point = c & (0x7Fu >> (more + 1));
    while (got < more && (s[got + 1] & 0xC0) == 0x80) {
        point = point << 6 | (s[got + 1] & 0x3Fu);
        got++;
    }
    if (more > 0 && got == more) {
        c = point;
        *at = s + more + 1;
    } else {
        *at = s + 1;
    }
    if (c < 0x10000) {
        unit[0] = c;
        return 1;
    }
    unit[0] = 0xD800 + ((c - 0x10000) >> 10);
    unit[1] = 0xDC00 + ((c - 0x10000) & 0x3FF);
    return 2;
}

bool bc_password_matches(const char *wanted, const u8 *given, int len)
{
    if (!wanted || !wanted[0]) return true;

    /* Wide against wide, as the original: only A to Z are the same in either case. */
    int at = 0;
    for (const u8 *w = (const u8 *)wanted;;) {
        unsigned unit[2] = { 0, 0 };
        int units = *w ? next_units(&w, unit) : 1;
        for (int i = 0; i < units; i++, at += 2) {
            unsigned c = at + 1 < len ? (unsigned)given[at] | (unsigned)given[at + 1] << 8 : 0;
            if (lower(c) != lower(unit[i])) return false;
        }
        if (!unit[0]) return true;
    }
}
