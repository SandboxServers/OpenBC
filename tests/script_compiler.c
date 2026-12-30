#include "script_compiler.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* For the tests, whose scripts are written as source. It never goes into the server, which
 * takes compiled files only: a source is a stranger's file too, and one more way in.
 * Python 1.5 source to the code its own compiler makes, in one pass, as that one does.
 * After an error `bad` is set and everything returns; the caller sees the exception. */

enum { T_END, T_NEWLINE, T_INDENT, T_DEDENT, T_NAME, T_NUMBER, T_STRING, T_OP };

typedef struct unit {
    struct unit *up;
    py_string *code;                            /* a buffer, longer than what is used */
    int size, line, args, flags;
    py_seq *consts, *names, *vars;
    py_dict *globals;
    bool in_function;
    int begin;                                  /* of the innermost loop, -1: none */
    bool in_loop, in_try;                       /* whether continue can reach it */
} unit;

typedef struct {
    py_vm *vm;
    const char *p, *end, *file;
    int kind, line;                             /* of the token at hand */
    char text[200];                             /* its name or sign */
    py_val value;                               /* of a number or string */
    int indents[60], levels, dedents, brackets;
    bool fresh, bad;                            /* at the beginning of a line */
    unit *u;
} parser;

static void wrong(parser *s, const char *what)
{
    if (!s->bad) py_raise(s->vm, "SyntaxError", "%.80s:%d: %.200s", s->file, s->line, what);
    s->bad = true;
    s->kind = T_END;
}

/* --- words --- */

static void a_string(parser *s, bool raw)
{
    const char quote = *s->p, *from;
    bool three = s->end - s->p >= 3 && s->p[1] == quote && s->p[2] == quote;
    s->p += three ? 3 : 1;
    from = s->p;
    for (;; s->p++) {
        if (s->p >= s->end || (!three && *s->p == '\n')) { wrong(s, "a string without an end"); return; }
        if (*s->p == '\\') { if (++s->p >= s->end) { wrong(s, "a string without an end"); return; } continue; }
        if (*s->p == quote && (!three || (s->end - s->p >= 3 && s->p[1] == quote && s->p[2] == quote))) break;
    }
    py_string *out = pyi_str(s->vm, NULL, (size_t)(s->p - from));
    u32 n = 0;
    for (const char *q = from; q < s->p; q++) {
        if (*q == '\r' && q + 1 < s->p && q[1] == '\n') continue;
        if (*q != '\\' || raw) {
            out->s[n++] = *q;
            if (*q == '\\' && raw && q + 1 < s->p) out->s[n++] = *++q;
            continue;
        }
        q++;
        if (*q == '\r' && q + 1 < s->p && q[1] == '\n') q++;
        static const char FROM[] = "\\'\"abfnrtv", TO[] = "\\'\"\a\b\f\n\r\t\v";
        const char *known = *q ? strchr(FROM, *q) : NULL;
        if (*q == '\n') continue;
        if (known) {
            out->s[n++] = TO[known - FROM];
        } else if (*q >= '0' && *q <= '7') {
            int c = 0;
            for (int i = 0; i < 3 && q < s->p && *q >= '0' && *q <= '7'; i++) c = c * 8 + (*q++ - '0');
            q--;
            out->s[n++] = (char)c;
        } else if (*q == 'x' && q + 1 < s->p && isxdigit((unsigned char)q[1])) {
            unsigned c = 0;
            while (q + 1 < s->p && isxdigit((unsigned char)q[1])) {
                char d = *++q;
                c = c * 16 + (unsigned)(isdigit((unsigned char)d) ? d - '0' : (d | 32) - 'a' + 10);
            }
            out->s[n++] = (char)c;
        } else {
            out->s[n++] = '\\';
            out->s[n++] = *q;
        }
    }
    s->p += three ? 3 : 1;
    s->value = py_strn(s->vm, out->s, n);
    s->kind = T_STRING;
}

static void a_number(parser *s)
{
    char buf[80];
    const char *from = s->p;
    size_t n = 0;
    bool hex = *s->p == '0' && s->p + 1 < s->end && (s->p[1] | 32) == 'x', real = false;
    for (; s->p < s->end && n < sizeof(buf) - 1; s->p++) {
        char c = *s->p;
        if (!(isalnum((unsigned char)c) || c == '.' ||
              ((c == '+' || c == '-') && !hex && s->p > from && (s->p[-1] | 32) == 'e'))) break;
        if (!hex && (c == '.' || (c | 32) == 'e')) real = true;
        buf[n++] = c;
    }
    buf[n] = '\0';
    char *stop;
    if (n && (buf[n - 1] | 32) == 'l') buf[--n] = '\0';
    if (real) {
        s->value = py_float(strtod(buf, &stop));
    } else {
        unsigned long long v = strtoull(buf, &stop, 0);
        bool based = buf[0] == '0' && n > 1;            /* 0xffffffff is -1, 4294967295 is none */
        if (v > (based ? 0xffffffffull : 0x7fffffffull)) { wrong(s, "a number too large"); return; }
        s->value = py_int((i32)(u32)v);
    }
    if (*stop || !n) { wrong(s, "not a number"); return; }
    s->kind = T_NUMBER;
}

