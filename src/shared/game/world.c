#include "openbc/world.h"
#include "openbc/json_parse.h"
#include "openbc/movement.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* An atmosphere does nothing up to the first speed, and all it can from the second. */
#define BURN_MIN_SPEED  0.5f
#define BURN_FULL_SPEED 7.5f

/* --- Loading --- */

static json_value_t *read_json(const char *path, bool *damaged)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *text = size > 0 ? malloc((size_t)size + 1) : NULL;
    json_value_t *root = NULL;
    if (text) {
        text[fread(text, 1, (size_t)size, f)] = '\0';
        root = json_parse(text);
        free(text);
    }
    fclose(f);
    *damaged = !root;
    return root;
}

/* False unless all are there and finite: a body in the wrong place kills ships. */
static bool read_floats(const json_value_t *arr, f32 *out, size_t count)
{
    if (json_array_len(arr) != count) return false;
    for (size_t i = 0; i < count; i++) {
        const json_value_t *v = json_array_get(arr, i);
        if (!v || v->type != JSON_NUMBER) return false;
        out[i] = (f32)json_number(v);
        if (!isfinite(out[i])) return false;
    }
    return true;
}

static bool load_body(bc_body_t *b, const json_value_t *obj)
{
    static const char *const kinds[] = { "planet", "sun", "asteroid" };
    const char *kind = json_string(json_get(obj, "kind"));
    const char *name = json_string(json_get(obj, "name"));
    f32 at[3];
    int k = 0;
    while (k < 3 && (!kind || strcmp(kind, kinds[k]) != 0)) k++;
    if (k == 3 || !read_floats(json_get(obj, "position"), at, 3)) return false;

    b->kind = (bc_body_kind_t)k;
    snprintf(b->name, sizeof(b->name), "%s", name ? name : kinds[k]);
    b->pos = (bc_vec3_t){ at[0], at[1], at[2] };
    b->radius = (f32)json_number(json_get(obj, "radius"));
    b->extent = (f32)json_number(json_get(obj, "extent"));
    b->atmosphere = (f32)json_number(json_get(obj, "atmosphere"));
    b->shield_damage = (f32)json_number(json_get(obj, "shield_damage"));
    b->hull_damage = (f32)json_number(json_get(obj, "hull_damage"));
    if (b->extent <= 0.0f) b->extent = b->radius;
    return b->radius > 0.0f;
}

static bool load_nebula(bc_nebula_t *n, const json_value_t *obj)
{
    const json_value_t *spheres = json_get(obj, "spheres");
    size_t count = json_array_len(spheres);
    if (count == 0 || count > BC_MAX_NEBULA_SPHERES) return false;
    for (size_t i = 0; i < count; i++) {
        f32 s[4];
        if (!read_floats(json_array_get(spheres, i), s, 4)) return false;
        n->centre[i] = (bc_vec3_t){ s[0], s[1], s[2] };
        n->radius[i] = s[3];
    }
    n->sphere_count = (int)count;
    n->shield_damage = (f32)json_number(json_get(obj, "shield_damage"));
    n->hull_damage = (f32)json_number(json_get(obj, "hull_damage"));
    const json_value_t *sensors = json_get(obj, "sensors");
    n->sensors = 1.0f;
    if (sensors) {
        if (sensors->type != JSON_NUMBER) return false;
        n->sensors = (f32)json_number(sensors);
        if (!(n->sensors >= 0.0f && isfinite(n->sensors))) return false;
    }
    return true;
}

/* A truth value if there is one; anything else in its place is a damaged map. */
static bool read_flag(const json_value_t *obj, const char *key, bool *out)
{
    const json_value_t *v = json_get(obj, key);
    if (v && v->type != JSON_BOOL) return false;
    *out = v && json_bool(v);
    return true;
}

/* A number of at least low if there is one, else what it is without. */
static bool read_least(const json_value_t *obj, const char *key, f32 without, f32 low, f32 *out)
{
    const json_value_t *v = json_get(obj, key);
    *out = without;
    if (!v) return true;
    if (v->type != JSON_NUMBER) return false;
    *out = (f32)json_number(v);
    return isfinite(*out) && *out >= low;
}

