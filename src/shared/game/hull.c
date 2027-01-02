#include "openbc/log.h"
#include "openbc/hull.h"
#include "openbc/hull_model.h"
#include "openbc/movement.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The bubble reaches the corners of a box, had it that shape: sqrt(3) times half. */
#define BUBBLE 1.7320508f

/* Steps of a trace, as a part of the smallest side of a cell */
#define STEP   0.5f

/* The most steps one trace takes. A trace takes about twice the cells it crosses on the way,
 * a few hundred for the ships in the data; this holds the work of a trace through any grid to
 * a small fixed bound. Past it the trace stops and the shot is placed by the coarser means. */
#define MOST_STEPS 16384

/* With measured points, how far around a point the hull's lie there is read from, and how
 * near it the line has to cross that to have met the hull: both in widths of a cell. A
 * cell is six times as wide as it is high, so on a slope the neighbours of one are many
 * cells up or down. Measured against the ships' models over 4,000 lines a ship. */
#define AROUND 1.2f
#define NEAR   0.5f
/* The most cells either way that is looked through, so a very flat grid costs no more. */
#define MOST_CELLS 12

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

/* The number of a filled cell's measured point, or -1 without one. */
static int point_of(const bc_hull_shape_t *h, int cell)
{
    if (h->points <= 0) return -1;
    int n = h->points_before[cell / 64];
    for (int byte = cell / 64 * 8; byte <= cell / 8; byte++) {
        u32 bits = h->filled[byte];
        if (byte == cell / 8) bits &= (1u << (cell % 8)) - 1u;      /* those before it */
        bits -= (bits >> 1) & 0x55u;
        bits = (bits & 0x33u) + ((bits >> 2) & 0x33u);
        n += (int)((bits + (bits >> 4)) & 0x0Fu);
    }
    return n < h->points ? n : -1;
}

/* How many cells a distance takes in, at most MOST_CELLS. */
static int reach_cells(f32 reach, f32 size)
{
    f32 n = reach / size;
    return n < (f32)MOST_CELLS ? (int)n + 1 : MOST_CELLS;
}

/* Where the hull is in a filled cell: the point measured there, or else its middle. */
static bc_vec3_t hull_in(const bc_hull_shape_t *h, int cell)
{
    bc_vec3_t size = cell_size(h), part = { 0.5f, 0.5f, 0.5f };
    int at[3];
    cell_place(h, cell, at);
    {
        const int n = point_of(h, cell);
        if (n >= 0) {
            part.x = ((f32)(h->point[n] >> 8) + 0.5f) / 16.0f;
            part.y = ((f32)((h->point[n] >> 4) & 15) + 0.5f) / 16.0f;
            part.z = ((f32)(h->point[n] & 15) + 0.5f) / 16.0f;
        }
    }
    return (bc_vec3_t){ h->low.x + size.x * ((f32)at[0] + part.x),
                        h->low.y + size.y * ((f32)at[1] + part.y),
                        h->low.z + size.z * ((f32)at[2] + part.z) };
}

/* How the hull lies at a cell's point: the direction in which the points within AROUND
 * of it differ least. */