static void next(parser *s)
{
    if (s->bad) return;
    pyi_work(s->vm, 0);
    s->text[0] = '\0';
    if (s->dedents) { s->dedents--; s->kind = T_DEDENT; return; }
    while (s->fresh) {                          /* how far in is this line? */
        int in = 0;
        const char *p = s->p;
        for (; p < s->end && (*p == ' ' || *p == '\t' || *p == '\f'); p++)
            in = *p == '\t' ? (in / 8 + 1) * 8 : *p == '\f' ? 0 : in + 1;
        if (p < s->end && (*p == '\n' || *p == '\r' || *p == '#')) {
            while (p < s->end && *p != '\n') p++;
            if (p < s->end) p++;
            s->p = p;
            s->line++;
            continue;
        }
        s->p = p;
        s->fresh = false;
        if (p >= s->end) in = 0;
        if (in > s->indents[s->levels]) {
            if (s->levels + 1 >= (int)(sizeof(s->indents) / sizeof(s->indents[0]))) { wrong(s, "too many levels"); return; }
            s->indents[++s->levels] = in;
            s->kind = T_INDENT;
            return;
        }
        while (in < s->indents[s->levels]) { s->levels--; s->dedents++; }
        if (in != s->indents[s->levels]) { wrong(s, "inconsistent dedent"); return; }
        if (s->dedents) { s->dedents--; s->kind = T_DEDENT; return; }
    }
    for (;;) {
        while (s->p < s->end && (*s->p == ' ' || *s->p == '\t' || *s->p == '\f' || *s->p == '\r')) s->p++;
        if (s->p < s->end && *s->p == '#') while (s->p < s->end && *s->p != '\n') s->p++;
        if (s->p >= s->end) {
            if (s->kind != T_NEWLINE && s->kind != T_DEDENT && s->kind != T_END) { s->kind = T_NEWLINE; s->fresh = true; return; }
            if (s->levels) { s->levels--; s->kind = T_DEDENT; return; }
            s->kind = T_END;
            return;
        }
        if (*s->p == '\\') {
            const char *p = s->p + 1;
            if (p < s->end && *p == '\r') p++;
            if (p >= s->end || *p != '\n') { wrong(s, "a stray \\"); return; }
            s->p = p + 1;
            s->line++;
            continue;
        }
        if (*s->p != '\n') break;
        s->p++;
        s->line++;
        if (s->brackets) continue;
        s->fresh = true;
        s->kind = T_NEWLINE;
        return;
    }
    char c = *s->p, d = s->p + 1 < s->end ? s->p[1] : '\0';
    if (c == '"' || c == '\'' || ((c | 32) == 'r' && (d == '"' || d == '\''))) {
        bool raw = (c | 32) == 'r';
        const char *from = s->p += raw;
        a_string(s, raw);
        if (!s->bad) for (; from < s->p; from++) s->line += *from == '\n';
        return;
    }
    if (isdigit((unsigned char)c) || (c == '.' && isdigit((unsigned char)d))) { a_number(s); return; }
    if (isalpha((unsigned char)c) || c == '_') {
        size_t n = 0;
        while (s->p < s->end && (isalnum((unsigned char)*s->p) || *s->p == '_')) {
            if (n + 1 >= sizeof(s->text)) { wrong(s, "a name too long"); return; }
            s->text[n++] = *s->p++;
        }
        s->text[n] = '\0';
        s->kind = T_NAME;
        return;
    }
    static const char *const LONG[] = { "**", "<<", ">>", "<=", ">=", "==", "!=", "<>" };
    s->kind = T_OP;
    s->text[0] = c;
    s->text[1] = '\0';
    for (size_t i = 0; i < sizeof(LONG) / sizeof(LONG[0]); i++)
        if (LONG[i][0] == c && LONG[i][1] == d) { s->text[1] = d; s->text[2] = '\0'; }
    if (!c || !strchr("()[]{},:.;=<>+-*/%&|^~`!", c) || (c == '!' && !s->text[1])) { wrong(s, "a stray character"); return; }
    s->p += strlen(s->text);
    if (strchr("([{", c)) s->brackets++;
    if (strchr(")]}", c) && s->brackets) s->brackets--;
}

static bool is(const parser *s, const char *what)
{
    return (s->kind == T_OP || s->kind == T_NAME) && !strcmp(s->text, what);
}

static bool eat(parser *s, const char *what)
{
    if (!is(s, what)) return false;
    next(s);
    return true;
}

static void want(parser *s, const char *what)
{
    char text[40];
    snprintf(text, sizeof(text), "%.10s expected", what);
    if (!eat(s, what)) wrong(s, text);
}

static bool is_keyword(const char *t)
{
    static const char *const WORDS[] = { "and", "assert", "break", "class", "continue", "def", "del",
        "elif", "else", "except", "exec", "finally", "for", "from", "global", "if", "import", "in",
        "is", "lambda", "not", "or", "pass", "print", "raise", "return", "try", "while" };
    for (size_t i = 0; i < sizeof(WORDS) / sizeof(WORDS[0]); i++) if (!strcmp(t, WORDS[i])) return true;
    return false;
}

static py_val a_name(parser *s)
{
    if (s->kind != T_NAME || is_keyword(s->text)) { wrong(s, "a name expected"); return py_str(s->vm, "?"); }
    py_val v = py_str(s->vm, s->text);
    next(s);
    return v;
}

/* --- code --- */

static void byte(parser *s, int b)
{
    unit *u = s->u;
    if (u->size >= 0xfff0) { wrong(s, "a function too long"); return; }
    if ((u32)u->size == u->code->len) {
        py_string *more = pyi_str(s->vm, NULL, (size_t)u->code->len * 2 + 64);
        memcpy(more->s, u->code->s, (size_t)u->size);
        u->code = more;
    }
    u->code->s[u->size++] = (char)b;
}

