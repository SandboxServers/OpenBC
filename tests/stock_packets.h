#ifndef STOCK_PACKETS_H
#define STOCK_PACKETS_H

/* Reader for tests/fixtures/stock_client_packets.txt. */

#include <stdio.h>
#include <string.h>
#include "openbc/types.h"

#define SP_FILE "tests/fixtures/stock_client_packets.txt"

typedef struct {
    int  session;
    int  ms;
    bool whole;       /* false: trimmed or head, see the file's own header */
    u8   data[64];
    int  len;
} sp_packet_t;

/* Next packet. False at the end of the file; *bad is set on a line that does
 * not parse. */
static bool sp_next(FILE *fp, sp_packet_t *out, bool *bad)
{
    char line[256];
    while (fgets(line, sizeof(line), fp)) {
        char kind[16], hex[160];
        if (line[0] == '#') continue;
        if (sscanf(line, "%d %d %15s %159s", &out->session, &out->ms,
                   kind, hex) != 4) { *bad = true; return false; }
        out->whole = strcmp(kind, "whole") == 0;
        out->len = 0;
        for (const char *h = hex; h[0] && h[1]; h += 2) {
            unsigned v;
            if (out->len >= (int)sizeof(out->data) ||
                sscanf(h, "%2x", &v) != 1) { *bad = true; return false; }
            out->data[out->len++] = (u8)v;
        }
        return true;
    }
    return false;
}

#endif /* STOCK_PACKETS_H */
