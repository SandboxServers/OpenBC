#include "script_maker.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static char *g_out;
static size_t g_len, g_room;
static u32 g_state;
static int g_deep;                              /* tabs before a line */

static u32 any(u32 below)
{
    g_state ^= g_state << 13; g_state ^= g_state >> 17; g_state ^= g_state << 5;
    return g_state % below;
}
#define ONE_OF(list) list[any(sizeof(list) / sizeof(list[0]))]

static void put(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(g_out + g_len, g_room - g_len, fmt, ap);
    va_end(ap);
    if (n > 0 && (size_t)n < g_room - g_len) g_len += (size_t)n;
}
static bool full(void) { return g_len + 1500 > g_room; }

/* Few names, so that they meet one another again and again. */
static const char *const NAMES[] = { "a", "b", "c", "d", "l", "k", "f", "A", "B", "s", "t" };
static const char *const SPECIAL[] = {
    "__init__", "__init__", "__init__", "__init__", "__cmp__", "__cmp__", "__cmp__", "__getattr__", "__setattr__", "__delattr__", "__getitem__",
    "__setitem__", "__delitem__", "__len__", "__call__", "__repr__", "__str__", "__nonzero__",
    "__add__", "__radd__", "__mul__", "__int__", "__float__", "__hash__", "__del__",
    "__getslice__", "__setslice__", "__neg__", "__coerce__" };
static const char *const PARTS[] = {
    "__class__", "__dict__", "__bases__", "__name__", "__doc__", "im_self", "im_func",
    "im_class", "func_code", "func_globals", "func_defaults", "args", "x", "y", "append" };
static const char *const METHODS[] = {
    "append", "insert", "index", "remove", "pop", "count", "extend", "reverse", "sort", "keys",
    "values", "items", "has_key", "get", "clear", "update", "copy" };
static const char *const BUILTINS[] = {
    "abs", "apply", "callable", "chr", "cmp", "delattr", "dir", "divmod", "filter", "float",
    "getattr", "hasattr", "hex", "int", "isinstance", "issubclass", "len", "list", "map", "max",
    "min", "oct", "ord", "pow", "range", "reduce", "reload", "repr", "round", "setattr", "str",
    "tuple", "type", "__import__", "ValueError", "KeyError", "Exception" };
static const char *const TEXT[] = {
    "atof", "atoi", "capitalize", "center", "count", "find", "index", "join", "ljust", "lower",
    "lstrip", "replace", "rfind", "rjust", "rstrip", "split", "strip", "upper", "zfill" };
static const char *const PLAIN[] = {
    "0", "1", "2", "3", "-1", "7", "1000", "2147483647", "-2147483647 - 1", "0.5", "1e300",
    "None", "''", "'x'", "' 12 '", "'%s %d'", "'%(x)*.3f'", "'__init__'", "[]", "{}",
    "()", "[3, 1, 2]", "'a b c'", "range(9)" };
static const char *const LARGE[] = { "'x' * 70000", "' ' * 70000", "[0] * 3000", "range(400)" };
static const char *const TWO[] = {
    "+", "-", "*", "/", "%", "**", "<<", ">>", "&", "|", "^", "<", "==", "!=", ">=", "in",
    "not in", "is", "and", "or" };

static void expr(int more);

static void args(int more)
{
    int n = (int)any(4);
    for (int i = 0; i < n; i++) {
        if (i) put(", ");
        if (i == n - 1 && !any(12)) put("%s=", any(2) ? "x" : "q");
        expr(more);
    }
}

