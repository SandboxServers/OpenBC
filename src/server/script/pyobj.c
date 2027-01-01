#include "pyint.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void pyi_stop(py_vm *vm, const char *why)
{
    snprintf(vm->error, sizeof(vm->error), "%s", why);
    if (!vm->inside) abort();                   /* only from within a guarded call */
    longjmp(vm->out, 1);
}

void pyi_work(py_vm *vm, size_t bytes)
{
    size_t steps = 1 + bytes / 64;
    if (!vm->inside) return;                    /* the host's own values cost nothing */
    if (steps > vm->step_limit || vm->steps > vm->step_limit - (u32)steps)
        pyi_stop(vm, "stopped: a script ran for too long");
    vm->steps += (u32)steps;
}

/* Most blocks are small and are given back at once. They go round among ourselves, as asking
 * the system for each takes longer than the step it is for. Not where a tool looks for memory
 * that is used after it was given back: it would see none of ours. */
#ifdef __has_feature
#if __has_feature(address_sanitizer)
#define NO_PILES
#endif
#endif
#if defined(__SANITIZE_ADDRESS__) || defined(NO_PILES)
#define PILED 0
#else
#define PILED 256
#endif
#define MOST_PILED (4u * 1024 * 1024)           /* or a script could take its memory once for each size */

static void *get(py_vm *vm, size_t size)
{
    if (size > PILED) return malloc(size);
    const size_t k = size ? (size + 15) / 16 : 1;
    void *p = vm->pile[k];
    if (!p) return malloc(k * 16);
    memcpy(&vm->pile[k], p, sizeof(void *));
    vm->piled -= k * 16;
    return p;
}

void pyi_drop(py_vm *vm, void *p, size_t had)
{
    if (!p) return;
    vm->bytes -= had;
    const size_t k = had ? (had + 15) / 16 : 1;
    if (had > PILED || vm->piled + k * 16 > MOST_PILED) { free(p); return; }
    vm->piled += k * 16;
    memcpy(p, &vm->pile[k], sizeof(void *));
    vm->pile[k] = p;
}

void *pyi_mem(py_vm *vm, void *p, size_t had, size_t want)
{
    /* Asking for it costs more than filling it, and a big block is new to the system too:
     * on a processor of 2012 its pages take some 5 ns a byte. */
    pyi_work(vm, 256 + (want > 4096 ? want * 10 : want));
    if (vm->inside && want > had && vm->bytes + (want - had) > vm->host.memory)
        pyi_stop(vm, "stopped: the scripts use too much memory");
    void *q = get(vm, want);
    if (!q) pyi_stop(vm, "stopped: no memory left");
    vm->bytes += want;
    if (p) {
        memcpy(q, p, had < want ? had : want);
        pyi_drop(vm, p, had);
    }
    return q;
}

static size_t size_of(const py_obj *o)
{
    switch (o->kind) {
    case PY_STR:      return sizeof(py_string) + ((const py_string *)o)->len + 1;
    case PY_TUPLE:
    case PY_LIST:     return sizeof(py_seq);
    case PY_DICT:     return sizeof(py_dict);
    case PY_CODE:     return sizeof(py_code);
    case PY_FUNC:     return sizeof(py_func);
    case PY_CLASS:    return sizeof(py_class);
    case PY_INSTANCE: return sizeof(py_instance);
    case PY_METHOD:   return sizeof(py_method);
    case PY_NATIVE:   return sizeof(py_nativef);
    case PY_MODULE:   return sizeof(py_mod);
    default:          return sizeof(py_hostobj) + ((const py_hostobj *)o)->size;
    }
}

void *pyi_new(py_vm *vm, py_kind kind, size_t size)
{
    py_obj *o = pyi_mem(vm, NULL, 0, size);
    memset(o, 0, size);
    o->kind = (u8)kind;
    o->serial = ++vm->serial;
    o->next = vm->all;
    vm->all = o;
    return o;
}

static void free_obj(py_vm *vm, py_obj *o)
{
    if (o->kind == PY_TUPLE || o->kind == PY_LIST) {
        py_seq *q = (py_seq *)o;
        pyi_drop(vm, q->v, (size_t)q->cap * sizeof(py_val));
    } else if (o->kind == PY_DICT) {
        py_dict *d = (py_dict *)o;
        pyi_drop(vm, d->e, (size_t)d->cap * sizeof(py_entry));
        pyi_drop(vm, d->slot, d->slots * sizeof(i32));
    }
    pyi_drop(vm, o, size_of(o));
}

/* --- strings, tuples, lists --- */

py_string *pyi_str(py_vm *vm, const char *s, size_t len)
{
    if (len > 0x1000000) pyi_stop(vm, "stopped: a string of over 16 MB");
    py_string *o = pyi_new(vm, PY_STR, sizeof(py_string) + len + 1);
    o->len = (u32)len;
    if (s) memcpy(o->s, s, len);
    return o;
}

