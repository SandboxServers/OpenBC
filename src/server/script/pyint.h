#ifndef OPENBC_PYINT_H
#define OPENBC_PYINT_H

/* The inside of the script runner, shared by its files. */

#include "pyrun.h"

#include <setjmp.h>

struct py_obj {
    py_obj *next;                               /* all there are */
    u32 serial;                                 /* stands for its address, which no script sees */
    u8 kind, mark;
};

typedef struct { py_obj h; u32 len, hash; char s[]; } py_string;
typedef struct { py_obj h; int n, cap; py_val *v; } py_seq;     /* tuple and list */
typedef struct { py_val key, value; u32 hash; } py_entry;       /* key PY_NULL: deleted */
typedef struct { py_obj h; int n, used, cap; py_entry *e; i32 *slot; u32 slots; } py_dict;
typedef struct {
    py_obj h;
    int args, locals, stack, flags, line;
    py_string *code, *file, *name;
    py_seq *consts, *names, *vars;
} py_code;
typedef struct { py_obj h; py_code *code; py_dict *globals; py_seq *defaults; py_val doc; } py_func;
typedef struct { py_obj h; py_string *name; py_seq *bases; py_dict *dict; int depth; } py_class;
typedef struct { py_obj h; py_class *cls; py_dict *dict; } py_instance;
typedef struct { py_obj h; py_func *func; py_val self; py_class *cls; } py_method;
typedef struct { py_obj h; const char *name; py_fn fn; py_val self; bool named; } py_nativef;
typedef struct { py_obj h; py_string *name; py_dict *dict; const py_type *type; bool loading, failed, looked; } py_mod;
typedef struct { py_obj h; const py_type *type; i32 id, more; u32 size; py_val tied; i32 data[]; } py_hostobj;

enum { CO_OPTIMIZED = 1, CO_NEWLOCALS = 2, CO_VARARGS = 4, CO_VARKEYWORDS = 8 };

#define PY_STACK   32768                        /* values of all frames together */
#define PY_DEPTH   150                          /* calls within calls */
#define PY_CLASSES 32                           /* a class below a class */
#define PY_SAYS    16384                        /* characters one call may print */
#define PY_NESTING 60                           /* tuples in tuples, brackets in brackets */

struct py_vm {
    py_host host;
    py_obj *all, *lasting;
    py_obj **grey;                              /* to be looked at while marking */
    int greys, grey_cap;
    size_t bytes, collect_at;
    bool later;                                 /* no tidying up now, see py_tidy_later() */
    void *pile[17];                             /* small blocks given back, by their size in 16 bytes */
    size_t piled;                               /* bytes in them, which are not in `bytes` */
    u32 steps, step_limit, serial;
    py_dict *modules, *builtins, *kept;
    py_val *stack;
    int top, depth, nesting;
    py_dict *globals;                           /* of the code that is running, or NULL */
    py_val exc, exc_value;                      /* PY_NULL: none */
    py_val caught, caught_value;                /* what a bare raise raises again */
    char trace[512];                            /* where the exception came through */
    char error[1024];
    char *file[2];                              /* the host's, given back if a call ends here */
    void *scratch;                              /* of pyi_check, given back likewise */
    size_t scratch_size;
    size_t said;
    void (*holds)(py_vm *vm);                   /* the host's, see py_watch() */
    void (*gone)(py_val v);
    jmp_buf out;                                /* of the call from outside */
    bool inside;
    const char *package;                        /* where py_import() looks first, NULL: nowhere */
    /* Makes code of a source; NULL in the server, which takes compiled files only. The
     * tests have one, for the scripts they are written with. */
    py_code *(*compile)(py_vm *vm, const char *source, size_t len, const char *file);
};

#define NUL  ((py_val){ .kind = PY_NULL })
#define NONE ((py_val){ .kind = PY_NONE })
#define OBJ(k, p) ((py_val){ .kind = (k), .u.o = (py_obj *)(p) })
#define STR(v)   ((py_string *)(v).u.o)
#define SEQ(v)   ((py_seq *)(v).u.o)
#define DICT(v)  ((py_dict *)(v).u.o)
#define INST(v)  ((py_instance *)(v).u.o)
#define CLS(v)   ((py_class *)(v).u.o)
#define MOD(v)   ((py_mod *)(v).u.o)
#define FUNC(v)  ((py_func *)(v).u.o)
#define IS_SEQ(v) ((v).kind == PY_TUPLE || (v).kind == PY_LIST)

