#include "pyint.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* What scripts find ready: the built-in names, and the modules string, math and nt. No
 * eval, exec, open or compile, and nothing that tells where in memory a thing is. */

#define FN(name) static py_val name(py_vm *vm, py_val self, const py_val *arg, int n)
#define ARGS(least, most) \
    do { (void)self; (void)arg; \
         if (n < (least) || n > (most)) return py_raise(vm, "TypeError", "wrong number of arguments"); \
    } while (0)
#define WANT(i, k) \
    do { if (arg[i].kind != (k)) return py_raise(vm, "TypeError", "argument %d must not be a %.60s", \
                                                 (i) + 1, pyi_kind(arg[i])); } while (0)
#define NUMBER(i) \
    do { if (arg[i].kind != PY_INT && arg[i].kind != PY_FLOAT) \
         return py_raise(vm, "TypeError", "argument %d must be a number", (i) + 1); } while (0)

/* --- % --- */

py_val pyi_format(py_vm *vm, py_val fmt, py_val args)
{
    const char *p = STR(fmt)->s, *end = p + STR(fmt)->len;
    pyi_work(vm, STR(fmt)->len);
    py_seq *out = pyi_seq(vm, PY_LIST, NULL, 0);        /* its pieces */
    int next = 0;
    size_t total = 0;
    while (p < end) {
        const char *q = memchr(p, '%', (size_t)(end - p));
        if (!q) q = end;
        if (q > p) pyi_add(vm, out, py_strn(vm, p, (size_t)(q - p)));
        p = q;
        if (p == end) break;
        p++;
        py_val v = NUL;
        if (p < end && *p == '(') {
            const char *close = memchr(p, ')', (size_t)(end - p));
            if (!close || args.kind != PY_DICT) return py_raise(vm, "TypeError", "format requires a mapping");
            v = pyi_item(vm, args, py_strn(vm, p + 1, (size_t)(close - p - 1)));
            if (!v.kind) return NUL;
            p = close + 1;
        }
        char spec[32] = "%";
        int at = 1, width[2] = { -1, -1 };
        while (p < end && strchr("-+ #0", *p) && *p && at < 6) spec[at++] = *p++;
        for (int part = 0; part < 2; part++) {
            if (part) { if (p >= end || *p != '.') break; p++; width[1] = 0; }
            if (p < end && *p == '*') {
                py_val w = args.kind == PY_TUPLE ? py_at(args, next++) : NUL;
                if (w.kind != PY_INT) return py_raise(vm, "TypeError", "* wants int");
                width[part] = w.u.i < 0 ? 0 : w.u.i;    /* as in 1.5: not to the left */
                p++;
            }
            while (p < end && isdigit((unsigned char)*p) && width[part] < 10000)
                width[part] = (width[part] < 0 ? 0 : width[part]) * 10 + (*p++ - '0');
            if (width[part] > 1000)
                return py_raise(vm, "ValueError", "a width of over 1000");
        }
        if (width[0] > 0) at += snprintf(spec + at, sizeof(spec) - (size_t)at, "%d", width[0]);
        while (p < end && (*p == 'l' || *p == 'h' || *p == 'L')) p++;
        if (p >= end) return py_raise(vm, "ValueError", "incomplete format");
        char kind = *p++, buf[1500];
        if (kind == '%') { pyi_add(vm, out, py_str(vm, "%")); continue; }
        if (!v.kind) {
            if (args.kind == PY_TUPLE) {
                if (next >= SEQ(args)->n) return py_raise(vm, "TypeError", "not enough arguments for format string");
                v = SEQ(args)->v[next++];
            } else {
                if (next++) return py_raise(vm, "TypeError", "not enough arguments for format string");
                v = args;
            }
        }
        if (width[1] >= 0 && kind != 'c') at += snprintf(spec + at, sizeof(spec) - (size_t)at, ".%d", width[1]);
        switch (kind) {
        case 's': case 'r': case 'c': {
            py_string *s;
            if (kind == 'c') {
                if (v.kind == PY_STR && STR(v)->len == 1) v = py_int((u8)STR(v)->s[0]);
                if (v.kind != PY_INT) return py_raise(vm, "TypeError", "%%c requires int or char");
                buf[0] = (char)v.u.i;
                s = pyi_str(vm, buf, 1);
            } else s = pyi_repr(vm, v, kind == 's');
            if (!s) return NUL;
            size_t len = kind != 'c' && width[1] >= 0 && (u32)width[1] < s->len ? (size_t)width[1] : s->len;
            size_t wide = width[0] < 0 ? 0 : (size_t)width[0];
            py_string *t = pyi_str(vm, NULL, wide > len ? wide : len);
            bool left = memchr(spec, '-', 6) != NULL;
            memset(t->s, ' ', t->len);
            memcpy(t->s + (left ? 0 : t->len - len), s->s, len);
            pyi_add(vm, out, OBJ(PY_STR, t));
            continue;
        }
        case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': {
            double d = py_number(v, NAN);
            if (!(d >= -2147483648.0 && d <= 4294967295.0))
                return py_raise(vm, "TypeError", "an int is required");
            spec[at++] = kind;
            spec[at] = '\0';
            if (kind == 'd' || kind == 'i') {
                if (d > 2147483647.0) return py_raise(vm, "OverflowError", "too large for an int");
                snprintf(buf, sizeof(buf), spec, (int)d);
            } else {
                snprintf(buf, sizeof(buf), spec, d < 0 ? (unsigned)(int)d : (unsigned)d);
            }
            break;
        }
        case 'e': case 'E': case 'f': case 'g': case 'G':
            if (v.kind != PY_INT && v.kind != PY_FLOAT) return py_raise(vm, "TypeError", "a float is required");
            if (fabs(py_number(v, 0)) > 1e50 && kind == 'f') kind = 'g';
            spec[at++] = kind;
            spec[at] = '\0';
            pyi_work(vm, 1280);
            snprintf(buf, sizeof(buf), spec, py_number(v, 0));
            break;
        default: return py_raise(vm, "ValueError", "unsupported format character");
        }
        pyi_add(vm, out, py_str(vm, buf));
    }
    if (args.kind == PY_TUPLE ? next < SEQ(args)->n : !next && args.kind != PY_DICT)
        return py_raise(vm, "TypeError", "not all arguments converted");
    for (int i = 0; i < out->n; i++) total += STR(out->v[i])->len;
    py_string *s = pyi_str(vm, NULL, total);
    total = 0;
    for (int i = 0; i < out->n; i++) {
        memcpy(s->s + total, STR(out->v[i])->s, STR(out->v[i])->len);
        total += STR(out->v[i])->len;
    }
    return OBJ(PY_STR, s);
}

/* --- lists and dictionaries --- */

/* What a list's method is given: several are one tuple in 1.5, and a mod counts on it. */
static py_val together(py_vm *vm, const py_val *arg, int n) { return n == 1 ? arg[0] : py_tuple(vm, arg, n); }

FN(list_append) { ARGS(1, 255); pyi_add(vm, SEQ(self), together(vm, arg, n)); return NONE; }

static py_val insert(py_vm *vm, py_seq *l, i32 at, py_val v)
{
    if (at < 0) at = 0;                         /* 1.5 counts no place from the end here */
    if (at > l->n) at = l->n;
    pyi_add(vm, l, v);
    pyi_work(vm, (size_t)(l->n - at) * sizeof(py_val));
    memmove(l->v + at + 1, l->v + at, (size_t)(l->n - 1 - at) * sizeof(py_val));
    l->v[at] = v;
    return NONE;
}

