#ifndef OPENBC_SERVER_SCRIPT_INSIDE_H
#define OPENBC_SERVER_SCRIPT_INSIDE_H

/* What the files share that give the game to a mission's script: how a function of the game's
 * is written, and who has which part of it. One script's game at a time. */

#include "server_script_math.h"
#include "openbc/types.h"

#include <math.h>
#include <string.h>

#define FN(name) static py_val name(py_vm *vm, py_val self, const py_val *arg, int n)
#define IDLE (void)vm; (void)self; (void)arg; (void)n
#define COUNT(list) (sizeof(list) / sizeof((list)[0]))
#define FIND(list) find(vm, list, COUNT(list), name, self)

typedef struct { const char *name; py_fn fn; } entry;
typedef struct { const char *name; i32 value; } number;

static inline py_val nothing(void) { return (py_val){ .kind = PY_NULL }; }

static inline py_val find(py_vm *vm, const entry *list, size_t count, const char *name, py_val self)
{
    for (size_t i = 0; i < count; i++)
        if (!strcmp(list[i].name, name)) return py_native_named(vm, list[i].name, list[i].fn, self);
    return nothing();
}
static inline py_val find_number(const number *list, size_t count, const char *name)
{
    for (size_t i = 0; i < count; i++) if (!strcmp(list[i].name, name)) return py_int(list[i].value);
    return nothing();
}

static inline i32 whole(const py_val *arg, int n, int i)
{
    return i < n ? (i32)fmax(-2147483648.0, fmin(2147483647.0, py_number(arg[i], 0.0))) : 0;
}
static inline f32 real(const py_val *arg, int n, int i)
{
    const double v = i < n ? py_number(arg[i], 0.0) : 0.0;
    return v > -1e30 && v < 1e30 ? (f32)v : 0.0f;
}

/* --- server_script_ship.c: the ships the script knows, and groups of names of them --- */

#define BC_SCRIPT_NAME 64
#define BC_SCRIPT_SHIPS (BC_SHIP_SLOTS * 2)

typedef enum { FREE, HERE, BURNING } bc_script_ship_state_t;
typedef struct {
    bc_script_ship_state_t state;
    i32  id, player;
    int  slot, species;
    char name[BC_SCRIPT_NAME];
    f32  radius, burnt;                             /* game time at which it has burned out */
    bool station;                                   /* it fires at the ships of targets */
    py_val targets;
} bc_script_ship_t;

extern bc_script_ship_t g_script_ships[BC_SCRIPT_SHIPS];

/* All of them away. In play what a script does to a ship is done to the server's. */
void bc_script_ships_clear(bool in_play);
void bc_script_ships_hold(py_vm *vm);               /* for py_watch() */
bc_script_ship_t *bc_script_ship_new(void);         /* NULL: there are too many */
bc_script_ship_t *bc_script_ship_by_id(i32 id);
bc_script_ship_t *bc_script_ship_in(int slot);      /* the one that is no wreck */
bc_script_ship_t *bc_script_ship_named(const char *name);
bc_script_ship_t *bc_script_ship_of(py_vm *vm, py_val v);  /* NULL: raised */
py_val bc_script_a_ship(py_vm *vm, const bc_script_ship_t *s);      /* NULL: None */
py_val bc_script_the_set(py_vm *vm);

typedef struct { u8 told; bool changed; } bc_script_group_t;        /* of what it tells */
enum { BC_GROUP_ENTERED = 1, BC_GROUP_EXITED = 2, BC_GROUP_DESTROYED = 4, BC_GROUP_CHANGED = 8 };
py_val bc_script_group(py_vm *vm);
bc_script_group_t *bc_script_group_of(py_val v);    /* NULL: it is none */
bool   bc_script_in_group(py_val group, const char *name);

/* What App has of these; without a kind if it is something else. */
py_val bc_script_ship_app(py_vm *vm, const char *name);

#endif
