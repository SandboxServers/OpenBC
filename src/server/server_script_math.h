#ifndef OPENBC_SERVER_SCRIPT_MATH_H
#define OPENBC_SERVER_SCRIPT_MATH_H

/* The game's points and matrices, as its scripts use them. Each belongs to the script that
 * made it, and is a copy: what is done to it changes nothing in the game. */

#include "openbc/ship_data.h"
#include "script/pyrun.h"

py_val     bc_script_point(py_vm *vm, bc_vec3_t v);
bc_vec3_t *bc_script_point_of(py_val v);            /* NULL: it is none */
/* A ship's turn: how what is right, ahead and up of it lies in the world */
py_val     bc_script_turn(py_vm *vm, bc_vec3_t fwd, bc_vec3_t up);

/* What App has of these under a name; without a kind if it is something else */
py_val     bc_script_math(py_vm *vm, const char *name);

#endif
