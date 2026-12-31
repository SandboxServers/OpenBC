#include "server_script_math.h"

#include "openbc/movement.h"

#include <math.h>
#include <string.h>

#define FN(name) static py_val name(py_vm *vm, py_val self, const py_val *arg, int n)
#define IDLE (void)vm; (void)self; (void)arg; (void)n
#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

typedef struct { const char *name; py_fn fn; } entry;
typedef struct { f32 at[3][3]; } matrix;            /* by row and column */

static const py_type POINT_TYPE, MATRIX_TYPE;

static py_val none_such(void) { return (py_val){ .kind = PY_NULL }; }
static py_val find(py_vm *vm, const entry *list, size_t count, const char *name, py_val self)
{
    for (size_t i = 0; i < count; i++)
        if (!strcmp(list[i].name, name)) return py_native_named(vm, list[i].name, list[i].fn, self);
    return none_such();
}
static f32 real(const py_val *arg, int n, int i)
{
    const double v = i < n ? py_number(arg[i], 0.0) : 0.0;
    return v > -1e30 && v < 1e30 ? (f32)v : 0.0f;
}

py_val bc_script_point(py_vm *vm, bc_vec3_t v) { return py_host_data(vm, &POINT_TYPE, &v, sizeof(v)); }
bc_vec3_t *bc_script_point_of(py_val v) { return py_data(v, &POINT_TYPE); }

/* The one a call is about, and the one it is given */
#define ME bc_vec3_t *p = py_data(self, &POINT_TYPE); IDLE; \
    if (!p) return py_raise(vm, "TypeError", "not a point")
#define ME_AND_OTHER ME; const bc_vec3_t *o = n ? py_data(arg[0], &POINT_TYPE) : NULL; \
    if (!o) return py_raise(vm, "TypeError", "another point")

FN(new_point) { IDLE; return bc_script_point(vm, (bc_vec3_t){ 0.0f, 0.0f, 0.0f }); }
FN(set_xyz) { ME; *p = (bc_vec3_t){ real(arg, n, 0), real(arg, n, 1), real(arg, n, 2) }; return py_none(); }
FN(set) { ME_AND_OTHER; *p = *o; return py_none(); }
FN(add) { ME_AND_OTHER; *p = bc_vec3_add(*p, *o); return py_none(); }
FN(subtract) { ME_AND_OTHER; *p = bc_vec3_sub(*p, *o); return py_none(); }
FN(scale) { ME; *p = bc_vec3_scale(*p, real(arg, n, 0)); return py_none(); }
FN(get_x) { ME; return py_float(p->x); }
FN(get_y) { ME; return py_float(p->y); }
FN(get_z) { ME; return py_float(p->z); }
FN(set_x) { ME; p->x = real(arg, n, 0); return py_none(); }
FN(set_y) { ME; p->y = real(arg, n, 0); return py_none(); }
FN(set_z) { ME; p->z = real(arg, n, 0); return py_none(); }
FN(length) { ME; return py_float(bc_vec3_len(*p)); }
FN(square) { ME; return py_float(bc_vec3_dot(*p, *p)); }
FN(dot) { ME_AND_OTHER; return py_float(bc_vec3_dot(*p, *o)); }
FN(cross) { ME_AND_OTHER; return bc_script_point(vm, bc_vec3_cross(*p, *o)); }
FN(unit_cross) { ME_AND_OTHER; return bc_script_point(vm, bc_vec3_normalize(bc_vec3_cross(*p, *o))); }
FN(unitize)                                         /* and says how long it was */
{
    ME;
    const f32 was = bc_vec3_len(*p);
    *p = bc_vec3_normalize(*p);
    return py_float(was);
}
/* What of it goes along another, and what of it across */
static bc_vec3_t along(bc_vec3_t v, bc_vec3_t dir)
{
    const f32 square_of = bc_vec3_dot(dir, dir);
    return square_of != 0.0f ? bc_vec3_scale(dir, bc_vec3_dot(v, dir) / square_of)
                             : (bc_vec3_t){ 0.0f, 0.0f, 0.0f };
}
FN(aligned) { ME_AND_OTHER; return bc_script_point(vm, along(*p, *o)); }
FN(across) { ME_AND_OTHER; return bc_script_point(vm, bc_vec3_sub(*p, along(*p, *o))); }

