#ifndef OPENBC_HULL_MODEL_H
#define OPENBC_HULL_MODEL_H

#include <stddef.h>
#include "openbc/ship_data.h"

/* The hull of a modded ship as its model has it: triangles. A shot meets them where the
 * original's does, where the grid of hull.json is up to a cell or so off. Made by
 * tools/mod_data.py from the owner's own copy of the mod, as ships/<ship>/hull.model:
 *
 *   "OBCHULL1", then points and triangles as two numbers of 32 bits, then three floats a
 *   point and three numbers of points a triangle, all with the low byte first.
 *
 * It is not trusted: everything in it is checked before it is used. */

typedef struct bc_hull_model bc_hull_model_t;

#define BC_HULL_MODEL_POINTS    (1u << 18)
#define BC_HULL_MODEL_TRIANGLES (1u << 18)
#define BC_HULL_MODELS_BYTES    (256u << 20)    /* that all ships' take together */

/* Reads a model. NULL if it is no good, and why says what is wrong. All its points have to
 * lie in the box, but for what rounding takes. left is what may still be taken of memory, and
 * is lowered by what this one takes. */
bc_hull_model_t *bc_hull_model_read(const u8 *data, size_t size, bc_vec3_t low, bc_vec3_t high,
                                    size_t *left, const char **why);
void bc_hull_model_free(bc_hull_model_t *m);

/* The first place on the way from one point to another where the hull is, as a part of the
 * way. False if it is nowhere on it. */
bool bc_hull_model_meets(const bc_hull_model_t *m, bc_vec3_t from, bc_vec3_t way, f32 *at);

#endif /* OPENBC_HULL_MODEL_H */