static bool read_lie(const bc_hull_shape_t *h, int cell, bc_vec3_t *normal)
{
    bc_vec3_t size = cell_size(h), own = hull_in(h, cell);
    const f32 reach = fmaxf(size.x, size.y) * AROUND;
    const int rx = reach_cells(reach, size.x), ry = reach_cells(reach, size.y),
              rz = reach_cells(reach, size.z);
    int at[3], n = 0;
    double sum[3] = {0}, m[3][3] = {{0}}, v[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    cell_place(h, cell, at);
    for (int z = -rz; z <= rz; z++)
        for (int y = -ry; y <= ry; y++)
            for (int x = -rx; x <= rx; x++) {
                if (!filled_near(h, at, x, y, z)) continue;
                bc_vec3_t d = bc_vec3_sub(hull_in(h, ((at[2] + z) * h->cells[1] + at[1] + y) *
                                                     h->cells[0] + at[0] + x), own);
                if (bc_vec3_len(d) > reach) continue;
                const double e[3] = { d.x, d.y, d.z };
                for (int r = 0; r < 3; r++) {
                    sum[r] += e[r];
                    for (int c = 0; c < 3; c++) m[r][c] += e[r] * e[c];
                }
                n++;
            }
    if (n < 4) return false;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) m[r][c] -= sum[r] * sum[c] / n;
    for (int sweep = 0; sweep < 8; sweep++)         /* Jacobi's rotations */
        for (int p = 0; p < 2; p++)
            for (int q = p + 1; q < 3; q++) {
                if (fabs(m[p][q]) < 1e-14) continue;
                double th = (m[q][q] - m[p][p]) / (2.0 * m[p][q]);
                double t = (th >= 0.0 ? 1.0 : -1.0) / (fabs(th) + sqrt(th * th + 1.0));
                double c = 1.0 / sqrt(t * t + 1.0), s = t * c;
                for (int k = 0; k < 3; k++) {
                    double a = m[k][p], b = m[k][q];
                    m[k][p] = c * a - s * b;
                    m[k][q] = s * a + c * b;
                }
                for (int k = 0; k < 3; k++) {
                    double a = m[p][k], b = m[q][k];
                    m[p][k] = c * a - s * b;
                    m[q][k] = s * a + c * b;
                    a = v[k][p];
                    b = v[k][q];
                    v[k][p] = c * a - s * b;
                    v[k][q] = s * a + c * b;
                }
            }
    int least = 0;
    for (int i = 1; i < 3; i++)
        if (m[i][i] < m[least][least]) least = i;
    *normal = (bc_vec3_t){ (f32)v[0][least], (f32)v[1][least], (f32)v[2][least] };
    return true;
}

/* read_lie(), once for each point where there is room to keep it. */
static bool lie_at(const bc_hull_shape_t *h, int cell, bc_vec3_t *normal)
{
    const int n = h->lies ? point_of(h, cell) : -1;
    if (n < 0) return read_lie(h, cell, normal);
    bc_hull_lie_t *kept = &h->lies[n];
    if (kept->state == 0) {
        bc_vec3_t way;
        kept->state = 2;
        if (read_lie(h, cell, &way)) {
            kept->way[0] = (i16)lrintf(way.x * 32767.0f);
            kept->way[1] = (i16)lrintf(way.y * 32767.0f);
            kept->way[2] = (i16)lrintf(way.z * 32767.0f);
            kept->state = 1;
        }
    }
    if (kept->state != 1) return false;
    *normal = (bc_vec3_t){ (f32)kept->way[0] / 32767.0f, (f32)kept->way[1] / 32767.0f,
                           (f32)kept->way[2] / 32767.0f };
    return true;
}

/* Does the line cross the hull near a cell's point? *t: where, as a part of the line. */
static bool crosses_at(const bc_hull_shape_t *h, int cell, bc_vec3_t from, bc_vec3_t way,
                       f32 near, f32 *t)
{
    bc_vec3_t point = hull_in(h, cell), normal;
    bc_vec3_t rel = bc_vec3_sub(point, from);
    f32 along = bc_vec3_dot(rel, way) / bc_vec3_dot(way, way);
    /* One further off the line than that has no crossing near it: not worth reading. */
    if (bc_vec3_len(bc_vec3_sub(rel, bc_vec3_scale(way, along))) > near ||
        !lie_at(h, cell, &normal)) return false;
    f32 toward = bc_vec3_dot(way, normal);
    if (fabsf(toward) < 1e-9f) return false;
    *t = bc_vec3_dot(rel, normal) / toward;
    return *t >= 0.0f &&
           bc_vec3_dist(bc_vec3_add(from, bc_vec3_scale(way, *t)), point) <= near;
}

/* The first place at which the line crosses the hull near a measured point, looking from
 * where it first comes to a cell of the hull. False if it does so near none. The place
 * may lie past the line's end (*met over 1): a torpedo is traced a step at a time, and a
 * step that ends short of the hull has not met it. */