static void expr(int more)
{
    if (more <= 0 || full()) { put("%s", any(3) ? ONE_OF(NAMES) : "1"); return; }
    more--;
    switch (any(20)) {
    case 0: case 1: case 2: case 3: put("%s", ONE_OF(NAMES)); break;
    case 4: case 5: put("(%s)", any(40) ? ONE_OF(PLAIN) : ONE_OF(LARGE)); break;
    case 6: put("["); expr(more); put(", "); expr(more); put("]"); break;
    case 7: put("("); expr(more); put(", "); expr(more); put(")"); break;
    case 8: put("{"); expr(more); put(": "); expr(more); put("}"); break;
    case 9: put("%s.%s", ONE_OF(NAMES), any(2) ? ONE_OF(PARTS) : ONE_OF(SPECIAL)); break;
    case 10: put("%s.%s", ONE_OF(NAMES), ONE_OF(METHODS)); break;
    case 11: put("%s(", ONE_OF(NAMES)); args(more); put(")"); break;
    case 12: put("%s.%s(", ONE_OF(NAMES), ONE_OF(METHODS)); args(more); put(")"); break;
    case 13: case 14: put("%s(", ONE_OF(BUILTINS)); args(more); put(")"); break;
    case 15: put("string.%s(", ONE_OF(TEXT)); args(more); put(")"); break;
    case 16: put("%s[", ONE_OF(NAMES)); expr(more); if (any(2)) { put(":"); expr(more); } put("]"); break;
    case 17: put("(lambda x=0, y=0, *z: "); expr(more); put(")"); break;
    case 18: if (any(4)) { put("("); expr(more); put(" %s ", ONE_OF(TWO)); expr(more); put(")"); }
             else { put("(%s", any(2) ? "not " : "-"); expr(more); put(")"); }
             break;
    default: if (any(2)) { put("`"); put("%s", ONE_OF(NAMES)); put("`"); }
             else { put("App.%s(", any(2) ? "g_kUtopiaModule" : "Thing"); args(more); put(")"); }
    }
}

/* A method of a container that has it, or something else that can be called. */
static void callable(void)
{
    static const char *const LISTS[] = { "l", "c" }, *const DICTS[] = { "d", "k" };
    int m = (int)any(sizeof(METHODS) / sizeof(METHODS[0]));
    switch (any(6)) {
    case 0: case 1: case 2: put("%s.%s", m < 9 ? ONE_OF(LISTS) : ONE_OF(DICTS), METHODS[m]); break;
    case 3: put("%s", ONE_OF(BUILTINS)); break;
    case 4: put("%s", ONE_OF(NAMES)); break;
    default: expr(2); break;
    }
}

