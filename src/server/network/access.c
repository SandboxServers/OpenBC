#include "openbc/access.h"

#include <stdio.h>
#include <string.h>

bool bc_ban_listed(const char *path, u32 ip)
{
    FILE *f = path ? fopen(path, "r") : NULL;
    if (!f) return false;

    u8 who[4];
    memcpy(who, &ip, sizeof(who));      /* network order: the first part first */

    char line[256];
    bool banned = false;
    while (!banned && fgets(line, sizeof(line), f)) {
        unsigned part[4];
        char rest;
        line[strcspn(line, "\r\n")] = '\0';
        if (sscanf(line, "%u.%u.%u.%u%c", &part[0], &part[1], &part[2], &part[3], &rest) != 4)
            continue;
        banned = true;
        for (int i = 0; i < 4; i++)
            if (part[i] > 255 || (part[i] != 255 && part[i] != who[i])) banned = false;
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
