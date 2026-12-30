#ifdef _WIN32
#  define _CRT_RAND_S            /* rand_s */
#  include <stdlib.h>
#endif

#include "server_random.h"

#include <stdio.h>

bool bc_random_bytes(u8 *out, int n)
{
#ifdef _WIN32
    for (int i = 0; i < n; i++) {
        unsigned int v;
        if (rand_s(&v) != 0) return false;
        out[i] = (u8)v;
    }
    return true;
#else
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f) return false;
    const bool ok = fread(out, 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    return ok;
#endif
}