py_seq *pyi_seq(py_vm *vm, py_kind kind, const py_val *v, int n)
{
    py_seq *q = pyi_new(vm, kind, sizeof(py_seq));
    if (n > 0) {
        q->v = pyi_mem(vm, NULL, 0, (size_t)n * sizeof(py_val));
        q->cap = q->n = n;
        for (int i = 0; i < n; i++) q->v[i] = v ? v[i] : NONE;
    }
    return q;
}

void pyi_add(py_vm *vm, py_seq *q, py_val v)
{
    if (q->n == q->cap) {
        int cap = q->cap ? q->cap * 2 : 4;
        q->v = pyi_mem(vm, q->v, (size_t)q->cap * sizeof(py_val), (size_t)cap * sizeof(py_val));
        q->cap = cap;
    }
    q->v[q->n++] = v;
}

/* --- dictionaries: the entries in the order they came, and slots that find them --- */

py_dict *pyi_dict(py_vm *vm)
{
    return pyi_new(vm, PY_DICT, sizeof(py_dict));
}

bool pyi_hash(py_vm *vm, py_val k, u32 *hash)
{
    u32 h = 2166136261u;
    pyi_work(vm, 0);
    switch (k.kind) {
    case PY_STR: {
        py_string *s = STR(k);
        if (!s->hash) {
            pyi_work(vm, s->len);
            for (u32 i = 0; i < s->len; i++) h = (h ^ (u8)s->s[i]) * 16777619u;
            s->hash = h ? h : 1;
        }
        *hash = s->hash;
        return true;
    }
    case PY_FLOAT:
        if (k.u.f >= -2147483648.0 && k.u.f <= 2147483647.0 && k.u.f == floor(k.u.f)) {
            *hash = (u32)(i32)k.u.f * 2654435761u;      /* 1.0 is the key 1 */
        } else {
            u8 raw[sizeof(double)];
            memcpy(raw, &k.u.f, sizeof(raw));
            for (size_t i = 0; i < sizeof(raw); i++) h = (h ^ raw[i]) * 16777619u;
            *hash = h;
        }
        return true;
    case PY_INT:  *hash = (u32)k.u.i * 2654435761u; return true;
    case PY_NONE: *hash = 7; return true;
    case PY_NULL: py_raise(vm, "SystemError", "no value"); return false;
    case PY_TUPLE:
        if (vm->nesting >= PY_NESTING) { py_raise(vm, "RuntimeError", "nested too deep"); return false; }
        vm->nesting++;
        for (int i = 0; i < SEQ(k)->n; i++) {
            u32 one;
            if (!pyi_hash(vm, SEQ(k)->v[i], &one)) { vm->nesting--; return false; }
            h = (h ^ one) * 16777619u;
        }
        vm->nesting--;
        *hash = h;
        return true;
    case PY_LIST: case PY_DICT:
        py_raise(vm, "TypeError", "unhashable type");
        return false;
    case PY_HOST: {
        const py_hostobj *o = (const py_hostobj *)k.u.o;
        *hash = ((u32)o->id * 31u + (u32)o->more) * 2654435761u;
        return true;
    }
    default:
        *hash = k.u.o->serial * 2654435761u;
        return true;
    }
}

/* No code of a script runs in here, or it could change the dictionary that is looked
 * into. So an instance is the same key only as itself, whatever its __cmp__ says. */
static bool same_key(py_vm *vm, py_val a, py_val b)
{
    if (a.kind >= PY_STR && a.kind == b.kind && a.u.o == b.u.o) return true;
    if (a.kind == PY_TUPLE && b.kind == PY_TUPLE) {     /* hashed before: not nested deep */
        if (SEQ(a)->n != SEQ(b)->n) return false;
        for (int i = 0; i < SEQ(a)->n; i++) {
            pyi_work(vm, 0);
            if (!same_key(vm, SEQ(a)->v[i], SEQ(b)->v[i])) return false;
        }
        return true;
    }
    if (a.kind == PY_STR && b.kind == PY_STR) {
        if (STR(a)->len != STR(b)->len) return false;
        pyi_work(vm, STR(a)->len);
        return !memcmp(STR(a)->s, STR(b)->s, STR(a)->len);
    }
    if (a.kind == PY_INSTANCE || b.kind == PY_INSTANCE) return false;
    return py_equal(vm, a, b);
}

static int look(py_vm *vm, const py_dict *d, py_val key, u32 hash)
{
    if (!d->slots) return -1;
    for (u32 at = hash & (d->slots - 1);; at = (at + 1) & (d->slots - 1)) {
        i32 i = d->slot[at];
        if (i < 0) return -1;
        const py_entry *e = &d->e[i];
        pyi_work(vm, 0);
        if (e->key.kind == PY_NULL || e->hash != hash) continue;
        if (same_key(vm, e->key, key)) return i;
    }
}

