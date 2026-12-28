#include "openbc/hull.h"
#include "openbc/movement.h"
#include <math.h>

/* The bubble reaches the corners of a box, had it that shape: sqrt(3) times half. */
#define BUBBLE 1.7320508f

/* Steps of a trace, as a part of the smallest side of a cell */
#define STEP   0.5f

static f32 axis(bc_vec3_t v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }

/* The number of the cell a point is in, or -1 outside the box. */
static int cell_at(const bc_hull_shape_t *h, bc_vec3_t p)
{
    int cell[3];
    for (int i = 0; i < 3; i++) {
        f32 low = axis(h->low, i), size = axis(h->high, i) - low;
        f32 at = (axis(p, i) - low) / size * (f32)h->cells[i];
        if (!(at >= 0.0f) || at >= (f32)h->cells[i]) return -1;
        cell[i] = (int)at;
    }
    return (cell[2] * h->cells[1] + cell[1]) * h->cells[0] + cell[0];
}

static bool filled(const bc_hull_shape_t *h, int cell)
{
    return cell >= 0 && ((h->filled[cell / 8] >> (cell % 8)) & 1);
}

static bc_vec3_t cell_size(const bc_hull_shape_t *h)
{
    return (bc_vec3_t){ (h->high.x - h->low.x) / (f32)h->cells[0],
                        (h->high.y - h->low.y) / (f32)h->cells[1],
                        (h->high.z - h->low.z) / (f32)h->cells[2] };
}

static void cell_place(const bc_hull_shape_t *h, int cell, int at[3])
{
    at[0] = cell % h->cells[0];
    at[1] = cell / h->cells[0] % h->cells[1];
    at[2] = cell / h->cells[0] / h->cells[1];
}

/* Does the hull pass through the cell some way off from this one? */
static bool filled_near(const bc_hull_shape_t *h, const int at[3], int x, int y, int z)
{
    x += at[0];
    y += at[1];
    z += at[2];
    return x >= 0 && y >= 0 && z >= 0 && x < h->cells[0] && y < h->cells[1] &&
           z < h->cells[2] && filled(h, (z * h->cells[1] + y) * h->cells[0] + x);
}

/* The survey missed a cell here and there, mostly along the middle of the ships. One
 * between two cells of the hull is taken for a part of it. */
static bool filled_or_gap(const bc_hull_shape_t *h, int cell)
{
    if (cell < 0 || filled(h, cell)) return cell >= 0;
    int at[3];
    cell_place(h, cell, at);
    for (int i = 14; i < 27; i++) {             /* one of each two opposite ways */
        int x = i % 3 - 1, y = i / 3 % 3 - 1, z = i / 9 - 1;
        if (filled_near(h, at, x, y, z) && filled_near(h, at, -x, -y, -z)) return true;
    }
    return false;
}

/* Cut a stretch of a line down to the part of it that is within a box. */
static bool clip(bc_vec3_t box_low, bc_vec3_t box_high, bc_vec3_t from, bc_vec3_t way,
                 f32 *first, f32 *last)
{
    for (int i = 0; i < 3; i++) {
        f32 at = axis(from, i), d = axis(way, i);
        f32 low = axis(box_low, i), high = axis(box_high, i);
        if (fabsf(d) < 1e-9f) {
            if (at < low || at > high) return false;
            continue;
        }
        f32 a = (low - at) / d, b = (high - at) / d;
        if (a > b) { f32 t = a; a = b; b = t; }
        if (a > *first) *first = a;
        if (b < *last) *last = b;
    }
    return *first <= *last;
}

