#include "openbc/hull_model.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* A tree of boxes over the triangles. A box has either two boxes in it, side by side in
 * the list, or a few triangles. */
#define IN_A_BOX  8u            /* triangles, at most */
#define HALVES    24            /* so deep boxes are cut in the middle, then by number */
#define DEEPEST   64            /* 24 and the 18 halvings of the most triangles are fewer */
#define ROUNDING  0.001f        /* the box in hull.json has four digits */

typedef struct {
    f32 low[3], high[3];
    u32 first;                  /* of its triangles, or the first of its two boxes */
    u32 count;                  /* of its triangles; 0: it has boxes */
} box_t;

struct bc_hull_model {
    f32  (*point)[3];
    u32  (*corner)[3];
    box_t *box;
    u32   triangles, boxes;
};

static u32 number(const u8 *p)
{
    return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

static f32 middle(const bc_hull_model_t *m, u32 t, int axis)
{
    const u32 *c = m->corner[t];
    return (m->point[c[0]][axis] + m->point[c[1]][axis] + m->point[c[2]][axis]) / 3.0f;
}

static void swap(bc_hull_model_t *m, u32 a, u32 b)
{
    u32 kept[3];
    memcpy(kept, m->corner[a], sizeof(kept));
    memcpy(m->corner[a], m->corner[b], sizeof(kept));
    memcpy(m->corner[b], kept, sizeof(kept));
}

static void measure(const bc_hull_model_t *m, box_t *b)
{
    for (int a = 0; a < 3; a++) {
        f32 low = m->point[m->corner[b->first][0]][a], high = low;
        for (u32 t = b->first; t < b->first + b->count; t++)
            for (int k = 0; k < 3; k++) {
                f32 v = m->point[m->corner[t][k]][a];
                low = fminf(low, v);
                high = fmaxf(high, v);
            }
        b->low[a] = low;
        b->high[a] = high;
    }
}

/* Puts the triangles of a box in two groups and says how many are in the first. */
static u32 part(bc_hull_model_t *m, const box_t *b, int deep)
{
    int axis = 0;
    for (int a = 1; a < 3; a++)
        if (b->high[a] - b->low[a] > b->high[axis] - b->low[axis]) axis = a;
    f32 cut = b->low[axis] + (b->high[axis] - b->low[axis]) * 0.5f;
    u32 first = b->first, end = b->first + b->count;
    if (deep < HALVES)
        for (u32 t = first; t < end; t++)
            if (middle(m, t, axis) < cut) swap(m, t, first++);
    u32 n = first - b->first;
    return n > 0 && n < b->count ? n : b->count / 2;
}

static void build(bc_hull_model_t *m)
{
    struct { u32 box; int deep; } todo[DEEPEST + 2];
    int n = 0;
    m->box[0] = (box_t){ .first = 0, .count = m->triangles };
    m->boxes = 1;
    todo[n].box = 0;
    todo[n++].deep = 0;
    while (n > 0) {
        n--;
        box_t *b = &m->box[todo[n].box];
        int deep = todo[n].deep;
        measure(m, b);
        if (b->count <= IN_A_BOX || deep >= DEEPEST) continue;
        u32 half = part(m, b, deep), two = m->boxes;
        m->box[two] = (box_t){ .first = b->first, .count = half };
        m->box[two + 1] = (box_t){ .first = b->first + half, .count = b->count - half };
        m->boxes += 2;
        b->first = two;
        b->count = 0;
        /* One of the two is done at once and the other waits, so no more wait than the
         * tree is deep. */
        todo[n].box = two;
        todo[n++].deep = deep + 1;
        todo[n].box = two + 1;
        todo[n++].deep = deep + 1;
    }
}

bc_hull_model_t *bc_hull_model_read(const u8 *data, size_t size, bc_vec3_t low, bc_vec3_t high,
                                    size_t *left, const char **why)
{
    enum { HEAD = 16 };
    *why = "it is no hull model";
    if (size < HEAD || memcmp(data, "OBCHULL1", 8) != 0) return NULL;
    u32 points = number(data + 8), triangles = number(data + 12);
    *why = "it has too many points or triangles, or none";
    if (points < 3 || points > BC_HULL_MODEL_POINTS || triangles < 1 ||
        triangles > BC_HULL_MODEL_TRIANGLES) return NULL;
    *why = "it is not as long as it says";
    if (size - HEAD != ((size_t)points + triangles) * 12) return NULL;

    size_t takes = sizeof(bc_hull_model_t) + (size_t)points * 12 + (size_t)triangles * 12 +
                   (size_t)triangles * 2 * sizeof(box_t);
    *why = "the ships' models take too much memory";
    if (takes > *left) return NULL;
    bc_hull_model_t *m = calloc(1, sizeof(*m));
    if (!m) return NULL;
    m->point = malloc((size_t)points * sizeof(*m->point));
    m->corner = malloc((size_t)triangles * sizeof(*m->corner));
    m->box = malloc((size_t)triangles * 2 * sizeof(*m->box));
    if (!m->point || !m->corner || !m->box) goto fail;

    const f32 least[3] = { low.x - ROUNDING, low.y - ROUNDING, low.z - ROUNDING };
    const f32 most[3] = { high.x + ROUNDING, high.y + ROUNDING, high.z + ROUNDING };
    const u8 *at = data + HEAD;
    *why = "it has a point outside of the ship";
    for (u32 i = 0; i < points; i++)
        for (int a = 0; a < 3; a++, at += 4) {
            u32 bits = number(at);
            f32 v;
            memcpy(&v, &bits, sizeof(v));
            if (!(v >= least[a] && v <= most[a])) goto fail;    /* nor is it no number */
            m->point[i][a] = v;
        }
    *why = "a triangle has a corner that is not there";
    for (u32 i = 0; i < triangles; i++)
        for (int k = 0; k < 3; k++, at += 4) {
            m->corner[i][k] = number(at);
            if (m->corner[i][k] >= points) goto fail;
        }
    m->triangles = triangles;
    build(m);
    box_t *fits = realloc(m->box, m->boxes * sizeof(*m->box));
    if (fits) m->box = fits;
    *left -= takes - ((size_t)triangles * 2 - m->boxes) * sizeof(box_t);
    *why = NULL;
    return m;

fail:
    bc_hull_model_free(m);
    return NULL;
}

void bc_hull_model_free(bc_hull_model_t *m)
{
    if (!m) return;
    free(m->point);
    free(m->corner);
    free(m->box);
    free(m);
}

/* Does the way go through the box before that part of it? *in is where it comes in. */
static bool enters(const box_t *b, const f32 from[3], const f32 way[3], f32 before, f32 *in)
{
    f32 first = 0.0f, last = before;
    for (int a = 0; a < 3; a++) {
        if (fabsf(way[a]) < 1e-12f) {
            if (from[a] < b->low[a] || from[a] > b->high[a]) return false;
            continue;
        }
        f32 one = (b->low[a] - from[a]) / way[a], other = (b->high[a] - from[a]) / way[a];
        first = fmaxf(first, fminf(one, other));
        /* a little more, so that rounding hides no flat box */
        last = fminf(last, fmaxf(one, other) * 1.000001f);
    }
    *in = first;
    return first <= last;
}

/* Where a way meets a triangle, from either side. The edges are part of it, and a hair more:
 * a shot does not slip through between two that share one. */
static bool crosses(const bc_hull_model_t *m, u32 t, const f32 from[3], const f32 way[3],
                    f64 *at)
{
    const f64 hair = 1e-6;
    const f32 *p = m->point[m->corner[t][0]], *q = m->point[m->corner[t][1]];
    const f32 *r = m->point[m->corner[t][2]];
    f64 e[3], f[3], s[3], d[3];
    for (int a = 0; a < 3; a++) {
        e[a] = (f64)q[a] - p[a];
        f[a] = (f64)r[a] - p[a];
        s[a] = (f64)from[a] - p[a];
        d[a] = way[a];
    }
    f64 h[3] = { d[1] * f[2] - d[2] * f[1], d[2] * f[0] - d[0] * f[2], d[0] * f[1] - d[1] * f[0] };
    f64 k = e[0] * h[0] + e[1] * h[1] + e[2] * h[2];
    if (!(fabs(k) > 1e-15)) return false;       /* along it, or it has no size */
    f64 u = (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]) / k;
    if (u < -hair || u > 1.0 + hair) return false;
    f64 w[3] = { s[1] * e[2] - s[2] * e[1], s[2] * e[0] - s[0] * e[2], s[0] * e[1] - s[1] * e[0] };
    f64 v = (d[0] * w[0] + d[1] * w[1] + d[2] * w[2]) / k;
    if (v < -hair || u + v > 1.0 + hair) return false;
    *at = (f[0] * w[0] + f[1] * w[1] + f[2] * w[2]) / k;
    return *at >= 0.0 && *at <= 1.0;
}