static bc_vec3_t row_of(const matrix *m, int i) { return (bc_vec3_t){ m->at[i][0], m->at[i][1], m->at[i][2] }; }
static bc_vec3_t column_of(const matrix *m, int i) { return (bc_vec3_t){ m->at[0][i], m->at[1][i], m->at[2][i] }; }

FN(times_matrix)
{
    ME;
    const matrix *m = n ? py_data(arg[0], &MATRIX_TYPE) : NULL;
    if (!m) return py_raise(vm, "TypeError", "a matrix");
    *p = (bc_vec3_t){ bc_vec3_dot(*p, column_of(m, 0)), bc_vec3_dot(*p, column_of(m, 1)),
                      bc_vec3_dot(*p, column_of(m, 2)) };
    return py_none();
}
FN(matrix_times)
{
    ME;
    const matrix *m = n ? py_data(arg[0], &MATRIX_TYPE) : NULL;
    if (!m) return py_raise(vm, "TypeError", "a matrix");
    *p = (bc_vec3_t){ bc_vec3_dot(row_of(m, 0), *p), bc_vec3_dot(row_of(m, 1), *p),
                      bc_vec3_dot(row_of(m, 2), *p) };
    return py_none();
}

static py_val point_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "SetXYZ", set_xyz }, { "Set", set }, { "Add", add }, { "Subtract", subtract },
        { "Scale", scale }, { "GetX", get_x }, { "GetY", get_y }, { "GetZ", get_z },
        { "SetX", set_x }, { "SetY", set_y }, { "SetZ", set_z }, { "Length", length },
        { "SqrLength", square }, { "Dot", dot }, { "Cross", cross }, { "UnitCross", unit_cross },
        { "Unitize", unitize }, { "GetAlignedComponent", aligned },
        { "GetPerpendicularComponent", across }, { "MultMatrix", times_matrix },
        { "MultMatrixLeft", matrix_times },
    };
    const bc_vec3_t *p = py_data(self, &POINT_TYPE);
    if (p && name[0] >= 'x' && name[0] <= 'z' && !name[1])
        return py_float(name[0] == 'x' ? p->x : name[0] == 'y' ? p->y : p->z);
    return find(vm, LIST, COUNT(LIST), name, self);
}
static const py_type POINT_TYPE = { "TGPoint3", point_attr };

/* --- matrices --- */

static py_val a_matrix(py_vm *vm, const matrix *m) { return py_host_data(vm, &MATRIX_TYPE, m, sizeof(*m)); }

#define MATRIX matrix *m = py_data(self, &MATRIX_TYPE); IDLE; \
    if (!m) return py_raise(vm, "TypeError", "not a matrix")

