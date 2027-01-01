#include "pyint.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The way in from outside. */

static bool furnish(py_vm *vm)
{
    if (setjmp(vm->out)) return false;
    vm->inside = true;
    vm->modules = pyi_dict(vm);
    vm->builtins = pyi_dict(vm);
    vm->kept = pyi_dict(vm);
    pyi_builtins(vm);
    vm->inside = false;
    return true;
}

py_vm *py_new(const py_host *host)
{
    py_vm *vm = calloc(1, sizeof(*vm));
    if (!vm) return NULL;
    vm->host = *host;
    if (!vm->host.steps) vm->host.steps = 10000000;
    if (!vm->host.memory) vm->host.memory = 64u * 1024 * 1024;
    vm->step_limit = 0xffffffffu;
    vm->stack = calloc(PY_STACK, sizeof(*vm->stack));
    if (!vm->stack || !furnish(vm)) { py_free(vm); return NULL; }
    vm->step_limit = vm->host.steps;
    vm->steps = 0;
    vm->collect_at = vm->bytes + 256 * 1024;
    return vm;
}

void py_free(py_vm *vm)
{
    if (!vm) return;
    pyi_free_all(vm);
    free(vm->stack);
    free(vm);
}

static void say_error(py_vm *vm)
{
    vm->steps = 0;                              /* saying it gets a budget of its own */
    py_val exc = vm->exc, value = vm->exc_value;
    vm->exc = vm->exc_value = NUL;
    vm->nesting = 0;
    if (value.kind == PY_INSTANCE) {            /* of one with words, those */
        py_val args = pyi_find(vm, INST(value)->dict, py_str(vm, "args"));
        if (args.kind == PY_TUPLE && SEQ(args)->n == 1) value = SEQ(args)->v[0];
        else if (args.kind) value = args;
    }
    py_string *text = pyi_repr(vm, value, true);
    vm->exc = vm->exc_value = NUL;
    snprintf(vm->error, sizeof(vm->error), "%.80s: %.400s%s",
             exc.kind == PY_CLASS ? CLS(exc)->name->s : exc.kind == PY_STR ? STR(exc)->s : "?",
             text ? text->s : "", vm->trace);
}

/* what: PY_NULL: import the module arg names; get: PY_STR: that attribute of what. */
static bool guarded(py_vm *vm, py_val what, const char *name, const py_val *arg, int n, py_val *result)
{
    if (vm->inside) {                           /* from a function of the host's, within a call */
        py_val r = !what.kind ? pyi_import(vm, name, NULL, true)
                 : name ? pyi_attr(vm, what, py_str(vm, name)) : pyi_apply(vm, what, arg, n, NULL, 0);
        if (result) *result = r;
        return r.kind != PY_NULL;
    }
    vm->error[0] = vm->trace[0] = '\0';
    vm->steps = 0;
    vm->said = 0;
    vm->top = vm->depth = vm->nesting = 0;
    vm->exc = vm->exc_value = vm->caught = vm->caught_value = NUL;
    vm->globals = NULL;
    if (setjmp(vm->out)) {
        vm->inside = false;
        pyi_free_files(vm);
        pyi_forget_unloaded(vm);
        vm->top = vm->depth = vm->nesting = 0;
        vm->exc = vm->exc_value = vm->caught = vm->caught_value = NUL;
        if (vm->trace[0]) {
            size_t had = strlen(vm->error);
            snprintf(vm->error + had, sizeof(vm->error) - had, "%.200s", vm->trace);
        }
        vm->collect_at = 0;                     /* it may have been the memory */
        pyi_collect(vm, NUL);
        if (result) *result = NUL;
        return false;
    }
    vm->inside = true;
    py_val r = !what.kind ? pyi_import_in(vm, vm->package ? vm->package : "", name, true)
             : name ? pyi_attr(vm, what, py_str(vm, name)) : pyi_apply(vm, what, arg, n, NULL, 0);
    u32 steps = vm->steps;
    if (!r.kind) say_error(vm);
    vm->steps = steps;
    vm->inside = false;
    pyi_collect(vm, r);
    if (result) *result = r;
    return r.kind != PY_NULL;
}

void py_tidy_later(py_vm *vm, bool on)
{
    vm->later = on;
    /* Here too, and not only after a call: what the host itself asks for leaves texts behind,
     * and where no script has anything to do no call comes for hours. */
    if (!on && !vm->inside) pyi_collect(vm, NUL);
}

