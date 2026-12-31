#ifndef OPENBC_SCRIPT_ORDER_H
#define OPENBC_SCRIPT_ORDER_H

#include "openbc/types.h"

/* The order the original's mission script sends the scores in. It walks a dictionary of
 * its Python (1.5.2) keyed by player number, or by team, so the order is that
 * dictionary's and not the one the players joined in: 3, 2 and 4, 3, 2 for the first
 * numbers, and team 1 before team 0. */

#define BC_SCRIPT_KEYS 128

/* Put into that order: `keys` are n different numbers from 0 up, each smaller than 65536,
 * in the order the script got them; more than BC_SCRIPT_KEYS are left as they are. */
void bc_script_score_order(i32 *keys, int n);

#endif /* OPENBC_SCRIPT_ORDER_H */
