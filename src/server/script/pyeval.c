#include "pyint.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- exceptions --- */

void pyi_throw(py_vm *vm, py_val exc, py_val value)
{
    vm->exc = exc;
    vm->exc_value = value.kind ? value : NONE;
}

py_val py_raise(py_vm *vm, const char *exception, const char *fmt, ...)
{
    char text[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    vm->trace[0] = '\0';
    py_val exc = pyi_named(vm, vm->builtins, exception);
    pyi_throw(vm, exc.kind ? exc : py_str(vm, exception), py_str(vm, text));
    return NUL;
}

static void came_through(py_vm *vm, const py_code *c, int line)
{
    size_t had = strlen(vm->trace);
    snprintf(vm->trace + had, sizeof(vm->trace) - had, " <- %.60s:%d %.40s",
             c->file->s, line, c->name->s);
}

bool pyi_is_sub(py_vm *vm, const py_class *cls, const py_class *of)
{
    pyi_work(vm, 0);
    if (cls == of) return true;
    for (int i = 0; i < cls->bases->n; i++)             /* PY_CLASSES deep at most */
        if (pyi_is_sub(vm, CLS(cls->bases->v[i]), of)) return true;
    return false;
}

static bool matches(py_vm *vm, py_val exc, py_val want)
{
    if (want.kind == PY_TUPLE) {
        for (int i = 0; i < SEQ(want)->n; i++) {
            pyi_work(vm, 0);
            if (SEQ(want)->v[i].kind != PY_TUPLE && matches(vm, exc, SEQ(want)->v[i])) return true;
        }
        return false;
    }
    if (exc.kind == PY_CLASS && want.kind == PY_CLASS) return pyi_is_sub(vm, CLS(exc), CLS(want));
    return exc.kind == PY_STR && want.kind == PY_STR && py_equal(vm, exc, want);
}

/* A class raised becomes an instance of it, with its value as what it is made from. */
static void make_instance(py_vm *vm)
{
    py_val exc = vm->exc, value = vm->exc_value;
    if (exc.kind != PY_CLASS) return;
    if (value.kind == PY_INSTANCE && pyi_is_sub(vm, INST(value)->cls, CLS(exc))) return;
    vm->exc = vm->exc_value = NUL;
    py_val made = value.kind == PY_TUPLE
        ? pyi_apply(vm, exc, SEQ(value)->v, SEQ(value)->n, NULL, 0)
        : pyi_apply(vm, exc, &value, value.kind != PY_NONE && value.kind != PY_NULL, NULL, 0);
    if (made.kind) pyi_throw(vm, exc, made);
}

/* --- attributes --- */

py_val pyi_in_class(py_vm *vm, py_class *cls, py_val name)
{
    py_val v = pyi_find(vm, cls->dict, name);
    for (int i = 0; !v.kind && i < cls->bases->n; i++)
        v = pyi_in_class(vm, CLS(cls->bases->v[i]), name);
    return v;
}

static py_val method(py_vm *vm, py_val fn, py_val self, py_class *cls)
{
    if (fn.kind == PY_NATIVE && ((py_nativef *)fn.u.o)->self.kind == PY_NONE && self.kind)
        return py_native(vm, ((py_nativef *)fn.u.o)->name, ((py_nativef *)fn.u.o)->fn, self);
    if (fn.kind != PY_FUNC) return fn;
    py_method *m = pyi_new(vm, PY_METHOD, sizeof(*m));
    m->func = FUNC(fn);
    m->self = self;
    m->cls = cls;
    return OBJ(PY_METHOD, m);
}

static py_val a_name(py_string *s) { return OBJ(PY_STR, s); }

py_val pyi_attr(py_vm *vm, py_val of, py_val name)
{
    const char *n = STR(name)->s;
    py_val v = NUL;
    switch (of.kind) {
    case PY_NULL: return NUL;
    case PY_INSTANCE: {
        py_class *cls = INST(of)->cls;
        if (!strcmp(n, "__dict__")) return OBJ(PY_DICT, INST(of)->dict);
        if (!strcmp(n, "__class__")) return OBJ(PY_CLASS, cls);
        v = pyi_find(vm, INST(of)->dict, name);
        if (v.kind) return v;
        v = pyi_in_class(vm, cls, name);
        if (v.kind) return method(vm, v, of, cls);
        py_val hook = pyi_in_class(vm, cls, py_str(vm, "__getattr__"));
        if (hook.kind) return pyi_apply(vm, method(vm, hook, of, cls), &name, 1, NULL, 0);
        return py_raise(vm, "AttributeError", "%.100s instance has no %.200s", cls->name->s, n);
    }
    case PY_CLASS:
        if (!strcmp(n, "__dict__")) return OBJ(PY_DICT, CLS(of)->dict);
        if (!strcmp(n, "__name__")) return a_name(CLS(of)->name);
        if (!strcmp(n, "__bases__")) return OBJ(PY_TUPLE, CLS(of)->bases);
        v = pyi_in_class(vm, CLS(of), name);
        if (v.kind) return method(vm, v, NUL, CLS(of));
        return py_raise(vm, "AttributeError", "class %.100s has no %.200s", CLS(of)->name->s, n);
    case PY_MODULE:
        if (!strcmp(n, "__dict__")) return OBJ(PY_DICT, MOD(of)->dict);
        v = pyi_find(vm, MOD(of)->dict, name);
        if (!v.kind && MOD(of)->type) v = MOD(of)->type->attr(vm, of, n);
        if (v.kind || vm->exc.kind) return v;
        return py_raise(vm, "AttributeError", "%.100s has no %.200s", MOD(of)->name->s, n);
    case PY_FUNC:
        if (!strcmp(n, "func_name") || !strcmp(n, "__name__")) return a_name(FUNC(of)->code->name);
        if (!strcmp(n, "func_code")) return OBJ(PY_CODE, FUNC(of)->code);
        if (!strcmp(n, "func_doc") || !strcmp(n, "__doc__")) return FUNC(of)->doc;
        if (!strcmp(n, "func_globals")) return OBJ(PY_DICT, FUNC(of)->globals);
        break;
    case PY_METHOD: {
        const py_method *m = (const py_method *)of.u.o;
        if (!strcmp(n, "im_self")) return m->self.kind ? m->self : NONE;
        if (!strcmp(n, "im_func")) return OBJ(PY_FUNC, m->func);
        if (!strcmp(n, "im_class")) return OBJ(PY_CLASS, m->cls);
        if (!strcmp(n, "__name__")) return a_name(m->func->code->name);
        if (!strcmp(n, "__doc__")) return m->func->doc;
        break;
    }
    case PY_CODE: {
        const py_code *c = (const py_code *)of.u.o;
        if (!strcmp(n, "co_name")) return a_name(c->name);
        if (!strcmp(n, "co_filename")) return a_name(c->file);
        if (!strcmp(n, "co_argcount")) return py_int(c->args);
        break;
    }
    case PY_HOST:
        v = ((const py_hostobj *)of.u.o)->type->attr(vm, of, n);
        if (v.kind || vm->exc.kind) return v;
        break;
    default:
        v = pyi_type_attr(vm, of, n);
        if (v.kind || vm->exc.kind) return v;
        break;
    }
    return py_raise(vm, "AttributeError", "'%.100s' object has no %.200s", pyi_kind(of), n);
}

bool pyi_set_attr(py_vm *vm, py_val of, py_val name, py_val value)
{
    py_dict *d = NULL;
    const char *n = STR(name)->s;
    if (of.kind == PY_INSTANCE) {
        d = INST(of)->dict;
        py_val hook = pyi_in_class(vm, INST(of)->cls, py_str(vm, value.kind ? "__setattr__" : "__delattr__"));
        if (hook.kind) {
            py_val arg[2] = { name, value };
            return pyi_apply(vm, method(vm, hook, of, INST(of)->cls), arg, value.kind ? 2 : 1,
                             NULL, 0).kind != PY_NULL;
        }
        if (value.kind == PY_CLASS && !strcmp(n, "__class__")) { INST(of)->cls = CLS(value); return true; }
    } else if (of.kind == PY_CLASS) {
        d = CLS(of)->dict;
    } else if (of.kind == PY_MODULE) {
        d = MOD(of)->dict;
    }
    if (!d) {
        py_raise(vm, "AttributeError", "%.100s of a '%.100s' cannot be set", n, pyi_kind(of));
        return false;
    }
    if (value.kind) return pyi_put(vm, d, name, value);
    if (pyi_del(vm, d, name)) return true;
    if (!vm->exc.kind) py_raise(vm, "AttributeError", "%.200s", n);
    return false;
}

/* --- arithmetic --- */

enum { POWER = 19, TIMES, DIVIDE, MODULO, PLUS, MINUS, LEFT = 62, RIGHT, AND, XOR, OR };

static py_val overflow(py_vm *vm) { return py_raise(vm, "OverflowError", "integer too large"); }

static py_val of_ints(py_vm *vm, int op, i32 a, i32 b)
{
    long long r = 0;
    switch (op) {
    case PLUS:  r = (long long)a + b; break;
    case MINUS: r = (long long)a - b; break;
    case TIMES: r = (long long)a * b; break;
    case DIVIDE: case MODULO: {
        if (!b) return py_raise(vm, "ZeroDivisionError", "integer division or modulo");
        long long q = (long long)a / b, m = (long long)a % b;
        if (m && (m < 0) != (b < 0)) { q--; m += b; }   /* rounds down, as Python does */
        r = op == DIVIDE ? q : m;
        break;
    }
    case POWER:
        if (b < 0) return a ? py_raise(vm, "ValueError", "integer to the negative power")
                            : py_raise(vm, "ZeroDivisionError", "0 to the negative power");
        r = 1;
        if (a == 0 || a == 1) return py_int(b ? a : 1);
        if (a == -1) return py_int(b & 1 ? -1 : 1);
        for (; b > 0; b--) {
            r *= a;
            if (r > 2147483647LL || r < -2147483648LL) return overflow(vm);
        }
        break;
    case LEFT:
        if (b < 0) return py_raise(vm, "ValueError", "negative shift count");
        return py_int(b > 31 ? 0 : (i32)((u32)a << b));
    case RIGHT:
        if (b < 0) return py_raise(vm, "ValueError", "negative shift count");
        return py_int(b > 31 ? (a < 0 ? -1 : 0) : a < 0 ? ~(~a >> b) : a >> b);
    case AND: return py_int(a & b);
    case XOR: return py_int(a ^ b);
    default:  return py_int(a | b);
    }
    return r > 2147483647LL || r < -2147483648LL ? overflow(vm) : py_int((i32)r);
}

static py_val of_floats(py_vm *vm, int op, double a, double b)
{
    switch (op) {
    case PLUS:  return py_float(a + b);
    case MINUS: return py_float(a - b);
    case TIMES: return py_float(a * b);
    case DIVIDE:
        return b != 0 ? py_float(a / b) : py_raise(vm, "ZeroDivisionError", "float division");
    case MODULO: {
        if (b == 0) return py_raise(vm, "ZeroDivisionError", "float modulo");
        pyi_work(vm, 2048);                     /* one bit after the other, in some libraries */
        double m = fmod(a, b);
        return py_float(m != 0 && (m < 0) != (b < 0) ? m + b : m);
    }
    case POWER: {
        double r;
        if (a == 0 && b < 0) return py_raise(vm, "ZeroDivisionError", "0.0 to a negative power");
        r = pow(a, b);
        return isfinite(r) ? py_float(r) : py_raise(vm, "ValueError", "power out of range");
    }
    default: return NUL;
    }
}

static py_val repeated(py_vm *vm, py_val what, i32 times)
{
    size_t len = what.kind == PY_STR ? STR(what)->len : (size_t)SEQ(what)->n;
    if (times < 0 || !len) times = 0;
    if (times && (size_t)times > 0x100000 / len) return py_raise(vm, "MemoryError", "too long");
    if (what.kind == PY_STR) {
        py_string *s = pyi_str(vm, NULL, len * (size_t)times);
        for (i32 i = 0; i < times; i++) memcpy(s->s + len * (size_t)i, STR(what)->s, len);
        return OBJ(PY_STR, s);
    }
    py_seq *q = pyi_seq(vm, what.kind, NULL, 0);
    for (i32 i = 0; i < times; i++)
        for (size_t k = 0; k < len; k++) pyi_add(vm, q, SEQ(what)->v[k]);
    return OBJ(what.kind, q);
}

py_val pyi_binary(py_vm *vm, int op, py_val a, py_val b)
{
    static const struct { int op; const char *name, *back; } SPECIAL[] = {
        { PLUS, "__add__", "__radd__" }, { MINUS, "__sub__", "__rsub__" },
        { TIMES, "__mul__", "__rmul__" }, { DIVIDE, "__div__", "__rdiv__" },
        { MODULO, "__mod__", "__rmod__" }, { POWER, "__pow__", "__rpow__" },
        { AND, "__and__", "__rand__" }, { OR, "__or__", "__ror__" },
        { XOR, "__xor__", "__rxor__" }, { LEFT, "__lshift__", "__rlshift__" },
        { RIGHT, "__rshift__", "__rrshift__" },
    };
    if (a.kind == PY_INT && b.kind == PY_INT) return of_ints(vm, op, a.u.i, b.u.i);
    bool numbers = (a.kind == PY_INT || a.kind == PY_FLOAT) && (b.kind == PY_INT || b.kind == PY_FLOAT);
    if (numbers && op < LEFT) return of_floats(vm, op, py_number(a, 0), py_number(b, 0));
    if (a.kind == PY_INSTANCE || b.kind == PY_INSTANCE || a.kind == PY_HOST) {
        for (size_t i = 0; i < sizeof(SPECIAL) / sizeof(SPECIAL[0]); i++) {
            if (SPECIAL[i].op != op) continue;
            py_val name = py_str(vm, SPECIAL[i].name), back = py_str(vm, SPECIAL[i].back);
            if (a.kind == PY_HOST ||
                (a.kind == PY_INSTANCE && pyi_in_class(vm, INST(a)->cls, name).kind))
                return pyi_apply(vm, pyi_attr(vm, a, name), &b, 1, NULL, 0);
            if (b.kind == PY_INSTANCE && pyi_in_class(vm, INST(b)->cls, back).kind)
                return pyi_apply(vm, pyi_attr(vm, b, back), &a, 1, NULL, 0);
        }
    }
    if (op == MODULO && a.kind == PY_STR) return pyi_format(vm, a, b);
    if (op == PLUS && a.kind == b.kind) {
        if (a.kind == PY_STR) {
            py_string *s = pyi_str(vm, NULL, (size_t)STR(a)->len + STR(b)->len);
            memcpy(s->s, STR(a)->s, STR(a)->len);
            memcpy(s->s + STR(a)->len, STR(b)->s, STR(b)->len);
            return OBJ(PY_STR, s);
        }
        if (IS_SEQ(a)) {
            py_seq *q = pyi_seq(vm, a.kind, SEQ(a)->v, SEQ(a)->n);
            for (int i = 0, n = SEQ(b)->n; i < n; i++) pyi_add(vm, q, SEQ(b)->v[i]);
            return OBJ(a.kind, q);
        }
    }
    if (op == TIMES) {
        if ((a.kind == PY_STR || IS_SEQ(a)) && b.kind == PY_INT) return repeated(vm, a, b.u.i);
        if ((b.kind == PY_STR || IS_SEQ(b)) && a.kind == PY_INT) return repeated(vm, b, a.u.i);
    }
    return py_raise(vm, "TypeError", "'%.60s' and '%.60s' do not go together", pyi_kind(a), pyi_kind(b));
}

/* --- parts of things --- */

static int length(py_val v) { return v.kind == PY_STR ? (int)STR(v)->len : SEQ(v)->n; }

static py_val cut(py_vm *vm, py_val of, py_val from, py_val to)
{
    if (of.kind != PY_STR && !IS_SEQ(of)) return py_raise(vm, "TypeError", "only a sequence can be sliced");
    if ((from.kind && from.kind != PY_INT && from.kind != PY_NONE) ||
        (to.kind && to.kind != PY_INT && to.kind != PY_NONE))
        return py_raise(vm, "TypeError", "slice index must be int");
    int n = length(of), a = from.kind == PY_INT ? from.u.i : 0, b = to.kind == PY_INT ? to.u.i : n;
    if (a < 0) a = a + n < 0 ? 0 : a + n;
    if (b < 0) b += n;
    if (b > n) b = n;
    if (a > n) a = n;
    if (b < a) b = a;
    if (of.kind == PY_STR) return py_strn(vm, STR(of)->s + a, (size_t)(b - a));
    return OBJ(of.kind, pyi_seq(vm, of.kind, b > a ? SEQ(of)->v + a : NULL, b - a));
}

static bool cut_in(py_vm *vm, py_val of, py_val from, py_val to, py_val with)
{
    if (of.kind != PY_LIST || (with.kind && !IS_SEQ(with)) ||
        (from.kind && from.kind != PY_INT) || (to.kind && to.kind != PY_INT)) {
        py_raise(vm, "TypeError", "cannot assign to this slice");
        return false;
    }
    int n = SEQ(of)->n, a = from.kind ? from.u.i : 0, b = to.kind ? to.u.i : n;
    if (a < 0) a = a + n < 0 ? 0 : a + n;
    if (b < 0) b += n;
    if (a > n) a = n;
    if (b > n) b = n;
    if (b < a) b = a;
    py_seq *q = pyi_seq(vm, PY_LIST, NULL, 0), *l = SEQ(of);
    for (int i = 0; i < a; i++) pyi_add(vm, q, l->v[i]);
    for (int i = 0; with.kind && i < SEQ(with)->n; i++) pyi_add(vm, q, SEQ(with)->v[i]);
    for (int i = b; i < n; i++) pyi_add(vm, q, l->v[i]);
    py_seq was = *l;
    l->v = q->v; l->n = q->n; l->cap = q->cap;
    q->v = was.v; q->n = was.n; q->cap = was.cap;
    return true;
}

py_val pyi_item(py_vm *vm, py_val of, py_val key)
{
    if (of.kind == PY_DICT) {
        py_val v = pyi_find(vm, DICT(of), key);
        if (v.kind || vm->exc.kind) return v;
        py_string *s = pyi_repr(vm, key, true);
        return s ? py_raise(vm, "KeyError", "%.200s", s->s) : NUL;
    }
    if (of.kind == PY_INSTANCE)
        return pyi_apply(vm, pyi_attr(vm, of, py_str(vm, "__getitem__")), &key, 1, NULL, 0);
    if (of.kind != PY_STR && !IS_SEQ(of))
        return py_raise(vm, "TypeError", "'%.100s' has no items", pyi_kind(of));
    if (key.kind != PY_INT) return py_raise(vm, "TypeError", "sequence subscript must be int");
    int n = length(of), i = key.u.i < 0 ? key.u.i + n : key.u.i;
    if (i < 0 || i >= n) return py_raise(vm, "IndexError", "index out of range");
    return of.kind == PY_STR ? py_strn(vm, STR(of)->s + i, 1) : SEQ(of)->v[i];
}

static bool set_item(py_vm *vm, py_val of, py_val key, py_val value)
{
    if (of.kind == PY_DICT) {
        if (value.kind) return pyi_put(vm, DICT(of), key, value);
        if (pyi_del(vm, DICT(of), key)) return true;
        if (!vm->exc.kind) py_raise(vm, "KeyError", "no such key");
        return false;
    }
    if (of.kind == PY_INSTANCE) {
        py_val arg[2] = { key, value };
        return pyi_apply(vm, pyi_attr(vm, of, py_str(vm, value.kind ? "__setitem__" : "__delitem__")),
                         arg, value.kind ? 2 : 1, NULL, 0).kind != PY_NULL;
    }
    if (of.kind == PY_HOST && value.kind) {     /* a thing of the host's that takes items says so */
        const py_type *type = py_host_type(of);
        const py_val take = type && type->attr ? type->attr(vm, of, "__setitem__") : (py_val){ .kind = PY_NULL };
        py_val arg[2] = { key, value };
        if (take.kind == PY_NATIVE) return pyi_apply(vm, take, arg, 2, NULL, 0).kind != PY_NULL;
    }
    if (of.kind != PY_LIST || key.kind != PY_INT) {
        py_raise(vm, "TypeError", "'%.100s' items cannot be set so", pyi_kind(of));
        return false;
    }
    py_seq *l = SEQ(of);
    int i = key.u.i < 0 ? key.u.i + l->n : key.u.i;
    if (i < 0 || i >= l->n) { py_raise(vm, "IndexError", "list index out of range"); return false; }
    if (value.kind) l->v[i] = value;
    else {
        pyi_work(vm, (size_t)(l->n - i) * sizeof(py_val));
        memmove(l->v + i, l->v + i + 1, (size_t)(l->n - i - 1) * sizeof(py_val));
        l->n--;
    }
    return true;
}

static int is_in(py_vm *vm, py_val what, py_val of)     /* -1: raised */
{
    if (of.kind == PY_STR) {
        if (what.kind != PY_STR || STR(what)->len != 1) {
            py_raise(vm, "TypeError", "string member test needs char left operand");
            return -1;
        }
        pyi_work(vm, STR(of)->len);
        return memchr(STR(of)->s, STR(what)->s[0], STR(of)->len) != NULL;
    }
    if (IS_SEQ(of)) {
        for (int i = 0; i < SEQ(of)->n; i++) {
            bool same = py_equal(vm, SEQ(of)->v[i], what);
            if (vm->exc.kind) return -1;
            if (same) return 1;
        }
        return 0;
    }
    py_raise(vm, "TypeError", "'in' needs a sequence");
    return -1;
}

static bool same_thing(py_val a, py_val b)
{
    if (a.kind != b.kind) return false;
    if (a.kind == PY_INT) return a.u.i == b.u.i;
    if (a.kind == PY_FLOAT) return a.u.f == b.u.f;
    return a.kind < PY_STR || a.u.o == b.u.o;
}

/* --- running --- */

typedef struct { int kind, handler, level; } block;
enum { NOT, EXCEPTION, RETURN, BREAK };
enum { LOOP = 120, EXCEPT = 121, FINALLY = 122 };

static void broken(py_vm *vm) { pyi_stop(vm, "stopped: broken compiled code"); }

static bool from_import(py_vm *vm, py_val module, py_val name, py_dict *into, py_code *c, py_val *fast)
{
    if (!pyi_submodule(vm, module, name)) return false;
    if (!strcmp(STR(name)->s, "*")) {
        if (module.kind != PY_MODULE) return true;
        py_dict *d = MOD(module)->dict;
        pyi_work(vm, (size_t)d->used * sizeof(py_entry));
        for (int i = 0; i < d->used; i++)
            if (d->e[i].key.kind == PY_STR && STR(d->e[i].key)->s[0] != '_' &&
                !pyi_put(vm, into, d->e[i].key, d->e[i].value)) return false;
        return true;
    }
    py_val v = pyi_attr(vm, module, name);
    if (!v.kind) {
        if (vm->exc.kind == PY_CLASS && !strcmp(CLS(vm->exc)->name->s, "AttributeError"))
            py_raise(vm, "ImportError", "cannot import name %.200s", STR(name)->s);
        return false;
    }
    for (int i = 0; (c->flags & CO_OPTIMIZED) && i < c->vars->n; i++)
        if (py_equal(vm, c->vars->v[i], name)) { fast[i] = v; return true; }
    return pyi_put(vm, into, name, v);
}

static py_val run(py_vm *vm, py_code *c, py_dict *globals, py_dict *locals, py_val *fast)
{
    const u8 *code = (const u8 *)c->code->s;
    const int size = (int)c->code->len;
    py_val *const stack = fast + c->locals, result = NUL;
    block blocks[20];
    int at = 0, sp = 0, nb = 0, line = c->line, why = NOT;
    u32 more = 0;

#define PUSH(x) do { if (sp >= c->stack) broken(vm); stack[sp] = (x); sp++; } while (0)
#define NEED(k) do { if (sp < (k)) broken(vm); } while (0)
#define POP()   (stack[--sp])
#define TOP()   (stack[sp - 1])
#define NAME()  (arg < c->names->n ? c->names->v[arg] : (broken(vm), NUL))
#define FAIL_IF(cond) if (cond) { why = EXCEPTION; break; }
#define PUSH_OR_FAIL(x) { py_val got_ = (x); FAIL_IF(!got_.kind); PUSH(got_); }

    for (;;) {
        if (vm->steps >= vm->step_limit) pyi_stop(vm, "stopped: a script ran for too long");
        vm->steps++;
        if (at < 0 || at >= size) broken(vm);
        int op = code[at++], arg = 0;
        if (op >= 90) {
            if (at + 2 > size) broken(vm);
            if (more > 0x7f) broken(vm);
            arg = (int)(code[at] | (u32)code[at + 1] << 8 | more << 16);
            at += 2;
        }
        more = 0;
        why = NOT;
        switch (op) {
        case 1: NEED(1); sp--; break;
        case 2: { NEED(2); py_val t = stack[sp - 1]; stack[sp - 1] = stack[sp - 2]; stack[sp - 2] = t; break; }
        case 3: { NEED(3); py_val t = stack[sp - 1]; stack[sp - 1] = stack[sp - 2];
                  stack[sp - 2] = stack[sp - 3]; stack[sp - 3] = t; break; }
        case 4: { NEED(1); py_val t = TOP(); PUSH(t); break; }
        case 10: case 11: case 15: {
            NEED(1);
            py_val v = POP();
            if (v.kind == PY_INSTANCE) {
                const char *n = op == 10 ? "__pos__" : op == 11 ? "__neg__" : "__invert__";
                PUSH_OR_FAIL(pyi_apply(vm, pyi_attr(vm, v, py_str(vm, n)), NULL, 0, NULL, 0));
            } else if (v.kind == PY_INT) {
                if (op == 11 && v.u.i == (-2147483647 - 1)) { overflow(vm); why = EXCEPTION; break; }
                PUSH(py_int(op == 10 ? v.u.i : op == 11 ? -v.u.i : ~v.u.i));
            } else if (v.kind == PY_FLOAT && op != 15) {
                PUSH(py_float(op == 10 ? v.u.f : -v.u.f));
            } else {
                py_raise(vm, "TypeError", "bad operand for a sign");
                why = EXCEPTION;
            }
            break;
        }
        case 12: { NEED(1); py_val v = POP(); bool t = py_true(vm, v); FAIL_IF(vm->exc.kind); PUSH(py_int(!t)); break; }
        case 13: { NEED(1); py_string *s = pyi_repr(vm, POP(), false); FAIL_IF(!s); PUSH(OBJ(PY_STR, s)); break; }
        case 19: case 20: case 21: case 22: case 23: case 24:
        case 62: case 63: case 64: case 65: case 66: {
            NEED(2);
            py_val b = POP(), a = POP();
            PUSH_OR_FAIL(pyi_binary(vm, op, a, b));
            break;
        }
        case 25: { NEED(2); py_val k = POP(), v = POP(); PUSH_OR_FAIL(pyi_item(vm, v, k)); break; }
        case 30: case 31: case 32: case 33:
        case 40: case 41: case 42: case 43:
        case 50: case 51: case 52: case 53: {
            NEED(1 + !!(op % 10 & 1) + !!(op % 10 & 2) + (op / 10 == 4));
            py_val to = op % 10 & 2 ? POP() : NUL, from = op % 10 & 1 ? POP() : NUL, of = POP();
            if (op < 40) PUSH_OR_FAIL(cut(vm, of, from, to))
            else FAIL_IF(!cut_in(vm, of, from, to, op < 50 ? POP() : NUL));
            break;
        }
        case 60: { NEED(3); py_val k = POP(), of = POP(), v = POP(); FAIL_IF(!set_item(vm, of, k, v)); break; }
        case 61: { NEED(2); py_val k = POP(), of = POP(); FAIL_IF(!set_item(vm, of, k, NUL)); break; }
        case 70: NEED(1); sp--; break;
        case 71: {
            NEED(1);
            py_string *s = pyi_repr(vm, POP(), true);
            FAIL_IF(!s);
            pyi_work(vm, s->len);
            if (vm->host.say && vm->said < PY_SAYS) {   /* no more, or it fills the log */
                if (s->len > 1000) s = pyi_str(vm, s->s, 1000);
                vm->said += s->len + 1;
                vm->host.say(vm->host.ctx, s->s);
            }
            break;
        }
        case 72: break;
        case 80: why = BREAK; break;
        case 82: PUSH(OBJ(PY_DICT, locals)); break;
        case 83: NEED(1); result = POP(); why = RETURN; break;
        case 87: if (!nb) broken(vm); sp = blocks[--nb].level < sp ? blocks[nb].level : sp; break;
        case 88: {                              /* the end of a finally, or no except fits */
            NEED(1);
            py_val v = POP();
            if (v.kind == PY_INT) {
                why = v.u.i;
                if (why == RETURN) { NEED(1); result = POP(); }
                else if (why != BREAK) broken(vm);
            } else if (v.kind == PY_STR || v.kind == PY_CLASS) {
                NEED(2);
                py_val value = POP();
                sp--;
                pyi_throw(vm, v, value);
                why = EXCEPTION;
            } else if (v.kind != PY_NONE) {
                broken(vm);
            }
            break;
        }
        case 89: {
            NEED(3);
            py_val dict = POP(), bases = POP(), name = POP();
            bool ok = dict.kind == PY_DICT && bases.kind == PY_TUPLE && name.kind == PY_STR;
            if (ok) pyi_work(vm, (size_t)SEQ(bases)->n * 64);
            for (int i = 0; ok && i < SEQ(bases)->n; i++) ok = SEQ(bases)->v[i].kind == PY_CLASS;
            if (!ok) { py_raise(vm, "TypeError", "a class can only be made from classes"); why = EXCEPTION; break; }
            py_class *k = pyi_new(vm, PY_CLASS, sizeof(*k));
            k->name = STR(name);
            k->bases = SEQ(bases);
            k->dict = DICT(dict);
            for (int i = 0; i < k->bases->n; i++)
                if (CLS(k->bases->v[i])->depth >= k->depth) k->depth = CLS(k->bases->v[i])->depth + 1;
            if (k->depth > PY_CLASSES) { py_raise(vm, "TypeError", "too many classes below one another"); why = EXCEPTION; break; }
            py_val module = pyi_named(vm, globals, "__name__");
            if (module.kind) pyi_name(vm, k->dict, "__module__", module);
            PUSH(OBJ(PY_CLASS, k));
            break;
        }
        case 90: { NEED(1); py_val name = NAME(); FAIL_IF(!pyi_put(vm, locals, name, POP())); break; }
        case 91: case 98:
            if (!pyi_del(vm, op == 98 ? globals : locals, NAME())) {
                py_raise(vm, "NameError", "%.200s", STR(NAME())->s);
                why = EXCEPTION;
            }
            break;
        case 92: case 93: {
            NEED(1);
            py_val v = POP();
            if (!IS_SEQ(v) && v.kind != PY_STR) { py_raise(vm, "TypeError", "unpack non-sequence"); why = EXCEPTION; break; }
            if (length(v) != arg) { py_raise(vm, "ValueError", "unpack of wrong size"); why = EXCEPTION; break; }
            for (int i = arg; i-- > 0;) PUSH(v.kind == PY_STR ? py_strn(vm, STR(v)->s + i, 1) : SEQ(v)->v[i]);
            break;
        }
        case 95: { NEED(2); py_val name = NAME(), of = POP(), v = POP(); FAIL_IF(!pyi_set_attr(vm, of, name, v)); break; }
        case 96: { NEED(1); py_val name = NAME(); FAIL_IF(!pyi_set_attr(vm, POP(), name, NUL)); break; }
        case 97: { NEED(1); py_val name = NAME(); FAIL_IF(!pyi_put(vm, globals, name, POP())); break; }
        case 100: if (arg >= c->consts->n) broken(vm); PUSH(c->consts->v[arg]); break;
        case 101: case 116: {
            py_val name = NAME(), v = op == 101 ? pyi_find(vm, locals, name) : NUL;
            if (!v.kind) v = pyi_find(vm, globals, name);
            if (!v.kind) v = pyi_find(vm, vm->builtins, name);
            if (!v.kind) { py_raise(vm, "NameError", "%.200s", STR(name)->s); why = EXCEPTION; break; }
            PUSH(v);
            break;
        }
        case 102: case 103: {
            NEED(arg);
            py_kind kind = op == 102 ? PY_TUPLE : PY_LIST;
            py_seq *q = pyi_seq(vm, kind, arg ? stack + sp - arg : NULL, arg);
            sp -= arg;
            PUSH(OBJ(kind, q));
            break;
        }
        case 104: PUSH(OBJ(PY_DICT, pyi_dict(vm))); break;
        case 105: { NEED(1); py_val name = NAME(); PUSH_OR_FAIL(pyi_attr(vm, POP(), name)); break; }
        case 106: {
            NEED(2);
            py_val b = POP(), a = POP();
            bool r = false;
            if (arg == 6 || arg == 7) {
                int in = is_in(vm, a, b);
                FAIL_IF(in < 0);
                r = (arg == 6) == (in == 1);
            } else if (arg == 8 || arg == 9) {
                r = same_thing(a, b) == (arg == 8);
            } else if (arg == 10) {
                r = matches(vm, a, b);
            } else {
                int d = pyi_cmp(vm, a, b);
                FAIL_IF(vm->exc.kind);
                r = arg == 0 ? d < 0 : arg == 1 ? d <= 0 : arg == 2 ? d == 0 : arg == 3 ? d != 0 :
                    arg == 4 ? d > 0 : d >= 0;
            }
            PUSH(py_int(r));
            break;
        }
        case 107: {                             /* import a.b gives a, from a.b import c gives b */
            py_val name = NAME();
            bool from = at < size && code[at] == 108;
            PUSH_OR_FAIL(pyi_import(vm, STR(name)->s, globals, from));
            break;
        }
        case 108: {
            NEED(1);
            py_val name = NAME();
            if (!locals) locals = pyi_dict(vm);
            FAIL_IF(!from_import(vm, TOP(), name, locals, c, fast));
            break;
        }
        case 110: at += arg; break;
        case 111: case 112: {
            NEED(1);
            bool t = py_true(vm, TOP());
            FAIL_IF(vm->exc.kind);
            if (t == (op == 112)) at += arg;
            break;
        }
        case 113: at = arg; break;
        case 114: {
            NEED(2);
            py_val i = stack[sp - 1], of = stack[sp - 2], v;
            if (i.kind != PY_INT || i.u.i < 0 || i.u.i == 2147483647) broken(vm);
            if (of.kind == PY_STR || IS_SEQ(of)) {
                if (i.u.i >= length(of)) { sp -= 2; at += arg; break; }
                v = of.kind == PY_STR ? py_strn(vm, STR(of)->s + i.u.i, 1) : SEQ(of)->v[i.u.i];
            } else {
                if (of.kind != PY_INSTANCE) {
                    py_raise(vm, "TypeError", "loop over non-sequence");
                    why = EXCEPTION;
                    break;
                }
                v = pyi_item(vm, of, i);
                if (!v.kind) {
                    if (vm->exc.kind != PY_CLASS || strcmp(CLS(vm->exc)->name->s, "IndexError")) {
                        why = EXCEPTION;
                        break;
                    }
                    vm->exc = vm->exc_value = NUL;
                    sp -= 2;
                    at += arg;
                    break;
                }
            }
            stack[sp - 1].u.i++;
            PUSH(v);
            break;
        }
        case 120: case 121: case 122:
            if (nb == 20) broken(vm);
            blocks[nb++] = (block){ op, at + arg, sp };
            break;
        case 124:
            if (arg >= c->locals) broken(vm);
            if (!fast[arg].kind) {
                py_raise(vm, "NameError", "%.200s", arg < c->vars->n ? STR(c->vars->v[arg])->s : "?");
                why = EXCEPTION;
                break;
            }
            PUSH(fast[arg]);
            break;
        case 125: NEED(1); if (arg >= c->locals) broken(vm); fast[arg] = POP(); break;
        case 126: if (arg >= c->locals) broken(vm); fast[arg] = NUL; break;
        case 127: line = arg; break;
        case 130: {
            NEED(arg);
            if (arg > 3) broken(vm);
            if (arg == 3) sp--;                 /* a traceback */
            py_val value = arg >= 2 ? POP() : NUL, exc = arg ? POP() : NUL;
            if (!arg) { exc = vm->caught; value = vm->caught_value; }   /* once more */
            while (exc.kind == PY_TUPLE && SEQ(exc)->n) { pyi_work(vm, 0); exc = SEQ(exc)->v[0]; }
            vm->trace[0] = '\0';
            why = EXCEPTION;
            if (exc.kind == PY_INSTANCE) { value = exc; exc = OBJ(PY_CLASS, INST(exc)->cls); }
            if (exc.kind == PY_STR || exc.kind == PY_CLASS) pyi_throw(vm, exc, value);
            else py_raise(vm, "TypeError", "exceptions must be strings, classes, or instances");
            if (exc.kind == PY_CLASS) make_instance(vm);
            break;
        }
        case 131: {
            int n = arg & 0xff, keys = arg >> 8 & 0xff;
            NEED(n + 2 * keys + 1);
            sp -= n + 2 * keys + 1;
            for (int i = 0; i < keys; i++)
                if (stack[sp + 1 + n + 2 * i].kind != PY_STR) broken(vm);
            PUSH_OR_FAIL(pyi_apply(vm, stack[sp], stack + sp + 1, n, stack + sp + 1 + n, keys));
            break;
        }
        case 132: {
            NEED(arg + 1);
            py_val v = POP();
            if (v.kind != PY_CODE) broken(vm);
            py_func *f = pyi_new(vm, PY_FUNC, sizeof(*f));
            f->code = (py_code *)v.u.o;
            f->globals = globals;
            f->doc = f->code->consts->n && f->code->consts->v[0].kind == PY_STR
                   ? f->code->consts->v[0] : NONE;
            if (arg) f->defaults = pyi_seq(vm, PY_TUPLE, stack + sp - arg, arg);
            sp -= arg;
            PUSH(OBJ(PY_FUNC, f));
            break;
        }
        case 143: more = (u32)arg; break;
        default: {
            char text[80];
            snprintf(text, sizeof(text), "stopped: instruction %d is not known", op);
            pyi_stop(vm, text);
        }
        }

        if (why == NOT) {
            if (vm->exc.kind) why = EXCEPTION;
            else continue;
        }
        if (why == EXCEPTION) {
            /* Whoever failed says why. If not, a fault of ours: no script goes on with it. */
            if (!vm->exc.kind) pyi_stop(vm, "stopped: something failed without saying why");
            came_through(vm, c, line);
        }

        while (why != NOT && nb) {
            block b = blocks[--nb];
            if (sp > b.level) sp = b.level;
            if (b.kind == LOOP) {
                if (why == BREAK) { why = NOT; at = b.handler; }
            } else if (b.kind == FINALLY || why == EXCEPTION) {
                if (why == EXCEPTION) {
                    if (b.kind == EXCEPT) {
                        make_instance(vm);
                        vm->caught = vm->exc;
                        vm->caught_value = vm->exc_value;
                    }
                    PUSH(NONE);                 /* where a traceback would be */
                    PUSH(vm->exc_value);
                    PUSH(vm->exc);
                    vm->exc = vm->exc_value = NUL;
                } else {
                    if (why == RETURN) PUSH(result);
                    PUSH(py_int(why));
                }
                why = NOT;
                at = b.handler;
            }
        }
        if (why == NOT) continue;
        if (why == BREAK) broken(vm);
        return why == RETURN ? result : NUL;
    }
}

py_val pyi_eval(py_vm *vm, py_code *c, py_dict *globals, py_dict *locals,
                const py_val *arg, int n, const py_val *keyed, int keys, const py_seq *defaults)
{
    const int room = c->locals + c->stack, had = vm->top;
    if (vm->depth >= PY_DEPTH || had + room > PY_STACK)
        return py_raise(vm, "RuntimeError", "maximum recursion depth exceeded");
    py_val *fast = vm->stack + had;
    pyi_work(vm, (size_t)room * sizeof(py_val));
    for (int i = 0; i < room; i++) fast[i] = NUL;

    const char *name = c->name->s;
    const bool rest = c->flags & CO_VARARGS, by_name = c->flags & CO_VARKEYWORDS;
    if (n > c->args && !rest)
        return py_raise(vm, "TypeError", "%.100s takes %d arguments, %d given", name, c->args, n);
    for (int i = 0; i < n && i < c->args; i++) fast[i] = arg[i];
    if (rest) fast[c->args] = py_tuple(vm, n > c->args ? arg + c->args : NULL, n > c->args ? n - c->args : 0);
    py_dict *others = by_name ? pyi_dict(vm) : NULL;
    if (others) fast[c->args + rest] = OBJ(PY_DICT, others);
    for (int k = 0; k < keys; k++) {
        int i = 0;
        while (i < c->args && i < c->vars->n && !py_equal(vm, c->vars->v[i], keyed[2 * k])) i++;
        if (i < c->args && i < c->vars->n) {
            if (fast[i].kind) return py_raise(vm, "TypeError", "%.100s: keyword redefined", name);
            fast[i] = keyed[2 * k + 1];
        } else if (!others) {
            return py_raise(vm, "TypeError", "%.100s: unexpected keyword %.100s", name, STR(keyed[2 * k])->s);
        } else if (!pyi_put(vm, others, keyed[2 * k], keyed[2 * k + 1])) {
            return NUL;
        }
    }
    int given = defaults ? defaults->n : 0;
    for (int i = 0; i < c->args; i++) {
        if (fast[i].kind) continue;
        if (i < c->args - given || i - (c->args - given) >= given)
            return py_raise(vm, "TypeError", "%.100s: not enough arguments", name);
        fast[i] = defaults->v[i - (c->args - given)];
    }

    if (!locals) locals = c->flags & CO_NEWLOCALS ? pyi_dict(vm) : globals;
    if (!(c->flags & CO_OPTIMIZED))             /* such code asks for its arguments by name */
        for (int i = 0; i < c->locals && i < c->vars->n; i++)
            if (fast[i].kind && !pyi_put(vm, locals, c->vars->v[i], fast[i])) return NUL;
    vm->top = had + room;
    vm->depth++;
    /* As in Python 1.5, what a function caught is what its bare raise means, also after
     * the except; when it returns, its caller's is that again. */
    const py_val caught = vm->caught, caught_value = vm->caught_value;
    py_dict *const callers = vm->globals;
    vm->globals = globals;
    py_val r = run(vm, c, globals, locals, fast);
    vm->globals = callers;
    vm->caught = caught;
    vm->caught_value = caught_value;
    vm->depth--;
    vm->top = had;
    return r;
}

py_val pyi_apply(py_vm *vm, py_val what, const py_val *arg, int n, const py_val *keyed, int keys)
{
    switch (what.kind) {
    case PY_NULL: return NUL;
    case PY_FUNC:
        return pyi_eval(vm, FUNC(what)->code, FUNC(what)->globals, NULL, arg, n, keyed, keys,
                        FUNC(what)->defaults);
    case PY_METHOD: {
        const py_method *m = (const py_method *)what.u.o;
        if (!m->self.kind) {
            if (!n || arg[0].kind != PY_INSTANCE || !pyi_is_sub(vm, INST(arg[0])->cls, m->cls))
                return py_raise(vm, "TypeError", "unbound method must be called with class instance 1st argument");
            return pyi_eval(vm, m->func->code, m->func->globals, NULL, arg, n, keyed, keys, m->func->defaults);
        }
        if (n > 254) return py_raise(vm, "TypeError", "too many arguments");
        py_seq *with = pyi_seq(vm, PY_TUPLE, NULL, n + 1);
        with->v[0] = m->self;
        for (int i = 0; i < n; i++) with->v[i + 1] = arg[i];
        return pyi_eval(vm, m->func->code, m->func->globals, NULL, with->v, n + 1, keyed, keys,
                        m->func->defaults);
    }
    case PY_NATIVE: {
        const py_nativef *f = (const py_nativef *)what.u.o;
        if (keys && !f->named) return py_raise(vm, "TypeError", "%.100s takes no keyword arguments", f->name);
        if (vm->depth >= PY_DEPTH) return py_raise(vm, "RuntimeError", "maximum recursion depth exceeded");
        pyi_work(vm, 0);
        for (int i = 0; i < n; i++)             /* it may go through a text more than once, */
            if (arg[i].kind == PY_STR) pyi_work(vm, (size_t)STR(arg[i])->len * 4);  /* so four times */
        vm->depth++;
        py_val r = f->fn(vm, f->self, arg, n);
        vm->depth--;
        if (r.kind && vm->exc.kind) return NUL;
        if (!r.kind && !vm->exc.kind) return py_raise(vm, "SystemError", "%.100s gave no answer", f->name);
        return r;
    }
    case PY_CLASS: {
        if (vm->depth >= PY_DEPTH) return py_raise(vm, "RuntimeError", "maximum recursion depth exceeded");
        py_instance *o = pyi_new(vm, PY_INSTANCE, sizeof(*o));
        o->cls = CLS(what);
        o->dict = pyi_dict(vm);
        py_val self = OBJ(PY_INSTANCE, o), init = pyi_in_class(vm, o->cls, py_str(vm, "__init__"));
        if (init.kind) {
            vm->depth++;                        /* a class can be its own __init__ */
            py_val r = pyi_apply(vm, method(vm, init, self, o->cls), arg, n, keyed, keys);
            vm->depth--;
            if (!r.kind) return NUL;
            if (r.kind != PY_NONE) return py_raise(vm, "TypeError", "__init__() should return None");
        } else if (n || keys) {
            return py_raise(vm, "TypeError", "this constructor takes no arguments");
        }
        return self;
    }
    case PY_INSTANCE: {
        if (vm->depth >= PY_DEPTH) return py_raise(vm, "RuntimeError", "maximum recursion depth exceeded");
        vm->depth++;
        py_val r = pyi_apply(vm, pyi_attr(vm, what, py_str(vm, "__call__")), arg, n, keyed, keys);
        vm->depth--;
        return r;
    }
    case PY_HOST: {                             /* a class of the game's that has numbers too */
        const py_hostobj *o = (const py_hostobj *)what.u.o;
        const py_val made = o->type->attr(vm, what, "__call__");
        if (made.kind == PY_NATIVE) return pyi_apply(vm, made, arg, n, keyed, keys);
        return vm->exc.kind ? NUL : py_raise(vm, "TypeError", "call of non-function (type %.100s)", pyi_kind(what));
    }
    default:
        return py_raise(vm, "TypeError", "call of non-function (type %.100s)", pyi_kind(what));
    }
}

py_val py_apply(py_vm *vm, py_val what, const py_val *arg, int n)
{
    return pyi_apply(vm, what, arg, n, NULL, 0);
}
