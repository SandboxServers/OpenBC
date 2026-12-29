/* The script runner: what scripts mean, what they cannot do, and what broken or hostile
 * files do to it (nothing). All scripts here are our own.
 *
 *   OPENBC_FUZZ=1000000 OPENBC_FUZZ_SEED=7 build/tests/test_script     more broken files */
#include "test_util.h"
#include "server/script/pyint.h"

#include <math.h>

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

static char *read_file(void *ctx, const char *path, size_t *len, u32 *when)
{
    (void)ctx;
    for (int i = 0; i < g_file_count; i++)
        if (!strcmp(g_files[i].path, path)) {
            *len = g_files[i].len;
            *when = g_files[i].when;
            return copy(g_files[i].text, *len);
        }
    return NULL;
}

static char *list_files(void *ctx, const char *path)
{
    (void)ctx;
    return strcmp(path, "scripts/pack") ? NULL : copy("one.py\ntwo.py\n", 14);
}

static void say(void *ctx, const char *line)
{
    (void)ctx;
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
    return py_new(&h);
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

TEST(classes)
{
    ASSERT(same("class A:\n\t'doc'\n\tn = 1\n\tdef __init__(self, x): self.x = x\n\tdef get(self): return self.x + self.n\nclass B(A):\n\tn = 10\n\tdef get(self): return A.get(self) * 2\nb = B(5)\nf = b.get\nr = f(), A(1).get(), A.__doc__, isinstance(b, A), hasattr(b, 'q'), getattr(b, 'q', 3)\n",
                "(30, 2, 'doc', 1, 0, 3)"));
    ASSERT(same("class L:\n\tdef __getitem__(self, i):\n\t\tif i > 2: raise IndexError\n\t\treturn i * i\n\tdef __len__(self): return 3\n\tdef __getattr__(self, n): return n + '!'\n\tdef __cmp__(self, o): return 0\n\tdef __call__(self, a): return a\nl = L()\nr = []\nfor x in l: r.append(x)\nr = r, len(l), l.foo, l == 7, l(4), list(l)\n",
                "([0, 1, 4], 3, 'foo!', 1, 4, [0, 1, 4])"));
}

TEST(the_rest_of_the_library)
{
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

TEST(modules)
{
    g_file_count = 0;
    has("pack/__init__.py", "here = 'pack'\n");
    has("pack/one.py", "import two\nimport nt\nv = two.w + 1\nfiles = nt.listdir('scripts/pack')\n");
    has("pack/two.py", "w = 41\n");
    has("main.py", "import pack.one\nfrom pack.two import w\nfrom pack import *\nleaf = __import__('pack.one')\n"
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
    ASSERT(stops("l = []\nwhile 1: l.append('x' * 100000)\n", "too much memory", all));
    ASSERT(stops("s = 'x' * 1000\nwhile 1: s = s + s\n", "stopped", all));
    ASSERT(stops("r = 'x' * 2000000000\n", "MemoryError", all));
    ASSERT(stops("r = [0] * 1000000\n", "too much memory", all));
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

/* The host's side: a thing with functions, and a value of its own kept. */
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

static void one_broken_file(const raw *good, int seeds)
{
    static raw w;
    static char text[2048];
    int which = (int)any((u32)seeds), kind = (int)any(4);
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
    } else {
        w = good[which];
        for (u32 k = 1 + any(kind ? 4 : 30); k; k--) {
            size_t at = 8 + any((u32)w.n - 8);
            switch (any(4)) {
            case 0: w.b[at] = (u8)any(256); break;
            case 1: w.b[at] ^= (u8)(1u << any(8)); break;
            case 2: w.b[at] = (u8)any(144); break;
            default: {
                size_t from = 8 + any((u32)w.n - 8), len = any(9);
                if (from + len < w.n && at + len < w.n) memmove(w.b + at, w.b + from, len);
            }
            }
        }
        g_files[g_file_count++] = (file){ "main.pyc", (const char *)w.b, w.n - (any(20) ? 0 : any(40)), 1 };
    }
    py_vm *vm = fresh(4000, 1024 * 1024);
    py_val m;
    if (py_import(vm, "main", &m)) g_ran++;
    else if (py_steps(vm) > 20 && strstr(py_error(vm), "main.py")) g_failed++;
    else if (strstr(py_error(vm), " <- f:")) g_failed++;
    else g_refused++;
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
    for (long i = 0; i < count; i++) one_broken_file(good, seeds);
    printf("(%ld files, %d ran, %d failed, %d refused) ", count, g_ran, g_failed, g_refused);
    ASSERT(g_ran > count / 100 && g_refused > count / 100);
}

TEST_MAIN_BEGIN()
    RUN(numbers);
    RUN(text_and_lists);
    RUN(ways_through);
    RUN(exceptions);
    RUN(classes);
    RUN(the_rest_of_the_library);
    RUN(modules);
    RUN(compiled_or_source);
    RUN(a_script_ends_at_its_limits);
    RUN(memory_is_given_back);
    RUN(things_of_the_host);
    RUN(broken_files_do_no_harm);
TEST_MAIN_END()
