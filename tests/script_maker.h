#ifndef OPENBC_SCRIPT_MAKER_H
#define OPENBC_SCRIPT_MAKER_H

#include "openbc/types.h"

#include <stddef.h>

/* A script of its own for each seed: valid Python 1.5 that does what no sane script does,
 * such as a list's method for a constructor, or a loop over a list that its own body, or
 * the comparing of its members, empties. */
void make_script(u32 seed, char *out, size_t room);

#endif
