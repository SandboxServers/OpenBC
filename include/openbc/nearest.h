#ifndef OPENBC_NEAREST_H
#define OPENBC_NEAREST_H

#include <stddef.h>

/* The word of `known` that `word` was most likely meant to be, or NULL when none is
 * close: for "did you mean" after a mistyped option or setting. */
const char *bc_nearest(const char *word, const char *const *known, size_t count);

#endif /* OPENBC_NEAREST_H */
