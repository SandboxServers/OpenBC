/* The script runner: what scripts mean, what they cannot do, and what broken or hostile
 * files do to it (nothing). All scripts here are our own.
 *
 *   OPENBC_FUZZ=1000000 OPENBC_FUZZ_SEED=7 build/tests/test_script     more broken files
 *   OPENBC_FUZZ_SCRIPTS=folder OPENBC_FUZZ_NAMES=file ...              from real ones too:
 *       a game's scripts folder on this machine, and the modules in it to break, a line each */
#include "test_util.h"
#include "script_compiler.h"
#include "script_maker.h"
#include "server/script/script_files.h"

#include <math.h>
#include <time.h>
#ifdef _WIN32
#  include <direct.h>
#  include <malloc.h>
#  define MAKE_DIR(p) _mkdir(p)
#  define DROP_DIR(p) _rmdir(p)
#  include <sys/utime.h>
#  define SET_TIME(p) _utime(p, &(struct _utimbuf){ WHEN, WHEN })
#else
#  ifdef __APPLE__
#    include <malloc/malloc.h>
#  elif defined(__GLIBC__)
#    include <malloc.h>
#  endif
#  include <utime.h>
#  define SET_TIME(p) utime(p, &(struct utimbuf){ WHEN, WHEN })
#  include <sys/stat.h>
#  include <unistd.h>
#  define MAKE_DIR(p) mkdir(p, 0755)
#  define DROP_DIR(p) rmdir(p)
#endif

typedef struct { const char *path, *text; size_t len; u32 when; } file;
static file g_files[24];
static int g_file_count;
static char g_said[4096];

static char *copy(const char *s, size_t len)
{
    char *p = malloc(len + 1);
    if (p) { memcpy(p, s, len); p[len] = '\0'; }
    return p;
}

static int g_asked;
static char *read_file(void *ctx, const char *path, size_t *len, u32 *when)
{
    (void)ctx;
    g_asked++;
    for (int i = 0; i < g_file_count; i++)
        if (!strcmp(g_files[i].path, path)) {
            *len = g_files[i].len;
            *when = g_files[i].when;
            return copy(g_files[i].text, *len);
        }
    return NULL;
}

static const char *g_folder;                    /* of real scripts, only when asked for */
static char *real_file(void *ctx, const char *path, size_t *len, u32 *when)
{
    char *own = read_file(ctx, path, len, when), name[600];
    size_t n = strlen(path);
    if (own || !g_folder || n < 4 || strcmp(path + n - 4, ".pyc")) return own;
    snprintf(name, sizeof(name), "%s/%s", g_folder, path);
    FILE *f = fopen(name, "rb");
    if (!f) return NULL;
    char *text = malloc(400000);
    *len = text ? fread(text, 1, 400000, f) : 0;
    *when = 1;
    fclose(f);
    return text;
}

static char *list_files(void *ctx, const char *path)
{
    (void)ctx;
    return strcmp(path, "scripts/pack") ? NULL : copy("one.py\ntwo.py\n", 14);
}

static size_t g_printed;

static void say(void *ctx, const char *line)
{
    (void)ctx;
    g_printed += strlen(line);
    size_t had = strlen(g_said);
    snprintf(g_said + had, sizeof(g_said) - had, "%s|", line);
}

static void has(const char *path, const char *text)
{
    for (int i = 0; i < g_file_count; i++)
        if (!strcmp(g_files[i].path, path)) { g_files[i].text = text; g_files[i].len = strlen(text); return; }
    g_files[g_file_count++] = (file){ path, text, strlen(text), 1 };
}

static py_vm *fresh(u32 steps, size_t memory)
{
    py_host h = { .read = read_file, .list = list_files, .say = say, .steps = steps, .memory = memory };
    g_said[0] = '\0';
    py_vm *vm = py_new(&h);
    vm->compile = pyi_compile;
    return vm;
}

/* What repr(r) is after the script has run, or its error. */
static const char *after(const char *text)
{
    static char out[1200];
    g_file_count = 0;
    has("main.py", text);
    py_vm *vm = fresh(0, 0);
    py_val m, r, f, name = NUL;
    snprintf(out, sizeof(out), "no result");
    if (!py_import(vm, "main", &m)) {
        snprintf(out, sizeof(out), "%s", py_error(vm));
    } else {
        py_keep(vm, "m", m);
        name = py_str(vm, "r");
        f = pyi_named(vm, vm->builtins, "repr");
        r = pyi_named(vm, MOD(m)->dict, "r");
        (void)name;
        if (r.kind && py_call(vm, f, &r, 1, &r)) snprintf(out, sizeof(out), "%s", py_text(r));
    }
    py_free(vm);
    return out;
}

static int same(const char *text, const char *want)
{
    const char *got = after(text);
    if (!strcmp(got, want)) return 1;
    printf("\n    %s\n    gave %s\n    not  %s\n    ", text, got, want);
    return 0;
}

static int starts(const char *text, const char *want)
{
    const char *got = after(text);
    if (!strncmp(got, want, strlen(want))) return 1;
    printf("\n    %s\n    gave %s\n    not  %s...\n    ", text, got, want);
    return 0;
}

TEST(numbers)
{
    ASSERT(same("r = 7 / 2, -7 / 2, 7 / -2, -7 % 3, 7 % -3, 7.0 / 2, 2 ** 10, 2 ** 0.5 > 1.41\n",
                "(3, -4, -4, 2, -2, 3.5, 1024, 1)"));
    ASSERT(same("r = 1.0, 0.1, 1e20, 100000.0 * 100000, 1 == 1.0, 0x10, 010, .5, -3\n",
                "(1.0, 0.1, 1e+20, 10000000000.0, 1, 16, 8, 0.5, -3)"));
    ASSERT(same("r = 6 & 3, 6 | 3, 6 ^ 3, ~6, 1 << 4, -16 >> 2, 0xffffffff\n", "(2, 7, 5, -7, 16, -4, -1)"));
    ASSERT(same("r = int(3.9), int(-3.9), int('12'), float('7'), abs(-2), round(2.5), max(1, 3, 2), min([4, 2])\n",
                "(3, -3, 12, 7.0, 2, 3.0, 3, 2)"));
    ASSERT(starts("r = 2147483647 + 1\n", "OverflowError: integer too large <- main.py:1 ?"));
    ASSERT(starts("r = 1 / 0\n", "ZeroDivisionError"));
    ASSERT(starts("r = int('x')\n", "ValueError"));
}

TEST(text_and_lists)
{
    ASSERT(same("import string\nr = string.split('a b  c'), string.split('a.b', '.'), string.join(['x', 'y'], '-'), string.lower('AbC'), string.replace('aXbX', 'X', '..'), string.find('hello', 'l'), string.strip(' q ')\n",
                "(['a', 'b', 'c'], ['a', 'b'], 'x-y', 'abc', 'a..b..', 2, 'q')"));
    ASSERT(same("r = 'abc'[1], 'abc'[-1], 'abcd'[1:3], 'abcd'[:-1], 'ab' * 2, 'a' + 'b' 'c', 'b' in 'abc'\n",
                "('b', 'c', 'bc', 'abc', 'abab', 'abc', 1)"));
    ASSERT(same("r = '%d %s %5.2f|%-4s|%04d|%x|%c|%%' % (3, 'x', 2.5, 'ab', 7, 255, 'z')\n",
                "'3 x  2.50|ab  |0007|ff|z|%'"));
    ASSERT(same("r = '%(a)s-%(b)d' % {'a': 1, 'b': 2}\n", "'1-2'"));
    ASSERT(same("r = 'it\\'s\\n\\x41\\101', r'\\n', \"\"\"a\nb\"\"\"\n", "(\"it's\\nAA\", '\\\\n', 'a\\nb')"));
    ASSERT(same("r = []\nr.append(5, None)\nr.append(6)\nr = r, r.index(5, None)\n", "([(5, None), 6], 0)"));
    ASSERT(same("r = [3, 1, 2]\nr.sort()\nr.append(9)\nr.insert(0, 5)\nr.remove(2)\nr[1:2] = [7, 8]\ndel r[0]\nr.reverse()\n",
                "[9, 3, 8, 7]"));
    ASSERT(same("def down(a, b):\n\treturn cmp(b, a)\nr = [3, 1, 2, 5, 4]\nr.sort(down)\n", "[5, 4, 3, 2, 1]"));
    ASSERT(same("d = {'a': 1, 2: 'b'}\nd[1.0] = 'x'\ndel d['a']\nr = d[1], d.has_key('a'), len(d), d.get('q', 5), d.keys()\n",
                "('x', 0, 2, 5, [2, 1.0])"));
    ASSERT(same("r = [1, (2,), None, {}] == [1, (2,), None, {}], (1, 2) < (1, 3), None < 0, 'a' < 'b', [] or 'e', 1 and 2\n",
                "(1, 1, 1, 1, 'e', 2)"));
    ASSERT(same("r = map(lambda x: x * 2, range(3)), filter(None, [0, 1, 2]), reduce(lambda a, b: a + b, [1, 2, 3]), range(5, 0, -2), tuple([1]), list('ab')\n",
                "([0, 2, 4], [1, 2], 6, [5, 3, 1], (1,), ['a', 'b'])"));
}

TEST(ways_through)
{
    ASSERT(same("r = []\nfor i in range(10):\n\tif i == 2: continue\n\tif i > 5: break\n\tr.append(i)\nelse:\n\tr = 'no'\n", "[0, 1, 3, 4, 5]"));
    ASSERT(same("r = 0\nwhile r < 5:\n\tr = r + 1\nelse:\n\tr = r * 10\n", "50"));
    ASSERT(same("r = []\nfor a, (b, c) in [(1, (2, 3)), (4, (5, 6))]:\n\tr.append(a + b + c)\n", "[6, 15]"));
    ASSERT(same("x = 5\nr = 1 < x < 10, 1 < x < 3, 1 < x == 5 < 6, not x, x is None, x != 4, x <> 5\n", "(1, 0, 1, 0, 0, 1, 0)"));
    ASSERT(same("a = b = [1]\nc, d = 2, 3\n[e, f] = 'xy'\nc, d = d, c\nr = a is b, c, d, e, f\n", "(1, 3, 2, 'x', 'y')"));
    ASSERT(same("def f(a, b=2, *c, **d):\n\treturn a, b, c, d\nr = f(1), f(1, 3, 4, z=5), f(b=7, a=8), apply(f, (1, 2), {'q': 3})\n",
                "((1, 2, (), {}), (1, 3, (4,), {'z': 5}), (8, 7, (), {}), (1, 2, (), {'q': 3}))"));
    ASSERT(same("n = 0\ndef f():\n\tglobal n\n\tn = n + 1\n\treturn n\nf()\nr = f(), n\n", "(2, 2)"));
    ASSERT(same("def f((a, b), c):\n\treturn a + b + c\nr = f((1, 2), 3)\n", "6"));
    ASSERT(starts("def f():\n\treturn x\n\tx = 1\nf()\n", "NameError: x <- main.py:2 f <- main.py:4 ?"));
    ASSERT(starts("def f(a):\n\tpass\nf()\n", "TypeError"));
}

TEST(exceptions)
{
    ASSERT(same("r = []\nfor i in range(3):\n\ttry:\n\t\ttry:\n\t\t\tif i == 1: raise 'odd', i\n\t\t\tif i == 2: {}['k']\n\t\tfinally:\n\t\t\tr.append(i)\n\texcept 'odd', v:\n\t\tr.append(('odd', v))\n\texcept (ValueError, KeyError), e:\n\t\tr.append(str(e))\n\telse:\n\t\tr.append('ok')\n",
                "[0, 'ok', 1, ('odd', 1), 2, 'k']"));
    ASSERT(same("class E(ValueError):\n\tpass\ntry:\n\traise E, 'why'\nexcept ValueError, e:\n\tr = e.args, e.__class__.__name__\n", "(('why',), 'E')"));
    ASSERT(same("def f():\n\ttry:\n\t\treturn 1\n\tfinally:\n\t\tl.append(2)\nl = []\nr = f(), l\n", "(1, [2])"));
    ASSERT(same("r = 0\nfor i in range(300):\n\ttry:\n\t\traise ValueError\n\texcept:\n\t\tr = r + 1\n", "300"));
    ASSERT(starts("raise 'own', 3\n", "own: 3"));
    ASSERT(starts("assert 1 == 2, 'no'\n", "AssertionError: no"));
}