FN(list_insert) { ARGS(2, 2); WANT(0, PY_INT); return insert(vm, SEQ(self), arg[0].u.i, arg[1]); }

static int place_of(py_vm *vm, py_val list, py_val v)
{
    for (int i = 0; i < SEQ(list)->n; i++) {
        bool same = py_equal(vm, SEQ(list)->v[i], v);
        if (vm->exc.kind) return -1;
        if (same) return i;
    }
    py_raise(vm, "ValueError", "x not in list");
    return -1;
}

static py_val taken_out(py_vm *vm, py_seq *l, int at)
{
    if (at < 0 || at >= l->n) return py_raise(vm, "IndexError", "pop index out of range");
    py_val v = l->v[at];
    pyi_work(vm, (size_t)(l->n - at) * sizeof(py_val));
    memmove(l->v + at, l->v + at + 1, (size_t)(l->n - at - 1) * sizeof(py_val));
    l->n--;
    return v;
}

FN(list_index) { ARGS(1, 255); int i = place_of(vm, self, together(vm, arg, n)); return i < 0 ? NUL : py_int(i); }
FN(list_remove)
{
    ARGS(1, 255);
    int i = place_of(vm, self, together(vm, arg, n));
    return i < 0 || !taken_out(vm, SEQ(self), i).kind ? NUL : NONE;
}
FN(list_pop)
{
    ARGS(0, 1);
    if (n) WANT(0, PY_INT);
    int at = n ? arg[0].u.i : -1;
    if (at < 0 && at >= -SEQ(self)->n) at += SEQ(self)->n;
    return taken_out(vm, SEQ(self), at);
}
FN(list_count)
{
    ARGS(1, 1);
    int c = 0;
    for (int i = 0; i < SEQ(self)->n && !vm->exc.kind; i++) c += py_equal(vm, SEQ(self)->v[i], arg[0]);
    return vm->exc.kind ? NUL : py_int(c);
}
FN(list_extend)
{
    ARGS(1, 1);
    WANT(0, PY_LIST);
    /* paid for here: a list that has the room already costs nothing to add to */
    pyi_work(vm, (size_t)SEQ(arg[0])->n * sizeof(py_val));
    for (int i = 0, k = SEQ(arg[0])->n; i < k; i++) pyi_add(vm, SEQ(self), SEQ(arg[0])->v[i]);
    return NONE;
}
FN(list_reverse)
{
    ARGS(0, 0);
    py_seq *l = SEQ(self);
    pyi_work(vm, (size_t)l->n * sizeof(py_val));
    for (int a = 0, b = l->n - 1; a < b; a++, b--) { py_val t = l->v[a]; l->v[a] = l->v[b]; l->v[b] = t; }
    return NONE;
}

/* Sorted beside the list, which the comparing script may change meanwhile. */
FN(list_sort)
{
    ARGS(0, 1);
    int count = SEQ(self)->n;
    py_seq *a = pyi_seq(vm, PY_LIST, SEQ(self)->v, count), *b = pyi_seq(vm, PY_LIST, NULL, count);
    for (int run = 1; run < count; run = run > count / 2 ? count : run * 2) {
        for (int from = 0; from < count; from += 2 * run) {
            int mid = from + run < count ? from + run : count;
            int end = mid + run < count ? mid + run : count, x = from, y = mid;
            for (int k = from; k < end; k++) {
                bool second = x >= mid;
                if (!second && y < end) {
                    if (n) {
                        py_val two[2] = { a->v[y], a->v[x] }, r = py_apply(vm, arg[0], two, 2);
                        if (!r.kind) return NUL;
                        if (r.kind != PY_INT) return py_raise(vm, "TypeError", "comparison function should return int");
                        second = r.u.i < 0;
                    } else {
                        second = pyi_cmp(vm, a->v[y], a->v[x]) < 0;
                        if (vm->exc.kind) return NUL;
                    }
                }
                b->v[k] = a->v[second ? y++ : x++];
            }
            if (count - from <= 2 * run) break;
        }
        py_seq *t = a; a = b; b = t;
    }
    py_seq *l = SEQ(self), was = *l;
    l->v = a->v; l->n = a->n; l->cap = a->cap;
    a->v = was.v; a->n = was.n; a->cap = was.cap;
    return NONE;
}

static py_val entries(py_vm *vm, py_val self, int what)
{
    py_seq *q = pyi_seq(vm, PY_LIST, NULL, 0);
    pyi_work(vm, (size_t)DICT(self)->used * sizeof(py_entry));
    for (int i = 0; i < DICT(self)->used; i++) {
        const py_entry *e = &DICT(self)->e[i];
        if (!e->key.kind) continue;
        py_val pair[2] = { e->key, e->value };
        pyi_add(vm, q, what == 0 ? pair[0] : what == 1 ? pair[1] : py_tuple(vm, pair, 2));
    }
    return OBJ(PY_LIST, q);
}

FN(dict_keys)   { ARGS(0, 0); return entries(vm, self, 0); }
FN(dict_values) { ARGS(0, 0); return entries(vm, self, 1); }
FN(dict_items)  { ARGS(0, 0); return entries(vm, self, 2); }
FN(dict_has_key)
{
    ARGS(1, 1);
    bool has = pyi_find(vm, DICT(self), arg[0]).kind != PY_NULL;
    return vm->exc.kind ? NUL : py_int(has);
}
FN(dict_get)
{
    ARGS(1, 2);
    py_val v = pyi_find(vm, DICT(self), arg[0]);
    return v.kind || vm->exc.kind ? v : n > 1 ? arg[1] : NONE;
}
FN(dict_clear)
{
    ARGS(0, 0);
    py_dict *d = DICT(self);
    pyi_work(vm, (size_t)d->used * sizeof(py_entry) + d->slots * sizeof(i32));
    for (u32 i = 0; i < d->slots; i++) d->slot[i] = -1;
    d->n = d->used = 0;
    return NONE;
}
FN(dict_update)
{
    ARGS(1, 1);
    WANT(0, PY_DICT);
    pyi_work(vm, (size_t)DICT(arg[0])->used * sizeof(py_entry));
    for (int i = 0, k = DICT(arg[0])->used; i < k && i < DICT(arg[0])->used; i++) {
        py_entry e = DICT(arg[0])->e[i];
        if (e.key.kind && !pyi_put(vm, DICT(self), e.key, e.value)) return NUL;
    }
    return NONE;
}
FN(dict_copy)
{
    ARGS(0, 0);
    py_val d = OBJ(PY_DICT, pyi_dict(vm));
    return dict_update(vm, d, &self, 1).kind ? d : NUL;
}

typedef struct { const char *name; py_fn fn; } entry;

static py_val one_of(py_vm *vm, const entry *list, size_t count, const char *name, py_val self)
{
    for (size_t i = 0; i < count; i++)
        if (!strcmp(list[i].name, name)) return py_native(vm, list[i].name, list[i].fn, self);
    return NUL;
}

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

py_val pyi_type_attr(py_vm *vm, py_val of, const char *name)
{
    static const entry LIST[] = {
        { "append", list_append }, { "insert", list_insert }, { "index", list_index },
        { "remove", list_remove }, { "pop", list_pop }, { "count", list_count },
        { "extend", list_extend }, { "reverse", list_reverse }, { "sort", list_sort } };
    static const entry DICTIONARY[] = {
        { "keys", dict_keys }, { "values", dict_values }, { "items", dict_items },
        { "has_key", dict_has_key }, { "get", dict_get }, { "clear", dict_clear },
        { "update", dict_update }, { "copy", dict_copy } };
    if (of.kind == PY_LIST) return one_of(vm, LIST, COUNT(LIST), name, of);
    if (of.kind == PY_DICT) return one_of(vm, DICTIONARY, COUNT(DICTIONARY), name, of);
    return NUL;
}