py_val pyi_find(py_vm *vm, py_dict *d, py_val key)
{
    u32 hash;
    if (!pyi_hash(vm, key, &hash)) return NUL;
    int i = look(vm, d, key, hash);
    return i < 0 ? NUL : d->e[i].value;
}

static void make_slots(py_vm *vm, py_dict *d)
{
    u32 want = 8;
    while (want < (u32)(d->n + 1) * 3) want *= 2;
    d->slot = pyi_mem(vm, d->slot, d->slots * sizeof(i32), want * sizeof(i32));
    d->slots = want;
    int kept = 0;
    for (int i = 0; i < d->used; i++)
        if (d->e[i].key.kind) d->e[kept++] = d->e[i];
    d->used = kept;
    for (u32 i = 0; i < want; i++) d->slot[i] = -1;
    for (int i = 0; i < kept; i++) {
        u32 at = d->e[i].hash & (want - 1);
        while (d->slot[at] >= 0) at = (at + 1) & (want - 1);
        d->slot[at] = i;
    }
}

bool pyi_put(py_vm *vm, py_dict *d, py_val key, py_val value)
{
    u32 hash;
    if (!pyi_hash(vm, key, &hash)) return false;
    int i = look(vm, d, key, hash);
    if (i >= 0) { d->e[i].value = value; return true; }
    if (d->used == d->cap) {
        int cap = d->cap ? d->cap * 2 : 8;
        d->e = pyi_mem(vm, d->e, (size_t)d->cap * sizeof(py_entry), (size_t)cap * sizeof(py_entry));
        d->cap = cap;
    }
    if ((u32)(d->used + 1) * 3 > d->slots * 2) make_slots(vm, d);
    d->e[d->used] = (py_entry){ .key = key, .value = value, .hash = hash };
    u32 at = hash & (d->slots - 1);
    while (d->slot[at] >= 0) at = (at + 1) & (d->slots - 1);
    d->slot[at] = d->used++;
    d->n++;
    return true;
}

bool pyi_del(py_vm *vm, py_dict *d, py_val key)
{
    u32 hash;
    if (!pyi_hash(vm, key, &hash)) return false;
    int i = look(vm, d, key, hash);
    if (i < 0) return false;
    d->e[i].key = d->e[i].value = NUL;          /* its slot stays taken until the next make */
    d->n--;
    return true;
}

py_val pyi_named(py_vm *vm, py_dict *d, const char *name)
{
    size_t len = strlen(name);
    u32 h = 2166136261u;
    if (!d->slots) return NUL;
    for (size_t i = 0; i < len; i++) h = (h ^ (u8)name[i]) * 16777619u;
    if (!h) h = 1;
    for (u32 at = h & (d->slots - 1); d->slot[at] >= 0; at = (at + 1) & (d->slots - 1)) {
        const py_entry *e = &d->e[d->slot[at]];
        pyi_work(vm, 0);
        if (e->key.kind == PY_STR && e->hash == h && STR(e->key)->len == len &&
            !memcmp(STR(e->key)->s, name, len)) return e->value;
    }
    return NUL;
}

void pyi_name(py_vm *vm, py_dict *d, const char *name, py_val value)
{
    pyi_put(vm, d, py_str(vm, name), value);
}

/* --- giving back what nobody holds. Only between calls from outside, so that nothing in
 * the middle of a script has to say what it holds --- */

enum { LASTS = 2 };                             /* a mark that stays */

static void grey(py_vm *vm, py_obj *o)
{
    if (!o || o->mark) return;
    o->mark = 1;
    if (vm->greys == vm->grey_cap) {
        int cap = vm->grey_cap ? vm->grey_cap * 2 : 256;
        py_obj **more = realloc(vm->grey, (size_t)cap * sizeof(*more));
        if (!more) { fprintf(stderr, "script runner: no memory left\n"); abort(); }
        vm->grey = more;
        vm->grey_cap = cap;
    }
    vm->grey[vm->greys++] = o;
}

static void grey_val(py_vm *vm, py_val v)
{
    if (v.kind >= PY_STR) grey(vm, v.u.o);
}