static void op(parser *s, int o) { byte(s, o); }
static void op_arg(parser *s, int o, int arg) { byte(s, o); byte(s, arg & 0xff); byte(s, arg >> 8 & 0xff); }

static int in_list(parser *s, py_seq *q, py_val v)
{
    pyi_work(s->vm, (size_t)q->n * 8);
    for (int i = 0; i < q->n; i++) {
        if (q->v[i].kind != v.kind || v.kind >= PY_TUPLE) continue;
        if (v.kind == PY_FLOAT ? !memcmp(&q->v[i].u.f, &v.u.f, sizeof(double)) : py_equal(s->vm, q->v[i], v)) return i;
    }
    pyi_add(s->vm, q, v);
    if (q->n > 0xffff) wrong(s, "too many names or constants");
    return q->n - 1;
}

static void constant(parser *s, py_val v) { op_arg(s, 100, in_list(s, s->u->consts, v)); }

/* A name by what is known so far; names of a function become its own in own_names(). */
static void op_name(parser *s, int o, py_val name)
{
    if ((o == 90 || o == 91 || o == 101) && pyi_find(s->vm, s->u->globals, name).kind)
        o = o == 90 ? 97 : o == 91 ? 98 : 116;
    op_arg(s, o, in_list(s, s->u->names, name));
}

static int jump(parser *s, int o) { op_arg(s, o, 0); return s->u->size - 2; }

static void lands(parser *s, int at)            /* a jump forward ends here */
{
    if (s->bad) return;
    int far = s->u->size - at - 2;
    s->u->code->s[at] = (char)(far & 0xff);
    s->u->code->s[at + 1] = (char)(far >> 8 & 0xff);
}

static void own_names(parser *s)
{
    unit *u = s->u;
    u8 *c = (u8 *)u->code->s;
    bool star = false;
    for (int at = 0; at < u->size; at += c[at] >= 90 ? 3 : 1) {
        int arg = c[at] >= 90 ? c[at + 1] | c[at + 2] << 8 : 0;
        if (c[at] == 108 && !strcmp(STR(u->names->v[arg])->s, "*")) star = true;
        else if (c[at] == 90 || c[at] == 91 || c[at] == 108) in_list(s, u->vars, u->names->v[arg]);
    }
    if (star) { u->flags &= ~CO_OPTIMIZED; u->vars->n = u->args + !!(u->flags & CO_VARARGS) + !!(u->flags & CO_VARKEYWORDS); return; }
    for (int at = 0; at < u->size; at += c[at] >= 90 ? 3 : 1) {
        if (c[at] != 90 && c[at] != 91 && c[at] != 101) continue;
        py_val name = u->names->v[c[at + 1] | c[at + 2] << 8];
        int i = 0;
        pyi_work(s->vm, (size_t)u->vars->n * 8);
        while (i < u->vars->n && !py_equal(s->vm, u->vars->v[i], name)) i++;
        if (i == u->vars->n) { c[at] = 116; continue; }
        c[at] = c[at] == 90 ? 125 : c[at] == 91 ? 126 : 124;
        c[at + 1] = (u8)(i & 0xff);
        c[at + 2] = (u8)(i >> 8);
    }
}

static void begin(parser *s, unit *u, bool function, int line)
{
    py_vm *vm = s->vm;
    *u = (unit){ .up = s->u, .code = pyi_str(vm, NULL, 128), .line = line, .begin = -1,
                 .consts = pyi_seq(vm, PY_TUPLE, NULL, 0), .names = pyi_seq(vm, PY_TUPLE, NULL, 0),
                 .vars = pyi_seq(vm, PY_TUPLE, NULL, 0), .globals = pyi_dict(vm),
                 .in_function = function, .flags = function ? CO_OPTIMIZED | CO_NEWLOCALS : 0 };
    s->u = u;
    op_arg(s, 127, line & 0xffff);
}

static py_code *finish(parser *s, const char *name)
{
    unit *u = s->u;
    s->u = u->up;
    if (s->bad) return NULL;
    if (u->in_function) { s->u = u; own_names(s); s->u = u->up; }
    if (s->bad) return NULL;
    py_code *c = pyi_new(s->vm, PY_CODE, sizeof(*c));
    c->args = u->args;
    c->flags = u->flags;
    c->line = u->line;
    c->consts = u->consts;
    c->names = u->names;
    c->vars = u->vars;
    c->locals = u->vars->n;
    c->code = pyi_str(s->vm, u->code->s, (size_t)u->size);
    c->file = pyi_str(s->vm, s->file, strlen(s->file));
    c->name = pyi_str(s->vm, name, strlen(name));
    if (c->locals > 4096 || !pyi_check(s->vm, c, &c->stack)) { wrong(s, "too large or too deep to run"); return NULL; }
    return c;
}

/* --- expressions --- */

static void test(parser *s);
static void either(parser *s);
static void suite(parser *s);

static bool deeper(parser *s)
{
    if (s->vm->nesting < PY_NESTING) { s->vm->nesting++; return true; }
    wrong(s, "nested too deep");
    return false;
}

