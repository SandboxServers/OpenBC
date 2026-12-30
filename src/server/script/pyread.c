#include "pyint.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The game's compiled scripts, as Python 1.5 writes them. They come from strangers. */

/* What an instruction takes from the stack and leaves on it; -1: there is no such one. */
static int effect(int op, int arg, int *takes)
{
    int gives = 0;
    *takes = 0;
    switch (op) {
    case 1: case 70: case 71: case 90: case 97: case 125: *takes = 1; break;
    case 2: *takes = gives = 2; break;
    case 3: *takes = gives = 3; break;
    case 4: *takes = 1; gives = 2; break;
    case 10: case 11: case 12: case 13: case 15: case 105: *takes = gives = 1; break;
    case 19: case 20: case 21: case 22: case 23: case 24: case 25:
    case 62: case 63: case 64: case 65: case 66: case 106: *takes = 2; gives = 1; break;
    case 30: *takes = gives = 1; break;
    case 31: case 32: *takes = 2; gives = 1; break;
    case 33: *takes = 3; gives = 1; break;
    case 40: *takes = 2; break;
    case 41: case 42: *takes = 3; break;
    case 43: *takes = 4; break;
    case 50: *takes = 1; break;
    case 51: case 52: *takes = 2; break;
    case 53: *takes = 3; break;
    case 60: *takes = 3; break;
    case 61: case 95: *takes = 2; break;
    case 72: case 80: case 87: case 91: case 98: case 110: case 113: case 120: case 121:
    case 122: case 126: case 127: case 143: break;
    case 82: case 100: case 101: case 104: case 107: case 116: case 124: gives = 1; break;
    case 83: case 88: case 96: *takes = 1; break;
    case 89: *takes = 3; gives = 1; break;
    case 92: case 93: *takes = 1; gives = arg; break;
    case 102: case 103: *takes = arg; gives = 1; break;
    case 108: case 111: case 112: *takes = gives = 1; break;
    case 114: *takes = 2; gives = 3; break;
    case 130: *takes = arg; break;
    case 131: *takes = (arg & 0xff) + 2 * (arg >> 8 & 0xff) + 1; gives = 1; break;
    case 132: *takes = arg + 1; gives = 1; break;
    default: return -1;
    }
    return gives;
}

/* Follows every way through the code. Each instruction may be reached with a least and a
 * most on the stack; a finally is, with 1 to 3 more than it began with. The interpreter
 * checks again what it does, so this is the first of two locks, not the only one. */
typedef struct { i32 low, high; u8 start, turns, waits; } place;

static bool reach(place *p, i32 *queue, int *queued, int size, int at, int low, int high)
{
    if (at < 0 || at >= size || !p[at].start) return false;
    if (p[at].turns && p[at].low <= low && p[at].high >= high) return true;
    if (p[at].turns == 200) return false;               /* it grows on every turn */
    if (!p[at].turns || low < p[at].low) p[at].low = low;
    if (!p[at].turns || high > p[at].high) p[at].high = high;
    p[at].turns++;
    if (!p[at].waits) { p[at].waits = 1; queue[(*queued)++] = at; }
    return true;
}

bool pyi_check(py_vm *vm, const py_code *c, int *stack)
{
    const u8 *code = (const u8 *)c->code->s;
    const int size = (int)c->code->len;
    int most = 0, queued = 0;
    bool good = false;
    if (size < 1 || size > 0x100000) return false;
    /* Paid for like all else, and held by vm: a limit may end the call in here. */
    const size_t room = (size_t)size * (sizeof(place) + sizeof(i32));
    vm->scratch = pyi_mem(vm, NULL, 0, room);
    vm->scratch_size = room;
    memset(vm->scratch, 0, room);
    place *p = vm->scratch;
    i32 *queue = (i32 *)(p + size);

    for (int at = 0, more = 0; at < size;) {            /* each instruction by itself */
        int op = code[at], arg = 0, takes;
        p[at].start = !more;                            /* none may jump between the two */
        at++;
        if (op >= 90) {
            if (at + 2 > size) goto done;
            arg = code[at] | code[at + 1] << 8 | more << 16;
            at += 2;
        }
        more = 0;
        if (effect(op, arg, &takes) < 0) goto done;
        switch (op) {
        case 143: if (arg > 0x7f || !arg) goto done; more = arg; break;
        case 90: case 91: case 95: case 96: case 97: case 98: case 101: case 105: case 107:
        case 108: case 116: if (arg >= c->names->n) goto done; break;
        case 100: if (arg >= c->consts->n) goto done; break;
        case 124: case 125: case 126: if (arg >= c->locals) goto done; break;
        case 106: if (arg > 10) goto done; break;
        case 130: if (arg > 3) goto done; break;
        default: break;
        }
    }

    if (!reach(p, queue, &queued, size, 0, 0, 0)) goto done;
    while (queued) {
        int from = queue[--queued], at = from, op, arg = 0, more = 0, takes;
        pyi_work(vm, 0);
        p[from].waits = 0;
        if (code[at] == 143) { more = code[at + 1] | code[at + 2] << 8; at += 3; }
        if (at >= size) goto done;
        op = code[at++];
        if (op >= 90) { arg = code[at] | code[at + 1] << 8 | more << 16; at += 2; }
        int gives = effect(op, arg, &takes), low = p[from].low - takes + gives;
        int high = p[from].high - takes + gives;
        if (p[from].low < takes || high > 4096) goto done;
        if (high > most) most = high;
        bool on = true;
        switch (op) {
        case 80: case 83: case 130: continue;
        case 88: if (low == high) continue;             /* after excepts: raised again */
                 high = low; break;                     /* only an even finally goes on */
        case 110: on = reach(p, queue, &queued, size, at + arg, low, high); break;
        case 113: on = reach(p, queue, &queued, size, arg, low, high); break;
        case 111: case 112: case 120: on = reach(p, queue, &queued, size, at + arg, low, high); break;
        case 114: on = reach(p, queue, &queued, size, at + arg, low - 3, high - 3); break;
        case 121: on = reach(p, queue, &queued, size, at + arg, low + 3, high + 3); break;
        case 122: on = reach(p, queue, &queued, size, at + arg, low + 1, high + 3); break;
        default: break;
        }
        if (op == 121 || op == 122) most = high + 3 > most ? high + 3 : most;
        if (!on) goto done;
        if (op != 110 && op != 113 && !reach(p, queue, &queued, size, at, low, high)) goto done;
    }
    if (stack) *stack = most;
    good = stack || most <= c->stack;
done:
    pyi_free_files(vm);
    return good;
}