bool py_import(py_vm *vm, const char *name, py_val *module) { return guarded(vm, NUL, name, NULL, 0, module); }
bool py_get(py_vm *vm, py_val of, const char *name, py_val *value)
{
    return of.kind && guarded(vm, of, name, NULL, 0, value);
}
bool py_call(py_vm *vm, py_val what, const py_val *arg, int n, py_val *result)
{
    return what.kind && guarded(vm, what, NULL, arg, n, result);
}

/* ---- What functions import when they are called ---- */

typedef struct { char package[200], name[201]; int from; } import_t;     /* from: letters before the last dot, 0: a plain import */
typedef struct {
    import_t *one;                              /* each once, and not taken off again */
    int count, room, tried;
    const py_class **seen;                      /* one may be in another under many names */
    int classes, class_room;
} wanted;

static void want(wanted *w, const char *package, const char *from, const char *name)
{
    import_t one;
    const int len = snprintf(one.name, sizeof(one.name), "%s%s%s", from, from[0] ? "." : "", name);
    if (len <= 0 || len >= (int)sizeof(one.name)) return;
    snprintf(one.package, sizeof(one.package), "%s", package);
    one.from = (int)strlen(from);
    for (int i = 0; i < w->count; i++)
        if (!strcmp(w->one[i].name, one.name) && !strcmp(w->one[i].package, one.package) &&
            w->one[i].from == one.from) return;
    if (w->count == w->room) {
        import_t *more = realloc(w->one, (size_t)(w->room + 64) * sizeof(*more));
        if (!more) return;
        w->one = more;
        w->room += 64;
    }
    w->one[w->count++] = one;
}

/* The code was looked through whole when it was loaded (pyread.c): it ends with an
 * instruction, and what one names is there. */
static void wants(wanted *w, const py_code *c, const char *package, int depth)
{
    enum { IMPORT_NAME = 107, IMPORT_FROM = 108, WITH_ARGUMENT = 90, EXTENDED_ARG = 143 };
    const char *last = "";
    int more = 0;                               /* the upper half of the next one's number */
    for (u32 at = 0; at + 2 < c->code->len;) {
        const u8 *b = (const u8 *)c->code->s + at;
        const int n = b[1] | b[2] << 8 | more << 16;
        more = b[0] == EXTENDED_ARG ? n & 0x7fff : 0;
        if ((b[0] == IMPORT_NAME || b[0] == IMPORT_FROM) && n < c->names->n) {
            const char *name = STR(c->names->v[n])->s;
            if (b[0] == IMPORT_NAME) last = name;
            want(w, package, b[0] == IMPORT_FROM ? last : "", name);
        }
        at += b[0] >= WITH_ARGUMENT ? 3 : 1;
    }
    for (int i = 0; depth < 20 && i < c->consts->n; i++)
        if (c->consts->v[i].kind == PY_CODE)
            wants(w, (const py_code *)c->consts->v[i].u.o, package, depth + 1);
}

static void see(wanted *w, const py_class *c)
{
    for (int i = 0; i < w->classes; i++) if (w->seen[i] == c) return;
    if (w->classes == w->class_room) {
        const py_class **more = realloc(w->seen, (size_t)(w->class_room + 64) * sizeof(*more));
        if (!more) return;
        w->seen = more;
        w->class_room += 64;
    }
    w->seen[w->classes++] = c;
}
/* A function's own module says where its imports are looked for, wherever its name is. A class
 * may be there only as that of an object or of a method that was kept, or below another. */
static void look_through(py_vm *vm, wanted *w, const py_dict *d)
{
    for (int i = 0; i < d->used; i++) {
        const py_val v = d->e[i].value;
        if (!d->e[i].key.kind) continue;
        if (v.kind == PY_CLASS) see(w, CLS(v));
        if (v.kind == PY_INSTANCE) see(w, INST(v)->cls);
        if (v.kind == PY_METHOD && ((const py_method *)v.u.o)->cls) see(w, ((const py_method *)v.u.o)->cls);
        if (v.kind != PY_FUNC) continue;
        char package[PY_PACKAGE];
        pyi_package(vm, FUNC(v)->globals, package);
        if (strlen(package) < sizeof(w->one->package)) wants(w, FUNC(v)->code, package, 0);
    }
}

/* Those that raised while they were tried: gone again, or left as a script's own import
 * would leave them. */