static void line(const char *fmt, ...)
{
    char text[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    for (int i = 0; i < g_deep; i++) put("\t");
    put("%s", text);
}

static void statement(int more);

static void block(int more)
{
    g_deep++;
    int n = 1 + (int)any(3);
    for (int i = 0; i < n; i++) statement(more);
    g_deep--;
}

static void function(const char *name, const char *with, int more)
{
    line("def %s(%s):\n", name, with);
    g_deep++;
    line("global a, b, c, d, l, k, s, t\n");
    g_deep--;
    block(more);
    if (any(3)) {
        g_deep++;
        line("return "); expr(2); put("\n");
        g_deep--;
    }
}

static void simple(void)
{
    const char *n = ONE_OF(NAMES);
    switch (any(17)) {
    case 13: case 14:                           /* and then what makes use of it */
        n = any(2) ? "A" : "B";
        line("%s.%s = ", n, ONE_OF(SPECIAL)); callable(); put("\n");
        line("%s = %s(", any(2) ? "a" : "b", n); args(1); put(")");
        break;
    case 15: line(""); callable(); put("("); args(2); put(")"); break;
    case 16: {
        static const char *const USES[] = {
            "a == b", "d[a]", "d[a] = b", "del d[a]", "c.sort()", "c.index(b)", "len(a)", "`a`",
            "a.x", "a.x = b", "a[1]", "a(b)", "a + b", "b + 1", "-a", "k[(a, 1)] = 1",
            "k[(b, 1)]", "a[1] = 2", "a[0:1]", "int(a)", "if a: pass", "max(c)", "c == [b, a]" };
        line("%s", ONE_OF(USES));
        break;
    }
    case 0: case 1: case 2: line("%s = ", n); expr(3); break;
    case 3: line("%s.%s = ", n, any(3) ? ONE_OF(SPECIAL) : ONE_OF(PARTS)); expr(3); break;
    case 4: line("%s[", n); expr(2); put("] = "); expr(2); break;
    case 5: line("%s[", n); expr(1); put(":"); expr(1); put("] = "); expr(2); break;
    case 6: line("del %s[", n); expr(2); put("%s", any(3) ? "]" : ":]"); break;
    case 7: line("del %s", n); if (any(4)) put(".%s", any(2) ? ONE_OF(SPECIAL) : "x"); break;
    case 8: line("%s.%s(", n, ONE_OF(METHODS)); args(2); put(")"); break;
    case 9: line("print "); expr(2); break;
    case 10: line("raise "); expr(1); if (any(2)) { put(", "); expr(1); } break;
    case 11: line("%s, %s = ", n, ONE_OF(NAMES)); expr(3); break;
    default: line(""); expr(3); break;
    }
    put("\n");
}

static void statement(int more)
{
    if (more <= 0 || full()) { simple(); return; }
    more--;
    switch (any(12)) {
    case 0: line("for %s in ", ONE_OF(NAMES)); expr(2); put(":\n"); block(more); break;
    case 1:                                     /* seldom one without an end */
        line("n%d = 0\n", g_deep);
        if (any(40)) line("while n%d < 4:\n", g_deep); else line("while 1:\n");
        g_deep++;
        line("n%d = n%d + 1\n", g_deep - 1, g_deep - 1);
        g_deep--;
        block(more);
        break;
    case 2: case 3: {
        const char *name = any(2) ? "A" : "B";
        line("class %s%s:\n", name, any(3) ? "" : any(2) ? "(A)" : "(ValueError)");
        g_deep++;
        for (int i = 1 + (int)any(3); i > 0; i--) {
            if (any(3)) function(ONE_OF(SPECIAL), any(2) ? "self, *z" : "self, x=1, y=2", more);
            else { line("%s = ", ONE_OF(SPECIAL)); expr(2); put("\n"); }
        }
        g_deep--;
        break;
    }
    case 4: function("f", any(2) ? "x=1, y=2" : "*z", more); break;
    case 5: line("if "); expr(2); put(":\n"); block(more); break;
    case 6: line("try:\n"); block(more); line("finally:\n"); block(more); break;
    case 7: case 8: line("try:\n"); block(more); line("except %s:\n", any(2) ? "ValueError, t" : "KeyError"); block(more); break;
    default: line("try:\n"); block(more); line("except: pass\n"); break;
    }
}

void make_script(u32 seed, char *out, size_t room)
{
    g_out = out;
    g_room = room;
    g_len = 0;
    g_deep = 0;
    g_state = seed * 2654435761u | 1;
    for (int i = 0; i < 4; i++) any(2);
    put("import string, App\n"
        "class A: pass\nclass B(A): pass\n"
        "def f(*z): return z\n"
        "a = A()\nb = B()\nc = [a, b, 3, 1, 2]\nd = {1: a, 'x': b, a: 2}\nl = [1, 2, 3]\n"
        "k = {}\ns = 'some text'\nt = (1, a)\n");
    if (!any(4)) {                              /* one thing again and again, on a lot */
        put("s = %s * 70000\nl = [0] * 5000\nc = range(3000)\nt = (s, s + 'x')\n"
            "for a in c: k[a] = a\nd[s] = s + ''\nwhile 1:\n\ttry:\n",
            any(2) ? "' '" : "'x'");
        g_deep = 2;
        simple();
        if (any(2)) simple();
        put("\texcept: pass\n");
        return;
    }
    for (int i = 6 + (int)any(20); i > 0 && !full(); i--) {
        put("try:\n");
        block(3);
        put("except: pass\n");
    }
}