/* --- numbers out of text --- */

#define LONGEST 500                             /* some libraries' strtod takes its square */

static py_val to_int(py_vm *vm, py_val v)
{
    if (v.kind == PY_INT) return v;
    if (v.kind == PY_FLOAT) {
        if (!(v.u.f > -2147483649.0 && v.u.f < 2147483648.0))
            return py_raise(vm, "OverflowError", "float too large to convert");
        return py_int((i32)v.u.f);
    }
    if (v.kind == PY_STR) {
        const char *s = STR(v)->s;
        char *end;
        if (STR(v)->len > LONGEST) return py_raise(vm, "ValueError", "int() of a text that long");
        pyi_work(vm, 256 + (size_t)STR(v)->len * 32);
        while (isspace((unsigned char)*s)) s++;
        double d = strtod(s, &end);
        bool plain = end != s && !memchr(s, '.', (size_t)(end - s)) && isfinite(d);
        for (const char *p = s; plain && p < end; p++)
            if (!isdigit((unsigned char)*p) && !(p == s && (*p == '-' || *p == '+'))) plain = false;
        while (isspace((unsigned char)*end)) end++;
        if (!plain || end != STR(v)->s + STR(v)->len)
            return py_raise(vm, "ValueError", "invalid literal for int(): %.60s", STR(v)->s);
        if (d < -2147483648.0 || d > 2147483647.0) return py_raise(vm, "ValueError", "int() literal too large");
        return py_int((i32)d);
    }
    if (v.kind == PY_INSTANCE) return pyi_apply(vm, pyi_attr(vm, v, py_str(vm, "__int__")), NULL, 0, NULL, 0);
    return py_raise(vm, "TypeError", "int() argument can't be converted to int");
}

static py_val to_float(py_vm *vm, py_val v)
{
    if (v.kind == PY_INT || v.kind == PY_FLOAT) return py_float(py_number(v, 0));
    if (v.kind == PY_STR) {
        const char *s = STR(v)->s;
        char *end;
        if (STR(v)->len > LONGEST) return py_raise(vm, "ValueError", "float() of a text that long");
        pyi_work(vm, 256 + (size_t)STR(v)->len * 32);
        while (isspace((unsigned char)*s)) s++;
        bool number = isdigit((unsigned char)*s) || (*s && strchr("+-.", *s));
        for (const char *p = s; *p; p++) if (strchr("xXnNiIpP", *p)) number = false;
        double d = strtod(s, &end);
        while (isspace((unsigned char)*end)) end++;
        if (!number || end == s || end != STR(v)->s + STR(v)->len)
            return py_raise(vm, "ValueError", "invalid literal for float(): %.60s", STR(v)->s);
        return py_float(d);
    }
    if (v.kind == PY_INSTANCE) return pyi_apply(vm, pyi_attr(vm, v, py_str(vm, "__float__")), NULL, 0, NULL, 0);
    return py_raise(vm, "TypeError", "float() argument can't be converted to float");
}

/* --- the built-in names --- */

FN(b_abs)
{
    ARGS(1, 1);
    NUMBER(0);
    if (arg[0].kind == PY_FLOAT) return py_float(fabs(arg[0].u.f));
    if (arg[0].u.i == (-2147483647 - 1)) return py_raise(vm, "OverflowError", "integer absolute value");
    return py_int(arg[0].u.i < 0 ? -arg[0].u.i : arg[0].u.i);
}
FN(b_apply)
{
    ARGS(1, 3);
    if (n > 1 && !IS_SEQ(arg[1])) return py_raise(vm, "TypeError", "apply() 2nd argument must be a sequence");
    py_seq *keyed = pyi_seq(vm, PY_LIST, NULL, 0), *with = pyi_seq(vm, PY_TUPLE, NULL, 0);
    for (int i = 0; n > 1 && i < SEQ(arg[1])->n; i++) pyi_add(vm, with, SEQ(arg[1])->v[i]);
    if (n > 2) {
        WANT(2, PY_DICT);
        pyi_work(vm, (size_t)DICT(arg[2])->used * sizeof(py_entry));
        for (int i = 0; i < DICT(arg[2])->used; i++) {
            const py_entry *e = &DICT(arg[2])->e[i];
            if (!e->key.kind) continue;
            if (e->key.kind != PY_STR) return py_raise(vm, "TypeError", "keywords must be strings");
            py_val key = e->key, value = e->value;
            pyi_add(vm, keyed, key);
            pyi_add(vm, keyed, value);
        }
    }
    return pyi_apply(vm, arg[0], with->v, with->n, keyed->v, keyed->n / 2);
}
FN(b_callable)
{
    ARGS(1, 1);
    py_kind k = arg[0].kind;
    return py_int(k == PY_FUNC || k == PY_CLASS || k == PY_METHOD || k == PY_NATIVE ||
                  (k == PY_INSTANCE && pyi_in_class(vm, INST(arg[0])->cls, py_str(vm, "__call__")).kind));
}
FN(b_chr)
{
    ARGS(1, 1);
    WANT(0, PY_INT);
    if (arg[0].u.i < 0 || arg[0].u.i > 255) return py_raise(vm, "ValueError", "chr() arg not in range(256)");
    char c = (char)arg[0].u.i;
    return py_strn(vm, &c, 1);
}
FN(b_cmp) { ARGS(2, 2); int d = pyi_cmp(vm, arg[0], arg[1]); return vm->exc.kind ? NUL : py_int(d); }
FN(b_delattr) { ARGS(2, 2); WANT(1, PY_STR); return pyi_set_attr(vm, arg[0], arg[1], NUL) ? NONE : NUL; }
FN(b_dir)
{
    ARGS(1, 1);
    py_dict *d = arg[0].kind == PY_MODULE ? MOD(arg[0])->dict : arg[0].kind == PY_CLASS ? CLS(arg[0])->dict :
                 arg[0].kind == PY_INSTANCE ? INST(arg[0])->dict : NULL;
    if (!d) return py_list(vm, NULL, 0);
    py_val l = entries(vm, OBJ(PY_DICT, d), 0);
    return list_sort(vm, l, NULL, 0).kind ? l : NUL;
}
FN(b_divmod)
{
    ARGS(2, 2);
    NUMBER(0);
    NUMBER(1);
    py_val two[2] = { pyi_binary(vm, 21, arg[0], arg[1]), NUL };
    if (!two[0].kind) return NUL;
    two[1] = pyi_binary(vm, 22, arg[0], arg[1]);
    if (two[0].kind == PY_FLOAT) two[0].u.f = floor(two[0].u.f);
    return two[1].kind ? py_tuple(vm, two, 2) : NUL;
}

/* The items of a sequence, one after the other. False: at its end, or raised. */
static bool item_of(py_vm *vm, py_val of, int i, py_val *v)
{
    pyi_work(vm, 0);
    if (IS_SEQ(of)) { if (i >= SEQ(of)->n) return false; *v = SEQ(of)->v[i]; return true; }
    if (of.kind == PY_STR && i >= (int)STR(of)->len) return false;
    *v = pyi_item(vm, of, py_int(i));
    if (v->kind) return true;
    if (of.kind == PY_INSTANCE && vm->exc.kind == PY_CLASS && !strcmp(CLS(vm->exc)->name->s, "IndexError"))
        vm->exc = vm->exc_value = NUL;
    return false;
}