FN(new_matrix)
{
    static const matrix NOTHING;
    IDLE;
    return a_matrix(vm, &NOTHING);
}
FN(identity)
{
    MATRIX;
    *m = (matrix){ { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } } };
    return py_none();
}
/* The game's turns go the other way round than the right hand does, for a point on the right. */
static void rotation(matrix *m, f32 angle, bc_vec3_t a)
{
    const f32 c = cosf(angle), s = sinf(angle), rest = 1.0f - c;
    m->at[0][0] = a.x * a.x * rest + c;
    m->at[0][1] = a.x * a.y * rest + a.z * s;
    m->at[0][2] = a.x * a.z * rest - a.y * s;
    m->at[1][0] = a.x * a.y * rest - a.z * s;
    m->at[1][1] = a.y * a.y * rest + c;
    m->at[1][2] = a.y * a.z * rest + a.x * s;
    m->at[2][0] = a.x * a.z * rest + a.y * s;
    m->at[2][1] = a.y * a.z * rest - a.x * s;
    m->at[2][2] = a.z * a.z * rest + c;
}
FN(make_rotation)                                   /* the axis as a point or as three numbers */
{
    MATRIX;
    const bc_vec3_t *axis = n > 1 ? py_data(arg[1], &POINT_TYPE) : NULL;
    if (!axis && n != 4) return py_raise(vm, "TypeError", "an angle and an axis");
    rotation(m, real(arg, n, 0),
             axis ? *axis : (bc_vec3_t){ real(arg, n, 1), real(arg, n, 2), real(arg, n, 3) });
    return py_none();
}
FN(about_x) { MATRIX; rotation(m, real(arg, n, 0), (bc_vec3_t){ 1.0f, 0.0f, 0.0f }); return py_none(); }
FN(about_y) { MATRIX; rotation(m, real(arg, n, 0), (bc_vec3_t){ 0.0f, 1.0f, 0.0f }); return py_none(); }
FN(about_z) { MATRIX; rotation(m, real(arg, n, 0), (bc_vec3_t){ 0.0f, 0.0f, 1.0f }); return py_none(); }
FN(transpose)                                       /* of a turn also what undoes it */
{
    MATRIX;
    matrix t;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) t.at[i][k] = m->at[k][i];
    return a_matrix(vm, &t);
}
FN(copy_matrix)
{
    MATRIX;
    const matrix *o = n ? py_data(arg[0], &MATRIX_TYPE) : NULL;
    if (!o) return py_raise(vm, "TypeError", "another matrix");
    *m = *o;
    return py_none();
}
FN(times)
{
    MATRIX;
    const matrix *o = n ? py_data(arg[0], &MATRIX_TYPE) : NULL;
    if (!o) return py_raise(vm, "TypeError", "another matrix");
    matrix t;
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 3; k++) t.at[i][k] = bc_vec3_dot(row_of(m, i), column_of(o, k));
    return a_matrix(vm, &t);
}
static bool which(const py_val *arg, int n, int *i)
{
    *i = n ? (int)real(arg, n, 0) : -1;
    return *i >= 0 && *i < 3;
}
FN(get_row) { MATRIX; int i; return which(arg, n, &i) ? bc_script_point(vm, row_of(m, i)) : py_raise(vm, "IndexError", "a row"); }
FN(get_column) { MATRIX; int i; return which(arg, n, &i) ? bc_script_point(vm, column_of(m, i)) : py_raise(vm, "IndexError", "a column"); }

static py_val matrix_attr(py_vm *vm, py_val self, const char *name)
{
    static const entry LIST[] = {
        { "MakeRotation", make_rotation }, { "MakeXRotation", about_x }, { "MakeYRotation", about_y },
        { "MakeZRotation", about_z }, { "MakeIdentity", identity }, { "Transpose", transpose },
        { "Set", copy_matrix }, { "MultMatrix", times }, { "GetRow", get_row }, { "GetCol", get_column },
    };
    return find(vm, LIST, COUNT(LIST), name, self);
}
static const py_type MATRIX_TYPE = { "TGMatrix3", matrix_attr };

py_val bc_script_turn(py_vm *vm, bc_vec3_t fwd, bc_vec3_t up)
{
    const bc_vec3_t right = bc_vec3_cross(fwd, up);
    const matrix m = { { { right.x, fwd.x, up.x }, { right.y, fwd.y, up.y }, { right.z, fwd.z, up.z } } };
    return a_matrix(vm, &m);
}

/* --- App --- */

