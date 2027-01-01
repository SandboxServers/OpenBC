/* Makes the compiled file of a script, as Python 1.5 writes it, from its source.
 *
 *     compile_script IN.py OUT.pyc
 *
 * The server's script runner takes compiled files only, which the game makes. This is for
 * missions of one's own, where there is no game to make them. It knows what the tests'
 * compiler knows, a part of the language. */
#include "server/script/pyint.h"
#include "script_compiler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void number(FILE *f, u32 v, int bytes)
{
    for (int i = 0; i < bytes; i++) fputc((int)(v >> (8 * i) & 0xff), f);
}

static void text(FILE *f, const py_string *s)
{
    fputc('s', f);
    number(f, s->len, 4);
    fwrite(s->s, 1, s->len, f);
}

static bool object(FILE *f, py_val v);

static bool tuple(FILE *f, const py_seq *q)
{
    fputc('(', f);
    number(f, (u32)q->n, 4);
    for (int i = 0; i < q->n; i++) if (!object(f, q->v[i])) return false;
    return true;
}

static bool code(FILE *f, const py_code *c)
{
    fputc('c', f);
    number(f, (u32)c->args, 2);
    number(f, (u32)c->locals, 2);
    number(f, (u32)c->stack, 2);
    number(f, (u32)c->flags, 2);
    text(f, c->code);
    if (!tuple(f, c->consts) || !tuple(f, c->names) || !tuple(f, c->vars)) return false;
    text(f, c->file);
    text(f, c->name);
    number(f, (u32)c->line, 2);
    fputc('s', f);                                  /* no table of lines */
    number(f, 0, 4);
    return true;
}

static bool object(FILE *f, py_val v)
{
    char buf[40];
    switch (v.kind) {
    case PY_NONE: fputc('N', f); return true;
    case PY_INT: fputc('i', f); number(f, (u32)v.u.i, 4); return true;
    case PY_FLOAT:
        snprintf(buf, sizeof(buf), "%.17g", v.u.f);
        fputc('f', f);
        number(f, (u32)strlen(buf), 1);
        fputs(buf, f);
        return true;
    case PY_STR: text(f, STR(v)); return true;
    case PY_TUPLE: return tuple(f, SEQ(v));
    case PY_CODE: return code(f, (const py_code *)v.u.o);
    default: return false;
    }
}

/* False: said on stderr why. */
bool compile_script(const char *source, size_t len, const char *name, FILE *out)
{
    static const py_host NOTHING = { .memory = 16 * 1024 * 1024 };
    static const u8 HEAD[8] = { 0x99, 0x4e, '\r', '\n', 0, 0, 0, 0 };
    py_vm *vm = py_new(&NOTHING);
    bool good = false;
    if (!vm) return false;
    if (!setjmp(vm->out)) {                         /* what py_import() would do around it */
        vm->inside = true;
        const py_code *c = pyi_compile(vm, source, len, name);
        if (c) good = fwrite(HEAD, 1, sizeof(HEAD), out) == sizeof(HEAD) && code(out, c);
    }
    if (!good) fprintf(stderr, "%s: %s\n", name, py_error(vm));
    py_free(vm);
    return good;
}

#ifndef COMPILE_SCRIPT_NO_MAIN
int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "compile_script IN.py OUT.pyc\n");
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "%s cannot be read\n", argv[1]); return 1; }
    static char source[1 << 20];
    const size_t len = fread(source, 1, sizeof(source), f);
    const bool whole = !ferror(f) && len < sizeof(source);
    fclose(f);
    /* A source with the line ends of Windows is the same script. */
    size_t n = 0;
    for (size_t i = 0; i < len; i++) if (source[i] != '\r') source[n++] = source[i];
    FILE *out = whole ? fopen(argv[2], "wb") : NULL;
    if (!out) { fprintf(stderr, "%s cannot be written\n", argv[2]); return 1; }
    bool good = compile_script(source, n, argv[1], out);
    good = !fclose(out) && good;
    if (!good) remove(argv[2]);
    return good ? 0 : 1;
}
#endif