FN(b_filter)
{
    ARGS(2, 2);
    py_seq *q = pyi_seq(vm, PY_LIST, NULL, 0);
    py_val v;
    for (int i = 0; item_of(vm, arg[1], i, &v); i++) {
        py_val r = arg[0].kind == PY_NONE ? v : py_apply(vm, arg[0], &v, 1);
        if (!r.kind) return NUL;
        bool stays = py_true(vm, r);
        if (vm->exc.kind) return NUL;
        if (stays) pyi_add(vm, q, v);
    }
    if (vm->exc.kind) return NUL;
    if (arg[1].kind == PY_STR) {                /* of a string: a string */
        py_string *s = pyi_str(vm, NULL, (size_t)q->n);
        for (int i = 0; i < q->n; i++) s->s[i] = STR(q->v[i])->s[0];
        return OBJ(PY_STR, s);
    }
    if (arg[1].kind == PY_TUPLE) return py_tuple(vm, q->v, q->n);
    return OBJ(PY_LIST, q);
}
FN(b_float) { ARGS(1, 1); return to_float(vm, arg[0]); }
FN(b_getattr)
{
    ARGS(2, 3);
    WANT(1, PY_STR);
    py_val v = pyi_attr(vm, arg[0], arg[1]);
    if (v.kind || n < 3 || vm->exc.kind != PY_CLASS || strcmp(CLS(vm->exc)->name->s, "AttributeError")) return v;
    vm->exc = vm->exc_value = NUL;
    return arg[2];
}
FN(b_globals)
{
    ARGS(0, 0);
    return vm->globals ? OBJ(PY_DICT, vm->globals) : py_raise(vm, "SystemError", "no script is running");
}
FN(b_hasattr)
{
    ARGS(2, 2);
    WANT(1, PY_STR);
    bool has = pyi_attr(vm, arg[0], arg[1]).kind != PY_NULL;
    vm->exc = vm->exc_value = NUL;
    return py_int(has);
}
FN(b_hex) { ARGS(1, 1); WANT(0, PY_INT); return pyi_format(vm, py_str(vm, "0x%x"), arg[0]); }
FN(b_oct) { ARGS(1, 1); WANT(0, PY_INT); return pyi_format(vm, py_str(vm, "0%o"), arg[0]); }
FN(b_int) { ARGS(1, 1); return to_int(vm, arg[0]); }
FN(b_isinstance)
{
    ARGS(2, 2);
    if (arg[1].kind == PY_CLASS)
        return py_int(arg[0].kind == PY_INSTANCE && pyi_is_sub(vm, INST(arg[0])->cls, CLS(arg[1])));
    return py_int(arg[1].kind == PY_STR && !strcmp(pyi_kind(arg[0]), STR(arg[1])->s));
}
FN(b_issubclass) { ARGS(2, 2); WANT(0, PY_CLASS); WANT(1, PY_CLASS); return py_int(pyi_is_sub(vm, CLS(arg[0]), CLS(arg[1]))); }
FN(b_len)
{
    ARGS(1, 1);
    if (arg[0].kind == PY_STR) return py_int((i32)STR(arg[0])->len);
    if (IS_SEQ(arg[0])) return py_int(SEQ(arg[0])->n);
    if (arg[0].kind == PY_DICT) return py_int(DICT(arg[0])->n);
    if (arg[0].kind == PY_INSTANCE) return pyi_apply(vm, pyi_attr(vm, arg[0], py_str(vm, "__len__")), NULL, 0, NULL, 0);
    return py_raise(vm, "TypeError", "len() of unsized object");
}
FN(b_list)
{
    ARGS(1, 1);
    py_seq *q = pyi_seq(vm, PY_LIST, NULL, 0);
    py_val v;
    for (int i = 0; item_of(vm, arg[0], i, &v); i++) pyi_add(vm, q, v);
    return vm->exc.kind ? NUL : OBJ(PY_LIST, q);
}
FN(b_tuple)
{
    ARGS(1, 1);
    if (arg[0].kind == PY_TUPLE) return arg[0];
    py_val l = b_list(vm, self, arg, n);
    return l.kind ? py_tuple(vm, SEQ(l)->v, SEQ(l)->n) : NUL;
}
FN(b_map)
{
    ARGS(2, 9);
    py_seq *q = pyi_seq(vm, PY_LIST, NULL, 0);
    for (int i = 0;; i++) {
        py_val with[8];
        bool any = false;
        for (int k = 1; k < n; k++) {
            if (item_of(vm, arg[k], i, &with[k - 1])) any = true;
            else if (vm->exc.kind) return NUL;
            else with[k - 1] = NONE;
        }
        if (!any) return OBJ(PY_LIST, q);
        py_val r = arg[0].kind != PY_NONE ? py_apply(vm, arg[0], with, n - 1)
                 : n == 2 ? with[0] : py_tuple(vm, with, n - 1);
        if (!r.kind) return NUL;
        pyi_add(vm, q, r);
    }
}
static py_val furthest(py_vm *vm, const py_val *arg, int n, int side)
{
    py_val of = n == 1 ? arg[0] : py_tuple(vm, arg, n), best = NUL, v;
    for (int i = 0; item_of(vm, of, i, &v); i++) {
        if (!best.kind || pyi_cmp(vm, v, best) * side > 0) best = v;
        if (vm->exc.kind) return NUL;
    }
    if (vm->exc.kind) return NUL;
    return best.kind ? best : py_raise(vm, "ValueError", "min() or max() of empty sequence");
}
FN(b_max) { ARGS(1, 255); return furthest(vm, arg, n, 1); }
FN(b_min) { ARGS(1, 255); return furthest(vm, arg, n, -1); }
FN(b_ord)
{
    ARGS(1, 1);
    WANT(0, PY_STR);
    if (STR(arg[0])->len != 1) return py_raise(vm, "TypeError", "ord() expected a character");
    return py_int((u8)STR(arg[0])->s[0]);
}
FN(b_pow) { ARGS(2, 2); return pyi_binary(vm, 19, arg[0], arg[1]); }
FN(b_range)
{
    ARGS(1, 3);
    for (int i = 0; i < n; i++) {
        if (arg[i].kind == PY_FLOAT) continue;          /* 1.5 cuts it */
        WANT(i, PY_INT);
    }
    double from = n > 1 ? trunc(py_number(arg[0], 0)) : 0, to = trunc(py_number(arg[n > 1], 0));
    double step = n > 2 ? trunc(py_number(arg[2], 0)) : 1;
    if (step == 0 || !isfinite(from + to + step)) return py_raise(vm, "ValueError", "zero step for range()");
    double count = ceil((to - from) / step);
    if (count > 1e7) return py_raise(vm, "OverflowError", "range() has too many items");
    py_seq *q = pyi_seq(vm, PY_LIST, NULL, count > 0 ? (int)count : 0);
    for (int i = 0; i < q->n; i++) {
        double at = from + step * i;
        if (at < -2147483648.0 || at > 2147483647.0) return py_raise(vm, "OverflowError", "range()");
        q->v[i] = py_int((i32)at);
    }
    return OBJ(PY_LIST, q);
}
FN(b_reduce)
{
    ARGS(2, 3);
    py_val sum = n > 2 ? arg[2] : NUL, v;
    for (int i = 0; item_of(vm, arg[1], i, &v); i++) {
        py_val two[2] = { sum, v };
        sum = sum.kind ? py_apply(vm, arg[0], two, 2) : v;
        if (!sum.kind) return NUL;
    }
    if (vm->exc.kind) return NUL;
    return sum.kind ? sum : py_raise(vm, "TypeError", "reduce() of empty sequence with no initial value");
}
FN(b_repr) { ARGS(1, 1); py_string *s = pyi_repr(vm, arg[0], false); return s ? OBJ(PY_STR, s) : NUL; }
FN(b_str)  { ARGS(1, 1); py_string *s = pyi_repr(vm, arg[0], true); return s ? OBJ(PY_STR, s) : NUL; }
FN(b_round)
{
    ARGS(1, 2);
    NUMBER(0);
    if (n > 1) WANT(1, PY_INT);
    double scale = n > 1 && arg[1].u.i ? pow(10, arg[1].u.i) : 1, x = py_number(arg[0], 0) * scale;
    double r = (x < 0 ? -floor(-x + 0.5) : floor(x + 0.5)) / scale;
    return isfinite(r) ? py_float(r) : py_float(py_number(arg[0], 0));
}
FN(b_setattr) { ARGS(3, 3); WANT(1, PY_STR); return pyi_set_attr(vm, arg[0], arg[1], arg[2]) ? NONE : NUL; }
FN(b_type) { ARGS(1, 1); return py_str(vm, pyi_kind(arg[0])); }
FN(b_import)
{
    ARGS(1, 4);
    WANT(0, PY_STR);
    /* The game's own scripts count on the last of a dotted name, and on being looked for beside
     * the one that asks: its Python does both if it is told nothing else. */
    bool last = n < 4 || py_true(vm, arg[3]);
    py_dict *from = n < 2 ? vm->globals : arg[1].kind == PY_DICT ? DICT(arg[1]) : NULL;
    py_val m = pyi_import(vm, STR(arg[0])->s, from, last);
    for (int i = 0; m.kind && n > 3 && i < py_len(arg[3]); i++)
        if (!pyi_submodule(vm, m, SEQ(arg[3])->v[i])) return NUL;
    return m;
}