/* The plane that fits the cells of the hull around one best, through *middle. */
static bool fit_plane(const bc_hull_shape_t *h, int cell, bc_vec3_t *middle,
                      bc_vec3_t *normal)
{
    enum { AROUND = 2 };
    bc_vec3_t size = cell_size(h), found[125], sum = { 0.0f, 0.0f, 0.0f };
    int at[3], n = 0;
    cell_place(h, cell, at);
    for (int z = -AROUND; z <= AROUND; z++)
        for (int y = -AROUND; y <= AROUND; y++)
            for (int x = -AROUND; x <= AROUND; x++) {
                if (!filled_near(h, at, x, y, z)) continue;
                found[n] = (bc_vec3_t){ h->low.x + size.x * ((f32)(at[0] + x) + 0.5f),
                                        h->low.y + size.y * ((f32)(at[1] + y) + 0.5f),
                                        h->low.z + size.z * ((f32)(at[2] + z) + 0.5f) };
                sum = bc_vec3_add(sum, found[n++]);
            }
    if (n < 4) return false;
    *middle = bc_vec3_scale(sum, 1.0f / (f32)n);

    f32 xx = 0, yy = 0, zz = 0, xy = 0, xz = 0, yz = 0;
    for (int i = 0; i < n; i++) {
        bc_vec3_t d = bc_vec3_sub(found[i], *middle);
        xx += d.x * d.x;
        yy += d.y * d.y;
        zz += d.z * d.z;
        xy += d.x * d.y;
        xz += d.x * d.z;
        yz += d.y * d.z;
    }
    /* Least squares along the axis the plane faces most */
    f32 dx = yy * zz - yz * yz, dy = xx * zz - xz * xz, dz = xx * yy - xy * xy;
    bc_vec3_t across;
    if (dx >= dy && dx >= dz)
        across = (bc_vec3_t){ dx, xz * yz - xy * zz, xy * yz - xz * yy };
    else if (dy >= dz)
        across = (bc_vec3_t){ xz * yz - xy * zz, dy, xy * xz - yz * xx };
    else
        across = (bc_vec3_t){ xy * yz - xz * yy, xy * xz - yz * xx, dz };
    if (!(bc_vec3_len(across) > 0.0f)) return false;
    *normal = bc_vec3_normalize(across);
    return true;
}

/* Where a line meets the hull that passes through a cell. A shot along the hull goes
 * through many of its cells before it gets there, so the cells around count too:
 * without them, the middle of the way through this one has to do. */
static f32 meets_hull(const bc_hull_shape_t *h, int cell, bc_vec3_t from, bc_vec3_t way,
                      f32 fallback)
{
    int at[3];
    cell_place(h, cell, at);
    bc_vec3_t size = cell_size(h), middle, normal;
    bc_vec3_t low = { h->low.x + size.x * (f32)at[0], h->low.y + size.y * (f32)at[1],
                      h->low.z + size.z * (f32)at[2] };
    if (fit_plane(h, cell, &middle, &normal)) {
        f32 toward = bc_vec3_dot(way, normal);
        f32 t = bc_vec3_dot(bc_vec3_sub(middle, from), normal) / toward;
        bc_vec3_t around = bc_vec3_scale(size, 2.0f), first = bc_vec3_sub(low, around);
        bc_vec3_t last = bc_vec3_add(bc_vec3_add(low, size), around);
        f32 in = -1e9f, out = 1e9f;
        if (fabsf(toward) > 1e-9f && clip(first, last, from, way, &in, &out) &&
            t >= in && t <= out) return t;
    }
    f32 in = -1e9f, out = 1e9f;
    if (!clip(low, bc_vec3_add(low, size), from, way, &in, &out)) return fallback;
    return (in + out) * 0.5f;
}

/* Where a line that comes to a cell of the hull meets the hull. On its way along a flat
 * hull it goes through a stretch of such cells, and the plane through the first ones only
 * tells roughly in which of them: look again from there until it stays in one. */
static f32 follow_hull(const bc_hull_shape_t *h, int cell, bc_vec3_t from, bc_vec3_t way,
                       f32 first, f32 step)
{
    enum { TRIES = 6 };
    f32 last = first, met = first;
    while (last + step <= 1.0f && last + step > last &&
           filled_or_gap(h, cell_at(h, bc_vec3_add(from, bc_vec3_scale(way, last + step)))))
        last += step;
    for (int i = 0; i < TRIES; i++) {
        met = meets_hull(h, cell, from, way, first);
        if (cell_at(h, bc_vec3_add(from, bc_vec3_scale(way, met))) == cell) break;
        met = fminf(fmaxf(met, first), last);
        int next = cell_at(h, bc_vec3_add(from, bc_vec3_scale(way, met)));
        if (next < 0 || next == cell) break;
        cell = next;
    }
    return met;
}

