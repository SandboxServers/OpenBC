/* tools/compile_script.c: what it writes is what the server's runner reads and runs. */
#include "test_util.h"

#define COMPILE_SCRIPT_NO_MAIN
#include "../tools/compile_script.c"

static char g_made[65536];
static size_t g_made_len;

static char *read_file(void *ctx, const char *path, size_t *len, u32 *mtime)
{
    (void)ctx;
    if (strcmp(path, "made.pyc")) return NULL;
    char *copy = malloc(g_made_len);
    if (!copy) return NULL;
    memcpy(copy, g_made, g_made_len);
    *len = g_made_len;
    *mtime = 0;
    return copy;
}

static bool made(const char *source)
{
    FILE *f = tmpfile();
    if (!f) return false;
    bool good = compile_script(source, strlen(source), "made.py", f);
    rewind(f);
    g_made_len = good ? fread(g_made, 1, sizeof(g_made), f) : 0;
    fclose(f);
    return good;
}

TEST(a_compiled_script_runs)
{
    ASSERT(made("n = 3\nhalf = 0.25\nword = 'ab'\n"
                "def add(a, b = (1, 2)):\n\treturn a + b[1]\n"
                "class C:\n\tdef of(self, x):\n\t\treturn x * n\n"
                "r = C().of(add(n)), half, word + word, -7, None\n"));
    /* No compile hook: as in the server, which takes compiled files only. */
    const py_host host = { .read = read_file };
    py_vm *vm = py_new(&host);
    ASSERT(vm != NULL);
    py_val m, r, repr;
    ASSERT(py_import(vm, "made", &m));
    ASSERT(py_get(vm, m, "r", &r));
    repr = pyi_named(vm, vm->builtins, "repr");
    ASSERT(py_call(vm, repr, &r, 1, &r));
    ASSERT(!strcmp(py_text(r), "(15, 0.25, 'abab', -7, None)"));
    py_free(vm);
}

TEST(a_broken_source_is_refused)
{
    ASSERT(!made("def f(:\n\tpass\n"));
    ASSERT(!made("x = 'no end\n"));
}

int main(void)
{
    run_test_a_compiled_script_runs();
    run_test_a_broken_source_is_refused();
    printf("%d/%d passed\n", test_pass, test_count);
    return test_fail ? 1 : 0;
}