/* --- modules and their files --- */

#define PY_PATH 448
#define ASKING (500 * 64)                       /* what it costs to ask the host for a file */

/* Files are asked for by it. A mod may have a space or a dash in one: "Photon 1". */
bool pyi_is_name(const char *s)
{
    size_t len = 0;
    while (len <= 200 && s[len]) len++;
    if (!len || len > 200 || s[0] == '.' || s[len - 1] == '.' || strstr(s, "..")) return false;
    for (; *s; s++) if (!isalnum((unsigned char)*s) && !strchr("_. -", *s)) return false;
    return true;
}

/* One file. As the game: the compiled one only if it was made from the source as it is, or
 * if there is no source. */
static py_code *code_of(py_vm *vm, const char *path, char *found, size_t room)
{
    char compiled[PY_PATH];
    size_t len[2] = { 0, 0 };
    u32 when[2] = { 0, 0 };
    snprintf(found, room, "%s.py", path);
    snprintf(compiled, sizeof(compiled), "%s.pyc", path);
    if (!vm->host.read) return NULL;
    pyi_work(vm, ASKING);
    vm->file[0] = vm->host.read(vm->host.ctx, found, &len[0], &when[0]);
    vm->file[1] = vm->host.read(vm->host.ctx, compiled, &len[1], &when[1]);
    if (!vm->file[0] && !vm->file[1]) return NULL;
    py_string *text[2] = { NULL, NULL };
    for (int i = 0; i < 2; i++) if (vm->file[i]) text[i] = pyi_str(vm, vm->file[i], len[i]);
    pyi_free_files(vm);
    pyi_work(vm, (len[0] + len[1]) * 4);
    if (text[1] && text[0]) {
        const u8 *t = (const u8 *)text[1]->s + 4;
        u32 stamp = text[1]->len < 8 ? 0 : t[0] | t[1] << 8 | t[2] << 16 | (u32)t[3] << 24;
        if (stamp != when[0]) text[1] = NULL;
    }
    if (text[1]) {
        snprintf(found, room, "%s", compiled);
        return pyi_unmarshal(vm, text[1]->s, text[1]->len);
    }
    if (vm->compile) return vm->compile(vm, text[0]->s, text[0]->len, found);
    py_raise(vm, "ImportError", "%.200s has no compiled file made from it: the game makes "
             "one when it uses the script", found);
    return NULL;
}

static py_val run_module(py_vm *vm, py_val module, py_code *code)
{
    py_dict *d = MOD(module)->dict;
    return pyi_eval(vm, code, d, d, NULL, 0, NULL, 0, NULL);
}

py_val py_run_file(py_vm *vm, const char *full)
{
    char path[PY_PATH - 8], file[PY_PATH], as[PY_PATH];
    snprintf(path, sizeof(path), "%.420s", full);
    for (char *p = path; *p; p++) if (*p == '.') *p = '/';
    py_code *code = code_of(vm, path, file, sizeof(file));
    if (!code) {
        vm->exc = vm->exc_value = NUL;      /* one that is no good is as one that is not there */
        return NUL;
    }
    snprintf(as, sizeof(as), "the file of %.400s", full);
    py_val m = py_module(vm, as, NULL);
    pyi_name(vm, MOD(m)->dict, "__file__", py_str(vm, file));
    return run_module(vm, m, code).kind ? m : NUL;
}

/* NULL value without an exception: there is no such module. */
static py_val load(py_vm *vm, const char *full, py_val parent)
{
    char path[PY_PATH - 8], file[PY_PATH];
    py_val m = pyi_named(vm, vm->modules, full);
    if (m.kind == PY_NONE) return NUL;
    if (m.kind) return m;
    if (parent.kind && !pyi_named(vm, MOD(parent)->dict, "__path__").kind) return NUL;
    const py_type *ours = vm->host.stands ? vm->host.stands(vm->host.ctx, full) : NULL;
    if (ours) {
        /* Its file is read all the same, for py_run_file(): a server reads its scripts at
         * the start, and none later. Only a story's host stands in for anything. One that is
         * missing or no good stands in all the same, and is not run later. */
        snprintf(path, sizeof(path), "%.420s", full);
        for (char *p = path; *p; p++) if (*p == '.') *p = '/';
        (void)code_of(vm, path, file, sizeof(file));
        vm->exc = vm->exc_value = NUL;
        m = py_module(vm, full, ours);
        if (parent.kind) pyi_name(vm, MOD(parent)->dict, strrchr(full, '.') + 1, m);
        return m;
    }
    snprintf(path, sizeof(path), "%.420s/__init__", full);
    for (char *p = path; *p; p++) if (*p == '.') *p = '/';
    bool package = true;
    py_code *code = code_of(vm, path, file, sizeof(file));
    if (!code && !vm->exc.kind) {
        path[strlen(full)] = '\0';
        package = false;
        code = code_of(vm, path, file, sizeof(file));
    }
    if (!code) return NUL;
    m = py_module(vm, full, NULL);
    pyi_name(vm, MOD(m)->dict, "__file__", py_str(vm, file));
    if (package) pyi_name(vm, MOD(m)->dict, "__path__", py_str(vm, full));
    /* One that raises stays among the modules half done, and the next import finds it so:
     * Python did that until 2.4, the game does. */
    MOD(m)->loading = true;
    bool ran = run_module(vm, m, code).kind;
    MOD(m)->loading = false;
    if (!ran) {
        MOD(m)->failed = true;
        return NUL;
    }
    if (parent.kind) pyi_name(vm, MOD(parent)->dict, strrchr(full, '.') + 1, m);
    return m;
}

/* One that a limit of ours ended is another matter: no game ever saw it half done. */
void pyi_forget_unloaded(py_vm *vm)
{
    py_dict *d = vm->modules;
    for (int i = 0; d && i < d->used; i++)
        if (d->e[i].value.kind == PY_MODULE && MOD(d->e[i].value)->loading)
            pyi_del(vm, d, d->e[i].key);
}