/* The first point of the hull on a line, as a part of the line. */
static bool trace(const bc_hull_shape_t *h, bc_vec3_t from, bc_vec3_t way, bool fill_gaps,
                  f32 *at)
{
    f32 len = bc_vec3_len(way), first = 0.0f, last = 1.0f;
    if (!h->known || !(len > 0.0f) ||
        !clip(h->low, h->high, from, way, &first, &last)) return false;

    bc_vec3_t size = cell_size(h);
    f32 step = fminf(size.x, fminf(size.y, size.z)) * STEP / len;
    for (f32 t = first; ; t += step) {
        if (t > last) t = last;
        int cell = cell_at(h, bc_vec3_add(from, bc_vec3_scale(way, t)));
        if (fill_gaps ? filled_or_gap(h, cell) : filled(h, cell)) {
            *at = follow_hull(h, cell, from, way, t, step);
            return true;
        }
        if (t >= last || t + step <= t) return false;
    }
}

bool bc_hull_trace(const bc_ship_class_t *cls, bc_vec3_t from, bc_vec3_t to,
                   bc_vec3_t *point)
{
    bc_vec3_t way = bc_vec3_sub(to, from);
    f32 t;
    if (!trace(&cls->hull, from, way, false, &t)) return false;
    *point = bc_vec3_add(from, bc_vec3_scale(way, t));
    return true;
}

/* Is a point within the hull? The shape has holes, so it is asked whether the hull is
 * in the way nearly everywhere one looks from there. The systems of the stock ships
 * see it in 9 of 10 directions and more, or in 5 of 6 and fewer. */
static bool within_hull(const bc_hull_shape_t *h, bc_vec3_t p)
{
    enum { LOOKS = 100, ENOUGH = 87 };
    int cell = cell_at(h, p);
    if (cell < 0) return false;
    if (filled_or_gap(h, cell)) return true;
    f32 far = bc_vec3_dist(h->low, h->high);
    int blocked = 0;
    f32 at;
    for (int i = 0; i < LOOKS; i++) {           /* spread evenly over a ball */
        f32 up = 1.0f - (f32)(2 * i + 1) / (f32)LOOKS, turn = (f32)i * 2.3999632f;
        f32 flat = sqrtf(1.0f - up * up);
        bc_vec3_t way = { flat * cosf(turn) * far, flat * sinf(turn) * far, up * far };
        if (trace(h, p, way, true, &at)) blocked++;
    }
    return blocked >= ENOUGH;
}

/* The original looks this far, and goes this much past the hull it finds. */
#define INWARD      10.0f
#define PAST_HULL   0.05f

/* A way that runs along the hull, or through a hole in the survey, is not to be
 * trusted: a cell to one side, or on the other half of the ship, it ends elsewhere. */
#define SETTLED     0.2f

/* How far along a system's way inward the hull is; false if that is not certain. */
static bool hull_inward(const bc_hull_shape_t *h, bc_vec3_t from, f32 off, f32 *found)
{
    bc_vec3_t size = cell_size(h);
    f32 least = 1.0f, most = 0.0f;
    for (int i = 0; i < 14; i++) {              /* a cell off to each side, and back */
        bc_vec3_t at = from;
        f32 side = i % 2 ? 1.0f : -1.0f, t;
        if (i / 4 == 0) at.x += side * size.x;
        if (i / 4 == 1) at.y += side * size.y;
        if (i / 4 == 2) at.z += side * size.z;
        bc_vec3_t inward = bc_vec3_scale(from, -INWARD / off);
        if (i / 2 % 2) {
            at.x = -at.x;
            inward.x = -inward.x;
        }
        if (!trace(h, at, inward, true, &t)) return false;
        least = fminf(least, t);
        most = fmaxf(most, t);
    }
    return (most - least) * INWARD <= SETTLED &&
           trace(h, from, bc_vec3_scale(from, -INWARD / off), true, found);
}