/* pyobj.c. What needs memory never returns without it: the call from outside ends. */
#ifdef __GNUC__
__attribute__((noreturn))
#endif
void       pyi_stop(py_vm *vm, const char *why);
void       pyi_work(py_vm *vm, size_t bytes);   /* done within one step: 64 of them are a step */
void      *pyi_mem(py_vm *vm, void *p, size_t had, size_t want);
void       pyi_drop(py_vm *vm, void *p, size_t had);    /* one of pyi_mem()'s */
void      *pyi_new(py_vm *vm, py_kind kind, size_t size);
py_string *pyi_str(py_vm *vm, const char *s, size_t len);
py_seq    *pyi_seq(py_vm *vm, py_kind kind, const py_val *v, int n);
void       pyi_add(py_vm *vm, py_seq *q, py_val v);
py_dict   *pyi_dict(py_vm *vm);
bool       pyi_hash(py_vm *vm, py_val key, u32 *hash);  /* false: raised */
py_val     pyi_find(py_vm *vm, py_dict *d, py_val key); /* PY_NULL: not there, or raised */
bool       pyi_put(py_vm *vm, py_dict *d, py_val key, py_val value);
bool       pyi_del(py_vm *vm, py_dict *d, py_val key);  /* false: not there, or raised */
py_val     pyi_named(py_vm *vm, py_dict *d, const char *name);
void       pyi_name(py_vm *vm, py_dict *d, const char *name, py_val value);
void       pyi_collect(py_vm *vm, py_val result);
void       pyi_free_all(py_vm *vm);
void       pyi_free_files(py_vm *vm);          /* and the scratch */
const char *pyi_kind(py_val v);
int        pyi_cmp(py_vm *vm, py_val a, py_val b);      /* look at vm->exc after it */
py_string *pyi_repr(py_vm *vm, py_val v, bool plain);   /* plain: str(); NULL: raised */

/* pyeval.c */
py_val pyi_eval(py_vm *vm, py_code *code, py_dict *globals, py_dict *locals,
                const py_val *arg, int n, const py_val *keyed, int keys, const py_seq *defaults);
py_val pyi_apply(py_vm *vm, py_val what, const py_val *arg, int n, const py_val *keyed, int keys);
py_val pyi_attr(py_vm *vm, py_val of, py_val name);
bool   pyi_set_attr(py_vm *vm, py_val of, py_val name, py_val value);   /* PY_NULL: delete */
py_val pyi_in_class(py_vm *vm, py_class *cls, py_val name);
bool   pyi_is_sub(py_vm *vm, const py_class *cls, const py_class *of);
py_val pyi_item(py_vm *vm, py_val of, py_val key);
py_val pyi_binary(py_vm *vm, int op, py_val a, py_val b);
void   pyi_throw(py_vm *vm, py_val exc, py_val value);

/* pylib.c */
void   pyi_builtins(py_vm *vm);
py_val pyi_type_attr(py_vm *vm, py_val of, const char *name);   /* of lists and dicts */
py_val pyi_format(py_vm *vm, py_val fmt, py_val args);
py_val pyi_import(py_vm *vm, const char *name, py_dict *from, bool last);
#define PY_PACKAGE 220
void   pyi_package(py_vm *vm, py_dict *globals, char package[PY_PACKAGE]);     /* "": of none */
py_val pyi_import_in(py_vm *vm, const char *package, const char *name, bool last);
bool   pyi_submodule(py_vm *vm, py_val package, py_val name);   /* false: raised */
void   pyi_forget_unloaded(py_vm *vm);                  /* modules whose loading was stopped */
bool   pyi_is_name(const char *s);                      /* that a module can have */

/* pyread.c. NULL: raised. */
bool     pyi_check(py_vm *vm, const py_code *c, int *stack);       /* the whole of it, before it runs */
py_code *pyi_unmarshal(py_vm *vm, const char *data, size_t len);

#endif