static void look_into(py_vm *vm, py_obj *o)
{
    switch (o->kind) {
    case PY_TUPLE: case PY_LIST:
        for (int i = 0; i < ((py_seq *)o)->n; i++) grey_val(vm, ((py_seq *)o)->v[i]);
        break;
    case PY_DICT:
        for (int i = 0; i < ((py_dict *)o)->used; i++) {
            grey_val(vm, ((py_dict *)o)->e[i].key);
            grey_val(vm, ((py_dict *)o)->e[i].value);
        }
        break;
    case PY_CODE: {
        py_code *c = (py_code *)o;
        grey(vm, &c->code->h); grey(vm, &c->file->h); grey(vm, &c->name->h);
        grey(vm, &c->consts->h); grey(vm, &c->names->h); grey(vm, &c->vars->h);
        break;
    }
    case PY_FUNC: {
        py_func *f = (py_func *)o;
        grey(vm, &f->code->h); grey(vm, &f->globals->h);
        if (f->defaults) grey(vm, &f->defaults->h);
        grey_val(vm, f->doc);
        break;
    }
    case PY_CLASS:
        grey(vm, &((py_class *)o)->name->h);
        grey(vm, &((py_class *)o)->bases->h);
        grey(vm, &((py_class *)o)->dict->h);
        break;
    case PY_INSTANCE:
        grey(vm, &((py_instance *)o)->cls->h);
        grey(vm, &((py_instance *)o)->dict->h);
        break;
    case PY_METHOD:
        grey(vm, &((py_method *)o)->func->h);
        grey(vm, &((py_method *)o)->cls->h);
        grey_val(vm, ((py_method *)o)->self);
        break;
    case PY_NATIVE: grey_val(vm, ((py_nativef *)o)->self); break;
    case PY_HOST: grey_val(vm, ((py_hostobj *)o)->tied); break;
    case PY_MODULE:
        grey(vm, &((py_mod *)o)->name->h);
        grey(vm, &((py_mod *)o)->dict->h);
        break;
    default: break;
    }
}

void py_watch(py_vm *vm, void (*holds)(py_vm *vm), void (*gone)(py_val v))
{
    vm->holds = holds;
    vm->gone = gone;
}
void py_hold(py_vm *vm, py_val value) { grey_val(vm, value); }

void pyi_collect(py_vm *vm, py_val result)
{
    if (vm->bytes < vm->collect_at || (vm->later && vm->bytes < vm->host.memory / 2)) return;
    grey(vm, &vm->modules->h);
    grey(vm, &vm->builtins->h);
    grey(vm, &vm->kept->h);
    grey_val(vm, result);
    grey_val(vm, vm->exc);
    grey_val(vm, vm->exc_value);
    if (vm->holds) vm->holds(vm);
    while (vm->greys) look_into(vm, vm->grey[--vm->greys]);
    for (py_obj **at = &vm->all; *at;) {
        py_obj *o = *at;
        if (o->mark) { o->mark = 0; at = &o->next; continue; }
        *at = o->next;
        if (vm->gone && o->kind == PY_HOST && ((py_hostobj *)o)->size) vm->gone(OBJ(PY_HOST, o));
        free_obj(vm, o);
    }
    size_t more = vm->bytes / 2;
    if (vm->lasting && more > 1024 * 1024) more = 1024 * 1024;      /* in play: often and short */
    vm->collect_at = vm->bytes + more + 256 * 1024;
}

/* Text, code, and tuples of nothing else never change, so none of them can come to hold
 * something newer: what is there of them now is kept for good and not looked into again. */
static bool lasts(const py_obj *o)
{
    if (o->kind == PY_STR) return true;
    if (o->kind == PY_CODE) {
        const py_code *c = (const py_code *)o;
        return c->code->h.mark == LASTS && c->file->h.mark == LASTS && c->name->h.mark == LASTS &&
               c->consts->h.mark == LASTS && c->names->h.mark == LASTS && c->vars->h.mark == LASTS;
    }
    if (o->kind != PY_TUPLE) return false;
    for (int i = 0; i < ((const py_seq *)o)->n; i++) {
        const py_val v = ((const py_seq *)o)->v[i];
        if (v.kind >= PY_STR && v.u.o->mark != LASTS) return false;
    }
    return true;
}

void py_settle(py_vm *vm)
{
    if (vm->inside) return;
    vm->collect_at = 0;
    pyi_collect(vm, NUL);
    bool more = true;
    for (int deep = 0; more && deep < 20; deep++) {     /* what they hold first, then they */
        more = false;
        for (py_obj **at = &vm->all; *at;) {
            py_obj *o = *at;
            if (!lasts(o)) { at = &o->next; continue; }
            *at = o->next;
            o->mark = LASTS;
            o->next = vm->lasting;
            vm->lasting = o;
            more = true;
        }
    }
    vm->collect_at = 0;                         /* and from now on as in play */
    pyi_collect(vm, NUL);
}

void pyi_free_files(py_vm *vm)
{
    for (int i = 0; i < 2; i++) { free(vm->file[i]); vm->file[i] = NULL; }
    pyi_drop(vm, vm->scratch, vm->scratch_size);
    vm->scratch = NULL;
    vm->scratch_size = 0;
}