static bool load_ship(bc_map_ship_t *s, const json_value_t *obj)
{
    static const char *const fires[] = { "never", "when shot at", "on sight" };
    const char *name = json_string(json_get(obj, "name"));
    const json_value_t *fire = json_get(obj, "fires");
    f32 at[3], fwd[3] = { 0.0f, 1.0f, 0.0f }, up[3] = { 0.0f, 0.0f, 1.0f }, species, team;

    memset(s, 0, sizeof(*s));
    if (!name || !*name || strlen(name) >= sizeof(s->name) ||
        !read_least(obj, "species", 0.0f, 1.0f, &species) || !(species >= 1.0f) ||
        species > 255.0f || !read_floats(json_get(obj, "position"), at, 3) ||
        (json_get(obj, "forward") && !read_floats(json_get(obj, "forward"), fwd, 3)) ||
        (json_get(obj, "up") && !read_floats(json_get(obj, "up"), up, 3)) ||
        !read_least(obj, "hull", 1.0f, 0.0f, &s->hull) || !(s->hull > 0.0f && s->hull <= 1.0f) ||
        !read_least(obj, "team", (f32)BC_NO_TEAM, 0.0f, &team) ||
        !read_least(obj, "fires_after", 0.0f, 0.0f, &s->fires_after) ||
        !read_least(obj, "fires_within", 0.0f, 0.0f, &s->fires_within) ||
        !read_flag(obj, "new_round", &s->new_round) ||
        !read_flag(obj, "ends_round", &s->ends_round) || !read_flag(obj, "scores", &s->scores))
        return false;
    if (json_get(obj, "team") && team != 0.0f && team != 1.0f) return false;
    if (fire) {
        const char *how = json_string(fire);
        int k = 0;
        while (k < 3 && (!how || strcmp(how, fires[k]) != 0)) k++;
        if (k == 3) return false;
        s->fires = (bc_fires_t)k;
    }
    memcpy(s->name, name, strlen(name) + 1);
    s->species = (u16)species;
    s->team = (u8)team;
    s->pos = (bc_vec3_t){ at[0], at[1], at[2] };
    s->fwd = bc_vec3_normalize((bc_vec3_t){ fwd[0], fwd[1], fwd[2] });
    s->up = bc_vec3_normalize((bc_vec3_t){ up[0], up[1], up[2] });
    /* Gone for good it would end every round there is. */
    if (s->ends_round) s->new_round = true;
    return bc_vec3_len(bc_vec3_cross(s->fwd, s->up)) > 0.9f;      /* across each other */
}

/* The bodies, nebulae and ships of one place, added to what the world holds. */
static bool load_place(bc_world_t *world, const json_value_t *root, u8 place)
{
    const json_value_t *bodies = json_get(root, "bodies");
    const json_value_t *nebulae = json_get(root, "nebulae");
    size_t body_count = json_array_len(bodies), nebula_count = json_array_len(nebulae);
    const json_value_t *ships = json_get(root, "ships");
    size_t ship_count = json_array_len(ships);
    const char *name = json_string(json_get(root, "name"));
    if (!name || !*name || strlen(name) >= sizeof(world->name) ||
        ship_count > (size_t)(BC_MAX_MAP_SHIPS - world->ship_count) ||
        body_count > (size_t)(BC_MAX_BODIES - world->body_count) ||
        nebula_count > (size_t)(BC_MAX_NEBULAE - world->nebula_count))
        return false;

    for (size_t i = 0; i < body_count; i++) {
        bc_body_t *b = &world->bodies[world->body_count];
        if (!load_body(b, json_array_get(bodies, i))) return false;
        b->place = place;
        world->body_count++;
    }
    for (size_t i = 0; i < nebula_count; i++) {
        bc_nebula_t *n = &world->nebulae[world->nebula_count];
        if (!load_nebula(n, json_array_get(nebulae, i))) return false;
        n->place = place;
        world->nebula_count++;
    }
    for (size_t i = 0; i < ship_count; i++) {
        bc_map_ship_t *s = &world->ships[world->ship_count];
        if (!load_ship(s, json_array_get(ships, i))) return false;
        s->place = place;
        world->ship_count++;
    }
    memcpy(world->places[place], name, strlen(name) + 1);
    return true;
}

bool bc_world_load(bc_world_t *world, const char *data_dir, int system, bool *damaged)
{
    memset(world, 0, sizeof(*world));
    return bc_world_add(world, data_dir, system, damaged);
}