/* from package import name: a name the package does not have may be a module in it. */
bool pyi_submodule(py_vm *vm, py_val package, py_val name)
{
    char full[420];
    if (package.kind != PY_MODULE || name.kind != PY_STR || !pyi_is_name(STR(name)->s) ||
        strchr(STR(name)->s, '.') || !pyi_named(vm, MOD(package)->dict, "__path__").kind ||
        pyi_find(vm, MOD(package)->dict, name).kind) return !vm->exc.kind;
    if (MOD(package)->name->len > 200) return true;
    if (vm->depth >= PY_DEPTH - 20) { py_raise(vm, "RuntimeError", "maximum recursion depth exceeded"); return false; }
    snprintf(full, sizeof(full), "%s.%s", MOD(package)->name->s, STR(name)->s);
    vm->depth += 3;
    load(vm, full, package);
    vm->depth -= 3;
    return !vm->exc.kind;
}

/* The parts of a.b.c one after the other, below a package or from the top. */
static py_val chain(py_vm *vm, const char *package, const char *name, bool last)
{
    char full[420];
    py_val parent = NUL, first = NUL;
    size_t at = 0;
    if (package[0]) {
        parent = pyi_named(vm, vm->modules, package);
        if (parent.kind != PY_MODULE) return NUL;
        at = (size_t)snprintf(full, 200, "%s.", package);
        if (at >= 200) return NUL;
    }
    for (const char *p = name; *p;) {
        size_t len = strcspn(p, ".");
        memcpy(full + at, p, len);
        full[at + len] = '\0';
        py_val m = load(vm, full, parent);
        if (!m.kind) {
            if (!vm->exc.kind && first.kind) py_raise(vm, "ImportError", "No module named %.200s", full);
            return NUL;
        }
        if (!first.kind) first = m;
        parent = m;
        at += len;
        full[at++] = '.';
        p += len + (p[len] == '.');
    }
    return last ? parent : first;
}

/* The package the code of these globals is in: what it imports is looked for there first. */
void pyi_package(py_vm *vm, py_dict *globals, char package[PY_PACKAGE])
{
    const py_val own = pyi_named(vm, globals, "__name__");
    package[0] = '\0';
    if (own.kind != PY_STR) return;
    snprintf(package, PY_PACKAGE, "%.219s", STR(own)->s);
    if (pyi_named(vm, globals, "__path__").kind) return;
    char *dot = strrchr(package, '.');
    if (dot) *dot = '\0'; else package[0] = '\0';
}

py_val pyi_import(py_vm *vm, const char *name, py_dict *from, bool last)
{
    char package[PY_PACKAGE] = "";
    if (from) pyi_package(vm, from, package);
    return pyi_import_in(vm, package, name, last);
}
py_val pyi_import_in(py_vm *vm, const char *package, const char *name, bool last)
{
    if (!pyi_is_name(name)) return py_raise(vm, "ImportError", "not a module's name: %.100s", name);
    if (vm->depth >= PY_DEPTH - 20) return py_raise(vm, "RuntimeError", "maximum recursion depth exceeded");
    vm->depth += 3;                                     /* a file in a file costs more */
    py_val m = package[0] ? chain(vm, package, name, last) : NUL;
    if (!m.kind && !vm->exc.kind) {
        m = chain(vm, "", name, last);
        if (m.kind && package[0]) {                     /* not looked for beside it again, */
            char beside[420];                           /* as Python remembers a miss */
            snprintf(beside, sizeof(beside), "%s.%.*s", package, (int)strcspn(name, "."), name);
            if (!pyi_named(vm, vm->modules, beside).kind) pyi_name(vm, vm->modules, beside, py_none());
        }
    }
    vm->depth -= 3;
    if (!m.kind && !vm->exc.kind) return py_raise(vm, "ImportError", "No module named %.200s", name);
    return m;
}

FN(b_reload)
{
    char path[PY_PATH - 8], file[PY_PATH];
    ARGS(1, 1);
    WANT(0, PY_MODULE);
    if (MOD(arg[0])->type || vm->depth >= PY_DEPTH - 20) return arg[0];
    bool package = pyi_named(vm, MOD(arg[0])->dict, "__path__").kind != PY_NULL;
    if (MOD(arg[0])->name->len > 200) return arg[0];
    snprintf(path, sizeof(path), "%.200s%s", MOD(arg[0])->name->s, package ? "/__init__" : "");
    for (char *p = path; *p; p++) if (*p == '.') *p = '/';
    py_code *code = code_of(vm, path, file, sizeof(file));
    if (!code) return vm->exc.kind ? NUL : arg[0];      /* one of ours */
    return run_module(vm, arg[0], code).kind ? arg[0] : NUL;
}

/* --- string --- */