TEST(as_python_1_5_has_it)
{
    ASSERT(same("r = '%*d|%-*d|%.*f|%5c|%-3c|%c' % (-5, 1, 4, 2, -2, 2.5, 65, 'b', 'c')\n",
                "'1|2   |2|    A|b  |c'"));
    ASSERT(same("r = filter(None, 'abc'), filter(lambda c: c != 'b', 'abc'), filter(None, '')\n",
                "('abc', 'ac', '')"));
    /* dictionaries: by the smallest key that differs */
    ASSERT(same("r = cmp({1: 1}, {2: 2}), cmp({2: 2}, {1: 1}), cmp({1: 0, 2: 1}, {1: 5, 2: 0}), "
                "cmp({2: 1, 1: 0}, {1: 5, 2: 0}), cmp({1: 0, 2: 1}, {2: 1, 1: 0}), cmp({}, {})\n",
                "(-1, 1, -1, -1, 0, 0)"));
    ASSERT(same("r = cmp({1: 2, 3: 4}, {1: 2, 3: 5}), cmp({9: 9}, {1: 1, 2: 2})\n", "(-1, -1)"));
    /* one that empties the other while it is compared */
    ASSERT(same("d = {}\ne = {}\nclass K:\n\tdef __cmp__(self, o):\n\t\td.clear()\n\t\te.clear()\n\t\treturn 1\n"
                "d[1] = K()\ne[1] = K()\ncmp(d, e)\nr = len(d)\n", "0"));
    /* the first that fails ends it */
    ASSERT(same("n = []\nclass K:\n\tdef __nonzero__(self):\n\t\tn.append(1)\n\t\traise ValueError\n"
                "try: filter(None, [K(), K(), K()])\nexcept ValueError: pass\nr = len(n)\n", "1"));
}

/* A bare raise: what was caught last, in this function, until it returns. */
TEST(raised_again)
{
    ASSERT(starts("try:\n\traise ValueError, 'first'\nexcept:\n\traise\n", "ValueError: first"));
    ASSERT(same("try:\n\ttry:\n\t\traise 'own', 7\n\texcept 'own':\n\t\traise\nexcept 'own', v:\n\tr = v\n", "7"));
    /* one caught within: it is the last */
    ASSERT(starts("try:\n\traise ValueError, 'first'\nexcept:\n\ttry:\n\t\traise KeyError, 'second'\n"
                  "\texcept KeyError: pass\n\traise\n", "KeyError: second"));
    /* but not one that a function called from there caught */
    ASSERT(starts("def f():\n\ttry:\n\t\traise KeyError, 'second'\n\texcept KeyError: pass\n"
                  "try:\n\traise ValueError, 'first'\nexcept:\n\tf()\n\traise\n", "ValueError: first"));
    ASSERT(starts("raise\n", "TypeError"));
}

/* Found by fuzzing: a thing that takes itself out of the dictionary while it is shown. */
TEST(a_dictionary_changed_while_it_is_shown)
{
    ASSERT(same("d = {}\nclass K:\n\tdef __repr__(self):\n\t\tdel d[self]\n\t\treturn 'k'\n"
                "d[K()] = 5\nr = repr(d), len(d)\n", "('{k: 5}', 0)"));
    ASSERT(same("d = {}\nclass K:\n\tdef __repr__(self):\n\t\td.clear()\n\t\treturn 'k'\n"
                "d[K()] = 5\nd[1] = 2\nr = repr(d)\n", "'{k: 5}'"));
}

/* A thing of the host's takes x[name] = value where it offers __setitem__, and no other. */
static int g_taken;
static py_val take_item(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)vm; (void)self;
    if (n == 2 && arg[0].kind == PY_STR && !strcmp(py_text(arg[0]), "one")) g_taken += (int)arg[1].u.i;
    return py_none();
}
static py_val open_attr(py_vm *vm, py_val self, const char *name)
{
    if (!strcmp(name, "__setitem__")) return py_native(vm, name, take_item, self);
    return (py_val){ .kind = PY_NULL };
}
static py_val shut_attr(py_vm *vm, py_val self, const char *name)
{
    (void)vm; (void)self; (void)name;
    return (py_val){ .kind = PY_NULL };
}
static const py_type OPEN_BOX = { "Box", open_attr }, SHUT_BOX = { "Shut", shut_attr };

TEST(a_thing_of_the_hosts_takes_items_where_it_offers_to)
{
    g_file_count = 0;
    g_taken = 0;
    has("main.py", "import App\ndef go():\n\tApp.box['one'] = 5\ndef no():\n\tApp.shut['one'] = 5\n"
                   "def gone():\n\tdel App.box['one']\n");
    py_vm *vm = fresh(0, 0);
    const py_val app = py_module(vm, "App", NULL);
    py_set(vm, app, "box", py_host_obj(vm, &OPEN_BOX, 0, 0));
    py_set(vm, app, "shut", py_host_obj(vm, &SHUT_BOX, 0, 0));
    py_val m, f, r;
    ASSERT(py_import(vm, "main", &m));
    ASSERT(py_get(vm, m, "go", &f) && py_call(vm, f, NULL, 0, &r));
    ASSERT_EQ_INT(5, g_taken);
    ASSERT(py_get(vm, m, "no", &f) && !py_call(vm, f, NULL, 0, &r));
    ASSERT(strstr(py_error(vm), "TypeError"));
    ASSERT(py_get(vm, m, "gone", &f) && !py_call(vm, f, NULL, 0, &r));
    ASSERT_EQ_INT(5, g_taken);
    py_free(vm);
}

TEST(classes)
{
    ASSERT(same("class A:\n\t'doc'\n\tn = 1\n\tdef __init__(self, x): self.x = x\n\tdef get(self): return self.x + self.n\nclass B(A):\n\tn = 10\n\tdef get(self): return A.get(self) * 2\nb = B(5)\nf = b.get\nr = f(), A(1).get(), A.__doc__, isinstance(b, A), hasattr(b, 'q'), getattr(b, 'q', 3)\n",
                "(30, 2, 'doc', 1, 0, 3)"));
    ASSERT(same("class L:\n\tdef __getitem__(self, i):\n\t\tif i > 2: raise IndexError\n\t\treturn i * i\n\tdef __len__(self): return 3\n\tdef __getattr__(self, n): return n + '!'\n\tdef __cmp__(self, o): return 0\n\tdef __call__(self, a): return a\nl = L()\nr = []\nfor x in l: r.append(x)\nr = r, len(l), l.foo, l == 7, l(4), list(l)\n",
                "([0, 1, 4], 3, 'foo!', 1, 4, [0, 1, 4])"));
}

TEST(the_rest_of_the_library)
{
    ASSERT(same("globals()['a'] = 3\ndef f():\n\tb = 1\n\treturn a, globals().has_key('b'), globals()['r']\nr = 7\nr = f()\n",
                "(3, 0, 7)"));
    ASSERT(same("x = 1\nglobals().clear()\nr = len('ab')\n", "2"));
    ASSERT(same("l = [1, 2, 2, 3]\nr = l.index(3), l.pop(), l.pop(0), l.count(2), l\nl.extend([7, 8])\n", "(3, 3, 1, 2, [2, 2, 7, 8])"));
    ASSERT(starts("[1].index(2)\n", "ValueError"));
    ASSERT(starts("[].pop()\n", "IndexError"));
    ASSERT(starts("[1].pop(-3)\n", "IndexError"));
    ASSERT(same("d = {1: 'a'}\ne = d.copy()\ne.update({2: 'b'})\nr = d.values(), e.items(), e == {2: 'b', 1: 'a'}, d == e, e != d\ne.update(e)\ne.clear()\nr = r, e, len(d)\n",
                "((['a'], [(1, 'a'), (2, 'b')], 1, 0, 1), {}, 1)"));
    ASSERT(starts("d = {}\ndel d['q']\n", "KeyError"));
    ASSERT(starts("d = {[]: 1}\n", "TypeError: unhashable type"));
    ASSERT(same("r = {None: 1, 2.5: 2, (1, 'a'): 3}\nr = r[None], r[2.5], r[1, 'a']\n", "(1, 2, 3)"));
    ASSERT(same("class A:\n\tdef __int__(self): return 4\n\tdef __float__(self): return 4.5\n\tdef __call__(self): pass\nr = int(A()), float(A()), callable(A()), callable(A), callable(1), chr(65), ord('B'), hex(255), oct(8), pow(2, 3), divmod(7, 2), divmod(-7.0, 2)\n",
                "(4, 4.5, 1, 1, 0, 'A', 66, '0xff', '010', 8, (3, 1), (-4.0, 1.0))"));
    ASSERT(starts("int([])\n", "TypeError"));
    ASSERT(starts("float('q')\n", "ValueError"));
    ASSERT(starts("float({})\n", "TypeError"));
    ASSERT(starts("int(1e300)\n", "OverflowError"));
    ASSERT(starts("chr(256)\n", "ValueError"));
    ASSERT(starts("ord('ab')\n", "TypeError"));
    ASSERT(starts("len(3)\n", "TypeError"));
    ASSERT(starts("1 in 5\n", "TypeError"));
    ASSERT(starts("for i in 5: pass\n", "TypeError"));
    ASSERT(starts("0 ** -1\n", "ZeroDivisionError"));
    ASSERT(starts("5.0 % 0\n", "ZeroDivisionError"));
    ASSERT(same("class A: b = 1\na = A()\nsetattr(a, 'x', 2)\na.y = 3\ndelattr(a, 'y')\nA.c = 4\ndel A.b\nr = dir(a), a.c, hasattr(a, 'b'), issubclass(A, A), type(1) == type(2), type(a) == type('')\n",
                "(['x'], 4, 0, 1, 1, 0)"));
    ASSERT(starts("class A: pass\ndel A.q\n", "AttributeError"));
    ASSERT(starts("x = 1\nx.y = 2\n", "AttributeError"));
    ASSERT(starts("class A: pass\nA.q\n", "AttributeError"));
    ASSERT(same("def f(a):\n\t'says'\nclass A:\n\tdef g(self): 'too'\na = A()\nr = f.func_name, f.__doc__, f.func_code.co_name, f.func_code.co_argcount, a.g.im_self is a, a.g.im_class is A, a.g.__name__, a.g.__doc__, A.g.im_self, a.g == a.g, a.g == A.g, f\n",
                "('f', 'says', 'f', 1, 1, 1, 'g', 'too', None, 1, 0, <function f>)"));
    ASSERT(starts("class A:\n\tdef g(self): pass\nA.g(1)\n", "TypeError: unbound method"));
    ASSERT(starts("def f(a): pass\nf(b=1)\n", "TypeError: f: unexpected keyword b"));
    ASSERT(starts("def f(a): pass\nf(1, a=1)\n", "TypeError"));
    ASSERT(same("import string\nr = string.lstrip(' a '), string.rstrip(' a '), string.upper('ab'), string.capitalize('aB'), string.rfind('abab', 'ab'), string.count('aXbX', 'X'), string.index('ab', 'b')\n",
                "('a ', ' a', 'AB', 'Ab', 2, 2, 1)"));
    ASSERT(same("import string\nr = string.ljust('a', 3), string.rjust('a', 3), string.center('a', 3), string.zfill('7', 3), string.zfill(-7, 4), string.atoi('12'), string.atof('1.5'), string.count('abc', '')\n",
                "('a  ', '  a', ' a ', '007', '-007', 12, 1.5, 4)"));
    ASSERT(starts("import string\nstring.index('ab', 'q')\n", "ValueError"));
    ASSERT(starts("import string\nstring.ljust('ab', 1000000)\n", "ValueError"));
    ASSERT(same("from math import *\nr = floor(2.5), ceil(2.5), fabs(-1), sqrt(16), hypot(3, 4), fmod(7, 4), pow(2, 3), atan2(0, 1), sin(0), cos(0), tan(0), exp(0), log(1), asin(0), acos(1), atan(0)\n",
                "(2.0, 3.0, 1.0, 4.0, 5.0, 3.0, 8.0, 0.0, 0.0, 1.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0)"));
    ASSERT(starts("import math\nmath.sqrt(-1)\n", "ValueError"));
    ASSERT(same("class V:\n\tdef __init__(self, x): self.x = x\n\tdef __add__(self, o): return V(self.x + o)\n\tdef __radd__(self, o): return V(o - self.x)\n\tdef __neg__(self): return V(-self.x)\n\tdef __repr__(self): return 'V%d' % self.x\n\tdef __hash__(self): return 1\nr = V(1) + 2, 9 + V(1), -V(3)\n",
                "(V3, V8, V-3)"));
    ASSERT(starts("class V: pass\nV() + 1\n", "TypeError"));
    ASSERT(starts("class V:\n\tdef __repr__(self): return 3\nrepr(V())\n", "TypeError"));
    ASSERT(same("class S:\n\tdef __init__(self): self.__dict__['d'] = {}\n\tdef __setattr__(self, n, v): self.d[n] = v\n\tdef __setitem__(self, k, v): self.d[k] = v\n\tdef __delitem__(self, k): del self.d[k]\n\tdef __len__(self): return 0\ns = S()\ns.a = 1\ns['b'] = 2\ndel s['a']\nr = s.d, not s\n",
                "({'b': 2}, 1)"));
    ASSERT(starts("'abc'[1] = 'x'\n", "SyntaxError"));
    ASSERT(starts("s = 'abc'\ns[1] = 'x'\n", "TypeError"));
    ASSERT(same("r = 3 in [1, 3], 2 not in (1, 3), 7.5 % 2, -7.5 % 2, 7.5 - 1, [1, 2, 3][-2:], (1, 2) * 2, not 0.0, not '', not None, not [1]\n",
                "(1, 1, 1.5, 0.5, 6.5, [2, 3], (1, 2, 1, 2), 1, 1, 1, 0)"));
    ASSERT(same("x = 3\nif x == 1: r = 1\nelif x == 2: r = 2\nelif x == 3: r = 'three'\nelse: r = 4\n", "'three'"));
    ASSERT(starts("raise ValueError, (1, 2)\n", "ValueError: (1, 2)"));
    ASSERT(starts("from math import nothing\n", "ImportError: cannot import name nothing"));
}