void pyi_free_all(py_vm *vm)
{
    pyi_free_files(vm);
    while (vm->all) {
        py_obj *o = vm->all;
        vm->all = o->next;
        free_obj(vm, o);
    }
    while (vm->lasting) {
        py_obj *o = vm->lasting;
        vm->lasting = o->next;
        free_obj(vm, o);
    }
    free(vm->grey);
    for (size_t k = 0; k < sizeof(vm->pile) / sizeof(vm->pile[0]); k++) {
        while (vm->pile[k]) {
            void *p = vm->pile[k];
            memcpy(&vm->pile[k], p, sizeof(void *));
            free(p);
        }
    }
}

/* --- comparing and showing --- */

const char *pyi_kind(py_val v)
{
    static const char *const NAMES[] = { "null", "None", "int", "float", "string", "tuple",
        "list", "dictionary", "code", "function", "class", "instance", "instance method",
        "builtin_function_or_method", "module", "" };
    return v.kind == PY_HOST ? ((const py_hostobj *)v.u.o)->type->name : NAMES[v.kind];
}

static int sign(double d) { return d < 0 ? -1 : d > 0; }

/* The smallest key whose value in the other dictionary is another, or that is not there. */
static py_entry first_other(py_vm *vm, const py_dict *d, py_dict *other)
{
    py_entry least = { .key = NUL, .value = NUL };
    for (int i = 0; !vm->exc.kind && i < d->used; i++) {
        const py_entry e = d->e[i];             /* comparing can run code that changes it */
        if (!e.key.kind || (least.key.kind && pyi_cmp(vm, e.key, least.key) > 0)) continue;
        py_val o = pyi_find(vm, other, e.key);
        if (!o.kind || pyi_cmp(vm, e.value, o) != 0) least = e;
    }
    return least;
}

int pyi_cmp(py_vm *vm, py_val a, py_val b)
{
    pyi_work(vm, a.kind == PY_STR ? STR(a)->len : 0);
    if (a.kind == PY_INSTANCE || b.kind == PY_INSTANCE) {
        if (a.kind == b.kind && a.u.o == b.u.o) return 0;
        for (int turn = 0; turn < 2; turn++) {
            py_val self = turn ? b : a, other = turn ? a : b;
            if (self.kind != PY_INSTANCE ||
                !pyi_in_class(vm, INST(self)->cls, py_str(vm, "__cmp__")).kind) continue;
            py_val r = pyi_apply(vm, pyi_attr(vm, self, py_str(vm, "__cmp__")), &other, 1, NULL, 0);
            if (!r.kind) return 0;
            return (int)sign(py_number(r, 0)) * (turn ? -1 : 1);
        }
    }
    if ((a.kind == PY_INT || a.kind == PY_FLOAT) && (b.kind == PY_INT || b.kind == PY_FLOAT)) {
        if (a.kind == PY_INT && b.kind == PY_INT) return (a.u.i > b.u.i) - (a.u.i < b.u.i);
        double x = py_number(a, 0), y = py_number(b, 0);
        return (x > y) - (x < y);
    }
    if (a.kind != b.kind) {
        int d = strcmp(pyi_kind(a), pyi_kind(b));       /* as 1.5: by the kind's name */
        return d ? (d > 0) - (d < 0) : (a.kind > b.kind) - (a.kind < b.kind);
    }
    switch (a.kind) {
    case PY_NONE: return 0;
    case PY_STR: {
        u32 la = STR(a)->len, lb = STR(b)->len;
        int d = memcmp(STR(a)->s, STR(b)->s, la < lb ? la : lb);
        return d ? (d > 0) - (d < 0) : (la > lb) - (la < lb);
    }
    case PY_TUPLE: case PY_LIST: {
        if (a.u.o == b.u.o) return 0;
        if (vm->nesting >= PY_NESTING) { py_raise(vm, "RuntimeError", "nested too deep"); return 0; }
        vm->nesting++;
        int d = 0;
        for (int i = 0; !d && !vm->exc.kind && i < SEQ(a)->n && i < SEQ(b)->n; i++)
            d = pyi_cmp(vm, SEQ(a)->v[i], SEQ(b)->v[i]);
        vm->nesting--;
        return d ? d : (SEQ(a)->n > SEQ(b)->n) - (SEQ(a)->n < SEQ(b)->n);
    }
    case PY_DICT: {
        py_dict *x = DICT(a), *y = DICT(b);
        if (x == y) return 0;
        if (x->n != y->n) return x->n < y->n ? -1 : 1;
        pyi_work(vm, (size_t)x->used * sizeof(py_entry));
        if (vm->nesting >= PY_NESTING) { py_raise(vm, "RuntimeError", "nested too deep"); return 0; }
        vm->nesting++;
        int d = 0;
        const py_entry p = first_other(vm, x, y);
        if (p.key.kind && !vm->exc.kind) {
            const py_entry q = first_other(vm, y, x);
            d = !q.key.kind ? 1 : pyi_cmp(vm, p.key, q.key);
            if (!d && q.key.kind) d = pyi_cmp(vm, p.value, q.value);
        }
        vm->nesting--;
        return d;
    }
    case PY_HOST: {
        const py_hostobj *x = (const py_hostobj *)a.u.o, *y = (const py_hostobj *)b.u.o;
        if (x->type != y->type) {
            int d = strcmp(x->type->name, y->type->name);
            return d < 0 ? -1 : 1;
        }
        if (x->id != y->id) return x->id < y->id ? -1 : 1;
        return (x->more > y->more) - (x->more < y->more);
    }
    case PY_METHOD: {
        const py_method *x = (const py_method *)a.u.o, *y = (const py_method *)b.u.o;
        if (x->func == y->func && x->self.kind == y->self.kind &&
            (!x->self.kind || x->self.u.o == y->self.u.o)) return 0;
        return a.u.o->serial < b.u.o->serial ? -1 : 1;
    }
    default: return (a.u.o->serial > b.u.o->serial) - (a.u.o->serial < b.u.o->serial);
    }
}