static bool first_crossing(const bc_hull_shape_t *h, bc_vec3_t from, bc_vec3_t way,
                           f32 first, f32 step, f32 *met)
{
    bc_vec3_t size = cell_size(h);
    const f32 wide = fmaxf(size.x, size.y), near = wide * NEAR, len = bc_vec3_len(way);
    const int rx = reach_cells(near, size.x), ry = reach_cells(near, size.y),
              rz = reach_cells(near, size.z);
    f32 end = first + wide * 4.0f / len, best = 1e30f;
    int seen = -1, steps = 0, last[3] = {0};
    for (f32 s = first; s <= end && s < best + near / len && steps++ < 64;
         s += step * 0.5f) {
        int cell = cell_at(h, bc_vec3_add(from, bc_vec3_scale(way, s)));
        if (cell < 0 || cell == seen) continue;
        int at[3];
        cell_place(h, cell, at);
        for (int z = -rz; z <= rz; z++)
            for (int y = -ry; y <= ry; y++)
                for (int x = -rx; x <= rx; x++) {
                    f32 t;
                    /* Looked at with the cell before this one already */
                    if (seen >= 0 && abs(at[0] + x - last[0]) <= rx &&
                        abs(at[1] + y - last[1]) <= ry && abs(at[2] + z - last[2]) <= rz)
                        continue;
                    if (filled_near(h, at, x, y, z) &&
                        crosses_at(h, ((at[2] + z) * h->cells[1] + at[1] + y) *
                                      h->cells[0] + at[0] + x, from, way, near, &t) &&
                        t < best) best = t;
                }
        seen = cell;
        memcpy(last, at, sizeof(last));
    }
    *met = best;
    return best < 1e30f;
}