/* a, b, c: a tuple; one alone stays itself. False: it was one alone. */
static bool list_of(parser *s, void (*one)(parser *))
{
    int n = 1;
    one(s);
    if (!is(s, ",")) return false;
    while (!s->bad && eat(s, ",")) {
        if (s->kind == T_NEWLINE || s->kind == T_END ||
            (s->kind == T_OP && strchr(")]}=;:", s->text[0]) && strcmp(s->text, "=="))) break;
        one(s);
        n++;
    }
    op_arg(s, 102, n);
    return true;
}

static void test_list(parser *s) { list_of(s, test); }

static int parameters(parser *s, const char *close, int *defaults);

static void lambda(parser *s)
{
    int defaults = 0, line = s->line;
    unit u;
    begin(s, &u, true, line);
    parameters(s, ":", &defaults);              /* leaves the defaults' code in the unit above */
    want(s, ":");
    test(s);
    op(s, 83);
    py_code *c = finish(s, "<lambda>");
    if (!c) return;
    constant(s, OBJ(PY_CODE, c));
    op_arg(s, 132, defaults);
}

static void atom(parser *s)
{
    if (s->kind == T_NUMBER) { py_val v = s->value; next(s); constant(s, v); return; }
    if (s->kind == T_STRING) {
        py_val v = s->value;
        next(s);
        while (s->kind == T_STRING) { v = pyi_binary(s->vm, 23, v, s->value); next(s); }
        constant(s, v);
        return;
    }
    if (eat(s, "(")) {
        if (eat(s, ")")) { op_arg(s, 102, 0); return; }
        test_list(s);
        want(s, ")");
        return;
    }
    if (eat(s, "[")) {
        int n = 0;
        while (!s->bad && !is(s, "]")) {
            test(s);
            n++;
            if (!eat(s, ",")) break;
        }
        want(s, "]");
        op_arg(s, 103, n);
        return;
    }
    if (eat(s, "{")) {
        op_arg(s, 104, 0);
        while (!s->bad && !is(s, "}")) {        /* the value is worked out before its key */
            op(s, 4);
            int from = s->u->size;
            test(s);
            want(s, ":");
            int middle = s->u->size;
            test(s);
            if (s->bad) return;
            /* swap the two pieces: jumps in them are relative, but for loops, which are none here */
            size_t key = (size_t)(middle - from), value = (size_t)(s->u->size - middle);
            py_string *t = pyi_str(s->vm, s->u->code->s + from, key);
            memmove(s->u->code->s + from, s->u->code->s + middle, value);
            s->u->size = from + (int)value;
            op(s, 2);
            for (size_t i = 0; i < key; i++) byte(s, (u8)t->s[i]);
            op(s, 60);
            if (!eat(s, ",")) break;
        }
        want(s, "}");
        return;
    }
    if (eat(s, "`")) { test_list(s); want(s, "`"); op(s, 13); return; }
    if (s->kind != T_NAME || is_keyword(s->text)) { wrong(s, "an expression expected"); return; }
    op_name(s, 101, a_name(s));
}

static void arguments(parser *s)
{
    int n = 0, keys = 0;
    while (!s->bad && !is(s, ")")) {
        const char *p = s->p;
        while (p < s->end && (*p == ' ' || *p == '\t')) p++;
        if (s->kind == T_NAME && !is_keyword(s->text) && p + 1 < s->end && *p == '=' && p[1] != '=') {
            constant(s, a_name(s));
            next(s);
            test(s);
            keys++;
        } else {
            if (keys) { wrong(s, "an argument without a name after one with"); return; }
            test(s);
            n++;
        }
        if (!eat(s, ",")) break;
    }
    want(s, ")");
    if (n > 255 || keys > 255) { wrong(s, "more than 255 arguments"); return; }
    op_arg(s, 131, n | keys << 8);
}

/* [...]: which instruction it is, less 25 for one item and 30 to 33 for a slice. */
static int subscript(parser *s)
{
    int which = 30;
    if (!is(s, ":")) {
        if (list_of(s, test) || !is(s, ":")) { want(s, "]"); return 25; }
        which++;
    }
    want(s, ":");
    if (!is(s, "]")) { test(s); which += 2; }
    want(s, "]");
    return which;
}

static bool trailer(parser *s)
{
    if (eat(s, "(")) { arguments(s); return true; }
    if (eat(s, "[")) { op(s, subscript(s)); return true; }
    if (eat(s, ".")) { op_name(s, 105, a_name(s)); return true; }
    return false;
}

static void factor(parser *s);
static void power(parser *s)
{
    atom(s);
    while (!s->bad && trailer(s)) { }
    if (eat(s, "**")) { factor(s); op(s, 19); }
}

static void factor(parser *s)
{
    int o = is(s, "-") ? 11 : is(s, "+") ? 10 : is(s, "~") ? 15 : 0;
    if (!deeper(s)) return;
    if (o) { next(s); factor(s); op(s, o); } else power(s);
    s->vm->nesting--;
}

/* Two-sided signs, from those that bind least: | ^ & << >> + - * / % */
static void sides(parser *s, int level)
{
    static const struct { const char *sign; int level, op; } SIGNS[] = {
        { "|", 0, 66 }, { "^", 1, 65 }, { "&", 2, 64 }, { "<<", 3, 62 }, { ">>", 3, 63 },
        { "+", 4, 23 }, { "-", 4, 24 }, { "*", 5, 20 }, { "/", 5, 21 }, { "%", 5, 22 } };
    if (level == 6) { factor(s); return; }
    sides(s, level + 1);
    for (bool more = true; more && !s->bad;) {
        more = false;
        for (size_t i = 0; i < sizeof(SIGNS) / sizeof(SIGNS[0]); i++) {
            if (SIGNS[i].level != level || !is(s, SIGNS[i].sign)) continue;
            next(s);
            sides(s, level + 1);
            op(s, SIGNS[i].op);
            more = true;
            break;
        }
    }
}

