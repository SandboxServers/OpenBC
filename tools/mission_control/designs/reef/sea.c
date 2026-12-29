/* The sea of the Reef: where every fish is and how it swims. Plain C, no library, compiled to
   WebAssembly. The page writes what each fish is about; step() moves them. */
#define MAX 220
#define F __attribute__((visibility("default")))
typedef struct { float x, y, vx, vy, beat, size, deep, zest, leader, on; } fish_t;   /* ten floats: main.js reads them */
static fish_t fish[MAX];
static unsigned seed = 2463534242u;
static float w = 1200, h = 700, keepx = 0, keepy = 0;       /* the corner with the words is kept free */

static float root(float v) { return __builtin_sqrtf(v); }
static float soon(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float)(seed & 0xffffff) / 16777216.0f; }
static float wave(float x)                       /* a sine good enough for fish */
{
    x = x * 0.15915494f; x = x - __builtin_floorf(x); x = x * 2.0f - 1.0f;
    return -4.0f * x * (1.0f - __builtin_fabsf(x));
}

F fish_t *shoal(void) { return fish; }
F int most(void) { return MAX; }
F void sea(float width, float height, float x, float y) { w = width; h = height; keepx = x; keepy = y; }

/* A fish that is new comes in from the side; one that is known keeps its place. */
F void about(int i, float size, float deep, float zest, int leader)
{
    if (i < 0 || i >= MAX) return;
    fish_t *f = &fish[i];
    if (!f->on) {
        f->x = w * (0.06f + 0.88f * soon()); f->y = h * deep;
        if (leader >= 0 && leader < MAX) { f->x = fish[leader].x + (soon() - 0.5f) * 120; f->y = fish[leader].y + (soon() - 0.5f) * 80; }
        f->vx = (soon() < 0.5f ? -1 : 1) * (12 + 20 * soon()); f->vy = 0; f->beat = soon() * 6.0f; f->on = 1;
    }
    f->size = size; f->deep = deep; f->zest = zest; f->leader = (float)leader;
}
F void gone(int i) { if (i >= 0 && i < MAX) fish[i].on = 0; }

F void step(float t, float dt)
{
    for (int i = 0; i < MAX; i++) {
        fish_t *f = &fish[i];
        if (!f->on) continue;
        float ax = 0, ay = 0;
        int small = f->leader > -1.5f;                          /* -2: a big one, -1: a small one with no leader */
        float want = small ? 46 + 60 * f->zest : 5 + 52 * f->zest;
        float sx = 0, sy = 0, mx = 0, my = 0, cx = 0, cy = 0; int n = 0;
        for (int k = 0; k < MAX; k++) {
            fish_t *o = &fish[k];
            if (k == i || !o->on) continue;
            float dx = f->x - o->x, dy = (f->y - o->y) * 1.5f, d2 = dx * dx + dy * dy + 0.01f;
            float keep = small ? (o->leader > -1.5f ? 21 : o->size * 0.75f) : (o->leader > -1.5f ? 0 : (f->size + o->size) * 0.85f + 30);
            if (d2 < keep * keep) { float d = root(d2); sx += dx / d * (keep - d); sy += dy / d * (keep - d); }
            if (small && o->leader == f->leader && d2 < 130 * 130) { mx += o->vx; my += o->vy; cx += o->x; cy += o->y; n++; }
        }
        ax += sx * (small ? 9 : 1.6f); ay += sy * (small ? 7 : 1.4f);
        if (n) { ax += (mx / n - f->vx) * 1.3f + (cx / n - f->x) * 0.9f; ay += (my / n - f->vy) * 1.3f + (cy / n - f->y) * 0.9f; }
        if (small && f->leader >= 0) {
            fish_t *l = &fish[(int)f->leader];
            ax += (l->x - f->x) * 1.1f + l->vx * 0.6f; ay += (l->y + l->size * 0.1f - f->y) * 1.4f;
        }
        ay += (h * f->deep + wave(t * 0.23f + i * 1.7f) * h * (small ? 0.09f : 0.035f) - f->y) * (small ? 0.55f : 0.5f);
        float wall = 70 + f->size * 0.6f;
        if (f->x < wall) ax += (wall - f->x) * 3; if (f->x > w - wall) ax -= (f->x - w + wall) * 3;
        ax += wave(t * 0.11f + i * 2.9f) * 10 * f->zest;
        float lx = f->x - f->size * 0.6f, ly = f->y - f->size * 0.4f;
        if (lx < keepx && ly < keepy) { if (keepx - lx < keepy - ly) ax += (keepx - lx) * 2 + 20; else ay += (keepy - ly) * 2 + 20; }
        f->vx += ax * dt; f->vy += ay * dt;
        f->vy *= 1 - 1.7f * dt;
        float s = root(f->vx * f->vx + f->vy * f->vy) + 0.001f, to = s + (want - s) * 1.6f * dt;
        if (to > want * 2.4f) to = want * 2.4f;
        f->vx *= to / s; f->vy *= to / s;
        if (__builtin_fabsf(f->vy) > __builtin_fabsf(f->vx) * 0.7f + 6) f->vy *= 0.92f;
        f->x += f->vx * dt; f->y += f->vy * dt;
        if (f->y < h * 0.09f) f->y = h * 0.09f; if (f->y > h * 0.9f) f->y = h * 0.9f;
        f->beat += dt * (1.6f + to * (small ? 0.2f : 0.1f));
    }
}