static void place_system(const bc_hull_shape_t *h, bc_subsystem_def_t *ss)
{
    f32 off = bc_vec3_len(ss->position), t;
    bc_vec3_t other_side = { -ss->position.x, ss->position.y, ss->position.z };
    if (ss->damage_point_known) return;
    ss->damage_point = ss->position;
    if (!ss->is_targetable || !(off > 0.0f) || within_hull(h, ss->position) ||
        within_hull(h, other_side) || !hull_inward(h, ss->position, off, &t)) return;
    ss->damage_point = bc_vec3_add(ss->position,
        bc_vec3_scale(ss->position, -(fmaxf(t, 0.0f) * INWARD + PAST_HULL) / off));
}

void bc_hull_place_systems(bc_ship_class_t *cls)
{
    if (!cls->hull.known) return;
    for (int i = 0; i < cls->subsystem_count; i++)
        place_system(&cls->hull, &cls->subsystems[i]);
    for (int i = 0; i < cls->engine_count; i++)
        place_system(&cls->hull, &cls->engines[i]);
}

static bc_vec3_t bubble_centre(const bc_hull_shape_t *h)
{
    return bc_vec3_scale(bc_vec3_add(h->low, h->high), 0.5f);
}

/* A point in the frame in which the bubble is a ball of size 1. */
static bc_vec3_t in_bubble(const bc_hull_shape_t *h, bc_vec3_t p)
{
    bc_vec3_t v = bc_vec3_sub(p, bubble_centre(h));
    v.x /= (h->high.x - h->low.x) * 0.5f * BUBBLE;
    v.y /= (h->high.y - h->low.y) * 0.5f * BUBBLE;
    v.z /= (h->high.z - h->low.z) * 0.5f * BUBBLE;
    return v;
}

bool bc_shield_encloses(const bc_ship_class_t *cls, bc_vec3_t point)
{
    bc_vec3_t v = in_bubble(&cls->hull, point);
    return cls->hull.known && bc_vec3_dot(v, v) <= 1.0f;
}

int bc_shield_trace(const bc_ship_class_t *cls, bc_vec3_t from, bc_vec3_t to,
                    bc_vec3_t *point)
{
    if (!cls->hull.known) return -1;
    bc_vec3_t a = in_bubble(&cls->hull, from);
    bc_vec3_t d = bc_vec3_sub(in_bubble(&cls->hull, to), a);
    f32 dd = bc_vec3_dot(d, d), ad = bc_vec3_dot(a, d), c = bc_vec3_dot(a, a) - 1.0f;
    f32 root = ad * ad - dd * c;
    if (!(dd > 0.0f) || root < 0.0f) return -1;
    root = sqrtf(root);
    f32 t = c > 0.0f ? (-ad - root) / dd : (-ad + root) / dd;
    if (t < 0.0f || t > 1.0f) return -1;

    if (point) *point = bc_vec3_add(from, bc_vec3_scale(bc_vec3_sub(to, from), t));
    return bc_shield_side(bc_vec3_add(a, bc_vec3_scale(d, t)));
}

int bc_shield_side(bc_vec3_t v)
{
    f32 ax = fabsf(v.x), ay = fabsf(v.y), az = fabsf(v.z);
    if (ay >= ax && ay >= az) return v.y > 0.0f ? BC_SHIELD_FRONT : BC_SHIELD_REAR;
    if (az >= ax) return v.z > 0.0f ? BC_SHIELD_TOP : BC_SHIELD_BOTTOM;
    return v.x > 0.0f ? BC_SHIELD_RIGHT : BC_SHIELD_LEFT;
}

/* A direction as seen from a ship */
static bc_vec3_t seen_from(const bc_hull_pose_t *ship, bc_vec3_t v)
{
    return (bc_vec3_t){ bc_vec3_dot(v, bc_vec3_cross(ship->fwd, ship->up)),
                        bc_vec3_dot(v, ship->fwd), bc_vec3_dot(v, ship->up) };
}

