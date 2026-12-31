/* The game's points and matrices, used as its scripts use them. */
#include "test_util.h"
#include "script_compiler.h"
#include "server_script_math.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const char SOURCE[] =
    "import App\n"
    "def P(x, y, z):\n"
    "\tp = App.TGPoint3()\n"
    "\tp.SetXYZ(x, y, z)\n"
    "\treturn p\n"
    "def V(p):\n"
    "\treturn (p.x, p.GetY(), p.z)\n"
    "def sums():\n"
    "\tp = P(1, 2, 3)\n"
    "\tq = App.TGPoint3()\n"
    "\tq.Set(p)\n"
    "\tq.Add(p)\n"
    "\tq.Subtract(P(0, 0, 1))\n"
    "\tq.Scale(0.5)\n"
    "\treturn V(q) + (p.Dot(q), P(3, 4, 0).Length(), P(3, 4, 0).SqrLength())\n"
    "def unit():\n"
    "\tp = P(0, 3, 4)\n"
    "\twas = p.Unitize()\n"
    "\tn = P(0, 0, 0)\n"
    "\treturn (was, p.y, p.z, n.Unitize(), n.x)\n"
    "def products():\n"
    "\treturn V(P(2, 0, 0).Cross(P(0, 3, 0))) + V(P(2, 0, 0).UnitCross(P(0, 3, 0)))\n"
    "def parts():\n"
    "\tp = P(3, 4, 5)\n"
    "\treturn V(p.GetAlignedComponent(P(0, 9, 0))) + V(p.GetPerpendicularComponent(P(0, 9, 0)))\n"
    "def turned():\n"
    "\tm = App.TGMatrix3()\n"
    "\tm.MakeRotation(App.HALF_PI, P(0, 0, 1))\n"
    "\tp = P(1, 0, 0)\n"
    "\tp.MultMatrixLeft(m)\n"
    "\tq = P(1, 0, 0)\n"
    "\tq.MultMatrix(m)\n"
    "\tr = P(1, 0, 0)\n"
    "\tr.MultMatrixLeft(m)\n"
    "\tr.MultMatrixLeft(m.Transpose())\n"
    "\treturn V(p) + V(q) + V(r)\n"
    "def from_ship(m):\n"
    "\tp = App.TGPoint3_GetModelForward()\n"
    "\tp.MultMatrixLeft(m)\n"
    "\tq = P(5, 0, 0)\n"
    "\tq.MultMatrixLeft(m.Transpose())\n"
    "\treturn V(p) + V(q) + V(m.GetCol(2)) + V(App.TGPoint3_GetModelLeft())\n"
    "def many():\n"
    "\tkept = []\n"
    "\tfor i in range(1000):\n"
    "\t\tkept.append(P(i, 0, 0))\n"
    "\tsum = 0\n"
    "\tfor p in kept:\n"
    "\t\tsum = sum + p.x\n"
    "\tseen = {kept[3]: 1}\n"
    "\treturn (sum, kept[1] == kept[1], P(0, 0, 0) == P(0, 0, 0), seen.has_key(kept[4]))\n"
    "def meets(x, y, r):\n"
    "\ta = P(9, 9, 9)\n"
    "\tb = P(9, 9, 9)\n"
    "\tn = App.TGGeomUtils_LineSphereIntersection(P(x, 0, 0), P(10, 0, 0), P(5, y, 0), r, a, b)\n"
    "\treturn (n, a.x, b.x)\n"
    "class Has:\n"
    "\tdef __init__(self):\n"
    "\t\tself.own = [1]\n"
    "\tdef answer(self):\n"
    "\t\treturn 42\n"
    "def anywhere():\n"
    "\tp = App.TGPoint3_GetRandomUnitVector()\n"
    "\tq = App.TGPoint3_GetRandomUnitVector()\n"
    "\treturn (p.Length(), p.x == q.x)\n"
    "def wrong(which):\n"
    "\tif which == 0:\n"
    "\t\tP(0, 0, 0).Add(3)\n"
    "\tif which == 1:\n"
    "\t\tP(0, 0, 0).MultMatrixLeft(P(0, 0, 0))\n"
    "\tif which == 2:\n"
    "\t\tApp.TGMatrix3().GetRow(3)\n"
    "\tif which == 3:\n"
    "\t\tApp.TGGeomUtils_LineSphereIntersection(P(0, 0, 0))\n"
    "\tApp.TGMatrix3().Set()\n";

static py_val app_attr(py_vm *vm, py_val self, const char *name) { (void)self; return bc_script_math(vm, name); }
static const py_type APP = { "App", app_attr };

static char *read_file(void *ctx, const char *path, size_t *len, u32 *when)
{
    (void)ctx;
    if (strcmp(path, "maths.py")) return NULL;
    char *text = malloc(sizeof(SOURCE));
    if (text) memcpy(text, SOURCE, sizeof(SOURCE));
    *len = sizeof(SOURCE) - 1;
    *when = 1;
    return text;
}
static char *no_list(void *ctx, const char *path) { (void)ctx; (void)path; return NULL; }
static void say(void *ctx, const char *line) { (void)ctx; printf("%s\n", line); }

static py_vm *g_vm;
static py_val g_got;

static bool run(const char *name, const py_val *arg, int n)
{
    py_val m, f;
    const bool ok = py_import(g_vm, "maths", &m) && py_get(g_vm, m, name, &f) && py_call(g_vm, f, arg, n, &g_got);
    if (!ok) printf("\n    %s ", py_error(g_vm));
    else py_keep(g_vm, "got", g_got);
    return ok;
}
static bool gives(const double *want, int n)
{
    bool same = py_len(g_got) == n;
    for (int i = 0; i < n; i++) {
        const double v = py_number(py_at(g_got, i), 1e9);
        if (!(fabs(v - want[i]) < 1e-5)) {
            printf("\n    %d: %g, not %g ", i, v, want[i]);
            same = false;
        }
    }
    return same;
}
#define GIVES(name, ...) do { const double want[] = { __VA_ARGS__ }; ASSERT(run(name, NULL, 0)); \
                              ASSERT(gives(want, (int)(sizeof(want) / sizeof(want[0])))); } while (0)

