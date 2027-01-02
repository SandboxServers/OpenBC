#ifndef OPENBC_PYRUN_H
#define OPENBC_PYRUN_H

/* Runs the scripts of the game and its mods: Python 1.5, compiled or as source.
 *
 * A script is a stranger's. It reaches nothing but what the host below gives it: there is
 * no function that writes a file, opens a connection or starts a program. Each call from
 * outside has a budget of steps and memory; past it the call ends, whatever the script
 * tries to catch. Compiled code is not trusted either: every jump and index is checked. */

#include "openbc/types.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct py_vm py_vm;
typedef struct py_obj py_obj;

typedef enum {
    PY_NULL,                                    /* no value: an exception is set */
    PY_NONE, PY_INT, PY_FLOAT, PY_STR, PY_TUPLE, PY_LIST, PY_DICT, PY_CODE, PY_FUNC,
    PY_CLASS, PY_INSTANCE, PY_METHOD, PY_NATIVE, PY_MODULE, PY_HOST
} py_kind;

typedef struct {
    py_kind kind;
    union { i32 i; double f; py_obj *o; } u;
} py_val;

typedef py_val (*py_fn)(py_vm *vm, py_val self, const py_val *arg, int n);

/* A thing of the game's, to a script: a number and what it answers to. The number is
 * looked up on every use, so that a ship that is gone is none. */
typedef struct {
    const char *name;
    py_val (*attr)(py_vm *vm, py_val self, const char *name);   /* PY_NULL without an
                                                 * exception set: it has no such thing */
} py_type;

typedef struct {
    /* A file below the scripts' folder, '/' between parts; from malloc, or NULL. */
    char *(*read)(void *ctx, const char *path, size_t *len, u32 *mtime);
    /* The names in such a folder, a line each; from malloc, or NULL. */
    char *(*list)(void *ctx, const char *path);
    /* Whether "AI/PlainAI/Stay" is a script there; the host's own question, no script's. NULL: maybe */
    bool  (*there)(void *ctx, const char *path);
    /* While it is on, a file that is not known is not there either, and nothing is made of it.
     * Gives the first one passed over since it was last switched on, or NULL. May be NULL */
    const char *(*pass_over)(void *ctx, bool on);
    void  (*say)(void *ctx, const char *line);  /* what a script prints */
    void  *ctx;
    /* What the host answers itself for the module of this full name: no file of it is read.
     * NULL: none. May be NULL */
    const py_type *(*stands)(void *ctx, const char *full);
    u32    steps;                               /* a call may take, 0: 10 million */
    size_t memory;                              /* of all together, 0: 64 MB */
} py_host;

py_vm *py_new(const py_host *host);
void   py_free(py_vm *vm);

/* A module of the host's own, such as App. attr answers what was not set in it. */
py_val py_module(py_vm *vm, const char *name, const py_type *type);
void   py_set(py_vm *vm, py_val module, const char *name, py_val value);

/* From outside. False: it failed, py_error() says how. Everything a script made and
 * nobody holds is given back at the end of such a call, but for what it returned; values
 * made by the host live until the end of its next call, unless kept. */
bool py_import(py_vm *vm, const char *name, py_val *module);
/* From a function of the host's: runs that script's own file, also where the host stands in
 * for the module, into one nobody imports. Nothing: there is no such file. */
py_val py_run_file(py_vm *vm, const char *full);
bool py_call(py_vm *vm, py_val what, const py_val *arg, int n, py_val *result);
bool py_get(py_vm *vm, py_val of, const char *name, py_val *value);
/* Every module that a function of those loaded can import by name, and that one's: some do
 * it only when they are called. It is looked for as that call would. One that is not there or
 * fails is forgotten again, so that the call finds it so. */
void py_import_ahead(py_vm *vm);

/* The same, and every module of these folders ("AI.PlainAI") that a script loaded names in a
 * text of its code, whole or by its own name: some are imported by a name that is put together
 * or handed on. */
