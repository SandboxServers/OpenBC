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

/* The middle of the way of a line through a cell: the hull is somewhere in it. */
static f32 cell_middle(const bc_hull_shape_t *h, int cell, bc_vec3_t from, bc_vec3_t way,
                       f32 fallback)
{
    int x = cell % h->cells[0], y = cell / h->cells[0] % h->cells[1];
    int z = cell / h->cells[0] / h->cells[1];
    bc_vec3_t size = { (h->high.x - h->low.x) / (f32)h->cells[0],
                       (h->high.y - h->low.y) / (f32)h->cells[1],
                       (h->high.z - h->low.z) / (f32)h->cells[2] };
    bc_vec3_t low = { h->low.x + size.x * (f32)x, h->low.y + size.y * (f32)y,
                      h->low.z + size.z * (f32)z };
    f32 in = -1e9f, out = 1e9f;
    if (!clip(low, bc_vec3_add(low, size), from, way, &in, &out)) return fallback;
    return (in + out) * 0.5f;
}

bool bc_hull_trace(const bc_ship_class_t *cls, bc_vec3_t from, bc_vec3_t to,
                   bc_vec3_t *point)
{
    const bc_hull_shape_t *h = &cls->hull;
    bc_vec3_t way = bc_vec3_sub(to, from);
    f32 len = bc_vec3_len(way), first = 0.0f, last = 1.0f;
    if (!h->known || !(len > 0.0f) ||
        !clip(h->low, h->high, from, way, &first, &last)) return false;

    f32 step = 1e9f;
    for (int i = 0; i < 3; i++) {
        f32 side = (axis(h->high, i) - axis(h->low, i)) / (f32)h->cells[i];
        if (side < step) step = side;
    }
    step *= STEP / len;
    for (f32 t = first; ; t += step) {
        if (t > last) t = last;
        int cell = cell_at(h, bc_vec3_add(from, bc_vec3_scale(way, t)));
        if (filled(h, cell)) {
            t = cell_middle(h, cell, from, way, t);
            *point = bc_vec3_add(from, bc_vec3_scale(way, t));
            return true;
        }
        if (t >= last || t + step <= t) return false;
    }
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
