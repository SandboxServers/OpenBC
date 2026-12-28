#include "openbc/access.h"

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

/* The four parts of the address a line stands for: a dotted address, else the first
 * IPv4 address of the host it names. */
static bool parts_of(const char *line, u8 part[4])
{
    unsigned n[4];
    char rest;
    if (sscanf(line, "%u.%u.%u.%u%c", &n[0], &n[1], &n[2], &n[3], &rest) == 4 &&
        n[0] <= 255 && n[1] <= 255 && n[2] <= 255 && n[3] <= 255) {
        for (int i = 0; i < 4; i++) part[i] = (u8)n[i];
        return true;
    }
    struct addrinfo hints, *found = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (!line[0] || getaddrinfo(line, NULL, &hints, &found) != 0) return false;
    struct sockaddr_in first;
    memcpy(&first, found->ai_addr, sizeof(first));
    memcpy(part, &first.sin_addr, 4);
    freeaddrinfo(found);
    return true;
}

bool bc_ban_listed(const char *path, u32 ip)
{
    FILE *f = path ? fopen(path, "r") : NULL;
    if (!f) return false;

    u8 who[4];
    memcpy(who, &ip, sizeof(who));      /* network order: the first part first */

    char line[256];
    bool banned = false;
    while (!banned && fgets(line, sizeof(line), f)) {
        u8 part[4];
        line[strcspn(line, "\r\n")] = '\0';
        if (!parts_of(line, part)) continue;
        banned = true;
        for (int i = 0; i < 4; i++)
            if (part[i] != 255 && part[i] != who[i]) banned = false;
    }
    fclose(f);
    return banned;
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
