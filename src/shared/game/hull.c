#include "openbc/hull.h"
#include "openbc/movement.h"
#include <math.h>

/* The bubble reaches the corners of a box, had it that shape: sqrt(3) times half. */
#define BUBBLE 1.7320508f

/* Steps of a trace, as a part of the smallest side of a cell */
#define STEP   0.5f

static f32 axis(bc_vec3_t v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }

static bool filled(const bc_hull_shape_t *h, bc_vec3_t p)
{
    int cell[3];
    for (int i = 0; i < 3; i++) {
        f32 low = axis(h->low, i), size = axis(h->high, i) - low;
        f32 at = (axis(p, i) - low) / size * (f32)h->cells[i];
        if (!(at >= 0.0f) || at >= (f32)h->cells[i]) return false;
        cell[i] = (int)at;
    }
    int n = (cell[2] * h->cells[1] + cell[1]) * h->cells[0] + cell[0];
    return (h->filled[n / 8] >> (n % 8)) & 1;
}

/* The part of a line, from 0 to 1, that is within the box. */
static bool clip(const bc_hull_shape_t *h, bc_vec3_t from, bc_vec3_t way,
                 f32 *first, f32 *last)
{
    *first = 0.0f;
    *last = 1.0f;
    for (int i = 0; i < 3; i++) {
        f32 at = axis(from, i), d = axis(way, i);
        f32 low = axis(h->low, i), high = axis(h->high, i);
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

bool bc_hull_trace(const bc_ship_class_t *cls, bc_vec3_t from, bc_vec3_t to,
                   bc_vec3_t *point)
{
    const bc_hull_shape_t *h = &cls->hull;
    bc_vec3_t way = bc_vec3_sub(to, from);
    f32 len = bc_vec3_len(way), first, last;
    if (!h->known || !(len > 0.0f) || !clip(h, from, way, &first, &last)) return false;

    f32 step = 1e9f;
    for (int i = 0; i < 3; i++) {
        f32 side = (axis(h->high, i) - axis(h->low, i)) / (f32)h->cells[i];
        if (side < step) step = side;
    }
    step *= STEP / len;
    for (f32 t = first; ; t += step) {
        if (t > last) t = last;
        bc_vec3_t p = bc_vec3_add(from, bc_vec3_scale(way, t));
        if (filled(h, p)) { *point = p; return true; }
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