/* A function in a package that imports from outside it, each time it is called */
TEST(what_is_not_in_the_package_is_looked_for_there_once)
{
    g_file_count = 0;
    has("pack/__init__.py", "");
    has("pack/one.py", "def f():\n\timport far.away\n\timport math\n\timport near\n\treturn far.away.v + near.v\n");
    has("pack/near.py", "v = 2\n");
    has("near.py", "v = 9\n");
    has("far/__init__.py", "");
    has("far/away.py", "v = 1\n");
    has("main.py", "import pack.one\nr = pack.one.f()\nagain = pack.one.f\nimport far\nimport near\ns = near.v\n");
    py_vm *vm = fresh(0, 0);
    py_val m, r, again;
    ASSERT(py_import(vm, "main", &m) && py_get(vm, m, "r", &r) && r.u.i == 3);
    ASSERT(py_get(vm, m, "s", &r) && r.u.i == 9);
    const int asked = g_asked;
    ASSERT(py_get(vm, m, "again", &again) && py_call(vm, again, NULL, 0, &r) && r.u.i == 3);
    ASSERT_EQ_INT(asked, g_asked);
    ASSERT(!py_import(vm, "pack.far", &m));
    ASSERT(!py_import(vm, "pack.math", &m));
    py_free(vm);
}

static bool loaded(py_vm *vm, const char *name)
{
    return pyi_named(vm, vm->modules, name).kind == PY_MODULE;
}

/* What functions import when they are called is loaded ahead, just as the call would do it. */
TEST(imports_ahead_are_those_of_the_call)
{
    g_file_count = 0;
    has("pack/__init__.py", "def g():\n\timport inner\n\treturn inner.v\n");
    has("pack/one.py", "def f():\n\timport near\n\timport far\n\treturn near.v + far.v\n");
    has("pack/near.py", "v = 2\n");
    has("pack/inner.py", "v = 3\ndef h():\n\timport deep\n");
    has("pack/deep.py", "");
    has("near.py", "raise 'not this one'\n");
    has("inner.py", "raise 'nor this'\n");
    has("far.py", "v = 10\n");
    has("main.py", "import pack.one\nf, g = pack.one.f, pack.g\n");
    py_vm *vm = fresh(0, 0);
    py_val m, f, r;
    ASSERT(py_import(vm, "main", &m));
    py_import_ahead(vm);
    ASSERT(loaded(vm, "pack.near") && loaded(vm, "pack.inner") && loaded(vm, "pack.deep") && loaded(vm, "far"));
    ASSERT(!loaded(vm, "near") && !loaded(vm, "inner"));
    const int asked = g_asked;
    ASSERT(py_get(vm, m, "f", &f) && py_call(vm, f, NULL, 0, &r) && r.u.i == 12);
    ASSERT(py_get(vm, m, "g", &f) && py_call(vm, f, NULL, 0, &r) && r.u.i == 3);
    ASSERT_EQ_INT(asked, g_asked);
    py_free(vm);
}

/* One that raises does so again for who really asks, as if nobody had tried. */
TEST(an_import_ahead_that_fails_is_the_callers_to_hear)
{
    g_file_count = 0;
    has("pack/__init__.py", "");
    has("pack/bad.py", "v = 1\nraise 'halfway'\n");
    has("pack/one.py", "def f():\n\timport bad\n\treturn bad.v\ndef g():\n\timport outer\n");
    has("outer.py", "import pack.bad\n");
    has("main.py", "try: import half\nexcept 'halfway': pass\nimport pack.one\nf, g = pack.one.f, pack.one.g\n");
    has("half.py", "v = 1\nraise 'halfway'\n");
    py_vm *vm = fresh(0, 0);
    py_val m, f, r;
    ASSERT(py_import(vm, "main", &m));
    py_import_ahead(vm);
    ASSERT(!loaded(vm, "pack.bad") && !loaded(vm, "outer"));
    ASSERT(loaded(vm, "half"));                     /* a script's own, left as it leaves it */
    ASSERT(py_get(vm, m, "f", &f) && !py_call(vm, f, NULL, 0, &r) && strstr(py_error(vm), "halfway"));
    ASSERT(py_call(vm, f, NULL, 0, &r) && r.u.i == 1);
    py_free(vm);
}

/* What a package has goes before a file of that name in it, methods are looked through that
 * only an object, or a class below, still has, and a name may be as long as any. */
TEST(imports_ahead_change_nothing_and_miss_nothing)
{
    static char longest[201], folder[120], file[210];
    g_file_count = 0;
    has("pack/__init__.py", "x = 7\n");
    has("pack/x.py", "");
    has("pack/y.py", "v = 5\n");
    has("deep.py", "v = 1\n");
    has("under.py", "v = 2\n");
    memset(longest, 'n', 200);
    snprintf(folder, sizeof(folder), "%.99s/__init__.py", longest);
    snprintf(file, sizeof(file), "%.99s/%.100s.py", longest, longest);
    longest[99] = '.';
    has(folder, "");
    has(file, "v = 3\n");
    static char text[900];
    snprintf(text, sizeof(text), "def f():\n\tfrom pack import x\n\tfrom pack import y\n\treturn x + y.v\n"
             "class B:\n\tdef g(self):\n\t\timport under\n\t\treturn under.v\n"
             "class H(B):\n\tdef f(self):\n\t\timport deep\n\t\treturn deep.v + self.g()\n"
             "handler = H()\nH = B = None\ndef h(): return handler.f()\n"
             "def k():\n\timport %s\n\treturn %s.v\n", longest, longest);
    has("main.py", text);
    py_vm *vm = fresh(0, 0);
    py_val m, f, r;
    if (!py_import(vm, "main", &m)) printf("%s\n", py_error(vm));
    py_import_ahead(vm);
    ASSERT(loaded(vm, "main") && loaded(vm, "pack.y") && !loaded(vm, "pack.x"));
    const int asked = g_asked;
    ASSERT(py_get(vm, m, "f", &f) && py_call(vm, f, NULL, 0, &r) && r.u.i == 12);
    ASSERT(py_get(vm, m, "h", &f) && py_call(vm, f, NULL, 0, &r) && r.u.i == 3);
    ASSERT(py_get(vm, m, "k", &f) && py_call(vm, f, NULL, 0, &r) && r.u.i == 3);
    ASSERT_EQ_INT(asked, g_asked);
    py_free(vm);
}

/* Classes that name each other are each looked through once. */
TEST(classes_in_classes_are_looked_through_once)
{
    g_file_count = 0;
    has("main.py", "class A:\n\tdef f(self): import deep\nlast = A\n"
                   "for i in range(60):\n\tclass B: pass\n"
                   "\tfor k in range(40): setattr(B, 'c%d' % k, last)\n\tlast = B\n"
                   "A.again = last\nA = B = None\n");
    has("deep.py", "");
    py_vm *vm = fresh(0, 0);
    py_val m;
    if (!py_import(vm, "main", &m)) printf("%s\n", py_error(vm));
    ASSERT(loaded(vm, "main"));
    py_import_ahead(vm);
    ASSERT(loaded(vm, "deep"));
    py_free(vm);
}

TEST(modules)
{
    g_file_count = 0;
    has("pack/__init__.py", "here = 'pack'\n");
    has("pack/one.py", "import two\nimport nt\nif __import__('two') is not two: raise ValueError\nv = two.w + 1\nfiles = nt.listdir('scripts/pack')\n");
    has("pack/two.py", "w = 41\ndef mine(): return globals()['w']\n");
    has("main.py", "w = 5\nfrom pack.two import mine\nif mine() != 41 or globals()['w'] != 5: raise ValueError\nimport pack.one\nfrom pack.two import w\nfrom pack import *\nleaf = __import__('pack.one')\n"
                   "import pack.two\nr = pack.one.v, w, here, leaf.v, pack.one.files\nprint 'hi', 3\n");
    py_vm *vm = fresh(0, 0);
    py_val m, r, two;
    if (!py_import(vm, "main", &m)) printf("%s\n", py_error(vm));
    ASSERT(py_get(vm, m, "r", &r));
    ASSERT_EQ(py_len(r), 5);
    ASSERT_EQ_INT((int)py_number(py_at(r, 0), 0), 42);
    ASSERT_EQ_INT((int)py_number(py_at(r, 3), 0), 42);
    ASSERT(!strcmp(py_text(py_at(r, 2)), "pack"));
    ASSERT_EQ(py_len(py_at(r, 4)), 2);
    ASSERT(!strcmp(g_said, "hi|3|"));
    ASSERT(!py_import(vm, "absent", &m));
    ASSERT(!strncmp(py_error(vm), "ImportError: No module named absent", 35));

    /* a name that is none, and folders that are not the scripts' */
    ASSERT(!py_import(vm, "../main", &m));
    ASSERT(!py_import(vm, "/main", &m));
    has("away.py", "import nt\nr = 0\nfor p in ['..', '/etc', 'C:/', '\\\\\\\\pc', 'a/../../b', 'x\\0']:\n"
                   "\ttry: nt.listdir(p)\n\texcept IOError: r = r + 1\n");
    ASSERT(py_import(vm, "away", &m) && py_get(vm, m, "r", &r));
    ASSERT_EQ_INT((int)py_number(r, 0), 6);

    /* what a script has no way to */
    static const char *const NONE_SUCH[] = { "open('x', 'w')", "eval('1')", "execfile('x')",
        "compile('1', '', 'eval')", "id(1)", "input()", "nt.remove('x')", "nt.system('x')" };
    for (size_t i = 0; i < sizeof(NONE_SUCH) / sizeof(NONE_SUCH[0]); i++) {
        char text[80];
        snprintf(text, sizeof(text), "import nt\n%s\n", NONE_SUCH[i]);
        const char *e = after(text);
        ASSERT(!strncmp(e, "NameError", 9) || !strncmp(e, "AttributeError", 14));
    }
    g_file_count = 0;                           /* read again, and what was in it stays */
    has("two.py", "try: n = n + 1\nexcept NameError: n = 1\n");
    has("main.py", "import two\nreload(two)\nreload(two)\nr = two.n\n");
    has("bad.pyc", "nothing compiled");
    py_free(vm);
    vm = fresh(0, 0);
    ASSERT(py_import(vm, "main", &m) && py_get(vm, m, "r", &r));
    ASSERT_EQ_INT((int)r.u.i, 3);
    ASSERT(!py_import(vm, "bad", &m));
    ASSERT(!strncmp(py_error(vm), "ImportError: not compiled by", 28));
    ASSERT(starts("import socket\n", "ImportError"));
    ASSERT(starts("exec 'x = 1'\n", "SyntaxError"));
    (void)two;
    py_free(vm);
}