/* The original compares boxes around handfuls of triangles, which reach a little beyond
 * the hull. With this much, a Vor'cha behind a Sovereign and an Akira behind a Galaxy
 * meet within 0.3 of where they do on the original. */
#define MARGIN 0.15f

static bool near_hull(const bc_hull_shape_t *h, bc_vec3_t p)
{
    if (filled(h, cell_at(h, p))) return true;
    for (int i = 0; i < 6; i++) {
        f32 off = i % 2 ? MARGIN : -MARGIN;
        bc_vec3_t q = { p.x + (i / 2 == 0 ? off : 0.0f), p.y + (i / 2 == 1 ? off : 0.0f),
                        p.z + (i / 2 == 2 ? off : 0.0f) };
        if (filled(h, cell_at(h, q))) return true;
    }
    return false;
}

/* The cells of one hull whose middle is in or beside a cell of the other: how many, and the sum of
 * their places, seen from the other. */
static int cells_within(const bc_hull_pose_t *a, const bc_hull_pose_t *b, bc_vec3_t *sum)
{
    const bc_hull_shape_t *h = &a->cls->hull, *in = &b->cls->hull;
    bc_vec3_t size = cell_size(h);
    bc_vec3_t right = seen_from(b, bc_vec3_cross(a->fwd, a->up));
    bc_vec3_t fwd = seen_from(b, a->fwd), up = seen_from(b, a->up);
    bc_vec3_t origin = seen_from(b, bc_vec3_sub(a->pos, b->pos));
    int count = h->cells[0] * h->cells[1] * h->cells[2], found = 0;
    for (int cell = 0; cell < count; cell++) {
        if (h->filled[cell / 8] == 0) {
            cell |= 7;
            continue;
        }
        if (!filled(h, cell)) continue;
        int at[3];
        cell_place(h, cell, at);
        bc_vec3_t p = bc_vec3_add(origin, bc_vec3_scale(
            right, h->low.x + ((f32)at[0] + 0.5f) * size.x));
        p = bc_vec3_add(p, bc_vec3_scale(fwd, h->low.y + ((f32)at[1] + 0.5f) * size.y));
        p = bc_vec3_add(p, bc_vec3_scale(up, h->low.z + ((f32)at[2] + 0.5f) * size.z));
        if (!near_hull(in, p)) continue;
        *sum = bc_vec3_add(*sum, p);
        found++;
    }
    return found;
}

/* How far the corners of a hull's box are from the ship's middle */
static f32 farthest_corner(const bc_hull_shape_t *h)
{
    return bc_vec3_len((bc_vec3_t){ fmaxf(fabsf(h->low.x), fabsf(h->high.x)),
                                    fmaxf(fabsf(h->low.y), fabsf(h->high.y)),
                                    fmaxf(fabsf(h->low.z), fabsf(h->high.z)) });
}

bool bc_hulls_touch(const bc_hull_pose_t *a, const bc_hull_pose_t *b, bc_vec3_t *point)
{
    if (!a->cls->hull.known || !b->cls->hull.known) return false;
    if (bc_vec3_dist(a->pos, b->pos) >
        farthest_corner(&a->cls->hull) + farthest_corner(&b->cls->hull)) return false;

    /* Both ways round: small cells can lie between the middles of large ones. */
    bc_vec3_t sum = { 0.0f, 0.0f, 0.0f };
    const bc_hull_pose_t *seen = b;
    int found = cells_within(a, b, &sum);
    if (found == 0) {
        seen = a;
        found = cells_within(b, a, &sum);
    }
    if (found == 0) return false;
    if (point) {
        bc_vec3_t at = bc_vec3_scale(sum, 1.0f / (f32)found);
        bc_vec3_t p = bc_vec3_scale(bc_vec3_cross(seen->fwd, seen->up), at.x);
        p = bc_vec3_add(p, bc_vec3_scale(seen->fwd, at.y));
        p = bc_vec3_add(p, bc_vec3_scale(seen->up, at.z));
        *point = bc_vec3_add(seen->pos, p);
    }
    return true;
}