bool py_equal(py_vm *vm, py_val a, py_val b) { return pyi_cmp(vm, a, b) == 0; }

bool py_true(py_vm *vm, py_val v)
{
    switch (v.kind) {
    case PY_NULL: case PY_NONE: return false;
    case PY_INT:   return v.u.i != 0;
    case PY_FLOAT: return v.u.f != 0;
    case PY_STR:   return STR(v)->len != 0;
    case PY_TUPLE: case PY_LIST: return SEQ(v)->n != 0;
    case PY_DICT:  return DICT(v)->n != 0;
    case PY_INSTANCE: {
        static const char *const ASK[] = { "__nonzero__", "__len__" };
        for (int i = 0; i < 2; i++) {
            py_val name = py_str(vm, ASK[i]);
            if (!pyi_in_class(vm, INST(v)->cls, name).kind) continue;
            py_val r = pyi_apply(vm, pyi_attr(vm, v, name), NULL, 0, NULL, 0);
            if (r.kind && r.kind != PY_INT) py_raise(vm, "TypeError", "%s should return an int", ASK[i]);
            return r.kind == PY_INT && r.u.i != 0;
        }
        return true;
    }
    default: return true;
    }
}

typedef struct { char *s; size_t n, cap; } text;

static void put(py_vm *vm, text *t, const char *s, size_t n)
{
    if (t->n + n > t->cap) {
        size_t cap = (t->n + n) * 2 + 32;
        py_string *bigger = pyi_str(vm, NULL, cap); /* a script's own, given back like one */
        if (t->n) memcpy(bigger->s, t->s, t->n);
        t->s = bigger->s;
        t->cap = cap;
    }
    if (n) memcpy(t->s + t->n, s, n);
    t->n += n;
}

static void puts_to(py_vm *vm, text *t, const char *s) { put(vm, t, s, strlen(s)); }