typedef struct { py_vm *vm; const u8 *p, *end; bool bad; } reader;

static u32 number(reader *r, int bytes)
{
    u32 v = 0;
    if (r->end - r->p < bytes) { r->bad = true; return 0; }
    for (int i = 0; i < bytes; i++) v |= (u32)*r->p++ << (8 * i);
    return v;
}

static py_val object(reader *r);

static py_val of_kind(reader *r, py_kind kind)
{
    py_val v = object(r);
    if (v.kind != kind) r->bad = true;
    return v;
}

static py_val object(reader *r)
{
    py_vm *vm = r->vm;
    if (r->bad || r->p >= r->end || vm->nesting >= PY_NESTING) { r->bad = true; return NUL; }
    u8 kind = *r->p++;
    py_val v = NUL;
    vm->nesting++;
    switch (kind) {
    case 'N': v = NONE; break;
    case 'i': v = py_int((i32)number(r, 4)); break;
    case 'l': {                                 /* digits of 15 bits */
        i32 n = (i32)number(r, 4);
        if (n < -60 || n > 60) { r->bad = true; break; }
        int digits = n < 0 ? -n : n;
        double d = 0, scale = 1;
        for (int i = 0; i < digits; i++, scale *= 32768.0) d += number(r, 2) * scale;
        if (n < 0) d = -d;
        v = d >= -2147483648.0 && d <= 2147483647.0 ? py_int((i32)d) : py_float(d);
        break;
    }
    case 'f': {
        char buf[64];
        double d;
        u32 n = number(r, 1);
        if ((u32)(r->end - r->p) < n || n >= sizeof(buf)) { r->bad = true; break; }
        memcpy(buf, r->p, n);
        buf[n] = '\0';
        r->p += n;
        if (sscanf(buf, "%lf", &d) != 1) r->bad = true;
        else v = py_float(d);
        break;
    }
    case 's': {
        u32 n = number(r, 4);
        if ((u32)(r->end - r->p) < n) { r->bad = true; break; }
        v = py_strn(vm, (const char *)r->p, n);
        r->p += n;
        break;
    }
    case '(': case '[': {
        u32 n = number(r, 4);
        if ((u32)(r->end - r->p) < n) { r->bad = true; break; }
        py_seq *q = pyi_seq(vm, kind == '(' ? PY_TUPLE : PY_LIST, NULL, 0);
        for (u32 i = 0; i < n && !r->bad; i++) pyi_add(vm, q, object(r));
        v = OBJ(kind == '(' ? PY_TUPLE : PY_LIST, q);
        break;
    }
    case 'c': {
        int args = (int)number(r, 2), locals = (int)number(r, 2);
        int stack = (int)number(r, 2), flags = (int)number(r, 2);
        py_val code = of_kind(r, PY_STR), consts = of_kind(r, PY_TUPLE);
        py_val names = of_kind(r, PY_TUPLE), vars = of_kind(r, PY_TUPLE);
        py_val file = of_kind(r, PY_STR), name = of_kind(r, PY_STR);
        int line = (int)number(r, 2);
        of_kind(r, PY_STR);
        if (r->bad) break;
        for (int i = 0; i < SEQ(names)->n; i++) if (SEQ(names)->v[i].kind != PY_STR) r->bad = true;
        for (int i = 0; i < SEQ(vars)->n; i++) if (SEQ(vars)->v[i].kind != PY_STR) r->bad = true;
        if (args > locals || SEQ(vars)->n > locals || stack > 4096 || locals > 4096 ||
            args + !!(flags & CO_VARARGS) + !!(flags & CO_VARKEYWORDS) > locals) r->bad = true;
        if (r->bad) break;
        py_code *c = pyi_new(vm, PY_CODE, sizeof(*c));
        *c = (py_code){ .h = c->h, .args = args, .locals = locals, .stack = stack,
                        .flags = flags, .line = line, .code = STR(code), .file = STR(file),
                        .name = STR(name), .consts = SEQ(consts), .names = SEQ(names),
                        .vars = SEQ(vars) };
        if (pyi_check(vm, c, NULL)) v = OBJ(PY_CODE, c);
        break;
    }
    default: r->bad = true; break;
    }
    vm->nesting--;
    if (!v.kind) r->bad = true;
    return v;
}

py_code *pyi_unmarshal(py_vm *vm, const char *data, size_t len)
{
    static const u8 MAGIC[4] = { 0x99, 0x4e, '\r', '\n' };
    if (len < 8 || memcmp(data, MAGIC, 4)) {
        py_raise(vm, "ImportError", "not compiled by Python 1.5");
        return NULL;
    }
    reader r = { vm, (const u8 *)data + 8, (const u8 *)data + len, false };
    py_val v = object(&r);
    if (r.bad || v.kind != PY_CODE) {
        py_raise(vm, "ImportError", "a broken compiled file");
        return NULL;
    }
    return (py_code *)v.u.o;
}