bool bc_hull_model_meets(const bc_hull_model_t *m, bc_vec3_t from, bc_vec3_t way, f32 *at)
{
    const f32 a[3] = { from.x, from.y, from.z }, d[3] = { way.x, way.y, way.z };
    struct { u32 box; f32 in; } todo[DEEPEST + 2];
    f32 best = 1.0f, in;
    bool met = false;
    int n = 0;
    if (!enters(&m->box[0], a, d, best, &in)) return false;
    todo[n].box = 0;
    todo[n++].in = in;
    while (n > 0) {
        n--;
        if (todo[n].in > best) continue;
        const box_t *b = &m->box[todo[n].box];
        for (u32 t = b->first; t < b->first + b->count; t++) {
            f64 here;
            if (!crosses(m, t, a, d, &here) || (met && here >= best)) continue;
            best = (f32)here;
            met = true;
        }
        if (b->count > 0) continue;
        f32 one, other;
        u32 near_one = b->first, far_one = b->first + 1;
        bool first = enters(&m->box[near_one], a, d, best, &one);
        bool second = enters(&m->box[far_one], a, d, best, &other);
        if (first && second && other < one) {
            f32 kept = one;
            one = other;
            other = kept;
            near_one = b->first + 1;
            far_one = b->first;
        } else if (!first) {
            one = other;
            near_one = far_one;
            first = second;
            second = false;
        }
        if (second) {                           /* the nearer one is looked at first */
            todo[n].box = far_one;
            todo[n++].in = other;
        }
        if (first) {
            todo[n].box = near_one;
            todo[n++].in = one;
        }
    }
    *at = best;
    return met;
}