static bool show(py_vm *vm, text *t, py_val v, bool plain)
{
    char buf[128];
    pyi_work(vm, 0);
    if (vm->nesting >= PY_NESTING) { py_raise(vm, "RuntimeError", "nested too deep"); return false; }
    switch (v.kind) {
    case PY_NULL: return false;
    case PY_NONE: puts_to(vm, t, "None"); return true;
    case PY_INT:  pyi_work(vm, 256); snprintf(buf, sizeof(buf), "%d", (int)v.u.i); puts_to(vm, t, buf); return true;
    case PY_FLOAT:
        pyi_work(vm, 1280);
        snprintf(buf, sizeof(buf), "%.12g", v.u.f);     /* 1.5 shows a float so both ways */
        puts_to(vm, t, buf);
        if (!strpbrk(buf, ".eEnN")) puts_to(vm, t, ".0");
        return true;
    case PY_STR: {
        if (plain) { put(vm, t, STR(v)->s, STR(v)->len); return true; }
        const char quote = memchr(STR(v)->s, '\'', STR(v)->len) &&
                           !memchr(STR(v)->s, '"', STR(v)->len) ? '"' : '\'';
        put(vm, t, &quote, 1);
        pyi_work(vm, (size_t)STR(v)->len * 32);
        for (u32 i = 0; i < STR(v)->len; i++) {
            u8 c = (u8)STR(v)->s[i];
            if (c == (u8)quote || c == '\\') snprintf(buf, sizeof(buf), "\\%c", c);
            else if (c == '\n') snprintf(buf, sizeof(buf), "\\n");
            else if (c < ' ' || c >= 0x7f) snprintf(buf, sizeof(buf), "\\%03o", c);
            else snprintf(buf, sizeof(buf), "%c", c);
            puts_to(vm, t, buf);
        }
        put(vm, t, &quote, 1);
        return true;
    }
    case PY_TUPLE: case PY_LIST: {
        bool tuple = v.kind == PY_TUPLE;
        puts_to(vm, t, tuple ? "(" : "[");
        vm->nesting++;
        for (int i = 0; i < SEQ(v)->n; i++) {
            if (i) puts_to(vm, t, ", ");
            if (!show(vm, t, SEQ(v)->v[i], false)) { vm->nesting--; return false; }
        }
        vm->nesting--;
        puts_to(vm, t, tuple ? SEQ(v)->n == 1 ? ",)" : ")" : "]");
        return true;
    }
    case PY_DICT: {
        bool first = true;
        pyi_work(vm, (size_t)DICT(v)->used * sizeof(py_entry));
        puts_to(vm, t, "{");
        vm->nesting++;
        for (int i = 0; i < DICT(v)->used; i++) {
            /* Both now: showing the key can run code that takes them out. */
            const py_val key = DICT(v)->e[i].key, value = DICT(v)->e[i].value;
            if (!key.kind) continue;
            if (!first) puts_to(vm, t, ", ");
            first = false;
            bool ok = show(vm, t, key, false);
            puts_to(vm, t, ": ");
            if (!ok || !show(vm, t, value, false)) {
                vm->nesting--;
                return false;
            }
        }
        vm->nesting--;
        puts_to(vm, t, "}");
        return true;
    }
    case PY_INSTANCE: {
        static const char *const ASK[] = { "__str__", "__repr__" };
        for (int i = plain ? 0 : 1; i < 2; i++) {
            py_val name = py_str(vm, ASK[i]);
            if (!pyi_in_class(vm, INST(v)->cls, name).kind) continue;
            py_val r = pyi_apply(vm, pyi_attr(vm, v, name), NULL, 0, NULL, 0);
            if (r.kind != PY_STR) {
                if (r.kind) py_raise(vm, "TypeError", "%s returned non-string", ASK[i]);
                return false;
            }
            put(vm, t, STR(r)->s, STR(r)->len);
            return true;
        }
        snprintf(buf, sizeof(buf), "<%.80s instance>", INST(v)->cls->name->s);
        break;
    }
    case PY_CLASS:  snprintf(buf, sizeof(buf), "<class %.80s>", CLS(v)->name->s); break;
    case PY_FUNC:   snprintf(buf, sizeof(buf), "<function %.80s>", FUNC(v)->code->name->s); break;
    case PY_MODULE: snprintf(buf, sizeof(buf), "<module '%.80s'>", MOD(v)->name->s); break;
    default:        snprintf(buf, sizeof(buf), "<%.80s>", pyi_kind(v)); break;
    }
    puts_to(vm, t, buf);
    return true;
}

py_string *pyi_repr(py_vm *vm, py_val v, bool plain)
{
    if (plain && v.kind == PY_STR) return STR(v);
    text t = { 0 };
    return show(vm, &t, v, plain) ? pyi_str(vm, t.s, t.n) : NULL;
}

/* --- values for the host --- */

py_val py_none(void) { return NONE; }
py_val py_int(i32 i) { return (py_val){ .kind = PY_INT, .u.i = i }; }
py_val py_float(double f) { return (py_val){ .kind = PY_FLOAT, .u.f = f }; }
py_val py_strn(py_vm *vm, const char *s, size_t len) { return OBJ(PY_STR, pyi_str(vm, s, len)); }
py_val py_str(py_vm *vm, const char *s) { return py_strn(vm, s, strlen(s)); }
py_val py_tuple(py_vm *vm, const py_val *v, int n) { return OBJ(PY_TUPLE, pyi_seq(vm, PY_TUPLE, v, n)); }
py_val py_list(py_vm *vm, const py_val *v, int n) { return OBJ(PY_LIST, pyi_seq(vm, PY_LIST, v, n)); }

py_val py_native(py_vm *vm, const char *name, py_fn fn, py_val self)
{
    py_nativef *f = pyi_new(vm, PY_NATIVE, sizeof(*f));
    f->name = name;
    f->fn = fn;
    f->self = self;
    f->named = false;
    return OBJ(PY_NATIVE, f);
}

py_val py_native_named(py_vm *vm, const char *name, py_fn fn, py_val self)
{
    py_val v = py_native(vm, name, fn, self);
    ((py_nativef *)v.u.o)->named = true;
    return v;
}

py_val py_host_obj(py_vm *vm, const py_type *type, i32 id, i32 more)
{
    py_hostobj *o = pyi_new(vm, PY_HOST, sizeof(*o));
    o->type = type;
    o->id = id;
    o->more = more;
    return OBJ(PY_HOST, o);
}