static bool is_white(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

/* To look at every letter of a text by itself: 16 of them are a step. */
static void each_letter(py_vm *vm, size_t letters) { pyi_work(vm, letters * 4); }

static py_val strip(py_vm *vm, py_val v, int sides)
{
    const char *a = STR(v)->s, *b = a + STR(v)->len;
    each_letter(vm, STR(v)->len);
    while (sides & 1 && a < b && is_white(*a)) a++;
    while (sides & 2 && b > a && is_white(b[-1])) b--;
    return py_strn(vm, a, (size_t)(b - a));
}
FN(s_strip)  { ARGS(1, 1); WANT(0, PY_STR); return strip(vm, arg[0], 3); }
FN(s_lstrip) { ARGS(1, 1); WANT(0, PY_STR); return strip(vm, arg[0], 1); }
FN(s_rstrip) { ARGS(1, 1); WANT(0, PY_STR); return strip(vm, arg[0], 2); }

static py_val changed(py_vm *vm, py_val v, int how)
{
    each_letter(vm, STR(v)->len);
    py_string *s = pyi_str(vm, STR(v)->s, STR(v)->len);
    for (u32 i = 0; i < s->len; i++) {
        int c = (u8)s->s[i];
        if (c < 128) s->s[i] = (char)(how == 1 || (how == 2 && !i) ? toupper(c) : tolower(c));
    }
    return OBJ(PY_STR, s);
}
FN(s_lower) { ARGS(1, 1); WANT(0, PY_STR); return changed(vm, arg[0], 0); }
FN(s_upper) { ARGS(1, 1); WANT(0, PY_STR); return changed(vm, arg[0], 1); }
FN(s_capitalize) { ARGS(1, 1); WANT(0, PY_STR); return changed(vm, arg[0], 2); }

static int find_from(py_vm *vm, const py_string *s, const py_string *what, int from)
{
    for (int i = from; i + (int)what->len <= (int)s->len; i++) {
        if (what->len > 16 || !(i & 7)) pyi_work(vm, what->len);
        if (!memcmp(s->s + i, what->s, what->len)) return i;
    }
    return -1;
}
FN(s_find)
{
    ARGS(2, 3);
    WANT(0, PY_STR);
    WANT(1, PY_STR);
    if (n > 2) WANT(2, PY_INT);
    int from = n > 2 ? arg[2].u.i : 0;
    if (from < 0) from = from + (int)STR(arg[0])->len < 0 ? 0 : from + (int)STR(arg[0])->len;
    if (from > (int)STR(arg[0])->len) return py_int(-1);
    return py_int(find_from(vm, STR(arg[0]), STR(arg[1]), from));
}
FN(s_index)
{
    py_val r = s_find(vm, self, arg, n);
    return r.kind == PY_INT && r.u.i < 0 ? py_raise(vm, "ValueError", "substring not found") : r;
}
FN(s_rfind)
{
    ARGS(2, 2);
    WANT(0, PY_STR);
    WANT(1, PY_STR);
    int at = -1, next = -1;
    while ((next = find_from(vm, STR(arg[0]), STR(arg[1]), next + 1)) >= 0) at = next;
    return py_int(at);
}
FN(s_count)
{
    ARGS(2, 2);
    WANT(0, PY_STR);
    WANT(1, PY_STR);
    int c = 0, at = 0, len = (int)STR(arg[1])->len;
    if (!len) return py_int((i32)STR(arg[0])->len + 1);
    while ((at = find_from(vm, STR(arg[0]), STR(arg[1]), at)) >= 0) { c++; at += len; }
    return py_int(c);
}
FN(s_split)
{
    ARGS(1, 3);
    WANT(0, PY_STR);
    int most = n > 2 && arg[2].kind == PY_INT && arg[2].u.i > 0 ? arg[2].u.i : 0x7fffffff;
    const py_string *s = STR(arg[0]);
    py_seq *q = pyi_seq(vm, PY_LIST, NULL, 0);
    if (n < 2 || arg[1].kind == PY_NONE) {
        each_letter(vm, s->len);
        for (u32 i = 0; i < s->len;) {
            while (i < s->len && is_white(s->s[i])) i++;
            u32 from = i;
            if (q->n >= most) i = s->len;
            while (i < s->len && !is_white(s->s[i])) i++;
            if (i > from) pyi_add(vm, q, py_strn(vm, s->s + from, i - from));
        }
        return OBJ(PY_LIST, q);
    }
    WANT(1, PY_STR);
    if (!STR(arg[1])->len) return py_raise(vm, "ValueError", "empty separator");
    int from = 0, at;
    while (q->n < most && (at = find_from(vm, s, STR(arg[1]), from)) >= 0) {
        pyi_add(vm, q, py_strn(vm, s->s + from, (size_t)(at - from)));
        from = at + (int)STR(arg[1])->len;
    }
    pyi_add(vm, q, py_strn(vm, s->s + from, s->len - (u32)from));
    return OBJ(PY_LIST, q);
}
FN(s_join)
{
    ARGS(1, 2);
    if (!IS_SEQ(arg[0])) return py_raise(vm, "TypeError", "join() needs a sequence");
    if (n > 1) WANT(1, PY_STR);
    py_string *between = n > 1 ? STR(arg[1]) : pyi_str(vm, " ", 1);
    const py_seq *q = SEQ(arg[0]);
    size_t len = 0;
    pyi_work(vm, (size_t)q->n * 16);
    for (int i = 0; i < q->n; i++) {
        if (q->v[i].kind != PY_STR) return py_raise(vm, "TypeError", "sequence item %d: expected string", i);
        len += STR(q->v[i])->len + (i ? between->len : 0);
        if (len > 0x1000000) return py_raise(vm, "MemoryError", "too long");
    }
    py_string *s = pyi_str(vm, NULL, len);
    len = 0;
    for (int i = 0; i < q->n; i++) {
        if (i) { memcpy(s->s + len, between->s, between->len); len += between->len; }
        memcpy(s->s + len, STR(q->v[i])->s, STR(q->v[i])->len);
        len += STR(q->v[i])->len;
    }
    return OBJ(PY_STR, s);
}
FN(s_replace)
{
    ARGS(3, 4);
    WANT(0, PY_STR);
    WANT(1, PY_STR);
    WANT(2, PY_STR);
    if (!STR(arg[1])->len) return arg[0];
    py_val with[3] = { arg[0], arg[1], n > 3 ? arg[3] : NONE }, parts = s_split(vm, self, with, 3);
    if (!parts.kind) return NUL;
    py_val two[2] = { parts, arg[2] };
    return s_join(vm, self, two, 2);
}
static py_val padded(py_vm *vm, const py_val *arg, int side)
{
    int len = (int)STR(arg[0])->len, wide = arg[1].u.i;
    if (wide <= len) return arg[0];
    if (wide > 1000) return py_raise(vm, "ValueError", "a width of over 1000");
    int left = side == 0 ? 0 : side == 1 ? wide - len : (wide - len) / 2;
    py_string *s = pyi_str(vm, NULL, (size_t)wide);
    memset(s->s, ' ', (size_t)wide);
    memcpy(s->s + left, STR(arg[0])->s, (size_t)len);
    return OBJ(PY_STR, s);
}
FN(s_ljust)  { ARGS(2, 2); WANT(0, PY_STR); WANT(1, PY_INT); return padded(vm, arg, 0); }
FN(s_rjust)  { ARGS(2, 2); WANT(0, PY_STR); WANT(1, PY_INT); return padded(vm, arg, 1); }
FN(s_center) { ARGS(2, 2); WANT(0, PY_STR); WANT(1, PY_INT); return padded(vm, arg, 2); }
FN(s_zfill)
{
    ARGS(2, 2);
    WANT(1, PY_INT);
    py_val two[2] = { b_str(vm, self, arg, 1), arg[1] };
    if (!two[0].kind) return NUL;
    py_val v = padded(vm, two, 1);
    if (!v.kind || v.u.o == two[0].u.o) return v;
    char *s = STR(v)->s;
    int i = 0;
    while (s[i] == ' ') s[i++] = '0';
    if (s[i] == '-' || s[i] == '+') { s[0] = s[i]; if (i) s[i] = '0'; }
    return v;
}
FN(s_atoi) { ARGS(1, 1); WANT(0, PY_STR); return to_int(vm, arg[0]); }
FN(s_atof) { ARGS(1, 1); WANT(0, PY_STR); return to_float(vm, arg[0]); }

/* --- math --- */

static py_val checked(py_vm *vm, double r)
{
    return isfinite(r) ? py_float(r) : py_raise(vm, "ValueError", "math domain error");
}
#define MATH1(name, call) FN(name) { ARGS(1, 1); NUMBER(0); double x = py_number(arg[0], 0); return checked(vm, call); }
#define MATH2(name, call) FN(name) { ARGS(2, 2); NUMBER(0); NUMBER(1); \
    double x = py_number(arg[0], 0), y = py_number(arg[1], 0); return checked(vm, call); }
MATH1(m_acos, acos(x)) MATH1(m_asin, asin(x)) MATH1(m_atan, atan(x)) MATH1(m_ceil, ceil(x))
MATH1(m_cos, cos(x)) MATH1(m_exp, exp(x)) MATH1(m_fabs, fabs(x)) MATH1(m_floor, floor(x))
MATH1(m_log, log(x)) MATH1(m_sin, sin(x)) MATH1(m_sqrt, sqrt(x)) MATH1(m_tan, tan(x))
MATH2(m_atan2, atan2(x, y)) MATH2(m_fmod, (pyi_work(vm, 2048), fmod(x, y))) MATH2(m_hypot, hypot(x, y)) MATH2(m_pow, pow(x, y))

/* --- nt: one function --- */

FN(nt_listdir)
{
    ARGS(1, 1);
    WANT(0, PY_STR);
    const char *path = STR(arg[0])->s;
    const char *names = NULL;
    pyi_work(vm, ASKING + STR(arg[0])->len);
    if (vm->host.list && strlen(path) == STR(arg[0])->len && path[0] != '/' && path[0] != '\\' &&
        !strstr(path, "..") && !strchr(path, ':'))
        names = vm->file[0] = vm->host.list(vm->host.ctx, path);
    if (!names) return py_raise(vm, "IOError", "no such folder: %.200s", path);
    py_string *text = pyi_str(vm, names, strlen(names));
    pyi_free_files(vm);
    py_seq *q = pyi_seq(vm, PY_LIST, NULL, 0);
    for (char *p = text->s; *p;) {
        size_t one = strcspn(p, "\n");
        if (one) pyi_add(vm, q, py_strn(vm, p, one));
        p += one + (p[one] == '\n');
    }
    return OBJ(PY_LIST, q);
}