const char *const bc_single_systems[] = {
    "Alioth", "Artrus", "Ascella", "Beol", "Biranu", "Chambana", "DryDock", "Geble",
    "Itari", "Nepenthe", "OmegaDraconis", "Ona", "Prendel", "Riha", "Savoy", "Serris",
    "Tevron", "Tezle", "Voltair", "XiEntrades", "Yiles", NULL
};
const char *const bc_station_systems[] = { "Starbase12", "Vesuvi", NULL };

/* <stem>.json is where players start, <stem>-K.json each place besides. */
static bool add_places(bc_world_t *world, const char *data_dir, const char *stem,
                       bool *damaged)
{
    const int before = world->place_count;
    *damaged = false;
    world->unfit[0] = '\0';

    for (int place = 0; before + place <= BC_MAX_PLACES; place++) {
        char path[512];
        if (place)
            snprintf(path, sizeof(path), "%s/maps/%s-%d.json", data_dir, stem, place);
        else
            snprintf(path, sizeof(path), "%s/maps/%s.json", data_dir, stem);
        bool broken = false;
        json_value_t *root = read_json(path, &broken);
        if (!root && !broken) break;
        /* A mod may have a map that is another on each player's machine. */
        const char *unfit = place ? NULL : json_string(json_get(root, "unfit"));
        if (unfit) {
            snprintf(world->unfit, sizeof(world->unfit), "%s", *unfit ? unfit : "no reason given");
            json_free(root);
            return false;
        }
        /* One file more than a map can have places is refused, not left out. */
        bool ok = root && before + place < BC_MAX_PLACES &&
                   load_place(world, root, (u8)(before + place));
        json_free(root);
        if (!ok) {
            memset(world, 0, sizeof(*world));
            *damaged = true;
            fprintf(stderr, "world: %s is not a map, or is more than the server takes\n",
                    path);
            return false;
        }
        world->place_count = before + place + 1;
    }
    if (world->place_count == before) return false;
    memcpy(world->name, world->places[0], sizeof(world->name));
    return true;
}

bool bc_world_add(bc_world_t *world, const char *data_dir, int system, bool *damaged)
{
    char stem[48];
    if (system != BC_SINGLE_SYSTEMS && system != BC_STATION_SYSTEMS) {
        snprintf(stem, sizeof(stem), "system-%d", system);
        return add_places(world, data_dir, stem, damaged);
    }
    const bool stations = system == BC_STATION_SYSTEMS;
    const char *const *names = stations ? bc_station_systems : bc_single_systems;
    for (int i = 0; names[i]; i++) {
        snprintf(stem, sizeof(stem), "%s-%s", stations ? "stations" : "single", names[i]);
        if (!add_places(world, data_dir, stem, damaged)) return false;
    }
    return true;
}

int bc_world_place(const bc_world_t *world, const char *name, int len)
{
    for (int i = 0; name && len > 0 && i < world->place_count; i++)
        if (strlen(world->places[i]) == (size_t)len &&
            memcmp(world->places[i], name, (size_t)len) == 0)
            return i;
    return -1;
}

static bool is_named(const char *held, const char *name, int len)
{
    return strlen(held) == (size_t)len && memcmp(held, name, (size_t)len) == 0;
}

int bc_world_visit(bc_world_t *world, const char *name, int len)
{
    if (!world->place_count || !name || len <= 0 || len >= BC_MAP_NAME) return -1;
    const int here = bc_world_place(world, name, len);
    if (here >= 0) return here;
    for (int i = 0; i < world->elsewhere_count; i++)
        if (is_named(world->elsewhere[i], name, len)) return BC_MAX_PLACES + i;
    /* No stock game gets past the table. What is past it is one place without a name. */
    if (world->elsewhere_count == BC_MAX_ELSEWHERE) return BC_MAX_PLACES + BC_MAX_ELSEWHERE;
    char *kept = world->elsewhere[world->elsewhere_count];
    memcpy(kept, name, (size_t)len);
    kept[len] = '\0';
    return BC_MAX_PLACES + world->elsewhere_count++;
}

const char *bc_world_place_name(const bc_world_t *world, u8 place)
{
    if (place < world->place_count) return world->places[place];
    const int k = (int)place - BC_MAX_PLACES;
    return k >= 0 && k < world->elsewhere_count ? world->elsewhere[k] : "";
}