py_val py_host_data(py_vm *vm, const py_type *type, const void *data, size_t size)
{
    py_hostobj *o = pyi_new(vm, PY_HOST, sizeof(*o) + size);
    o->size = (u32)size;
    o->type = type;
    o->id = (i32)o->h.serial;
    memcpy(o->data, data, size);
    return OBJ(PY_HOST, o);
}
void *py_data(py_val v, const py_type *type)
{
    return py_host_type(v) == type && ((py_hostobj *)v.u.o)->size ? ((py_hostobj *)v.u.o)->data : NULL;
}

void py_tie(py_val v, py_val other) { if (v.kind == PY_HOST) ((py_hostobj *)v.u.o)->tied = other; }
py_val py_tied(py_val v) { return v.kind == PY_HOST && ((py_hostobj *)v.u.o)->tied.kind ? ((py_hostobj *)v.u.o)->tied : NONE; }
bool py_same(py_val a, py_val b)
{
    if (a.kind == PY_HOST && b.kind == PY_HOST) {
        const py_hostobj *x = (const py_hostobj *)a.u.o, *y = (const py_hostobj *)b.u.o;
        return x->type == y->type && x->id == y->id && x->more == y->more;
    }
    if (a.kind != b.kind) return false;
    return a.kind == PY_INT ? a.u.i == b.u.i : a.kind == PY_FLOAT ? a.u.f == b.u.f
         : a.kind >= PY_STR ? a.u.o == b.u.o : true;
}
bool py_has(py_val instance, py_val v)
{
    const py_dict *d = instance.kind == PY_INSTANCE ? INST(instance)->dict : NULL;
    for (int i = 0; d && i < d->used; i++) if (d->e[i].key.kind && py_same(d->e[i].value, v)) return true;
    return false;
}
bool py_there(py_vm *vm, py_val instance, const char *name, py_val *v)
{
    if (instance.kind != PY_INSTANCE) return false;
    const py_val key = py_str(vm, name);
    if (!pyi_find(vm, INST(instance)->dict, key).kind && !pyi_in_class(vm, INST(instance)->cls, key).kind)
        return false;
    *v = pyi_attr(vm, instance, key);
    return v->kind != PY_NULL;
}

bool py_put(py_vm *vm, py_val instance, const char *name, py_val v)
{
    return pyi_set_attr(vm, instance, py_str(vm, name), v);
}
const char *py_class_name(py_val v) { return v.kind == PY_INSTANCE ? INST(v)->cls->name->s : ""; }
const py_type *py_host_type(py_val v) { return v.kind == PY_HOST ? ((py_hostobj *)v.u.o)->type : NULL; }
i32 py_host_id(py_val v) { return v.kind == PY_HOST ? ((py_hostobj *)v.u.o)->id : 0; }
i32 py_host_more(py_val v) { return v.kind == PY_HOST ? ((py_hostobj *)v.u.o)->more : 0; }
const char *py_text(py_val v) { return v.kind == PY_STR ? STR(v)->s : ""; }
void py_append(py_vm *vm, py_val list, py_val v) { if (list.kind == PY_LIST) pyi_add(vm, SEQ(list), v); }
void py_cut(py_val list, int from)
{
    if (list.kind == PY_LIST && from >= 0 && from < SEQ(list)->n) SEQ(list)->n = from;
}
void py_cut_one(py_val list, int i)
{
    if (list.kind != PY_LIST || i < 0 || i >= SEQ(list)->n) return;
    SEQ(list)->n--;
    memmove(&SEQ(list)->v[i], &SEQ(list)->v[i + 1], (size_t)(SEQ(list)->n - i) * sizeof(py_val));
}
int py_len(py_val v) { return IS_SEQ(v) ? SEQ(v)->n : 0; }
py_val py_at(py_val v, int i) { return i >= 0 && i < py_len(v) ? SEQ(v)->v[i] : NONE; }

double py_number(py_val v, double otherwise)
{
    return v.kind == PY_INT ? v.u.i : v.kind == PY_FLOAT ? v.u.f : otherwise;
}

void py_budget(py_vm *vm, u32 steps) { vm->step_limit = steps; }
void *py_ctx(const py_vm *vm) { return vm->host.ctx; }
size_t py_memory(const py_vm *vm) { return vm->bytes; }
u32 py_steps(const py_vm *vm) { return vm->steps; }
const char *py_error(const py_vm *vm) { return vm->error; }

py_val py_pairs(py_vm *vm, const py_val *v, int n)
{
    py_dict *d = pyi_dict(vm);
    for (int i = 0; i < n; i++) if (!pyi_put(vm, d, v[2 * i], v[2 * i + 1])) return (py_val){ .kind = PY_NULL };
    return OBJ(PY_DICT, d);
}