TEST(points)
{
    GIVES("sums", 1, 2, 2.5, 12.5, 5, 25);
    GIVES("unit", 5, 0.6, 0.8, 0, 0);
    GIVES("products", 0, 0, 6, 0, 0, 1);
    GIVES("parts", 0, 4, 0, 3, 0, 5);
}

/* A quarter about what is up: the game's matrix takes right to behind, not to ahead. */
TEST(turns_are_the_games)
{
    GIVES("turned", 0, -1, 0, 0, 1, 0, 1, 0, 0);
}

TEST(a_ships_turn_takes_its_directions_into_the_world)
{
    /* It heads for +x, with up up: its right is -y. */
    const py_val m = bc_script_turn(g_vm, (bc_vec3_t){ 1, 0, 0 }, (bc_vec3_t){ 0, 0, 1 });
    const double want[] = { 1, 0, 0,  0, 5, 0,  0, 0, 1,  -1, 0, 0 };
    py_keep(g_vm, "m", m);
    ASSERT(run("from_ship", &m, 1) && gives(want, 12));
}

TEST(a_thousand_are_kept_and_each_is_itself)
{
    GIVES("many", 499500, 1, 0, 0);
}

/* Ties, and who has what: a box is tied to an instance that has it. */
static int g_lost;
static py_val g_boxes[2];
static py_val box_attr(py_vm *vm, py_val self, const char *name)
{
    (void)vm; (void)self; (void)name;
    return (py_val){ .kind = PY_NULL };
}
static const py_type BOX = { "Box", box_attr };
static void boxes_held(py_vm *vm) { py_hold(vm, g_boxes[0]); }
static void box_gone(py_val v) { if (py_data(v, &BOX)) g_lost++; }

TEST(what_is_held_stays_and_what_goes_is_told)
{
    const int number = 7;
    py_val module, class_of, one, other, v;
    ASSERT(py_import(g_vm, "maths", &module) && py_get(g_vm, module, "Has", &class_of));
    ASSERT(py_call(g_vm, class_of, NULL, 0, &one));
    py_keep(g_vm, "one", one);
    ASSERT(py_call(g_vm, class_of, NULL, 0, &other));
    py_watch(g_vm, boxes_held, box_gone);
    for (int i = 0; i < 2; i++) g_boxes[i] = py_host_data(g_vm, &BOX, &number, sizeof(number));
    py_tie(g_boxes[0], other);
    py_keep(g_vm, "one", (py_val){ .kind = PY_NULL });
    py_settle(g_vm);                                /* tidies up */
    ASSERT_EQ_INT(g_lost, 1);
    ASSERT(py_same(py_tied(g_boxes[0]), other) && !py_same(one, other));
    ASSERT(py_there(g_vm, other, "answer", &v) && py_call(g_vm, v, NULL, 0, &v) && py_number(v, 0) == 42);
    ASSERT(py_there(g_vm, other, "own", &v) && py_has(other, v) && !py_has(other, g_boxes[0]));
    ASSERT(!py_there(g_vm, other, "nothing", &v) && !py_there(g_vm, module, "Has", &v));
    g_boxes[0] = py_none();
    py_settle(g_vm);
    ASSERT_EQ_INT(g_lost, 2);
    py_watch(g_vm, NULL, NULL);
}

TEST(a_way_meets_a_ball)
{
    const struct { double x, y, r, times, a, b; } CASE[] = {
        { 0, 0, 2, 2, 3, 7 }, { 0, 3, 2, 0, 9, 9 }, { 4, 0, 2, 1, 7, 9 }, { -5, 0, 2, 1, 3, 9 },
        { 20, 0, 2, 0, 9, 9 },
    };
    for (size_t i = 0; i < sizeof(CASE) / sizeof(CASE[0]); i++) {
        const py_val arg[3] = { py_float(CASE[i].x), py_float(CASE[i].y), py_float(CASE[i].r) };
        const double want[3] = { CASE[i].times, CASE[i].a, CASE[i].b };
        ASSERT(run("meets", arg, 3) && gives(want, 3));
    }
}

TEST(any_direction_is_one_long)
{
    GIVES("anywhere", 1, 0);
}

TEST(what_is_wrong_is_the_scripts_error)
{
    for (int i = 0; i < 5; i++) {
        const py_val which = py_int(i);
        py_val m, f, got;
        ASSERT(py_import(g_vm, "maths", &m) && py_get(g_vm, m, "wrong", &f));
        ASSERT(!py_call(g_vm, f, &which, 1, &got) && strstr(py_error(g_vm), i == 2 ? "IndexError" : "TypeError"));
    }
}

TEST_MAIN_BEGIN()
    const py_host host = { .read = read_file, .list = no_list, .say = say };
    g_vm = py_new(&host);
    g_vm->compile = pyi_compile;
    py_keep(g_vm, "app", py_module(g_vm, "App", &APP));
    RUN(points);
    RUN(turns_are_the_games);
    RUN(a_ships_turn_takes_its_directions_into_the_world);
    RUN(a_thousand_are_kept_and_each_is_itself);
    RUN(what_is_held_stays_and_what_goes_is_told);
    RUN(a_way_meets_a_ball);
    RUN(any_direction_is_one_long);
    RUN(what_is_wrong_is_the_scripts_error);
    py_free(g_vm);
TEST_MAIN_END()