void py_import_named(py_vm *vm, const char *const *folders, int count);

void py_keep(py_vm *vm, const char *as, py_val value);  /* PY_NULL lets it go */
/* When it tidies up: `holds` says py_hold() of each value the host has and did not py_keep(),
 * and `gone` hears of each thing with data that no script has any more, whose tie may be gone
 * already. Neither may ask the scripts anything. */
void py_watch(py_vm *vm, void (*holds)(py_vm *vm), void (*gone)(py_val v));
void py_hold(py_vm *vm, py_val value);
void py_budget(py_vm *vm, u32 steps);           /* of each call from now on */
/* While it is on nothing is tidied up, unless half the memory is taken: for who has done much
 * already and wants the rest done another time. Turned off, it tidies up if it is time to: the
 * host must then hold nothing that it has not kept. */
void py_tidy_later(py_vm *vm, bool on);
void py_settle(py_vm *vm);                      /* all is loaded: tidying up is shorter from now on */
const char *py_error(const py_vm *vm);
size_t py_memory(const py_vm *vm);
u32    py_steps(const py_vm *vm);               /* the last call took */

/* For functions of the host's, while a script runs. */
void  *py_ctx(const py_vm *vm);
py_val py_none(void);
py_val py_int(i32 i);
py_val py_float(double f);
py_val py_str(py_vm *vm, const char *s);
py_val py_strn(py_vm *vm, const char *s, size_t len);
py_val py_tuple(py_vm *vm, const py_val *v, int n);
py_val py_list(py_vm *vm, const py_val *v, int n);
py_val py_pairs(py_vm *vm, const py_val *v, int n);     /* a dictionary: n keys, each with its value behind it */
void   py_append(py_vm *vm, py_val list, py_val v);
void   py_cut(py_val list, int from);           /* the values from there on, away */
void   py_cut_one(py_val list, int i);
py_val py_native(py_vm *vm, const char *name, py_fn fn, py_val self);
/* One that may be called with arguments by name as well; those it is not given. */
py_val py_native_named(py_vm *vm, const char *name, py_fn fn, py_val self);
py_val py_host_obj(py_vm *vm, const py_type *type, i32 id, i32 more);
/* One that is all there is of the thing: it holds these bytes (of numbers of up to 4 bytes) and
 * goes when no script has it any more. Each is itself only. py_data: NULL if it is another type. */
py_val py_host_data(py_vm *vm, const py_type *type, const void *data, size_t size);
void  *py_data(py_val v, const py_type *type);
/* It has one value with it, which stays as long as it does; none at first. */
void   py_tie(py_val v, py_val other);
py_val py_tied(py_val v);
bool   py_same(py_val a, py_val b);             /* one and the same thing, or equal numbers */
/* An instance's own values: whether this is one of them, and one by its name or of its class
 * (false: it has none, and nothing is raised). */
bool   py_has(py_val instance, py_val v);
bool   py_there(py_vm *vm, py_val instance, const char *name, py_val *v);
bool   py_put(py_vm *vm, py_val instance, const char *name, py_val v);      /* false: raised */
const char *py_class_name(py_val instance);     /* "" of anything else */
const py_type *py_host_type(py_val v);          /* NULL if it is none */
i32    py_host_id(py_val v);
i32    py_host_more(py_val v);
const char *py_text(py_val v);                  /* of a string, else "" */
int    py_len(py_val v);                        /* of a tuple or list, else 0 */
py_val py_at(py_val v, int i);                  /* of a tuple or list, else none */
bool   py_true(py_vm *vm, py_val v);
double py_number(py_val v, double otherwise);
bool   py_equal(py_vm *vm, py_val a, py_val b);
py_val py_raise(py_vm *vm, const char *exception, const char *fmt, ...);
py_val py_apply(py_vm *vm, py_val what, const py_val *arg, int n);

#endif