TEST(a_module_named_in_from_is_loaded)
{
    static const char *const MAINS[] = {
        "from pack import leaf\nr = leaf.v\n", "def f():\n\tfrom pack import leaf\n\treturn leaf.v\nr = f()\n",
        "m = __import__('pack', {}, {}, ['leaf'])\nr = m.leaf.v\n",
        "import pack\nfrom pack import leaf, other\nr = leaf.v + other - 1\n",
    };
    for (int i = 0; i < 4; i++) {
        g_file_count = 0;
        has("pack/__init__.py", "other = 1\n");
        has("pack/leaf.py", "v = 5\n");
        has("pack/worse.py", "raise 'from within'\n");
        has("main.py", MAINS[i]);
        has("none.py", "from pack import nothing\n");
        has("bad.py", "from pack import worse\n");
        py_vm *vm = fresh(0, 0);
        py_val m, r;
        if (!py_import(vm, "main", &m)) printf("%s\n", py_error(vm));
        ASSERT(py_get(vm, m, "r", &r) && r.u.i == 5);
        ASSERT(!py_import(vm, "none", &m) && strstr(py_error(vm), "cannot import name nothing"));
        ASSERT(!py_import(vm, "bad", &m) && strstr(py_error(vm), "from within"));
        py_free(vm);
    }
}

/* Half loaded: as in Python 1.5 one that raised is there for the next import. One that a
 * limit of the runner's ended is not: it is loaded from the start again. */
TEST(a_module_that_did_not_load)
{
    g_file_count = 0;
    has("half.py", "v = 1\nraise 'halfway'\n");
    has("main.py", "try: import half\nexcept 'halfway': pass\nimport half\nr = half.v\n");
    has("long.py", "v = 1\nfor i in range(20000): pass\nw = 2\n");
    has("asks.py", "import long\nr = long.w\n");
    py_vm *vm = fresh(0, 0);
    py_val m, r;
    ASSERT(py_import(vm, "main", &m) && py_get(vm, m, "r", &r) && r.u.i == 1);
    py_budget(vm, 10000);
    ASSERT(!py_import(vm, "asks", &m) && strstr(py_error(vm), "too long"));
    ASSERT(!py_import(vm, "long", &m) && strstr(py_error(vm), "too long"));
    py_budget(vm, 1000000);
    ASSERT(py_import(vm, "asks", &m) && py_get(vm, m, "r", &r) && r.u.i == 2);
    py_free(vm);
}

/* A compiled file counts only if it was made of the source beside it, as in the game. */
static size_t compiled(const char *source, u32 stamp, char *out, size_t room);
TEST(compiled_or_source)
{
    static char made[2048];
    size_t len = compiled("r = 'compiled'\n", 1, made, sizeof(made));
    for (int with = 0; with < 3; with++) {      /* alone; beside its source; beside a newer one */
        g_file_count = 0;
        g_files[g_file_count++] = (file){ "main.pyc", made, len, 9 };
        if (with) { has("main.py", "r = 'source'\n"); g_files[1].when = (u32)with; }
        py_vm *vm = fresh(0, 0);
        py_val m, r;
        ASSERT(py_import(vm, "main", &m) && py_get(vm, m, "r", &r));
        ASSERT(!strcmp(py_text(r), with == 2 ? "source" : "compiled"));
        py_free(vm);
    }
}

TEST(the_server_takes_no_source)
{
    static char made[2048];
    size_t len = compiled("r = 1\n", 1, made, sizeof(made));
    for (int with = 0; with < 3; with++) {      /* source alone; a newer one; the one it is of */
        g_file_count = 0;
        has("main.py", "r = 2\n");
        g_files[0].when = with == 1 ? 2 : 1;
        if (with) g_files[g_file_count++] = (file){ "main.pyc", made, len, 9 };
        py_vm *vm = fresh(0, 0);
        vm->compile = NULL;
        py_val m;
        ASSERT_EQ((int)py_import(vm, "main", &m), (int)(with == 2));
        ASSERT(with == 2 || strstr(py_error(vm), "main.py has no compiled file made from it"));
        py_free(vm);
    }
}

/* --- which files are run --- */

#define GAME "test_script_game"
#define LIST "test_script_known.txt"
#define WHEN 1000000000u                        /* the sources are of this time */

typedef struct { const char *path; char text[2048]; size_t len; bool there, listed; } on_disk;
static on_disk g_disk[8];
static char g_why[600];
static char g_passed[200];      /* the first of them */
static int g_passing;            /* unknown files passed over: in the first call, 2: and a call after it */

static size_t g_takes;           /* what the files and the runner together ask for, 0: not known here */

/* What the program has asked for and not given back. */
static size_t asked_for(void)
{
#ifdef _WIN32
    size_t all = 0;
    _HEAPINFO at = { 0 };
    while (_heapwalk(&at) == _HEAPOK) if (at._useflag == _USEDENTRY) all += at._size;
    return all;
#elif defined(__APPLE__)
    malloc_statistics_t now;
    malloc_zone_statistics(NULL, &now);
    return now.size_in_use;
#elif defined(__GLIBC__) && (__GLIBC__ > 2 || __GLIBC_MINOR__ >= 33)
    const struct mallinfo2 now = mallinfo2();
    return now.uordblks + now.hblkhd;
#else
    return 0;
#endif
}

static on_disk *disk(const char *path)
{
    for (int i = 0; i < 8; i++)
        if (g_disk[i].path && !strcmp(g_disk[i].path, path)) return &g_disk[i];
    for (int i = 0; i < 8; i++)
        if (!g_disk[i].path) { g_disk[i].path = path; g_disk[i].there = true; return &g_disk[i]; }
    return NULL;
}
static void write_out(const char *path, const char *text, size_t len)
{
    char full[200];
    snprintf(full, sizeof(full), "%s%s%s", strcmp(path, LIST) ? GAME : "", strcmp(path, LIST) ? "/" : "", path);
    FILE *f = fopen(full, "wb");
    if (f) { fwrite(text, 1, len, f); fclose(f); }
    if (!strstr(path, ".pyc") && SET_TIME(full) != 0) printf("cannot set the time of %s\n", full);
}

/* main imports pack.one, that one its neighbour two, and main has its source beside it. */
static void a_game(void)
{
    static const struct { const char *path, *text; } PARTS[] = {
        { "main.pyc", "import App\nimport pack.one\ndef go():\n\timport late\n\treturn late.v + pack.one.v\n" },
        { "pack/__init__.pyc", "\n" }, { "pack/one.pyc", "import two\nv = two.v\n" },
        { "pack/two.pyc", "v = 40\n" }, { "late.pyc", "v = 2\n" },
    };
    memset(g_disk, 0, sizeof(g_disk));
    for (int i = 0; i < 5; i++) {
        on_disk *d = disk(PARTS[i].path);
        d->len = compiled(PARTS[i].text, WHEN, d->text, sizeof(d->text));
        d->listed = true;
    }
    on_disk *d = disk("main.py");
    d->len = (size_t)snprintf(d->text, sizeof(d->text), "%s", PARTS[0].text);
    d->listed = true;
}

/* The list of those of g_disk that are on it, as they are now. */
static void a_list(char *text, size_t room)
{
    char hash[65];
    size_t n = (size_t)snprintf(text, room, "Scripts known to us\nhashed\tsha256 without the time stamp\nmod\tPebbles 1.0\n");
    for (int i = 0; i < 8; i++) {
        if (!g_disk[i].path || !g_disk[i].listed) continue;
        char all[2048];
        memcpy(all, g_disk[i].text, g_disk[i].len);
        if (strstr(g_disk[i].path, ".pyc")) memset(all + 4, 0, 4);
        script_sha256(all, g_disk[i].len, hash);
        n += (size_t)snprintf(text + n, room - n, "file\t%s\t%u\t%s\n", hash, (unsigned)g_disk[i].len, g_disk[i].path);
    }
    script_sha256(text, n, hash);
    snprintf(text + n, room - n, "end\t%s\n", hash);
}

/* What go() gives with the files as they are, 0: it did not start and g_why says why. */
static int go(bool any, int *unknown)
{
    const char *const START[] = { "main", "pack.Pebble 1" };
    const int starts = g_disk[6].path && !strcmp(g_disk[6].path, "pack/Pebble 1.pyc") ? 2 : 1;
    MAKE_DIR(GAME);
    MAKE_DIR(GAME "/pack");
    MAKE_DIR(GAME "/PACK");                     /* the same one on some systems */
    for (int i = 0; i < 8; i++)
        if (g_disk[i].path && g_disk[i].there) write_out(g_disk[i].path, g_disk[i].text, g_disk[i].len);
    const size_t before = asked_for();
    script_files *f = script_files_open(GAME, LIST, START, starts, any, g_why, sizeof(g_why));
    const char *wrong = NULL;
    py_host h = { 0 };
    py_vm *vm = NULL;
    py_val m, g = NUL, r = NUL;
    int gave = 0;
    if (f) {                                    /* what the server does as it starts */
        script_files_host(f, &h);
        vm = py_new(&h);
        py_module(vm, "App", NULL);
        if (g_passing) h.pass_over(h.ctx, true);
        if (py_import(vm, "main", &m) && py_get(vm, m, "go", &g)) {
            py_keep(vm, "go", g);
            py_call(vm, g, NULL, 0, &r);
        }
        if (g_passing) {
            const char *passed = h.pass_over(h.ctx, false);
            snprintf(g_passed, sizeof(g_passed), "%s", passed ? passed : "");
        }
        if (g_passing == 2 && g.kind) py_call(vm, g, NULL, 0, &r);
        wrong = script_files_fix(f);
        if (wrong) snprintf(g_why, sizeof(g_why), "%s", wrong);
        if (unknown) *unknown = script_files_unknown(f);
        const size_t now = asked_for();
        g_takes = now > before ? now - before : 0;
    }
    for (int i = 0; i < 8; i++) {               /* gone, or changed, once the server runs */
        char full[200];
        if (!g_disk[i].path) continue;
        snprintf(full, sizeof(full), GAME "/%s", g_disk[i].path);
        remove(full);
    }
    DROP_DIR(GAME "/pack");
    DROP_DIR(GAME "/PACK");
    DROP_DIR(GAME);
    if (!f) return 0;
    if (!wrong) {
        gave = -1;
        if (g.kind && py_call(vm, g, NULL, 0, &r)) gave = (int)r.u.i;
        else snprintf(g_why, sizeof(g_why), "%s", py_error(vm));
    }
    py_free(vm);
    script_files_close(f);
    return gave;
}

static void start_over(void)
{
    static char list[4096];
    a_game();
    a_list(list, sizeof(list));
    write_out(LIST, list, strlen(list));
}