/* An exception keeps what it was made with. Its methods have None for a self until they
 * are asked for on an instance. */
FN(exception_init)
{
    if (self.kind == PY_INSTANCE) pyi_name(vm, INST(self)->dict, "args", py_tuple(vm, arg, n));
    return NONE;
}
FN(exception_str)
{
    ARGS(0, 0);
    py_val args = self.kind == PY_INSTANCE ? pyi_named(vm, INST(self)->dict, "args") : NUL;
    if (args.kind != PY_TUPLE || !SEQ(args)->n) return py_str(vm, "");
    return b_str(vm, NUL, SEQ(args)->n == 1 ? SEQ(args)->v : &args, 1);
}

static void fill(py_vm *vm, py_dict *d, const entry *list, size_t count)
{
    for (size_t i = 0; i < count; i++)
        pyi_name(vm, d, list[i].name, py_native(vm, list[i].name, list[i].fn, NUL));
}

py_val py_module(py_vm *vm, const char *name, const py_type *type)
{
    py_mod *m = pyi_new(vm, PY_MODULE, sizeof(*m));
    m->name = pyi_str(vm, name, strlen(name));
    m->dict = pyi_dict(vm);
    m->type = type;
    pyi_name(vm, m->dict, "__name__", OBJ(PY_STR, m->name));
    pyi_name(vm, vm->modules, name, OBJ(PY_MODULE, m));
    return OBJ(PY_MODULE, m);
}

void py_set(py_vm *vm, py_val module, const char *name, py_val value)
{
    if (module.kind == PY_MODULE) pyi_name(vm, MOD(module)->dict, name, value);
}

void pyi_builtins(py_vm *vm)
{
    static const entry NAMES[] = {
        { "abs", b_abs }, { "apply", b_apply }, { "callable", b_callable }, { "chr", b_chr },
        { "cmp", b_cmp }, { "delattr", b_delattr }, { "dir", b_dir }, { "divmod", b_divmod },
        { "filter", b_filter }, { "float", b_float }, { "getattr", b_getattr },
        { "globals", b_globals }, { "hasattr", b_hasattr }, { "hex", b_hex }, { "int", b_int },
        { "isinstance", b_isinstance }, { "issubclass", b_issubclass }, { "len", b_len },
        { "list", b_list }, { "long", b_int }, { "map", b_map }, { "max", b_max },
        { "min", b_min }, { "oct", b_oct }, { "ord", b_ord }, { "pow", b_pow },
        { "range", b_range }, { "reduce", b_reduce }, { "reload", b_reload },
        { "repr", b_repr }, { "round", b_round }, { "setattr", b_setattr }, { "str", b_str },
        { "tuple", b_tuple }, { "type", b_type }, { "xrange", b_range },
        { "__import__", b_import } };
    static const entry STRING[] = {
        { "atof", s_atof }, { "atoi", s_atoi }, { "atol", s_atoi },
        { "capitalize", s_capitalize }, { "center", s_center }, { "count", s_count },
        { "find", s_find }, { "index", s_index }, { "join", s_join }, { "joinfields", s_join },
        { "ljust", s_ljust }, { "lower", s_lower }, { "lstrip", s_lstrip },
        { "replace", s_replace }, { "rfind", s_rfind }, { "rjust", s_rjust },
        { "rstrip", s_rstrip }, { "split", s_split }, { "splitfields", s_split },
        { "strip", s_strip }, { "upper", s_upper }, { "zfill", s_zfill } };
    static const entry MATH[] = {
        { "acos", m_acos }, { "asin", m_asin }, { "atan", m_atan }, { "atan2", m_atan2 },
        { "ceil", m_ceil }, { "cos", m_cos }, { "exp", m_exp }, { "fabs", m_fabs },
        { "floor", m_floor }, { "fmod", m_fmod }, { "hypot", m_hypot }, { "log", m_log },
        { "pow", m_pow }, { "sin", m_sin }, { "sqrt", m_sqrt }, { "tan", m_tan } };
    static const entry NT[] = { { "listdir", nt_listdir } };
    static const char *const EXCEPTIONS[][2] = {
        { "Exception", NULL }, { "StandardError", "Exception" }, { "SystemExit", "Exception" },
        { "ArithmeticError", "StandardError" }, { "ZeroDivisionError", "ArithmeticError" },
        { "OverflowError", "ArithmeticError" }, { "FloatingPointError", "ArithmeticError" },
        { "AssertionError", "StandardError" }, { "AttributeError", "StandardError" },
        { "EnvironmentError", "StandardError" }, { "IOError", "EnvironmentError" },
        { "OSError", "EnvironmentError" }, { "ImportError", "StandardError" },
        { "LookupError", "StandardError" }, { "IndexError", "LookupError" },
        { "KeyError", "LookupError" }, { "MemoryError", "StandardError" },
        { "NameError", "StandardError" }, { "RuntimeError", "StandardError" },
        { "NotImplementedError", "RuntimeError" }, { "SyntaxError", "StandardError" },
        { "SystemError", "StandardError" }, { "TypeError", "StandardError" },
        { "ValueError", "StandardError" } };

    pyi_name(vm, vm->builtins, "None", NONE);
    pyi_name(vm, vm->builtins, "__debug__", py_int(1));
    fill(vm, vm->builtins, NAMES, COUNT(NAMES));
    for (size_t i = 0; i < COUNT(EXCEPTIONS); i++) {
        py_val base = EXCEPTIONS[i][1] ? pyi_named(vm, vm->builtins, EXCEPTIONS[i][1]) : NUL;
        py_class *k = pyi_new(vm, PY_CLASS, sizeof(*k));
        k->name = pyi_str(vm, EXCEPTIONS[i][0], strlen(EXCEPTIONS[i][0]));
        k->bases = pyi_seq(vm, PY_TUPLE, &base, base.kind != PY_NULL);
        k->dict = pyi_dict(vm);
        k->depth = base.kind ? CLS(base)->depth + 1 : 0;
        pyi_name(vm, vm->builtins, EXCEPTIONS[i][0], OBJ(PY_CLASS, k));
    }
    py_dict *exception = CLS(pyi_named(vm, vm->builtins, "Exception"))->dict;
    pyi_name(vm, exception, "__init__", py_native(vm, "__init__", exception_init, NONE));
    pyi_name(vm, exception, "__str__", py_native(vm, "__str__", exception_str, NONE));
    py_val m = py_module(vm, "string", NULL);
    fill(vm, MOD(m)->dict, STRING, COUNT(STRING));
    py_set(vm, m, "digits", py_str(vm, "0123456789"));
    py_set(vm, m, "lowercase", py_str(vm, "abcdefghijklmnopqrstuvwxyz"));
    py_set(vm, m, "uppercase", py_str(vm, "ABCDEFGHIJKLMNOPQRSTUVWXYZ"));
    py_set(vm, m, "letters", py_str(vm, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"));
    py_set(vm, m, "whitespace", py_str(vm, "\t\n\v\f\r "));
    m = py_module(vm, "math", NULL);
    fill(vm, MOD(m)->dict, MATH, COUNT(MATH));
    py_set(vm, m, "pi", py_float(3.14159265358979323846));
    py_set(vm, m, "e", py_float(2.7182818284590452354));
    m = py_module(vm, "nt", NULL);
    fill(vm, MOD(m)->dict, NT, COUNT(NT));
}
