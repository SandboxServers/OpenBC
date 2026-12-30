#ifndef OPENBC_SERVER_RANDOM_H
#define OPENBC_SERVER_RANDOM_H

#include "openbc/types.h"

#include <stdbool.h>

/* n bytes from the system's generator, for secrets and nonces. False if it gives none. */
bool bc_random_bytes(u8 *out, int n);

#endif /* OPENBC_SERVER_RANDOM_H */