static void failed_ones(py_vm *vm, bool forget)
{
    for (int i = 0; i < vm->modules->used; i++) {
        const py_entry *e = &vm->modules->e[i];
        if (!e->key.kind || e->value.kind != PY_MODULE || !MOD(e->value)->failed) continue;
        MOD(e->value)->failed = false;
        if (forget) pyi_del(vm, vm->modules, e->key);
    }
}

void py_import_ahead(py_vm *vm)
{
    wanted w = { 0 };
    failed_ones(vm, false);
    for (bool more = true; more;) {
        more = false;
        for (int i = 0; i < vm->modules->used; i++) {
            const py_entry *e = &vm->modules->e[i];
            if (!e->key.kind || e->value.kind != PY_MODULE || MOD(e->value)->looked) continue;
            MOD(e->value)->looked = more = true;
            w.classes = 0;
            look_through(vm, &w, MOD(e->value)->dict);
            for (int k = 0; k < w.classes; k++) {
                look_through(vm, &w, w.seen[k]->dict);
                const py_seq *bases = w.seen[k]->bases;
                for (int b = 0; bases && b < bases->n; b++)
                    if (bases->v[b].kind == PY_CLASS) see(&w, CLS(bases->v[b]));
            }
        }
        for (; w.tried < w.count; w.tried++) {
            const import_t *one = &w.one[w.tried];
            vm->package = one->package;
            bool ok = true, has = false;
            if (one->from) {                            /* what the package has goes before a file in it */
                char package[sizeof(one->name)];
                py_val m;
                snprintf(package, sizeof(package), "%.*s", one->from, one->name);
                ok = py_import(vm, package, &m);
                has = ok && m.kind == PY_MODULE && pyi_named(vm, MOD(m)->dict, one->name + one->from + 1).kind;
            }
            if (ok && !has) ok = py_import(vm, one->name, NULL);
            vm->package = NULL;
            failed_ones(vm, !ok);                       /* that is for the caller to hear */
        }
    }
    free(w.one);
    free(w.seen);
}

/* The texts of one piece of code and those in it */
typedef struct { const py_host *host; const char *const *folders; int count; } places;

static void names_in(wanted *w, const py_code *c, const places *in, int depth)
{
    for (int i = 0; i < c->consts->n; i++) {
        const py_val v = c->consts->v[i];
        if (v.kind == PY_CODE && depth < 20) names_in(w, (const py_code *)v.u.o, in, depth + 1);
        if (v.kind != PY_STR || !STR(v)->len || STR(v)->len > 100) continue;
        for (int k = 0; k < in->count; k++) {
            const size_t len = strlen(in->folders[k]);
            const char *s = STR(v)->s;
            char path[210];
            if (!strncmp(s, in->folders[k], len) && s[len] == '.') s += len + 1;
            if (!s[0] || strlen(s) != strspn(s, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_")) continue;
            snprintf(path, sizeof(path), "%.100s/%.100s", in->folders[k], s);
            for (char *p = path; *p; p++) if (*p == '.') *p = '/';
            if (!in->host->there || in->host->there(in->host->ctx, path)) want(w, "", in->folders[k], s);
        }
    }
}
static void names_of(wanted *w, const py_dict *d, const places *in)
{
    for (int i = 0; i < d->used; i++) {
        const py_val v = d->e[i].value;
        if (!d->e[i].key.kind) continue;
        if (v.kind == PY_CLASS) see(w, CLS(v));
        if (v.kind == PY_FUNC) names_in(w, FUNC(v)->code, in, 0);
    }
}
void py_import_named(py_vm *vm, const char *const *folders, int count)
{
    const places in = { &vm->host, folders, count };
    wanted w = { 0 };
    for (bool more = true; more;) {
        py_import_ahead(vm);
        w.classes = 0;
        for (int i = 0; i < vm->modules->used; i++) {
            const py_entry *e = &vm->modules->e[i];
            if (e->key.kind && e->value.kind == PY_MODULE) names_of(&w, MOD(e->value)->dict, &in);
        }
        for (int k = 0; k < w.classes; k++) names_of(&w, w.seen[k]->dict, &in);
        more = w.tried < w.count;
        failed_ones(vm, false);
        for (; w.tried < w.count; w.tried++) {
            const bool ok = py_import(vm, w.one[w.tried].name, NULL);
            failed_ones(vm, !ok);
        }
    }
    free(w.one);
    free(w.seen);
}

void py_keep(py_vm *vm, const char *as, py_val value)
{
    if (value.kind) pyi_name(vm, vm->kept, as, value);
    else pyi_del(vm, vm->kept, py_str(vm, as));
}