/* --- Ships --- */

const bc_body_t *bc_world_touched(const bc_world_t *world, const bc_ship_state_t *ship,
                                  const bc_ship_class_t *cls)
{
    for (int i = 0; i < world->body_count; i++) {
        const bc_body_t *b = &world->bodies[i];
        /* A client reports what its ship does to an asteroid. */
        if (b->kind == BC_BODY_ASTEROID || !bc_places_meet(b->place, ship->place)) continue;
        if (bc_vec3_dist(ship->pos, b->pos) < b->radius + cls->radius) return b;
    }
    return NULL;
}

int bc_world_sources(const bc_world_t *world)
{
    return world->body_count + world->nebula_count;
}

static bool in_nebula(const bc_nebula_t *n, bc_vec3_t pos, f32 radius)
{
    for (int i = 0; i < n->sphere_count; i++)
        if (bc_vec3_dist(pos, n->centre[i]) <= n->radius[i] + radius) return true;
    return false;
}

bool bc_world_in_nebula(const bc_world_t *world, u8 place, bc_vec3_t pos, f32 radius)
{
    for (int i = 0; i < world->nebula_count; i++)
        if (bc_places_meet(world->nebulae[i].place, place) &&
            in_nebula(&world->nebulae[i], pos, radius)) return true;
    return false;
}

bool bc_world_burn(const bc_world_t *world, int source, const bc_ship_state_t *ship,
                   const bc_ship_class_t *cls, f32 *shields, f32 *hull)
{
    f32 share = 1.0f;
    if (source >= world->body_count) {
        const bc_nebula_t *n = &world->nebulae[source - world->body_count];
        *shields = n->shield_damage;
        *hull = n->hull_damage;
        if (!bc_places_meet(n->place, ship->place) || (*shields <= 0.0f && *hull <= 0.0f))
            return false;
        return in_nebula(n, ship->pos, cls->radius);
    }

    const bc_body_t *b = &world->bodies[source];
    if (!bc_places_meet(b->place, ship->place) || b->atmosphere <= 0.0f ||
        (b->shield_damage <= 0.0f && b->hull_damage <= 0.0f))
        return false;
    f32 height = bc_vec3_dist(ship->pos, b->pos) - b->radius;
    f32 speed = bc_vec3_len(ship->vel);
    if (height < 0.0f || height >= b->atmosphere || speed <= BURN_MIN_SPEED) return false;
    share = 1.0f - height / b->atmosphere;
    if (speed < BURN_FULL_SPEED) share *= speed / BURN_FULL_SPEED;
    *shields = b->shield_damage * share;
    *hull = b->hull_damage * share;
    return true;
}

/* --- Shots --- */

/* Where a way from one point to another goes in and out of a ball, as parts of the
 * way. False if the line misses it. */
static bool cross_ball(bc_vec3_t from, bc_vec3_t to, bc_vec3_t centre, f32 radius,
                       f32 *in, f32 *out)
{
    bc_vec3_t way = bc_vec3_sub(to, from), off = bc_vec3_sub(from, centre);
    f32 a = bc_vec3_dot(way, way);
    f32 c = bc_vec3_dot(off, off) - radius * radius;
    if (a <= 0.0f) return false;
    f32 half = bc_vec3_dot(off, way);
    f32 root = half * half - a * c;
    if (root < 0.0f) return false;
    root = sqrtf(root);
    *in = (-half - root) / a;
    *out = (-half + root) / a;
    return true;
}

/* --- Sensors --- */

/* The parts of a way of this length that a nebula's spheres count, added up. The
 * original has a fault here, which players know as the game: where the way goes
 * through a ball, the second figure is measured from the far end, so what counts can
 * be less than nothing. */