static void expr(parser *s) { sides(s, 0); }

static int comparing(parser *s)
{
    static const struct { const char *sign; int which; } SIGNS[] = {
        { "<", 0 }, { "<=", 1 }, { "==", 2 }, { "!=", 3 }, { "<>", 3 }, { ">", 4 }, { ">=", 5 }, { "in", 6 } };
    for (size_t i = 0; i < sizeof(SIGNS) / sizeof(SIGNS[0]); i++)
        if (eat(s, SIGNS[i].sign)) return SIGNS[i].which;
    if (eat(s, "is")) return eat(s, "not") ? 9 : 8;
    if (is(s, "not")) { next(s); want(s, "in"); return 7; }
    return -1;
}

static void negation(parser *s)
{
    if (!deeper(s)) return;
    if (eat(s, "not")) {
        negation(s);
        op(s, 12);
    } else {
        int which, ends[64], n = 0;
        expr(s);
        which = comparing(s);
        while (!s->bad && which >= 0) {
            expr(s);
            int more = comparing(s);
            if (more < 0 && !n) { op_arg(s, 106, which); break; }
            if (more >= 0) {                    /* a < b < c */
                if (n == 64) { wrong(s, "too many comparisons"); break; }
                op(s, 4);
                op(s, 3);
                op_arg(s, 106, which);
                ends[n++] = jump(s, 111);
                op(s, 1);
            } else {
                op_arg(s, 106, which);
                int over = jump(s, 110);
                while (n) lands(s, ends[--n]);
                op(s, 2);
                op(s, 1);
                lands(s, over);
            }
            which = more;
        }
    }
    s->vm->nesting--;
}

static void joined(parser *s, const char *word, int o, void (*one)(parser *))
{
    int ends[64], n = 0;
    one(s);
    while (!s->bad && eat(s, word)) {
        if (n == 64) { wrong(s, "too many parts"); return; }
        ends[n++] = jump(s, o);
        op(s, 1);
        one(s);
    }
    while (n) lands(s, ends[--n]);
}

static void both(parser *s) { joined(s, "and", 111, negation); }
static void either(parser *s) { joined(s, "or", 112, both); }
static void test(parser *s)
{
    if (!deeper(s)) return;
    if (eat(s, "lambda")) lambda(s); else either(s);
    s->vm->nesting--;
}

/* --- what is assigned to ---
 * It is read as an expression first, as only the sign after it tells. Its code is taken
 * back and the text read again. */

typedef struct { const char *p; int kind, line, brackets; char text[200]; py_val value; } mark;

static mark note(const parser *s)
{
    mark m = { .p = s->p, .kind = s->kind, .line = s->line, .brackets = s->brackets, .value = s->value };
    memcpy(m.text, s->text, sizeof(m.text));
    return m;
}

static void back(parser *s, const mark *m)
{
    s->p = m->p; s->kind = m->kind; s->line = m->line; s->brackets = m->brackets; s->value = m->value;
    memcpy(s->text, m->text, sizeof(s->text));
    s->fresh = false;
}

static void target_list(parser *s, bool delete);
static int targets(parser *s);

/* One target. The value is on the stack; delete: there is none. */
static void target(parser *s, bool delete)
{
    if (!deeper(s)) return;
    if (is(s, "(") || is(s, "[")) {
        /* (a, b) = or (a).b = : the second is not known to any script, and refused below */
        const char *close = is(s, "(") ? ")" : "]";
        bool list = close[0] == ']';
        next(s);
        if (list && !delete) {
            int n = targets(s);
            if (!n) n = 1;
            op_arg(s, 93, n);
            for (int i = 0; i < n && !s->bad; i++) { target(s, false); if (!eat(s, ",")) break; }
        } else {
            target_list(s, delete);
        }
        want(s, close);
        s->vm->nesting--;
        return;
    }
    if (s->kind != T_NAME) { wrong(s, "can't assign to this"); return; }
    py_val name = a_name(s);
    if (!is(s, "(") && !is(s, "[") && !is(s, ".")) {
        op_name(s, delete ? 91 : 90, name);
        s->vm->nesting--;
        return;
    }
    op_name(s, 101, name);
    while (!s->bad) {                           /* the last trailer stores, those before it load */
        int which = 0;
        py_val attr = NUL;
        if (eat(s, "(")) { arguments(s); which = 131; }
        else if (eat(s, "[")) which = subscript(s);
        else if (eat(s, ".")) { attr = a_name(s); which = 105; }
        bool more = is(s, "(") || is(s, "[") || is(s, ".");
        if (which == 131) {
            if (more) continue;
            wrong(s, "can't assign to function call");
        } else if (which == 105) {
            op_name(s, more ? 105 : delete ? 96 : 95, attr);
        } else {
            op(s, more ? which : which == 25 ? (delete ? 61 : 60) : which + (delete ? 20 : 10));
        }
        if (!more) break;
    }
    s->vm->nesting--;
}