/* The plane that fits the cells of the hull around one best, through *middle. */
static bool fit_plane(const bc_hull_shape_t *h, int cell, bc_vec3_t *middle,
                      bc_vec3_t *normal)
{
    /* With a point measured in each cell, the cells next door say best how the hull
     * lies; further ones are often of another part of it. The middles of cells are
     * coarser and take more of them. */
    const int around = h->points > 0 ? 1 : 2;
    bc_vec3_t found[125], sum = { 0.0f, 0.0f, 0.0f };
    int at[3], n = 0;
    cell_place(h, cell, at);
    for (int z = -around; z <= around; z++)
        for (int y = -around; y <= around; y++)
            for (int x = -around; x <= around; x++) {
                if (!filled_near(h, at, x, y, z)) continue;
                found[n] = hull_in(h, ((at[2] + z) * h->cells[1] + at[1] + y) *
                                      h->cells[0] + at[0] + x);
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

/* How far a line that is in the hull's cells stays in them. */
static f32 stretch_end(const bc_hull_shape_t *h, bc_vec3_t from, bc_vec3_t way,
                       f32 last, f32 step)
{
    while (last + step <= 1.0f && last + step > last &&
           filled_or_gap(h, cell_at(h, bc_vec3_add(from, bc_vec3_scale(way, last + step)))))
        last += step;
    return last;
}

/* Where a line that comes to a cell of the hull meets the hull. On its way along a flat
 * hull it goes through a stretch of such cells, and the plane through the first ones only
 * tells roughly in which of them: look again from there until it stays in one. */
static f32 follow_hull(const bc_hull_shape_t *h, int cell, bc_vec3_t from, bc_vec3_t way,
                       f32 first, f32 step)
{
    enum { TRIES = 6 };
    f32 last = stretch_end(h, from, way, first, step), met = first;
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

/* With a point measured in each cell, the hull is where the line first crosses it near one
 * of them. Where it does so near none, a plane through the points next to the first cell
 * stands for it: that plane goes on past the cells it was fitted to, so a point off the
 * line, or in a cell the hull is not in, is not the hull, and the cells are followed. */
static f32 on_measured_hull(const bc_hull_shape_t *h, int cell, bc_vec3_t from,
                            bc_vec3_t way, f32 first, f32 step)
{
    f32 met = meets_hull(h, cell, from, way, first);
    if (!(met >= 0.0f && met <= 1.0f) ||
        !filled_or_gap(h, cell_at(h, bc_vec3_add(from, bc_vec3_scale(way, met)))))
        met = fminf(fmaxf(follow_hull(h, cell, from, way, first, step), 0.0f), 1.0f);
    return met;
}

/* The first point of the hull on a line, as a part of the line. BC_HULL_COARSE, with *at
 * at the line's entry into the box, when the step budget runs out first (a very fine grid):
 * the caller places the shot there rather than losing it, keeping a true miss a miss. */
static bc_hull_hit_t trace(const bc_hull_shape_t *h, bc_vec3_t from, bc_vec3_t way,
                           bool fill_gaps, f32 *at)
{
    f32 len = bc_vec3_len(way), first = 0.0f, last = 1.0f;
    if (!h->known || !(len > 0.0f) ||
        !clip(h->low, h->high, from, way, &first, &last)) return BC_HULL_MISS;

    bc_vec3_t size = cell_size(h);
    f32 step = fminf(size.x, fminf(size.y, size.z)) * STEP / len;
    int steps = 0;
    for (f32 t = first; ; t += step) {
        if (++steps > MOST_STEPS) { *at = first; return BC_HULL_COARSE; }
        if (t > last) t = last;
        int cell = cell_at(h, bc_vec3_add(from, bc_vec3_scale(way, t)));
        if (fill_gaps ? filled_or_gap(h, cell) : filled(h, cell)) {
            /* The plane through cells' middles only tells roughly in which cell of a
             * stretch the line meets the hull, so the stretch is followed. */
            /* A crossing past the end is the next step's to meet. */
            if (h->points > 0 && first_crossing(h, from, way, t, step, at))
                return *at > 1.0f ? BC_HULL_MISS : BC_HULL_HIT;
            *at = h->points > 0 ? on_measured_hull(h, cell, from, way, t, step)
                                : follow_hull(h, cell, from, way, t, step);
            return BC_HULL_HIT;
        }
        if (t >= last || t + step <= t) return BC_HULL_MISS;
    }
}

/* Is there any of the hull on the line, or a little before or past it? */
static bool hull_about(const bc_hull_shape_t *h, bc_vec3_t from, bc_vec3_t way)
{
    const f32 len = bc_vec3_len(way);
    if (!h->known || !(len > 0.0f)) return false;
    const bc_vec3_t size = cell_size(h);
    const f32 margin = fmaxf(size.x, size.y) * 3.0f / len;
    const f32 step = fminf(size.x, fminf(size.y, size.z)) * STEP / len;
    f32 first = -margin, last = 1.0f + margin;
    if (!clip(h->low, h->high, from, way, &first, &last)) return false;
    int steps = 0;
    for (f32 t = first; t <= last && steps++ < MOST_STEPS; t += step)
        if (filled(h, cell_at(h, bc_vec3_add(from, bc_vec3_scale(way, t))))) return true;
    return false;
}

/* A shot is traced a step at a time, and every step has to say what the whole line would:
 * the line is followed from where it comes into the hull's box to where it leaves it, and
 * the step has met the hull if that crossing lies within it. A step that begins past the
 * crossing is followed by itself. */
static bc_hull_hit_t trace_line(const bc_hull_shape_t *h, bc_vec3_t from, bc_vec3_t way,
                                f32 *t)
{
    f32 in = -1e9f, out = 1e9f;
    /* A line that goes right through the box needs no look whether any hull is about. */
    if (!clip(h->low, h->high, from, way, &in, &out) ||
        (!(in >= 0.0f && out <= 1.0f) && !hull_about(h, from, way)))
        return trace(h, from, way, false, t);
    const bc_vec3_t entry = bc_vec3_add(from, bc_vec3_scale(way, in));
    f32 u;
    bc_hull_hit_t hit = trace(h, entry, bc_vec3_scale(way, out - in), false, &u);
    if (hit != BC_HULL_HIT) return trace(h, from, way, false, t);
    *t = in + u * (out - in);
    if (*t > 1.0f) return BC_HULL_MISS;
    return *t >= 0.0f ? BC_HULL_HIT : trace(h, from, way, false, t);
}

bc_hull_hit_t bc_hull_trace(const bc_ship_class_t *cls, bc_vec3_t from, bc_vec3_t to,
                            bc_vec3_t *point)
{
    bc_vec3_t way = bc_vec3_sub(to, from);
    f32 t;
    bc_hull_hit_t hit;
    if (cls->hull.model)
        hit = bc_hull_model_meets(cls->hull.model, from, way, &t) ? BC_HULL_HIT : BC_HULL_MISS;
    else if (cls->hull.points > 0)
        hit = trace_line(&cls->hull, from, way, &t);
    else
        hit = trace(&cls->hull, from, way, false, &t);
    if (hit == BC_HULL_MISS) return BC_HULL_MISS;
    *point = bc_vec3_add(from, bc_vec3_scale(way, t));
    return hit;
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
        if (trace(h, p, way, true, &at) == BC_HULL_HIT) blocked++;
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
        if (trace(h, at, inward, true, &t) != BC_HULL_HIT) return false;
        least = fminf(least, t);
        most = fmaxf(most, t);
    }
    return (most - least) * INWARD <= SETTLED &&
           trace(h, from, bc_vec3_scale(from, -INWARD / off), true, found) == BC_HULL_HIT;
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

bool bc_hull_box_ok(bc_vec3_t low, bc_vec3_t high)
{
    for (int i = 0; i < 3; i++) {
        f32 size = axis(high, i) - axis(low, i);
        if (!isfinite(size) || !(size > 0.0f)) return false;
    }
    return true;
}

static bc_vec3_t bubble_low(const bc_hull_shape_t *h)
{
    return h->has_shield_box ? h->shield_low : h->low;
}

static bc_vec3_t bubble_high(const bc_hull_shape_t *h)
{
    return h->has_shield_box ? h->shield_high : h->high;
}

/* A point in the frame in which the bubble is a ball of size 1. */
static bc_vec3_t in_bubble(const bc_hull_shape_t *h, bc_vec3_t p)
{
    bc_vec3_t low = bubble_low(h), high = bubble_high(h);
    bc_vec3_t v = bc_vec3_sub(p, bc_vec3_scale(bc_vec3_add(low, high), 0.5f));
    v.x /= (high.x - low.x) * 0.5f * BUBBLE;
    v.y /= (high.y - low.y) * 0.5f * BUBBLE;
    v.z /= (high.z - low.z) * 0.5f * BUBBLE;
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

/* The largest of the direction's parts and their negatives names the side. Where two
 * are as large, the original takes the first in this order: every side ahead, above
 * or to starboard comes before the ones opposite. */
int bc_shield_side(bc_vec3_t v)
{
    const f32 toward[] = { v.y, v.z, v.x, -v.y, -v.z, -v.x };
    static const int side[] = { BC_SHIELD_FRONT, BC_SHIELD_TOP, BC_SHIELD_RIGHT,
                                BC_SHIELD_REAR, BC_SHIELD_BOTTOM, BC_SHIELD_LEFT };
    int most = 0;
    for (int i = 1; i < 6; i++)
        if (toward[i] > toward[most]) most = i;
    return side[most];
}

/* A direction as seen from a ship */
static bc_vec3_t seen_from(const bc_hull_pose_t *ship, bc_vec3_t v)
{
    return (bc_vec3_t){ bc_vec3_dot(v, bc_vec3_cross(ship->fwd, ship->up)),
                        bc_vec3_dot(v, ship->fwd), bc_vec3_dot(v, ship->up) };
}

/* The original collides ships as follows. It fills a grid of cubes of this size, centred
 * on the model's box, wherever the larger ship's surface passes and inside it, and asks
 * whether any corner of the smaller ship's model lies in a filled one. Its cells of the
 * hull surveyed here stand for the corners. */
#define SOLID_CELL 0.15f

static bool bit(const u8 *bits, int n) { return (bits[n / 8] >> (n % 8)) & 1; }
static void set_bit(u8 *bits, int n)   { bits[n / 8] |= (u8)(1 << (n % 8)); }

/* The number of the cube a point is in, or -1 outside the grid. */
static int solid_at(const bc_hull_shape_t *h, bc_vec3_t p)
{
    int cell[3];
    for (int i = 0; i < 3; i++) {
        f32 at = (axis(p, i) - axis(h->solid_low, i)) / h->solid_cube;
        if (!(at >= 0.0f) || at >= (f32)h->solid_cells[i]) return -1;
        cell[i] = (int)at;
    }
    return (cell[2] * h->solid_cells[1] + cell[1]) * h->solid_cells[0] + cell[0];
}

static bc_vec3_t filled_middle(const bc_hull_shape_t *h, int cell)
{
    bc_vec3_t size = cell_size(h);
    int at[3];
    cell_place(h, cell, at);
    return (bc_vec3_t){ h->low.x + ((f32)at[0] + 0.5f) * size.x,
                        h->low.y + ((f32)at[1] + 0.5f) * size.y,
                        h->low.z + ((f32)at[2] + 0.5f) * size.z };
}

/* The next cube of the outside to look on from: empty, not yet known to be outside, and
 * on a face of the grid or beside one that is. */
static bool reached(const bc_hull_shape_t *h, const u8 *outside, int n, const int at[3])
{
    int step = 1;
    for (int i = 0; i < 3; i++) {
        if (at[i] == 0 || at[i] == h->solid_cells[i] - 1) return true;
        if (bit(outside, n - step) || bit(outside, n + step)) return true;
        step *= h->solid_cells[i];
    }
    return false;
}

void bc_hull_build_solid(bc_hull_shape_t *h)
{
    static u8 outside[BC_SOLID_MAX_CELLS / 8];      /* used while loading only */
    memset(h->solid, 0, sizeof(h->solid));
    memset(h->solid_cells, 0, sizeof(h->solid_cells));
    if (!h->known) return;

    bc_vec3_t low = bubble_low(h), high = bubble_high(h);
    if (!bc_hull_box_ok(low, high)) return;

    /* A ship too large for the grid, as a mod's may be, gets larger cubes. */
    f32 cube = SOLID_CELL;
    bool enlarged = false;
    for (;;) {
        f32 want = 1.0f;
        for (int i = 0; i < 3; i++)
            want *= floorf((axis(high, i) - axis(low, i)) / cube) + 1.0f;
        if (want <= (f32)BC_SOLID_MAX_CELLS) break;
        cube *= 1.25f;
        enlarged = true;
    }
    if (enlarged)
        LOG_DEBUG("hull", "collision cubes of %.2f for a large ship (usual size %.2f)",
                  (double)cube, (double)SOLID_CELL);
    h->solid_cube = cube;

    int cells[3], total = 1;
    f32 corner[3];
    for (int i = 0; i < 3; i++) {
        cells[i] = (int)((axis(high, i) - axis(low, i)) / cube) + 1;
        corner[i] = (axis(high, i) + axis(low, i) - (f32)cells[i] * cube) * 0.5f;
        total *= cells[i];
    }
    memcpy(h->solid_cells, cells, sizeof(cells));
    h->solid_low = (bc_vec3_t){ corner[0], corner[1], corner[2] };

    /* A cell of the shape longer than a cube, as the Warbird's are, fills all the cubes it
     * reaches over, or the outside would get in between them. Its parts are a little
     * shorter than a cube: as long as one, rounding could step over a cube. */
    const bc_vec3_t size = cell_size(h);
    int parts[3];
    for (int i = 0; i < 3; i++) {
        f32 cubes = floorf(axis(size, i) / cube * 1.001f) + 1.0f;
        parts[i] = cubes < 1.0f ? 1 : cubes > (f32)cells[i] ? cells[i] : (int)cubes;
    }
    int count = h->cells[0] * h->cells[1] * h->cells[2];
    for (int cell = 0; cell < count; cell++) {
        if (!filled(h, cell)) continue;
        bc_vec3_t from = bc_vec3_sub(filled_middle(h, cell), bc_vec3_scale(size, 0.5f));
        for (int k = 0; k < parts[0] * parts[1] * parts[2]; k++) {
            int part[3] = { k % parts[0], k / parts[0] % parts[1], k / parts[0] / parts[1] };
            int n = solid_at(h, (bc_vec3_t){
                from.x + ((f32)part[0] + 0.5f) * size.x / (f32)parts[0],
                from.y + ((f32)part[1] + 0.5f) * size.y / (f32)parts[1],
                from.z + ((f32)part[2] + 0.5f) * size.z / (f32)parts[2] });
            if (n >= 0) set_bit(h->solid, n);
        }
    }

    /* What the outside cannot get to is inside. Sweeps both ways until none is new. */
    memset(outside, 0, sizeof(outside));
    bool more = true;
    for (int sweep = 0; more; sweep++) {
        more = false;
        for (int k = 0; k < total; k++) {
            int n = sweep % 2 ? total - 1 - k : k;
            if (bit(outside, n) || bit(h->solid, n)) continue;
            int at[3] = { n % cells[0], n / cells[0] % cells[1], n / cells[0] / cells[1] };
            if (!reached(h, outside, n, at)) continue;
            set_bit(outside, n);
            more = true;
        }
    }
    for (int n = 0; n < total; n++)
        if (!bit(outside, n)) set_bit(h->solid, n);
}

f32 bc_hull_nearest(const bc_hull_pose_t *ship, bc_vec3_t from, bc_vec3_t *point)
{
    const bc_hull_shape_t *h = &ship->cls->hull;
    bc_vec3_t local = seen_from(ship, bc_vec3_sub(from, ship->pos));
    bc_vec3_t near = { 0.0f, 0.0f, 0.0f };
    f32 best = -1.0f;
    int nearest = 0;
    bc_vec3_t size = cell_size(h);
    /* A station's grid has millions of cells, so layers and rows that are no nearer than
     * what was found are left out: layers from the point's own outward, so that a near
     * one is found early. Of two equally near the first in the grid's order is taken. */
    f32 aside = fmaxf(0.0f, fmaxf(h->low.x - local.x, local.x - h->high.x));
    int start = (int)fminf(fmaxf((local.z - h->low.z) / size.z, 0.0f), (f32)(h->cells[2] - 1));
    for (int away = 0; away < h->cells[2]; away++) {
        for (int side = 0; side < (away ? 2 : 1); side++) {
            int z = side ? start + away : start - away;
            if (z < 0 || z >= h->cells[2]) continue;
            f32 dz = h->low.z + ((f32)z + 0.5f) * size.z - local.z;
            if (best >= 0.0f && dz * dz > best) continue;
            for (int y = 0; y < h->cells[1]; y++) {
                f32 dy = h->low.y + ((f32)y + 0.5f) * size.y - local.y;
                if (best >= 0.0f && aside * aside + dy * dy + dz * dz > best) continue;
                int cell = (z * h->cells[1] + y) * h->cells[0], end = cell + h->cells[0];
                for (; cell < end; cell++) {
                    if (h->filled[cell / 8] == 0) {
                        cell |= 7;
                        continue;
                    }
                    if (!filled(h, cell)) continue;
                    bc_vec3_t p = filled_middle(h, cell);
                    bc_vec3_t d = bc_vec3_sub(p, local);
                    f32 off = bc_vec3_dot(d, d);
                    if (best >= 0.0f && (off > best || (off == best && cell > nearest)))
                        continue;
                    best = off;
                    nearest = cell;
                    near = p;
                }
            }
        }
    }
    bc_vec3_t at = bc_vec3_scale(bc_vec3_cross(ship->fwd, ship->up), near.x);
    at = bc_vec3_add(at, bc_vec3_scale(ship->fwd, near.y));
    at = bc_vec3_add(at, bc_vec3_scale(ship->up, near.z));
    *point = bc_vec3_add(ship->pos, at);
    return best > 0.0f ? sqrtf(best) : 0.0f;
}

/* Whether b has anything solid as near as that to a point of its frame. False only if
 * no point within reach of it is solid; true too where looking would take more than
 * limit cubes, for the caller then does as well to search. */
static bool solid_near(const bc_hull_shape_t *h, bc_vec3_t at, f32 reach, int limit)
{
    int from[3], to[3], n = 1;
    for (int i = 0; i < 3; i++) {
        const f32 low = (axis(at, i) - reach - axis(h->solid_low, i)) / h->solid_cube;
        const f32 high = (axis(at, i) + reach - axis(h->solid_low, i)) / h->solid_cube;
        if (!(high >= 0.0f) || !(low < (f32)h->solid_cells[i])) return false;
        from[i] = low > 0.0f ? (int)low : 0;
        to[i] = high < (f32)h->solid_cells[i] ? (int)high : h->solid_cells[i] - 1;
        const int span = to[i] - from[i] + 1;
        if (span > limit / n) return true;
        n *= span;
    }
    for (int z = from[2]; z <= to[2]; z++)
        for (int y = from[1]; y <= to[1]; y++)
            for (int x = from[0]; x <= to[0]; x++)
                if (bit(h->solid, (z * h->solid_cells[1] + y) * h->solid_cells[0] + x))
                    return true;
    return false;
}

/* How far from a ship's middle the middle of a cell of its shape can be */
static f32 reach_of(const bc_hull_shape_t *h)
{
    const bc_vec3_t size = cell_size(h);
    bc_vec3_t far = { 0.0f, 0.0f, 0.0f };
    far.x = fmaxf(fabsf(h->low.x), fabsf(h->low.x + size.x * (f32)h->cells[0]));
    far.y = fmaxf(fabsf(h->low.y), fabsf(h->low.y + size.y * (f32)h->cells[1]));
    far.z = fmaxf(fabsf(h->low.z), fabsf(h->low.z + size.z * (f32)h->cells[2]));
    return bc_vec3_len(far) * 1.01f + 0.001f;       /* and a little, see square() */
}

/* Whether a ship's axes are so nearly square and of length one that reach_of() holds. A
 * game may send any two directions, and of slanting ones the offsets add up to more. */
static bool square(const bc_hull_pose_t *a)
{
    return fabsf(bc_vec3_dot(a->fwd, a->up)) < 0.005f &&
           bc_vec3_dot(a->fwd, a->fwd) < 1.005f && bc_vec3_dot(a->up, a->up) < 1.005f;
}

#define ROW_KEPT 256         /* cells across a ship; past these each is worked out anew */

/* The corners of one hull in the solid of the other: how many, and the sum of their
 * places, seen from the other. */
static int cells_within(const bc_hull_pose_t *a, const bc_hull_pose_t *b, bc_vec3_t *sum)
{
    const bc_hull_shape_t *h = &a->cls->hull, *in = &b->cls->hull;
    bc_vec3_t right = seen_from(b, bc_vec3_cross(a->fwd, a->up));
    bc_vec3_t fwd = seen_from(b, a->fwd), up = seen_from(b, a->up);
    bc_vec3_t origin = seen_from(b, bc_vec3_sub(a->pos, b->pos));
    int count = h->cells[0] * h->cells[1] * h->cells[2], found = 0;
    /* Near the starbase is mostly far from it: a ship inside the ball round it, its
     * cells by the tens of thousands, and nothing of it there. */
    if (square(a) && !solid_near(in, origin, reach_of(h), count)) return 0;
    /* Two large ships side by side come here with a hundred thousand cells and more, so
     * what is the same along a row or a layer is worked out once. The sums are taken in
     * the order of filled_middle and of placing it, and so come out the same to the bit. */
    const bc_vec3_t size = cell_size(h);
    const int wide = h->cells[0], deep = h->cells[1];
    bc_vec3_t across[ROW_KEPT];
    for (int x = 0; x < wide && x < ROW_KEPT; x++)
        across[x] = bc_vec3_add(origin, bc_vec3_scale(right, h->low.x + ((f32)x + 0.5f) * size.x));
    for (int z = 0; z < h->cells[2]; z++) {
        const bc_vec3_t high = bc_vec3_scale(up, h->low.z + ((f32)z + 0.5f) * size.z);
        for (int y = 0; y < deep; y++) {
            const bc_vec3_t along = bc_vec3_scale(fwd, h->low.y + ((f32)y + 0.5f) * size.y);
            const int row = (z * deep + y) * wide;
            for (int cell = row; cell < row + wide; cell++) {
                if (h->filled[cell / 8] == 0) {
                    cell |= 7;
                    continue;
                }
                if (!filled(h, cell)) continue;
                const int x = cell - row;
                bc_vec3_t p = x < ROW_KEPT ? across[x]
                    : bc_vec3_add(origin, bc_vec3_scale(right,
                                  h->low.x + ((f32)x + 0.5f) * size.x));
                p.x = p.x + along.x + high.x;
                p.y = p.y + along.y + high.y;
                p.z = p.z + along.z + high.z;
                const int n = solid_at(in, p);
                if (n < 0 || !bit(in->solid, n)) continue;
                *sum = bc_vec3_add(*sum, p);
                found++;
            }
        }
    }
    return found;
}

/* How far the corners of a hull's box are from the ship's middle */
static f32 farthest_corner(const bc_hull_shape_t *h)
{
    bc_vec3_t low = bubble_low(h), high = bubble_high(h);
    return bc_vec3_len((bc_vec3_t){ fmaxf(fabsf(low.x), fabsf(high.x)),
                                    fmaxf(fabsf(low.y), fabsf(high.y)),
                                    fmaxf(fabsf(low.z), fabsf(high.z)) });
}

/* Half the diagonal of the box: which of two ships is the smaller */
static f32 size_of(const bc_hull_shape_t *h)
{
    return bc_vec3_dist(bubble_low(h), bubble_high(h)) * 0.5f;
}

bool bc_hulls_touch(const bc_hull_pose_t *a, const bc_hull_pose_t *b, bc_vec3_t *point)
{
    if (!a->cls->hull.known || !b->cls->hull.known) return false;
    /* A solid reaches up to a cube past the box it is centred on. */
    if (bc_vec3_dist(a->pos, b->pos) > farthest_corner(&a->cls->hull) +
        farthest_corner(&b->cls->hull) + a->cls->hull.solid_cube +
        b->cls->hull.solid_cube) return false;

    /* The smaller ship's corners in the larger one; either way for two of a size, so
     * that it does not matter which of them is given first. */
    f32 size_a = size_of(&a->cls->hull), size_b = size_of(&b->cls->hull);
    bc_vec3_t sum = { 0.0f, 0.0f, 0.0f };
    const bc_hull_pose_t *seen = b;
    int found = size_a <= size_b ? cells_within(a, b, &sum) : 0;
    if (found == 0 && size_b <= size_a) {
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