static f32 counted_in(const bc_nebula_t *n, bc_vec3_t from, bc_vec3_t to, f32 length)
{
    f32 start[BC_MAX_NEBULA_SPHERES], end[BC_MAX_NEBULA_SPHERES];
    int count = 0;
    for (int i = 0; i < n->sphere_count; i++) {
        f32 in, out, r = n->radius[i];
        bool crosses = cross_ball(from, to, n->centre[i], r, &in, &out);
        bool enters = crosses && in >= 0.0f && in <= 1.0f;
        bool leaves = crosses && out >= 0.0f && out <= 1.0f;
        if (enters && leaves) {
            start[count] = in;
            end[count++] = 1.0f - out;
        } else if (enters || leaves) {
            f32 at = enters ? in : out;
            bool nearer = bc_vec3_dist(from, n->centre[i]) < bc_vec3_dist(to, n->centre[i]);
            start[count] = nearer ? 0.0f : at;
            end[count++] = nearer ? at : 1.0f;
        } else if (bc_vec3_dist(from, n->centre[i]) < r &&
                   bc_vec3_dist(to, n->centre[i]) < r) {
            start[count] = 0.0f;
            end[count++] = 1.0f;
            break;
        }
    }

    f32 sum = 0.0f;
    for (int i = 0; i < count; i++) {
        /* Joined as the original joins them, in this order of the cases. */
        for (int k = i + 1; k < count; ) {
            if (start[k] <= start[i] && end[k] >= end[i]) {
                start[i] = start[k];
                end[i] = end[k];
            } else if (start[i] <= start[k] && end[i] >= end[k]) {
                /* the other is within this one */
            } else if (start[k] <= end[i]) {
                end[i] = end[k];
            } else if (end[k] >= start[i]) {
                start[i] = start[k];
            } else {
                k++;
                continue;
            }
            count--;
            for (int m = k; m < count; m++) {
                start[m] = start[m + 1];
                end[m] = end[m + 1];
            }
        }
        sum += (end[i] - start[i]) * length;
    }
    return sum;
}

f32 bc_world_seen_distance(const bc_world_t *world, u8 place, bc_vec3_t from,
                           bc_vec3_t to)
{
    f32 length = bc_vec3_dist(from, to), seen = length;
    for (int i = 0; i < world->nebula_count; i++) {
        const bc_nebula_t *n = &world->nebulae[i];
        if (n->sensors != 1.0f && bc_places_meet(n->place, place))
            seen += (n->sensors - 1.0f) * counted_in(n, from, to, length);
    }
    return seen;
}

/* --- Shots, continued --- */

bool bc_world_hides(const bc_world_t *world, u8 place, bc_vec3_t from, bc_vec3_t to)
{
    for (int i = 0; i < world->body_count; i++) {
        const bc_body_t *b = &world->bodies[i];
        f32 in, out;
        if (b->kind == BC_BODY_ASTEROID || !bc_places_meet(b->place, place) ||
            !cross_ball(from, to, b->pos, b->extent, &in, &out)) continue;
        /* Two ships within the glow of a sun do see each other. */
        if ((in >= 0.0f && in <= 1.0f) || (out >= 0.0f && out <= 1.0f)) return true;
    }
    return false;
}

const bc_body_t *bc_world_stops(const bc_world_t *world, u8 place, bc_vec3_t from,
                                bc_vec3_t to, bool rocks_only, bc_vec3_t *point)
{
    const bc_body_t *first = NULL;
    f32 nearest = 1.0f;
    for (int i = 0; i < world->body_count; i++) {
        const bc_body_t *b = &world->bodies[i];
        bool rock = b->kind == BC_BODY_ASTEROID;
        if ((rocks_only && !rock) || !bc_places_meet(b->place, place)) continue;
        f32 in = 0.0f, out;
        /* A torpedo within a planet's ball ends where it is. A rock is no ball, and a
         * ship may lie closer to it than its average surface. */
        bool within = bc_vec3_dist(from, b->pos) < (rock ? b->radius : b->extent);
        if (within && rock) continue;
        if (!within &&
            (!cross_ball(from, to, b->pos, rock ? b->radius : b->extent, &in, &out) ||
             in < 0.0f)) continue;
        if (in > nearest) continue;
        nearest = in;
        first = b;
        *point = bc_vec3_add(from, bc_vec3_scale(bc_vec3_sub(to, from), in));
    }
    return first;
}

/* --- Places --- */

bool bc_world_is_free(const bc_world_t *world, u8 place, bc_vec3_t pos, f32 radius)
{
    for (int i = 0; i < world->body_count; i++) {
        const bc_body_t *b = &world->bodies[i];
        if (b->place == place && bc_vec3_dist(pos, b->pos) - b->extent <= radius) return false;
    }
    return true;
}
