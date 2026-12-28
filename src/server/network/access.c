#include "openbc/access.h"
#include "openbc/log.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  include <winsock2.h>
#  include <ws2tcpip.h>
#else
#  include <sys/socket.h>
#  include <netinet/in.h>
#  include <netdb.h>
#endif

#define BANS_MAX 256
#define NAME_MAX_LEN 253

typedef struct {
    u8   part[4];
    bool known;                         /* part holds an address */
    char name[NAME_MAX_LEN + 1];        /* "" for a line that was an address */
} ban_t;

static ban_t g_bans[BANS_MAX];
static int   g_ban_count;
static u32   g_looked;                  /* the file whose names were last looked up */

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

static bool dotted(const char *line, u8 part[4])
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

void bc_ban_refresh(const char *path, bool may_look_up)
{
    static ban_t before[BANS_MAX];
    int had = g_ban_count;
    memcpy(before, g_bans, sizeof(before[0]) * (size_t)had);
    g_ban_count = 0;

    FILE *f = path ? fopen(path, "r") : NULL;
    if (!f) return;

    char buf[NAME_MAX_LEN + 8], *line;
    u32 mark = 2166136261u;             /* FNV-1a of the lines: has the file changed? */
    while ((line = next_line(f, buf, sizeof(buf))) != NULL)
        for (const char *c = line;; c++) {
            mark = (mark ^ (u8)*c) * 16777619u;
            if (!*c) break;
        }
    bool look = may_look_up && mark != g_looked;

    rewind(f);
    while (g_ban_count < BANS_MAX && (line = next_line(f, buf, sizeof(buf))) != NULL) {
        ban_t *ban = &g_bans[g_ban_count];
        memset(ban, 0, sizeof(*ban));
        if (dotted(line, ban->part)) {
            ban->known = true;
        } else if (host_name(line)) {
            snprintf(ban->name, sizeof(ban->name), "%s", line);
            if (look) {
                ban->known = g_look_up(ban->name, ban->part);
                if (!ban->known)
                    LOG_WARN("net", "Ban list: no address found for %s", ban->name);
            } else {
                for (int i = 0; i < had; i++)
                    if (strcmp(before[i].name, ban->name) == 0) *ban = before[i];
            }
        } else {
            continue;                   /* empty, a comment, or no name of anything */
        }
        g_ban_count++;
    }
    fclose(f);
    if (look) g_looked = mark;
}

bool bc_ban_listed(u32 ip)
{
    u8 who[4];
    memcpy(who, &ip, sizeof(who));      /* network order: the first part first */

    for (int b = 0; b < g_ban_count; b++) {
        if (!g_bans[b].known) continue;
        int i = 0;
        while (i < 4 && (g_bans[b].part[i] == 255 || g_bans[b].part[i] == who[i])) i++;
        if (i == 4) return true;
    }
    return false;
}

static unsigned lower(unsigned c)
{
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

bool bc_password_matches(const char *wanted, const u8 *given, int len)
{
    if (!wanted || !wanted[0]) return true;

    int at = 0;
    for (const char *w = wanted;; w++, at += 2) {
        unsigned c = at + 1 < len ? (unsigned)given[at] | (unsigned)given[at + 1] << 8 : 0;
        if (lower(c) != lower((u8)*w)) return false;
        if (!*w) return true;
    }
}