static int targets(parser *s)                   /* how many there are ahead, 0: one alone */
{
    int depth = 0, n = 1;
    bool comma = false;
    parser look = *s;
    for (; look.kind != T_NEWLINE && look.kind != T_END && !look.bad; next(&look)) {
        if (look.kind != T_OP && !(look.kind == T_NAME && !strcmp(look.text, "in"))) { if (comma && !depth) { n++; comma = false; } continue; }
        char c = look.text[0];
        if (!depth && comma && strchr("([{", c)) { n++; comma = false; }
        if (strchr("([{", c)) depth++;
        else if (strchr(")]}", c)) { if (!depth--) break; }
        else if (!depth && (look.kind == T_NAME || c == ';' || (c == '=' && !look.text[1]))) break;
        else if (!depth && c == ',') comma = true;
    }
    if (look.bad) { s->bad = true; s->kind = T_END; }
    return n == 1 && !comma ? 0 : n;
}

static void target_list(parser *s, bool delete)
{
    int n = targets(s);
    if (n && !delete) op_arg(s, 92, n);
    do {
        if (is(s, ")") || is(s, "]") || is(s, "=") || is(s, "in") || is(s, ";") || s->kind == T_NEWLINE) break;
        target(s, delete);
    } while (!s->bad && eat(s, ","));
}

/* --- statements --- */

static void expression_statement(parser *s)
{
    mark at = note(s);
    unit was = *s->u;
    int names = was.names->n, consts = was.consts->n;
    test_list(s);
    if (!is(s, "=")) { op(s, 1); return; }
    mark lefts[8];                              /* a = b = c */
    int n = 0;
    lefts[n++] = at;
    while (!s->bad && eat(s, "=")) {
        py_string *code = s->u->code;           /* what was read was not a value */
        *s->u = was;
        s->u->code = code;
        s->u->names->n = names;
        s->u->consts->n = consts;
        if (n == 8) { wrong(s, "too many targets"); return; }
        lefts[n++] = note(s);
        test_list(s);
    }
    if (s->bad) return;
    mark after = note(s);
    bool fresh = s->fresh;
    for (int i = 0; i + 1 < n && !s->bad; i++) {
        if (i + 2 < n) op(s, 4);
        back(s, &lefts[i]);
        target_list(s, false);
        if (!is(s, "=")) wrong(s, "can't assign to this");
    }
    if (s->bad) return;
    back(s, &after);
    s->fresh = fresh;
}

static py_val dotted(parser *s, py_val *first)
{
    py_val v = a_name(s), dot = py_str(s->vm, ".");
    *first = v;
    while (!s->bad && eat(s, ".")) v = pyi_binary(s->vm, 23, pyi_binary(s->vm, 23, v, dot), a_name(s));
    return v;
}

static bool at_end(const parser *s) { return s->kind == T_NEWLINE || s->kind == T_END || is(s, ";"); }

static void small_statement(parser *s)
{
    unit *u = s->u;
    if (eat(s, "pass")) return;
    if (eat(s, "print")) {
        bool line = true;
        while (!s->bad && !at_end(s)) { test(s); op(s, 71); line = !eat(s, ","); if (line) break; }
        if (line) op(s, 72);
        return;
    }
    if (eat(s, "del")) { target_list(s, true); return; }
    if (eat(s, "break")) { if (!u->in_loop) wrong(s, "'break' outside loop"); op(s, 80); return; }
    if (eat(s, "continue")) {
        if (!u->in_loop || u->in_try) wrong(s, "'continue' not properly in loop");
        op_arg(s, 113, u->begin);
        return;
    }
    if (eat(s, "return")) {
        if (!u->in_function) wrong(s, "'return' outside function");
        if (at_end(s)) constant(s, NONE); else test_list(s);
        op(s, 83);
        return;
    }
    if (eat(s, "raise")) {
        int n = 0;
        if (!at_end(s)) do { test(s); n++; } while (n < 3 && eat(s, ","));
        op_arg(s, 130, n);
        return;
    }
    if (eat(s, "import")) {
        do {
            py_val first, all = dotted(s, &first);
            op_name(s, 107, all);
            op_name(s, 90, first);
        } while (!s->bad && eat(s, ","));
        return;
    }
    if (eat(s, "from")) {
        py_val first, all = dotted(s, &first);
        op_name(s, 107, all);
        want(s, "import");
        if (eat(s, "*")) op_name(s, 108, py_str(s->vm, "*"));
        else do { op_name(s, 108, a_name(s)); } while (!s->bad && eat(s, ","));
        op(s, 1);
        return;
    }
    if (eat(s, "global")) {
        do { pyi_put(s->vm, u->globals, a_name(s), py_int(1)); } while (!s->bad && eat(s, ","));
        return;
    }
    if (eat(s, "assert")) {
        op_name(s, 116, py_str(s->vm, "__debug__"));
        int off = jump(s, 111);
        op(s, 1);
        test(s);
        int good = jump(s, 112);
        op(s, 1);
        op_name(s, 116, py_str(s->vm, "AssertionError"));
        int n = 1;
        if (eat(s, ",")) { test(s); n = 2; }
        op_arg(s, 130, n);
        lands(s, off);
        lands(s, good);
        op(s, 1);
        return;
    }
    if (is(s, "exec")) { wrong(s, "exec is not for scripts here"); return; }
    expression_statement(s);
}

static void line_number(parser *s) { op_arg(s, 127, s->line & 0xffff); }

/* The body of a loop, or of what lies in a try: whether continue still reaches the loop. */
typedef struct { int begin; bool in_loop, in_try; } around;
static around set(unit *u, int begin, bool in_loop, bool in_try)
{
    around was = { u->begin, u->in_loop, u->in_try };
    u->begin = begin;
    u->in_loop = in_loop;
    u->in_try = in_try;
    return was;
}
static void reset(unit *u, around was) { u->begin = was.begin; u->in_loop = was.in_loop; u->in_try = was.in_try; }