TEST(hashes)
{
    char hex[65], many[200];
    script_sha256("abc", 3, hex);
    ASSERT(!strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    script_sha256("", 0, hex);
    ASSERT(!strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    script_sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, hex);
    ASSERT(!strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
    memset(many, 'a', sizeof(many));
    script_sha256(many, 200, hex);
    ASSERT(!strcmp(hex, "c2a908d98f5df987ade41b5fce213067efbcc21ef2240212a41e54b5e7c28ae5"));
}

TEST(known_files_are_run_and_no_others)
{
    int unknown = -1;
    start_over();
    ASSERT_EQ_INT(go(false, &unknown), 42);
    ASSERT_EQ_INT(unknown, 0);

    /* Any byte of any file, but for the four of the time stamp */
    for (int i = 0; i < 6; i++) {
        bool made = strstr(g_disk[i].path, ".pyc") != NULL;
        for (size_t at = 0; at < g_disk[i].len; at += at < 12 ? 1 : 7) {
            g_disk[i].text[at] ^= 1;
            int gave = go(false, NULL);
            g_disk[i].text[at] ^= 1;
            ASSERT_EQ_INT(gave, made && at >= 4 && at < 8 ? 42 : 0);
            ASSERT(gave || (strstr(g_why, g_disk[i].path) && strstr(g_why, "is changed") && strstr(g_why, "Pebbles 1.0")));
        }
    }
    g_disk[0].text[g_disk[0].len - 1] ^= 1;
    ASSERT_EQ_INT(go(false, NULL), 0);
    ASSERT(strstr(g_why, "main.pyc is changed (1 of 2 files"));
    g_disk[0].text[g_disk[0].len - 1] ^= 1;
    g_disk[0].len--;                            /* cut short */
    ASSERT_EQ_INT(go(false, NULL), 0);
}

/* Each is read into room for the largest there may be, and kept: 512 KB, and 4 MB for the
 * list. A mod has hundreds. */
TEST(a_small_file_keeps_no_more_room_than_it_needs)
{
    start_over();
    ASSERT_EQ_INT(go(false, NULL), 42);
    if (!g_takes) {
        printf("SKIPPED, this system does not say what was asked for: ");
        return;
    }
    printf("(%u KB) ", (unsigned)(g_takes / 1024));
    ASSERT(g_takes < 2u * 1024 * 1024);
}

TEST(a_file_put_beside_the_known_ones_is_not_run)
{
    start_over();                               /* found before late.pyc, by who is in pack */
    on_disk *d = disk("pack/App.pyc");
    d->len = compiled("v = 1\n", WHEN, d->text, sizeof(d->text));
    ASSERT_EQ_INT(go(false, NULL), 42);         /* nobody asks for it: it is not even read */
    d->path = "pack/two.py";
    d->len = (size_t)snprintf(d->text, sizeof(d->text), "v = 1\n");
    ASSERT_EQ_INT(go(false, NULL), 0);
    ASSERT(strstr(g_why, "pack/two.py is not a known one") && strstr(g_why, "--allow-unknown-scripts"));
    start_over();
    disk("late.pyc")->there = false;            /* one that is asked for only later */
    ASSERT_EQ_INT(go(false, NULL), -1);
    ASSERT(strstr(g_why, "No module named late"));
}

/* The game does not mind it, on any system: neither for a file nor for a folder. */
TEST(the_case_of_a_files_name_is_nothing)
{
    static const char *const AS[][2] = {
        { "late.pyc", "LATE.pyc" }, { "pack/one.pyc", "pack/One.PYC" }, { "pack/two.pyc", "PACK/tWo.pyc" },
    };
    for (int i = 0; i < 3; i++) {
        start_over();
        on_disk *d = disk(AS[i][0]);
        d->path = AS[i][1];
        int gave = go(false, NULL);
        if (gave != 42) printf("%s: %s\n", d->path, g_why);
        ASSERT_EQ_INT(gave, 42);
        d->text[d->len - 1] ^= 1;               /* and it is looked at */
        ASSERT_EQ_INT(go(false, NULL), 0);
        ASSERT(strstr(g_why, "is changed"));
    }
}

/* As mods name their projectiles; nothing but the list of projectiles speaks of it. */
TEST(a_script_can_have_a_space_in_its_name)
{
    static char list[4096];
    a_game();
    on_disk *d = disk("pack/Pebble 1.pyc");
    ASSERT(d == &g_disk[6]);
    d->len = compiled("v = 60\n", WHEN, d->text, sizeof(d->text));
    d->listed = true;
    d = disk("main.pyc");
    d->len = compiled("def go():\n\tm = __import__('pack.Pebble 1')\n\treturn m.v\n", WHEN, d->text, sizeof(d->text));
    a_list(list, sizeof(list));
    write_out(LIST, list, strlen(list));
    ASSERT_EQ_INT(go(false, NULL), 60);
}

TEST(unknown_files_are_run_only_when_asked_for)
{
    int unknown = -1;
    start_over();
    on_disk *d = disk("late.pyc");
    d->len = compiled("v = 3\n", WHEN, d->text, sizeof(d->text));
    ASSERT_EQ_INT(go(false, NULL), 0);
    ASSERT_EQ_INT(go(true, &unknown), 43);
    ASSERT_EQ_INT(unknown, 1);
}

/* For what the server can do without: it is not run, and the server starts all the same. */
TEST(unknown_files_can_be_passed_over)
{
    int unknown = -1;
    start_over();
    on_disk *d = disk("late.pyc");
    d->len = compiled("v = 3\n", WHEN, d->text, sizeof(d->text));
    g_passing = 1;
    const int passed = go(false, &unknown);
    const bool not_there = strstr(g_why, "No module named late") != NULL && !strcmp(g_passed, "late.pyc");
    const int asked = go(true, NULL);
    const bool none = !g_passed[0];
    g_passing = 2;                              /* and whoever asks for it later hears of it */
    const int later = go(false, NULL);
    const bool named = strstr(g_why, "late.pyc is changed") != NULL;
    d->there = false;                           /* a source alone, and one nobody knows */
    d = disk("late.py");
    d->len = (size_t)snprintf(d->text, sizeof(d->text), "v = 4\n");
    g_passing = 1;
    const int source = go(false, NULL);
    g_passing = 0;
    ASSERT_EQ_INT(passed, -1);
    ASSERT(not_there && unknown == 0);
    ASSERT_EQ_INT(asked, 43);
    ASSERT(none);
    ASSERT_EQ_INT(later, 0);
    ASSERT(named);
    ASSERT_EQ_INT(source, -1);
}

TEST(a_source_without_its_compiled_file_is_not_run)
{
    start_over();
    disk("main.pyc")->there = false;
    ASSERT_EQ_INT(go(false, NULL), 0);
    ASSERT(strstr(g_why, "main.py has no compiled file yet"));
    start_over();                               /* one from before the mod: not "changed" */
    disk("main.pyc")->len = compiled("v = 9\n", WHEN + 9, disk("main.pyc")->text, sizeof(g_disk[0].text));
    ASSERT_EQ_INT(go(false, NULL), 0);
    ASSERT(strstr(g_why, "main.pyc has no compiled file yet") && strstr(g_why, "Play once"));
    start_over();
    disk("main.pyc")->there = false;
    ASSERT_EQ_INT(go(true, NULL), 0);
}

TEST(a_damaged_list_is_not_used)
{
    static char list[4096];
    start_over();
    a_list(list, sizeof(list));
    size_t n = strlen(list);
    for (size_t at = 0; at < n; at += 9) {
        list[at] ^= 1;
        write_out(LIST, list, n);
        list[at] ^= 1;
        ASSERT_EQ_INT(go(true, NULL), 0);
        ASSERT(strstr(g_why, "list of known scripts"));
    }
    write_out(LIST, list, n / 2);
    ASSERT_EQ_INT(go(true, NULL), 0);
    remove(LIST);
    ASSERT_EQ_INT(go(true, NULL), 0);
    ASSERT(strstr(g_why, "There is no list"));
}

/* --- limits --- */

static int stops(const char *text, const char *want, u32 most_steps)
{
    g_file_count = 0;
    has("main.py", text);
    has("fine.py", "r = 3\n");
    py_vm *vm = fresh(200000, 4 * 1024 * 1024);
    py_val m, r;
    int good = !py_import(vm, "main", &m) && strstr(py_error(vm), want) && py_steps(vm) <= most_steps;
    if (!good) printf("\n    %s\n    gave %s after %u steps\n    ", text, py_error(vm), (unsigned)py_steps(vm));
    /* whatever it was, the next script runs */
    good = good && py_import(vm, "fine", &m) && py_get(vm, m, "r", &r) && r.u.i == 3;
    py_free(vm);
    return good;
}

TEST(a_script_ends_at_its_limits)
{
    const u32 all = 200000;
    ASSERT(stops("while 1: pass\n", "too long", all));
    ASSERT(stops("while 1:\n\ttry:\n\t\twhile 1: pass\n\texcept: pass\n", "too long", all));
    ASSERT(stops("l = []\nwhile 1: l = [l, 'x' * 3000]\n", "too much memory", all));
    ASSERT(stops("l = []\nwhile 1: l = [l, 'x' * 100000]\n", "stopped", all));   /* big blocks cost more */
    ASSERT(stops("s = 'x' * 1000\nwhile 1: s = s + s\n", "stopped", all));
    ASSERT(stops("r = 'x' * 2000000000\n", "MemoryError", all));
    ASSERT(stops("r = [0] * 1000000\n", "stopped", all));
    ASSERT(stops("r = range(9000000)\n", "stopped", all));
    ASSERT(stops("r = '%999999d' % 1\n", "ValueError", all));
    ASSERT(stops("r = '%*d' % (2000000000, 1)\n", "ValueError", all));
    ASSERT(stops("def f(): f()\nf()\n", "recursion", all));
    ASSERT(stops("class A:\n\tdef __getattr__(self, n): return self.q\nA().x\n", "recursion", all));
    ASSERT(stops("class A: pass\na = A()\na.__call__ = a\na()\n", "recursion", all));
    ASSERT(stops("class A:\n\tdef __nonzero__(self): return self\nif A(): pass\n", "TypeError", all));
    /* small things that would be a great deal of work */
    ASSERT(stops("a = [1]\nfor i in range(50): a = [a, a]\nb = [1]\nfor i in range(50): b = [b, b]\nr = a == b\n", "too long", all));
    ASSERT(stops("a = [1]\nfor i in range(50): a = [a, a]\nr = repr(a)\n", "stopped", all));
    ASSERT(stops("a = (1,)\nfor i in range(50): a = (a, a)\nr = {a: 1}\n", "too long", all));
    ASSERT(stops("a = []\na.append(a)\nr = repr(a)\n", "nested too deep", all));
    ASSERT(stops("a = []\na.append(a)\nb = []\nb.append(b)\nr = a == b\n", "nested too deep", all));
    ASSERT(stops("class A: pass\nfor i in range(100):\n\tclass A(A): pass\n", "too many classes", all));
    ASSERT(stops("import string\ns = 'a' * 100000\nwhile 1: string.find(s, 'a' * 5000 + 'b')\n", "too long", all));
    ASSERT(stops("def c(a, b): return l.sort(c) or 0\nl = [2, 1]\nl.sort(c)\n", "recursion", all));
    ASSERT(stops("import main2\n", "No module", all));

    char deep[4000];
    memset(deep, '(', 1500);
    snprintf(deep + 1500, sizeof(deep) - 1500, "1\n");
    ASSERT(stops(deep, "nested too deep", all));
    memset(deep, '-', 1500);
    ASSERT(stops(deep, "nested too deep", all));
    size_t n = 0;
    for (int i = 0; i < 70; i++) {
        memset(deep + n, ' ', (size_t)i);
        n += (size_t)i;
        n += (size_t)snprintf(deep + n, sizeof(deep) - n, "if 1:\n");
        if (n > 3800) break;
    }
    ASSERT(stops(deep, "SyntaxError", all));
}

/* Found by somebody who set out to break it: each of these once crashed the runner, or kept
 * it at work for minutes within its steps. */
TEST(scripts_that_mean_harm)
{
    const u32 all = 200000;
    /* anything can be put where a constructor belongs */
    ASSERT(stops("class A: pass\nl = []\nA.__init__ = l.append\na = A(1)\nb = A(2)\nif l != [1, 2]: raise 'lost'\nraise 'as asked'\n", "as asked", all));
    ASSERT(stops("class A: pass\nd = {1: 2}\nA.__init__ = d.clear\na = A()\nif d: raise 'lost'\nraise 'as asked'\n", "as asked", all));
    ASSERT(stops("class A: pass\nA.__init__ = A\nA()\n", "recursion", all));
    ASSERT(stops("class A: pass\nA.__init__ = apply\nt = (A, ())\nfor i in range(1000): t = (A, (A, t))\napply(A, (A, t))\n", "recursion", all));
    ASSERT(stops("class A: pass\nA.__init__ = len\nA('abc')\n", "should return None", all));
    /* a key that changes the dictionary it is looked for in: it is not asked */
    ASSERT(stops("class K:\n\tdef __cmp__(self, o):\n\t\traise 'was asked'\n"
                 "d = {}\nk = K()\nd[k] = 1\nd[(k, 1)] = 2\n"
                 "for i in range(2000): d[i] = i\nfor i in range(2000): del d[i]\n"
                 "if len(d) != 2 or d[k] != 1 or d[(k, 1)] != 2 or d.has_key(K()): raise 'lost'\n"
                 "raise 'as asked'\n", "as asked", all));
    /* a great deal of work in one step */
    ASSERT(stops("import string\ns = ' ' * 1000000\nwhile 1: string.strip(s)\n", "too long", all));
    ASSERT(stops("s = ' ' * 1000000\nwhile 1:\n\ttry: int(s)\n\texcept ValueError: pass\n", "too long", all));
    ASSERT(stops("l = [0] * 5000\nwhile 1:\n\tl.append(0)\n\tdel l[0]\n", "too long", all));
    ASSERT(stops("a = 'x' * 1000000\nb = 'x' * 1000000\nd = {a: 1}\nwhile 1: d[b]\n", "too long", all));
    g_printed = 0;
    ASSERT(stops("s = 'x' * 1000000\nwhile 1: print s\n", "too long", all));
    ASSERT(g_printed > 0 && g_printed < 20000);
    g_printed = 0;
    ASSERT(stops("while 1: print 'x'\n", "too long", all));
    ASSERT(g_printed > 0 && g_printed < 20000);
}

/* What looks at every letter pays for every letter: 16 are a step, nothing found or not. */
TEST(looking_through_a_text_is_paid_for)
{
    static const char *const EACH[] = {
        "string.strip(s)", "string.lstrip(s)", "string.rstrip(s)", "string.split(s)", "string.lower(s)",
        "string.upper(s)", "string.capitalize(s)", "string.find(s, 'b')", "string.count(s, 'b')",
        "string.rfind(s, 'b')", "string.replace(s, 'b', 'c')" };
    const u32 letters = 160000;
    for (size_t i = 0; i < sizeof(EACH) / sizeof(EACH[0]); i++) {
        char text[200];
        u32 steps[2];
        for (int with = 0; with < 2; with++) {
            snprintf(text, sizeof(text), "import string\ns = ' ' * %u\n%s\n", (unsigned)letters,
                     with ? EACH[i] : "0");
            g_file_count = 0;
            has("main.py", text);
            py_vm *vm = fresh(1000000, 4 * 1024 * 1024);
            py_val m;
            ASSERT(py_import(vm, "main", &m));
            steps[with] = py_steps(vm);
            py_free(vm);
        }
        if (steps[1] - steps[0] < letters / 16) printf("[%s: %u steps] ", EACH[i], (unsigned)(steps[1] - steps[0]));
        ASSERT(steps[1] - steps[0] >= letters / 16);
    }
}

/* Reading a compiled file is paid for like running it: its check needs sixteen times the
 * room of the code, and goes through it. */
TEST(the_check_of_a_compiled_file_is_paid_for)
{
    enum { CODE = 400000 };
    static char made[CODE + 200];
    static const u8 BEFORE[] = { 0x99, 0x4e, '\r', '\n', 0, 0, 0, 0, 'c', 0, 0, 0, 0, 1, 0, 0, 0, 's' };
    static const u8 AFTER[] = { 100, 0, 0, 83,          /* return None */
        '(', 1, 0, 0, 0, 'N', '(', 0, 0, 0, 0, '(', 0, 0, 0, 0, 's', 1, 0, 0, 0, 'f',
        's', 1, 0, 0, 0, 'm', 1, 0, 's', 0, 0, 0, 0 };
    size_t n = sizeof(BEFORE);
    memcpy(made, BEFORE, n);
    for (int i = 0; i < 4; i++) made[n++] = (char)((CODE + 4) >> (8 * i));
    memset(made + n, 72, CODE);                         /* print nothing, so many times */
    n += CODE;
    memcpy(made + n, AFTER, sizeof(AFTER));
    n += sizeof(AFTER);
    for (int little = 0; little < 2; little++) {        /* memory, then steps */
        g_file_count = 0;
        g_files[g_file_count++] = (file){ "main.pyc", made, n, 9 };
        has("fine.py", "r = 3\n");
        py_vm *vm = fresh(little ? 300000 : 10000000, little ? 0 : 4 * 1024 * 1024);
        py_val m;
        ASSERT(!py_import(vm, "main", &m));
        ASSERT(strstr(py_error(vm), little ? "too long" : "too much memory"));
        ASSERT(!strstr(py_error(vm), "<-"));            /* before any of it ran */
        ASSERT(py_memory(vm) < 1024 * 1024);            /* all of it given back */
        ASSERT(py_import(vm, "fine", &m));
        py_free(vm);
    }
}

/* The steps of one line, after some that make what it needs; 0: it was stopped by them. */
static u32 cost(const char *before, const char *line)
{
    static char text[4000];
    snprintf(text, sizeof(text), "import string, math\n%s\ndef nothing(): pass\ndef f():\n\t%s\n", before, line);
    g_file_count = 0;
    has("main.py", text);
    has("many.py", "x = 1\n");
    py_vm *vm = fresh(50000000, 0);
    py_val m, f, r;
    u32 steps = 0;
    if (py_import(vm, "main", &m) && py_get(vm, m, "f", &f)) {
        if (!py_call(vm, f, NULL, 0, &r)) printf("%s: %s\n", line, py_error(vm));
        steps = py_steps(vm);
    } else {
        printf("%s\n", py_error(vm));
    }
    py_free(vm);
    return steps;
}

/* Whatever one instruction goes through is paid for. */
TEST(no_step_does_much_for_nothing)
{
    static const struct { const char *before, *line; u32 least; } WORK[] = {
        { "t = ((),) * 100000", "try: raise 'x'\n\texcept t: pass\n\texcept: pass", 100000 },
        { "import many\nd = many.__dict__\nfor i in range(20000): d['_%d' % i] = i",
          "from many import *", 5000 },
        { "t = (0,) * 100000", "filter(None, t)", 100000 },
        { "l = [0] * 200000\nwhile l: l.pop()\nm = [0] * 100000", "l.extend(m)", 20000 },
        { "t = (0,) * 100000", "map(callable, t)", 200000 },
        { "l = [1] * 10000", "l.sort(isinstance)", 10000 },
        { "t = ('x',)\nfor i in range(20000): t = (t,)", "try: raise t\n\texcept: pass", 20000 },
        { "d = {}\nfor i in range(20000): d[i] = i\nfor i in range(20000): del d[i]", "str(d)", 2000 },
        { "s = '\\001' * 100000", "repr(s)", 50000 },
        { "s = '1' * 100000", "try: float(s)\n\texcept ValueError: pass", 1000 },
        { "", "try: import nosuch\n\texcept ImportError: pass", 500 },
        { "", "math.fmod(1e300, 1e-300)", 30 },
        { "x = 1e300", "x % 1e-300", 30 },
        { "s = '%' + 'l' * 1000000 + '%'", "try: s % ()\n\texcept: pass", 15000 },
        { "import nt\ns = 'x' * 1000000", "try: nt.listdir(s)\n\texcept: pass", 15000 },
    };
    int right = 0, all = (int)(sizeof(WORK) / sizeof(WORK[0]));
    for (int i = 0; i < all; i++) {
        u32 steps = cost(WORK[i].before, WORK[i].line);
        if (steps >= WORK[i].least) right++;
        else printf("%s takes %u steps\n", WORK[i].line, (unsigned)steps);
    }
    ASSERT_EQ_INT(right, all);
    /* and nothing repeated two thousand million times is nothing at once */
    ASSERT(cost("", "return '' * 2147483647, () * 2147483647, [] * 2147483647") < 1000);
}

/* What nobody holds is given back, also in circles, and what a script holds stays. */
TEST(memory_is_given_back)
{
    g_file_count = 0;
    has("main.py", "keep = [1, 'two', {3: (4,)}]\ndef f():\n\tl = []\n\tfor i in range(500):\n\t\ta = [i, 'x' * i]\n\t\ta.append(a)\n\t\tl.append(a)\n\treturn len(l)\n");
    py_vm *vm = fresh(0, 0);
    py_val m, f, r;
    ASSERT(py_import(vm, "main", &m));
    py_keep(vm, "main", m);
    ASSERT(py_get(vm, m, "f", &f));
    size_t most = 0, early = 0;
    for (int i = 0; i < 200; i++) {
        ASSERT(py_get(vm, m, "f", &f) && py_call(vm, f, NULL, 0, &r));
        ASSERT_EQ_INT((int)r.u.i, 500);
        if (py_memory(vm) > most) most = py_memory(vm);
        if (i == 20) early = most;
    }
    ASSERT(most < early + early / 2);
    ASSERT(py_get(vm, m, "keep", &r));
    ASSERT_EQ(py_len(r), 3);
    py_free(vm);
}

/* Small blocks given back are used again, but a script that takes its memory once for each
 * size does not keep all of it: 8 MB may be held here, and some 60 MB go through. */
TEST(blocks_given_back_are_not_hoarded)
{
    g_file_count = 0;
    has("main.py", "def f(size):\n\tl = []\n\tfor i in range(5000): l.append(('x' * size) + `i`)\n\treturn len(l)\n");
    py_vm *vm = fresh(0, 8u * 1024 * 1024);
    py_val m, f, r;
    size_t most = 0;
    for (int round = 0; round < 3; round++) {
        for (int size = 1; size < 256; size += 16) {
            const py_val n = py_int(size);
            vm->collect_at = 0;
            ASSERT(py_import(vm, "main", &m) && py_get(vm, m, "f", &f) && py_call(vm, f, &n, 1, &r));
            ASSERT_EQ_INT((int)r.u.i, 5000);
            size_t there = 0;
            for (size_t k = 1; k < sizeof(vm->pile) / sizeof(vm->pile[0]); k++)
                for (void *q = vm->pile[k]; q; memcpy(&q, q, sizeof(q))) there += k * 16;
            ASSERT(there == vm->piled);                 /* and it is counted right */
            if (there > most) most = there;
        }
    }
    ASSERT(most <= 4u * 1024 * 1024);
    py_free(vm);
}

/* Tidying up can wait for a better time, but not when memory gets short. */
TEST(tidying_up_can_wait)
{
    g_file_count = 0;
    has("main.py", "def f():\n\tl = []\n\tfor i in range(500): l.append('y' * 200 + `i`)\n\treturn 1\n");
    py_vm *vm = fresh(0, 8u * 1024 * 1024);
    py_val m, f, r;
    ASSERT(py_import(vm, "main", &m));
    py_keep(vm, "main", m);
    vm->collect_at = 0;
    py_tidy_later(vm, true);
    const size_t before = py_memory(vm);
    ASSERT(py_get(vm, m, "f", &f) && py_call(vm, f, NULL, 0, &r));
    ASSERT(py_memory(vm) > before + 100000);            /* it is still there */
    for (int i = 0; i < 200; i++) {
        ASSERT(py_get(vm, m, "f", &f) && py_call(vm, f, NULL, 0, &r));
        ASSERT(py_memory(vm) < 5u * 1024 * 1024);
    }
    vm->collect_at = 0;
    py_tidy_later(vm, false);
    ASSERT(py_get(vm, m, "f", &f));
    ASSERT(py_memory(vm) < before + 50000);
    py_free(vm);
}

/* The host's side: a thing with functions, and a value of its own kept. */
/* What was there when all was loaded is not looked into again. What it holds that can
 * change is, or something new put into it would be given back while it is still held. */
TEST(what_is_there_for_good_still_holds_what_is_new)
{
    g_file_count = 0;
    has("main.py", "inner = []\npair = ('a', (1, inner), {'k': 'v'})\ndeep = ()\n"
                   "for i in range(50): deep = (deep, `i`)\n"
                   "class C:\n\tshared = [('x',)]\n\tdef me(self): return self.n\nc = C()\n"
                   "def more(n):\n\tinner.append(('new', `n` * 3, [n]))\n\tpair[2][`n`] = {'n': `n` * 2}\n"
                   "\tnew = C()\n\tnew.n = `n` * 2\n\tc.way = new.me\n"     /* held by its method only */
                   "\tc.last = (`n`, C())\n\tC.shared.append('more' + `n`)\n"
                   "\tdel inner[:-20], C.shared[:-20]\n\tif n > 20: del pair[2][`n - 20`]\n"
                   "def all():\n\td = deep\n\tn = 0\n\twhile d: d, last = d; n = n + 1\n"
                   "\treturn n, last, pair[0], pair[1][1][-1], pair[2]['k'], pair[2]['300'], c.last[0], C.shared[-1], c.way()\n");
    py_vm *vm = fresh(0, 0);
    py_val m, f, r;
    ASSERT(py_import(vm, "main", &m));
    py_settle(vm);
    ASSERT(vm->lasting && vm->all);
    size_t early = 0;
    for (int i = 1; i <= 300; i++) {
        vm->collect_at = 0;                     /* tidied up after each call */
        const py_val n = py_int(i);
        ASSERT(py_import(vm, "main", &m) && py_get(vm, m, "more", &f) && py_call(vm, f, &n, 1, &r));
        if (i == 100) early = py_memory(vm);
    }
    ASSERT(py_memory(vm) < early + early / 10);
    ASSERT(py_get(vm, m, "all", &f) && py_call(vm, f, NULL, 0, &r));
    py_keep(vm, "r", r);
    ASSERT(py_call(vm, pyi_named(vm, vm->builtins, "repr"), &r, 1, &r));
    ASSERT(!strcmp(py_text(r), "(50, '0', 'a', ('new', '300300300', [300]), 'v', {'n': '300300'}, '300', 'more300', '300300')"));
    py_settle(vm);                              /* again is no harm */
    ASSERT(py_get(vm, m, "all", &f) && py_call(vm, f, NULL, 0, &r));
    py_free(vm);
}

static py_val double_it(py_vm *vm, py_val self, const py_val *arg, int n)
{
    if (n != 1) return py_raise(vm, "TypeError", "one argument");
    return py_float(py_number(arg[0], 0) * py_host_id(self));
}
static py_val ship_attr(py_vm *vm, py_val self, const char *name)
{
    return strcmp(name, "Double") ? NUL : py_native(vm, "Double", double_it, self);
}
TEST(things_of_the_host)
{
    static const py_type SHIP = { "Ship", ship_attr };
    g_file_count = 0;
    has("main.py", "import App\ndef f(s): return s.Double(3), s == App.same, s == None, hasattr(s, 'Fly'), str(s)\n");
    py_vm *vm = fresh(0, 0);
    py_val m, f, r, app = py_module(vm, "App", NULL), ship = py_host_obj(vm, &SHIP, 2, 0);
    py_set(vm, app, "same", py_host_obj(vm, &SHIP, 2, 0));
    py_keep(vm, "ship", ship);
    ASSERT(py_import(vm, "main", &m) && py_get(vm, m, "f", &f) && py_call(vm, f, &ship, 1, &r));
    ASSERT(py_number(py_at(r, 0), 0) == 6.0);
    ASSERT_EQ_INT((int)py_at(r, 1).u.i, 1);
    ASSERT_EQ_INT((int)py_at(r, 2).u.i, 0);
    ASSERT_EQ_INT((int)py_at(r, 3).u.i, 0);
    ASSERT(!strcmp(py_text(py_at(r, 4)), "<Ship>"));
    py_free(vm);
}

/* --- broken files --- */

typedef struct { u8 b[16384]; size_t n; } raw;

static void put(raw *w, u32 v, int bytes)
{
    for (int i = 0; i < bytes && w->n < sizeof(w->b); i++) w->b[w->n++] = (u8)(v >> (8 * i));
}
static void put_text(raw *w, const char *s, u32 len)
{
    put(w, 's', 1);
    put(w, len, 4);
    for (u32 i = 0; i < len && w->n < sizeof(w->b); i++) w->b[w->n++] = (u8)s[i];
}
static void dump(raw *w, py_val v)
{
    char buf[64];
    switch (v.kind) {
    case PY_INT:   put(w, 'i', 1); put(w, (u32)v.u.i, 4); break;
    case PY_FLOAT: put(w, 'f', 1); put(w, (u32)snprintf(buf, sizeof(buf), "%.17g", v.u.f), 1);
                   for (char *p = buf; *p; p++) put(w, (u8)*p, 1);
                   break;
    case PY_STR:   put_text(w, STR(v)->s, STR(v)->len); break;
    case PY_TUPLE: put(w, '(', 1); put(w, (u32)SEQ(v)->n, 4);
                   for (int i = 0; i < SEQ(v)->n; i++) dump(w, SEQ(v)->v[i]);
                   break;
    case PY_CODE: {
        const py_code *c = (const py_code *)v.u.o;
        put(w, 'c', 1);
        put(w, (u32)c->args, 2); put(w, (u32)c->locals, 2); put(w, (u32)c->stack, 2); put(w, (u32)c->flags, 2);
        put_text(w, c->code->s, c->code->len);
        dump(w, OBJ(PY_TUPLE, c->consts)); dump(w, OBJ(PY_TUPLE, c->names)); dump(w, OBJ(PY_TUPLE, c->vars));
        put_text(w, "f", 1); put_text(w, c->name->s, c->name->len);
        put(w, (u32)c->line, 2);
        put_text(w, "", 0);
        break;
    }
    default: put(w, 'N', 1); break;
    }
}

static size_t compiled(const char *source, u32 stamp, char *out, size_t room)
{
    static raw w;
    py_vm *vm = fresh(0, 0);
    size_t n = 0;
    w.n = 0;
    if (!setjmp(vm->out)) {
        vm->inside = true;
        py_code *c = pyi_compile(vm, source, strlen(source), "f");
        if (c) {
            put(&w, 0x0a0d4e99u, 4);
            put(&w, stamp, 4);
            dump(&w, OBJ(PY_CODE, c));
            n = w.n <= room ? w.n : 0;
            memcpy(out, w.b, n);
        } else {
            printf("%s\n", py_text(vm->exc_value));
        }
    }
    py_free(vm);
    return n;
}

static const char *const SEEDS[] = {
    "import string\nd = {1: 'a', 'k': [2]}\nd.update({3: 4})\nl = d.keys()\nl.extend(d.values())\nl.insert(1, l.pop())\nr = string.join(map(str, l), '-'), string.split('a b'), string.zfill('7', 5), string.replace('abc', 'b', 'xx')\nr = r, divmod(7, 2), '%5.2f %-3d %s' % (1.5, 2, `d`), hasattr(d, 'q'), int('12'), float(3), d.items()\n",
    "import string\nr = []\nfor i in range(5):\n\ttry:\n\t\tif i % 2: raise ValueError, i\n\t\tr.append('%d' % i)\n\texcept ValueError, e:\n\t\tr.append(e)\n",
    "class A:\n\tn = 1\n\tdef __init__(self, a, b=2, *c, **d):\n\t\tself.a = a\n\tdef __cmp__(self, o): return 1\n\tdef f(self, l): l.sort(); return l[1:3]\nx = A(1, 2, 3, z=4)\nr = x.f([3, 1, 2]), x == 2, `x`\n",
    "def f(a, (b, c)):\n\tglobal g\n\tg = a, b, c\n\twhile a:\n\t\ta = a - 1\n\t\tif a == 2: continue\n\t\ttry: a = a + 0\n\t\tfinally: b = c\n\telse: return {a: b}\nr = f(4, (2, 'x')), map(lambda q: q * 1.5, [1, 2])\ndel g\n",
    "import math\nr = 1 < 2 < 3, not 1, -2 ** 2, [1, 2][0], 'abc'[1:], (1, 2) + (3,), 5 / 2, 7 % 3, 'a' in 'abc'\na, b = r[0:2]\nr = apply(max, r[:2]), math.sin(1), math\n",
};

static u32 g_seed;
static u32 any(u32 below)
{
    g_seed ^= g_seed << 13; g_seed ^= g_seed >> 17; g_seed ^= g_seed << 5;
    return g_seed % below;
}

static int g_ran, g_failed, g_refused;    /* to the end; until an error in it; not begun */

/* Straight to the interpreter, past the checker: the second lock by itself. */
static void run_unchecked(py_vm *vm, const u8 *code, u32 len)
{
    if (setjmp(vm->out)) { vm->inside = false; return; }
    vm->inside = true;
    vm->steps = 0;
    vm->top = vm->depth = vm->nesting = 0;
    vm->exc = vm->exc_value = NUL;
    py_val some[4] = { py_int(3), py_str(vm, "abc"), NONE, py_float(2.5) }, name[2] = { py_str(vm, "x"), py_str(vm, "len") };
    py_code *c = pyi_new(vm, PY_CODE, sizeof(*c));
    c->code = pyi_str(vm, (const char *)code, len);
    c->file = c->name = pyi_str(vm, "f", 1);
    c->consts = pyi_seq(vm, PY_TUPLE, some, 4);
    c->names = pyi_seq(vm, PY_TUPLE, name, 2);
    c->vars = pyi_seq(vm, PY_TUPLE, name, 2);
    c->locals = 2;
    c->stack = 6;
    c->flags = (int)any(16) & ~(CO_VARARGS | CO_VARKEYWORDS);
    py_dict *d = pyi_dict(vm);
    pyi_eval(vm, c, d, NULL, NULL, 0, NULL, 0, NULL);
    vm->inside = false;
}

/* A file made up from nothing but the kinds of things there are in one. */
static void made_up(raw *w, int deep)
{
    static const char KINDS[] = "Nilfs(sis([{c0.xT";
    char kind = deep > 5 ? "Nis"[any(3)] : !deep ? 'c' : KINDS[any(sizeof(KINDS) - 1)];
    put(w, (u8)kind, 1);
    switch (kind) {
    case 'i': put(w, any(3) ? any(9) : any(0xffffffffu), 4); break;
    case 'l': put(w, any(4), 4); put(w, any(65536), 4); break;
    case 'f': put(w, any(6), 1); put(w, 0x31312e31u + any(3), 4); break;
    case 's': {
        static const char *const NAME[] = { "x", "len", "a", "range", "__init__", "append", "" };
        const char *s = NAME[any(7)];
        put(w, any(40) ? (u32)strlen(s) : any(0xffffffffu), 4);
        while (*s) put(w, (u8)*s++, 1);
        break;
    }
    case '(': case '[': {
        u32 n = any(6);
        put(w, any(40) ? n : any(0xffffffffu), 4);
        while (n--) made_up(w, deep + 1);
        break;
    }
    case '{': for (u32 n = any(4) * 2; n; n--) made_up(w, deep + 1); put(w, '0', 1); break;
    case 'c': {
        put(w, any(3), 2); put(w, any(5), 2); put(w, any(20), 2); put(w, any(16), 2);
        u32 n = any(120);
        put(w, 's', 1);
        put(w, n, 4);
        while (n--) put(w, any(3) ? any(6) : any(144), 1);
        for (int part = 0; part < 3; part++) {                  /* values, names, variables */
            u32 k = any(6);
            put(w, '(', 1);
            put(w, k, 4);
            while (k--) if (part && any(30)) put_text(w, any(2) ? "len" : "x", any(2)); else made_up(w, deep + 1);
        }
        put_text(w, "f", 1); put_text(w, "g", 1); put(w, 1, 2); put_text(w, "", 0);
        break;
    }
    default: break;
    }
}

static void damage(u8 *b, size_t n, u32 times)
{
    for (; times && n > 20; times--) {
        size_t at = 8 + any((u32)n - 8), from = 8 + any((u32)n - 8), len = any(9);
        switch (any(4)) {
        case 0: b[at] = (u8)any(256); break;
        case 1: b[at] ^= (u8)(1u << any(8)); break;
        case 2: b[at] = (u8)any(144); break;
        default: if (from + len < n && at + len < n) memmove(b + at, b + from, len);
        }
    }
}

/* The game as a broken script finds it: whatever is asked for is there and gives something. */
static py_val whatever(py_vm *vm);
static py_val gives(py_vm *vm, py_val self, const py_val *arg, int n)
{
    (void)self;
    return n && !any(8) ? arg[any((u32)n)] : whatever(vm);
}
static py_val any_attr(py_vm *vm, py_val self, const char *name)
{
    (void)name;
    return any(200) ? py_native(vm, "gives", gives, self) : whatever(vm);
}
static const py_type ANY = { "Any", any_attr };
static py_val whatever(py_vm *vm)
{
    switch (any(8)) {
    case 0: return NONE;
    case 1: return py_int((i32)any(5));
    case 2: return py_int((i32)any(0xffffffffu));
    case 3: return py_float(any(1000) / 7.0);
    case 4: return py_str(vm, any(2) ? "Hull" : "");
    default: return py_host_obj(vm, &ANY, (i32)any(9), 0);
    }
}

/* One of a real game's scripts, broken, and a few of its functions called. */
static void one_real_file(char names[][120], int count)
{
    static char path[160], broken[400000];
    const char *name = names[any((u32)count)];
    size_t n = 0;
    u32 when;
    g_file_count = 0;
    snprintf(path, sizeof(path), "%s.pyc", name);
    for (char *p = path; p < path + strlen(name); p++) if (*p == '.') *p = '/';
    char *text = real_file(NULL, path, &n, &when);
    if (!text) { printf("no %s\n", path); return; }
    memcpy(broken, text, n);
    free(text);
    damage((u8 *)broken, n, any(12));
    g_files[g_file_count++] = (file){ path, broken, n, 1 };

    py_host h = { .read = real_file, .list = list_files, .say = say, .steps = 20000, .memory = 6 * 1024 * 1024 };
    g_said[0] = '\0';
    py_vm *vm = py_new(&h);
    py_module(vm, "App", &ANY);
    py_val m, f;
    if (!py_import(vm, name, &m)) {
        if (py_steps(vm) > 20) g_failed++; else g_refused++;
        py_free(vm);
        return;
    }
    static char called[60][80];
    int args[60], k = 0;
    py_dict *d = MOD(m)->dict;
    for (int i = 0; i < d->used && k < 60; i++)
        if (d->e[i].key.kind == PY_STR && d->e[i].value.kind == PY_FUNC) {
            snprintf(called[k], sizeof(called[k]), "%s", py_text(d->e[i].key));
            args[k++] = FUNC(d->e[i].value)->code->args;
        }
    py_keep(vm, "module", m);
    bool good = true;
    for (int c = 0; k && c < 4; c++) {
        int which = (int)any((u32)k), given = args[which] < 8 ? args[which] : 8;
        py_val arg[8], r;
        for (int i = 0; i < given; i++) arg[i] = whatever(vm);
        for (int i = 0; i < given; i++) if (arg[i].kind == PY_STR || arg[i].kind == PY_HOST) py_keep(vm, called[i], arg[i]);
        if (py_get(vm, m, called[which], &f)) good &= py_call(vm, f, arg, given, &r);
    }
    if (good) g_ran++; else g_failed++;
    py_free(vm);
}

static void one_broken_file(const raw *good, int seeds)
{
    static raw w;
    static char text[2048];
    int which = (int)any((u32)seeds), kind = (int)any(5);
    g_file_count = 0;
    if (kind == 3) {                            /* source */
        size_t n = strlen(SEEDS[which]);
        memcpy(text, SEEDS[which], n + 1);
        for (u32 k = 1 + any(6); k; k--) {
            size_t at = any((u32)n), len = any(12);
            if (any(2)) text[at] = "()[]{}:,.=\n\t'\"\\*`0aeif%"[any(24)];
            else if (at + len < n && n + len < sizeof(text) - 1) {
                memmove(text + at + len, text + at, n - at + 1);
                n += len;
            }
        }
        has("main.py", text);
    } else if (kind == 4) {
        w.n = 0;
        put(&w, 0x0a0d4e99u, 4);
        put(&w, 1, 4);
        made_up(&w, 0);
        g_files[g_file_count++] = (file){ "main.pyc", (const char *)w.b, w.n, 1 };
    } else {
        w = good[which];
        damage(w.b, w.n, 1 + any(kind ? 4 : 30));
        g_files[g_file_count++] = (file){ "main.pyc", (const char *)w.b, w.n - (any(20) ? 0 : any(40)), 1 };
    }
    py_vm *vm = fresh(4000, 1024 * 1024);
    py_val m;
    if (py_import(vm, "main", &m)) g_ran++;
    else if (py_steps(vm) > 20 && strstr(py_error(vm), "main.py")) g_failed++;
    else if (strstr(py_error(vm), " <- f:")) g_failed++;
    else g_refused++;
    if (any(2)) {
        py_settle(vm);
        vm->collect_at = 0;
        py_import(vm, "main", &m);
    }
    if (kind == 1) {
        u8 code[40];
        u32 n = 1 + any(sizeof(code));
        for (u32 i = 0; i < n; i++) code[i] = any(3) ? (u8)any(133) : (u8)any(8);
        run_unchecked(vm, code, n);
    }
    py_free(vm);
}

TEST(broken_files_do_no_harm)
{
    static raw good[sizeof(SEEDS) / sizeof(SEEDS[0])];
    const int seeds = (int)(sizeof(SEEDS) / sizeof(SEEDS[0]));
    const char *more = getenv("OPENBC_FUZZ"), *seed = getenv("OPENBC_FUZZ_SEED");
    long count = more ? atol(more) : 20000;
    g_seed = seed ? (u32)atol(seed) * 2654435761u | 1 : 12345;
    for (int i = 0; i < seeds; i++) {
        good[i].n = compiled(SEEDS[i], 1, (char *)good[i].b, sizeof(good[i].b));
        ASSERT(good[i].n > 0);
        g_file_count = 0;                       /* and the file as it is runs */
        g_files[g_file_count++] = (file){ "main.pyc", (const char *)good[i].b, good[i].n, 1 };
        py_vm *vm = fresh(0, 0);
        py_val m;
        bool ran = py_import(vm, "main", &m);
        if (!ran) printf("%d: %s\n", i, py_error(vm));
        py_free(vm);
        ASSERT(ran);
    }
    static char names[6000][120];
    int real = 0;
    const char *list = getenv("OPENBC_FUZZ_NAMES");
    FILE *f = list ? fopen(list, "r") : NULL;
    g_folder = getenv("OPENBC_FUZZ_SCRIPTS");
    while (f && real < 6000 && fgets(names[real], sizeof(names[real]), f)) {
        names[real][strcspn(names[real], "\r\n")] = '\0';
        if (names[real][0]) real++;
    }
    if (f) fclose(f);
    ASSERT(!list || (real && g_folder));
    for (long i = 0; i < count; i++)
        if (real && any(4)) one_real_file(names, real); else one_broken_file(good, seeds);
    printf("(%ld files, %d ran, %d failed, %d refused) ", count, g_ran, g_failed, g_refused);
    ASSERT(real || (g_ran > count / 100 && g_refused > count / 100));
}

/* Broken files mostly end where they are read. These are whole scripts, made up to do what
 * the runner may not have thought of. OPENBC_MADE=count, OPENBC_MADE_SEED=the first one;
 * with OPENBC_MADE_SHOW each is printed before it runs. */
TEST(made_up_scripts_do_no_harm)
{
    static char text[24000];
    const char *more = getenv("OPENBC_MADE"), *seed = getenv("OPENBC_MADE_SEED");
    long count = more ? atol(more) : 3000, ran = 0, ended = 0;
    u32 first = seed ? (u32)atol(seed) : 1, worst_seed = 0;
    double worst = 0;
    for (long i = 0; i < count; i++) {
        make_script(first + (u32)i, text, sizeof(text));
        if (getenv("OPENBC_MADE_SHOW")) { printf("%s\n", text); fflush(stdout); }
        g_file_count = 0;
        has("main.py", text);
        has("fine.py", "import string\nr = string.upper(`[1, {'a': (2.5,)}]`)\n");
        g_seed = first + (u32)i;
        py_vm *vm = fresh(100000, 4 * 1024 * 1024);
        py_module(vm, "App", &ANY);
        py_val m, r;
        clock_t began = clock();
        if (py_import(vm, "main", &m)) ran++; else ended++;
        double took = (double)(clock() - began) / CLOCKS_PER_SEC;
        if (getenv("OPENBC_MADE_SHOW")) printf("-- %s, %u steps\n", py_error(vm), (unsigned)py_steps(vm));
        if (strstr(py_error(vm), "SyntaxError")) printf("\n%s\n%s\n", text, py_error(vm));
        ASSERT(!strstr(py_error(vm), "SyntaxError"));
        ASSERT(py_steps(vm) <= 100000);
        if (took > worst) { worst = took; worst_seed = first + (u32)i; }
        if (i % 2) {
            py_settle(vm);
            vm->collect_at = 0;
        }
        /* whatever it did, the next one runs, unless it took the names from it */
        if (py_import(vm, "fine", &m) && py_get(vm, m, "r", &r))
            ASSERT(!strcmp(py_text(r), "[1, {'A': (2.5,)}]"));
        py_free(vm);
    }
    printf("(%ld scripts, %ld ran, %ld ended, the longest %.0f ms, seed %u) ", count, ran, ended,
           worst * 1000, (unsigned)worst_seed);
    ASSERT(ran > count / 20);
    ASSERT(!more || worst < 2.0);               /* 100,000 steps are some ms */
}

TEST_MAIN_BEGIN()
    RUN(numbers);
    RUN(text_and_lists);
    RUN(ways_through);
    RUN(exceptions);
    RUN(as_python_1_5_has_it);
    RUN(raised_again);
    RUN(a_dictionary_changed_while_it_is_shown);
    RUN(a_thing_of_the_hosts_takes_items_where_it_offers_to);
    RUN(classes);
    RUN(the_rest_of_the_library);
    RUN(what_is_not_in_the_package_is_looked_for_there_once);
    RUN(imports_ahead_are_those_of_the_call);
    RUN(an_import_ahead_that_fails_is_the_callers_to_hear);
    RUN(imports_ahead_change_nothing_and_miss_nothing);
    RUN(classes_in_classes_are_looked_through_once);
    RUN(modules);
    RUN(a_module_named_in_from_is_loaded);
    RUN(a_module_that_did_not_load);
    RUN(compiled_or_source);
    RUN(the_server_takes_no_source);
    RUN(hashes);
    RUN(known_files_are_run_and_no_others);
    RUN(a_small_file_keeps_no_more_room_than_it_needs);
    RUN(a_file_put_beside_the_known_ones_is_not_run);
    RUN(the_case_of_a_files_name_is_nothing);
    RUN(a_script_can_have_a_space_in_its_name);
    RUN(unknown_files_are_run_only_when_asked_for);
    RUN(unknown_files_can_be_passed_over);
    RUN(a_source_without_its_compiled_file_is_not_run);
    RUN(a_damaged_list_is_not_used);
    RUN(a_script_ends_at_its_limits);
    RUN(scripts_that_mean_harm);
    RUN(looking_through_a_text_is_paid_for);
    RUN(the_check_of_a_compiled_file_is_paid_for);
    RUN(no_step_does_much_for_nothing);
    RUN(memory_is_given_back);
    RUN(blocks_given_back_are_not_hoarded);
    RUN(tidying_up_can_wait);
    RUN(what_is_there_for_good_still_holds_what_is_new);
    RUN(things_of_the_host);
    RUN(broken_files_do_no_harm);
    RUN(made_up_scripts_do_no_harm);
TEST_MAIN_END()