FN(ahead)    { IDLE; return bc_script_point(vm, (bc_vec3_t){ 0.0f, 1.0f, 0.0f }); }
FN(backward) { IDLE; return bc_script_point(vm, (bc_vec3_t){ 0.0f, -1.0f, 0.0f }); }
FN(upward)   { IDLE; return bc_script_point(vm, (bc_vec3_t){ 0.0f, 0.0f, 1.0f }); }
FN(downward) { IDLE; return bc_script_point(vm, (bc_vec3_t){ 0.0f, 0.0f, -1.0f }); }
FN(to_right) { IDLE; return bc_script_point(vm, (bc_vec3_t){ 1.0f, 0.0f, 0.0f }); }
FN(to_left)  { IDLE; return bc_script_point(vm, (bc_vec3_t){ -1.0f, 0.0f, 0.0f }); }

/* Dice of these scripts' own: nothing else rolls them. */
static f32 dice(void)
{
    static u32 state = 20011231u;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return (f32)(state >> 8) / 8388608.0f - 1.0f;   /* -1 to 1 */
}
FN(any_direction)                                   /* corners come up more often, as there */
{
    IDLE;
    bc_vec3_t v;
    do {
        v = bc_vec3_normalize((bc_vec3_t){ dice(), dice(), dice() });
    } while (bc_vec3_dot(v, v) < 0.5f);
    return bc_script_point(vm, v);
}

/* Where a way (from a point, as long as its direction) meets a ball: how often, and there. */
FN(line_and_ball)
{
    IDLE;
    bc_vec3_t *v[6] = { 0 };
    for (int i = 0; i < 6 && i < n; i++) v[i] = i == 3 ? NULL : py_data(arg[i], &POINT_TYPE);
    if (n < 6 || !v[0] || !v[1] || !v[2] || !v[4] || !v[5])
        return py_raise(vm, "TypeError", "from, direction, centre, radius, near, far");
    const bc_vec3_t from = *v[0], way = *v[1], to = bc_vec3_sub(*v[2], from);
    const f32 radius = real(arg, n, 3), a = bc_vec3_dot(way, way), b = 2.0f * bc_vec3_dot(way, to);
    const f32 root = b * b - 4.0f * a * (bc_vec3_dot(to, to) - radius * radius);
    if (a == 0.0f || root < 0.0f) return py_int(0);
    const f32 near_at = (b - sqrtf(root)) / (2.0f * a), far_at = (b + sqrtf(root)) / (2.0f * a);
    const bool near_on = near_at >= 0.0f && near_at <= 1.0f, far_on = far_at >= 0.0f && far_at <= 1.0f;
    if (near_on || far_on) *v[4] = bc_vec3_add(from, bc_vec3_scale(way, near_on ? near_at : far_at));
    if (near_on && far_on) *v[5] = bc_vec3_add(from, bc_vec3_scale(way, far_at));
    return py_int(near_on + far_on);
}

py_val bc_script_math(py_vm *vm, const char *name)
{
    static const entry LIST[] = {
        { "TGPoint3", new_point }, { "TGMatrix3", new_matrix },
        { "TGPoint3_GetModelForward", ahead }, { "TGPoint3_GetModelBackward", backward },
        { "TGPoint3_GetModelUp", upward }, { "TGPoint3_GetModelDown", downward },
        { "TGPoint3_GetModelRight", to_right }, { "TGPoint3_GetModelLeft", to_left },
        { "TGPoint3_GetRandomUnitVector", any_direction },
        { "TGGeomUtils_LineSphereIntersection", line_and_ball },
    };
    static const struct { const char *name; double value; } NUMBERS[] = {
        { "PI", 3.14159265358979 }, { "HALF_PI", 1.5707963267949 }, { "TWO_PI", 6.28318530717959 },
    };
    for (size_t i = 0; i < COUNT(NUMBERS); i++)
        if (!strcmp(NUMBERS[i].name, name)) return py_float(NUMBERS[i].value);
    return find(vm, LIST, COUNT(LIST), name, py_none());
}