static void if_statement(parser *s)
{
    int ends[256], n = 0;
    for (;;) {
        test(s);
        want(s, ":");
        int no = jump(s, 111);
        op(s, 1);
        suite(s);
        if (n == 256) { wrong(s, "too many elifs"); return; }
        ends[n++] = jump(s, 110);
        lands(s, no);
        op(s, 1);
        if (s->bad || !is(s, "elif")) break;
        line_number(s);
        next(s);
    }
    if (eat(s, "else")) { want(s, ":"); suite(s); }
    while (n) lands(s, ends[--n]);
}

static void while_statement(parser *s)
{
    int out = jump(s, 120), top = s->u->size;
    line_number(s);
    test(s);
    want(s, ":");
    int no = jump(s, 111);
    op(s, 1);
    around was = set(s->u, top, true, false);
    suite(s);
    reset(s->u, was);
    op_arg(s, 113, top);
    lands(s, no);
    op(s, 1);
    op(s, 87);
    if (eat(s, "else")) { want(s, ":"); suite(s); }
    lands(s, out);
}

static void for_statement(parser *s)
{
    mark left = note(s);
    while (!s->bad && !is(s, "in")) {
        if (s->kind == T_NEWLINE || s->kind == T_END) { wrong(s, "in expected"); return; }
        next(s);
    }
    int out = jump(s, 120);
    want(s, "in");
    test_list(s);
    if (!is(s, ":")) wrong(s, ": expected");
    if (s->bad) return;
    constant(s, py_int(0));
    int top = s->u->size;
    line_number(s);
    int done = jump(s, 114);
    mark after = note(s);
    back(s, &left);
    target_list(s, false);
    if (!is(s, "in")) wrong(s, "can't loop over this");
    if (s->bad) return;
    back(s, &after);
    want(s, ":");
    around was = set(s->u, top, true, false);
    suite(s);
    reset(s->u, was);
    op_arg(s, 113, top);
    lands(s, done);
    op(s, 87);
    if (eat(s, "else")) { want(s, ":"); suite(s); }
    lands(s, out);
}

static void try_statement(parser *s)
{
    unit *u = s->u;
    int start = u->size, handler = jump(s, 121), ends[64], n = 0;
    want(s, ":");
    around was = set(u, u->begin, u->in_loop, true);
    suite(s);
    reset(u, was);
    op(s, 87);
    if (is(s, "finally")) {
        if (!s->bad) u->code->s[start] = 122;
        constant(s, NONE);
        lands(s, handler);
        next(s);
        want(s, ":");
        was = set(u, u->begin, u->in_loop, true);
        suite(s);
        reset(u, was);
        op(s, 88);
        return;
    }
    if (!is(s, "except")) { wrong(s, "except or finally expected"); return; }
    int fine = jump(s, 110), no = -1;
    lands(s, handler);
    while (!s->bad && is(s, "except")) {
        if (n == 64) { wrong(s, "too many excepts"); return; }
        if (n && no < 0) { wrong(s, "a bare except must be the last"); return; }
        line_number(s);
        next(s);
        no = -1;
        mark into = { 0 };
        bool named = false;
        if (!is(s, ":")) {
            op(s, 4);
            test(s);
            op_arg(s, 106, 10);
            no = jump(s, 111);
            op(s, 1);
            if (eat(s, ",")) { into = note(s); named = true; }
        }
        op(s, 1);
        if (named) { back(s, &into); target(s, false); } else op(s, 1);
        op(s, 1);
        want(s, ":");
        suite(s);
        ends[n++] = jump(s, 110);
        if (no >= 0) { lands(s, no); op(s, 1); }
    }
    op(s, 88);
    lands(s, fine);
    if (eat(s, "else")) { want(s, ":"); suite(s); }
    while (n) lands(s, ends[--n]);
}

/* Parameters up to `close`. Defaults are worked out by who defines the function, so their
 * code goes to the unit above. Those that are tuples are taken apart at the beginning. */
static int parameters(parser *s, const char *close, int *defaults)
{
    unit *u = s->u;
    mark apart[8];
    int at[8], tuples = 0;
    while (!s->bad && !is(s, close)) {
        if (eat(s, "*")) {
            in_list(s, u->vars, a_name(s));
            u->flags |= CO_VARARGS;
            if (!eat(s, ",")) break;
            if (!is(s, "**")) wrong(s, "** expected");
        }
        if (eat(s, "**")) {
            in_list(s, u->vars, a_name(s));
            u->flags |= CO_VARKEYWORDS;
            break;
        }
        int had = u->vars->n;
        if (is(s, "(")) {
            char name[16];
            if (tuples == 8) { wrong(s, "too many tuples"); return 0; }
            snprintf(name, sizeof(name), ".%d", 2 * u->args);
            apart[tuples] = note(s);
            at[tuples++] = u->args;
            pyi_add(s->vm, u->vars, py_str(s->vm, name));
            int depth = 0;
            do {
                if (is(s, "(")) depth++;
                if (is(s, ")")) depth--;
                if (s->kind == T_END || s->kind == T_NEWLINE) wrong(s, ") expected");
                next(s);
            } while (!s->bad && depth);
        } else {
            in_list(s, u->vars, a_name(s));
        }
        if (u->vars->n == had) { wrong(s, "the same parameter twice"); return 0; }
        u->args++;
        if (eat(s, "=")) {
            s->u = u->up;
            test(s);
            s->u = u;
            (*defaults)++;
        } else if (*defaults) {
            wrong(s, "a parameter without a default after one with");
        }
        if (!eat(s, ",")) break;
    }
    if (tuples && !s->bad) {
        mark after = note(s);
        for (int i = 0; i < tuples && !s->bad; i++) {
            back(s, &apart[i]);
            op_arg(s, 124, at[i]);
            target(s, false);
        }
        if (!s->bad) back(s, &after);
    }
    if (u->args > 255) wrong(s, "more than 255 parameters");
    return u->args;
}

static bool first_text(parser *s)               /* whether the body begins with a string alone */
{
    parser look = *s;
    if (look.kind == T_NEWLINE) { next(&look); if (look.kind == T_INDENT) next(&look); }
    if (look.kind != T_STRING) { if (look.bad) s->bad = true; return false; }
    py_val v = look.value;
    for (next(&look); look.kind == T_STRING; next(&look)) v = pyi_binary(s->vm, 23, v, look.value);
    if (look.bad) { s->bad = true; return false; }
    if (look.kind != T_NEWLINE && !is(&look, ";")) return false;
    in_list(s, s->u->consts, v);
    return true;
}

static void definition(parser *s)
{
    int defaults = 0, line = s->line;
    char name[200];
    next(s);
    snprintf(name, sizeof(name), "%s", s->text);
    py_val as = a_name(s);
    unit u;
    begin(s, &u, true, line);
    want(s, "(");
    parameters(s, ")", &defaults);
    want(s, ")");
    want(s, ":");
    if (!s->bad && !first_text(s)) in_list(s, u.consts, NONE);
    suite(s);
    constant(s, NONE);
    op(s, 83);
    py_code *c = finish(s, name);
    if (!c) { wrong(s, "a function that cannot be made"); return; }
    constant(s, OBJ(PY_CODE, c));
    op_arg(s, 132, defaults);
    op_name(s, 90, as);
}

static void class_definition(parser *s)
{
    int line = s->line, bases = 0;
    char name[200];
    next(s);
    snprintf(name, sizeof(name), "%s", s->text);
    py_val as = a_name(s);
    constant(s, as);
    if (eat(s, "(")) {
        while (!s->bad && !is(s, ")")) { test(s); bases++; if (!eat(s, ",")) break; }
        want(s, ")");
    }
    op_arg(s, 102, bases);
    want(s, ":");
    unit u;
    begin(s, &u, false, line);
    u.flags = CO_NEWLOCALS;
    if (!s->bad && first_text(s)) {
        op_arg(s, 100, 0);
        op_name(s, 90, py_str(s->vm, "__doc__"));
    } else {
        in_list(s, u.consts, NONE);
    }
    suite(s);
    op(s, 82);
    op(s, 83);
    py_code *c = finish(s, name);
    if (!c) { wrong(s, "a class that cannot be made"); return; }
    constant(s, OBJ(PY_CODE, c));
    op_arg(s, 132, 0);
    op_arg(s, 131, 0);
    op(s, 89);
    op_name(s, 90, as);
}

static void statement(parser *s)
{
    if (!deeper(s)) return;
    line_number(s);
    if (is(s, "def")) definition(s);
    else if (is(s, "class")) class_definition(s);
    else {
        if (eat(s, "if")) if_statement(s);
        else if (eat(s, "while")) while_statement(s);
        else if (eat(s, "for")) for_statement(s);
        else if (eat(s, "try")) try_statement(s);
        else {
            do small_statement(s); while (!s->bad && eat(s, ";") && !at_end(s));
            if (s->kind == T_NEWLINE) next(s);
            else wrong(s, "invalid syntax");
        }
    }
    s->vm->nesting--;
}

static void suite(parser *s)
{
    if (s->bad) return;
    if (s->kind != T_NEWLINE) { statement(s); return; }
    next(s);
    if (s->kind != T_INDENT) { wrong(s, "an indented block expected"); return; }
    next(s);
    while (!s->bad && s->kind != T_DEDENT && s->kind != T_END) statement(s);
    if (s->kind == T_DEDENT) next(s);
}

py_code *pyi_compile(py_vm *vm, const char *source, size_t len, const char *file)
{
    parser *s = (parser *)(void *)pyi_str(vm, NULL, sizeof(parser) + 16)->s;
    /* the string's text is not aligned for a parser everywhere */
    s = (parser *)(void *)(((size_t)s + 15) & ~(size_t)15);
    memset(s, 0, sizeof(*s));
    s->vm = vm;
    s->p = source;
    s->end = source + len;
    s->file = file;
    s->line = 1;
    s->fresh = true;
    s->kind = T_NEWLINE;
    if (memchr(source, '\0', len)) { wrong(s, "a zero in the text"); return NULL; }
    unit u;
    int nesting = vm->nesting;
    begin(s, &u, false, 0);
    next(s);
    if (first_text(s)) { op_arg(s, 100, 0); op_name(s, 90, py_str(vm, "__doc__")); }
    while (!s->bad && s->kind != T_END) {
        if (s->kind == T_NEWLINE) next(s); else statement(s);
    }
    constant(s, NONE);
    op(s, 83);
    py_code *c = finish(s, "?");
    vm->nesting = nesting;
    return c;
}
