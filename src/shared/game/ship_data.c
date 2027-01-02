#include "openbc/ship_data.h"
#include "openbc/json_parse.h"
#include "openbc/movement.h"
#include "openbc/hull.h"
#include "openbc/hull_model.h"
#include "openbc/combat.h"
#include <errno.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Data that does not fit is refused, never cut: a mod's ship short of half its guns
 * plays on as if nothing were wrong. Set by whatever finds such a thing while the
 * registry loads, at startup and on one thread. */
static bool s_over;

static void over(const char *what, const char *of, long have, long room)
{
    fprintf(stderr, "ship_data: '%s' has %ld %s, and there is room for %ld\n",
            of, have, what, room);
    s_over = true;
}

/* Helper: copy string from JSON value into fixed buffer */
static void copy_str(char *dst, size_t dst_size, const json_value_t *val)
{
    const char *s = json_string(val);
    if (s) {
        size_t len = strlen(s);
        if (len >= dst_size) {
            over("characters in a name", s, (long)len, (long)dst_size - 1);
            len = dst_size - 1;
        }
        memcpy(dst, s, len);
        dst[len] = '\0';
    }
}

/* A whole number that has to fit a field. */
static long read_count(const json_value_t *obj, const char *key, long room, const char *of)
{
    long n = json_int(json_get(obj, key));
    if (n < 0 || n > room) {
        over(key, of, n, room);
        return 0;
    }
    return n;
}

/* Helper: read a JSON array of floats into a C array */
static void read_float_array(const json_value_t *arr, f32 *out, int max_count)
{
    if (!arr || arr->type != JSON_ARRAY) return;
    size_t n = json_array_len(arr);
    if ((int)n > max_count) {
        over("numbers in a list", "a ship", (long)n, max_count);
        n = (size_t)max_count;
    }
    for (size_t i = 0; i < n; i++) {
        out[i] = (f32)json_number(json_array_get(arr, i));
    }
}

/* Helper: read bc_vec3_t from JSON array [x, y, z] */
static bc_vec3_t read_vec3(const json_value_t *arr)
{
    bc_vec3_t v = {0, 0, 0};
    if (!arr || arr->type != JSON_ARRAY || json_array_len(arr) < 3) return v;
    v.x = (f32)json_number(json_array_get(arr, 0));
    v.y = (f32)json_number(json_array_get(arr, 1));
    v.z = (f32)json_number(json_array_get(arr, 2));
    return v;
}

/* Two angles, the lower first. The data has some the other way round, and the
 * game does not: an arc read like that would hold no angle at all. */
static void read_limits(const json_value_t *arr, f32 *out)
{
    read_float_array(arr, out, 2);
    if (out[0] > out[1]) {
        f32 low = out[1];
        out[1] = out[0];
        out[0] = low;
    }
}

static bool load_vec3(const json_value_t *arr, bc_vec3_t *out)
{
    if (json_array_len(arr) != 3) return false;
    out->x = (f32)json_number(json_array_get(arr, 0));
    out->y = (f32)json_number(json_array_get(arr, 1));
    out->z = (f32)json_number(json_array_get(arr, 2));
    return true;
}

static bool load_subsystem(bc_subsystem_def_t *ss, const json_value_t *obj)
{
    memset(ss, 0, sizeof(*ss));
    copy_str(ss->name, sizeof(ss->name), json_get(obj, "name"));
    copy_str(ss->type, sizeof(ss->type), json_get(obj, "type"));
    ss->position = read_vec3(json_get(obj, "position"));
    ss->damage_point = ss->position;
    ss->damage_point_known = load_vec3(json_get(obj, "damage_point"), &ss->damage_point);
    ss->radius = (f32)json_number(json_get(obj, "radius"));
    ss->max_condition = (f32)json_number(json_get(obj, "max_condition"));
    ss->disabled_pct = (f32)json_number(json_get(obj, "disabled_pct"));
    ss->is_critical = json_bool(json_get(obj, "is_critical"));
    ss->is_targetable = json_bool(json_get(obj, "is_targetable"));
    ss->repair_complexity = (f32)json_number(json_get(obj, "repair_complexity"));

    /* Weapon fields (phaser, pulse, tractor) */
    ss->max_damage = (f32)json_number(json_get(obj, "max_damage"));
    ss->max_charge = (f32)json_number(json_get(obj, "max_charge"));
    ss->min_firing_charge = (f32)json_number(json_get(obj, "min_firing_charge"));
    ss->recharge_rate = (f32)json_number(json_get(obj, "recharge_rate"));
    ss->discharge_rate = (f32)json_number(json_get(obj, "discharge_rate"));
    ss->max_damage_distance = (f32)json_number(json_get(obj, "max_damage_distance"));
    ss->damage_radius_factor = (f32)json_number(json_get(obj, "damage_radius_factor"));
    if (ss->damage_radius_factor <= 0.0f) ss->damage_radius_factor = BC_PHASER_HIT_RADIUS;
    ss->weapon_id = (u8)read_count(obj, "weapon_id", 255, ss->name);
    copy_str(ss->projectile, sizeof(ss->projectile), json_get(obj, "projectile"));
    const json_value_t *cooldown = json_get(obj, "cooldown_time");
    ss->cooldown_time = cooldown ? (f32)json_number(cooldown) : BC_DEFAULT_COOLDOWN;

    /* Orientation */
    ss->forward = read_vec3(json_get(obj, "forward"));
    ss->up = read_vec3(json_get(obj, "up"));
    read_limits(json_get(obj, "arc_width"), ss->arc_width);
    read_limits(json_get(obj, "arc_height"), ss->arc_height);
    ss->length = (f32)json_number(json_get(obj, "length"));
    ss->width = (f32)json_number(json_get(obj, "width"));

    /* Torpedo tube */
    ss->reload_delay = (f32)json_number(json_get(obj, "reload_delay"));
    ss->max_ready = json_int(json_get(obj, "max_ready"));
    ss->immediate_delay = (f32)json_number(json_get(obj, "immediate_delay"));
    ss->direction = read_vec3(json_get(obj, "direction"));
    if (!strcmp(ss->type, "torpedo_tube") && bc_vec3_len(ss->direction) < 0.5f)
        ss->direction = (bc_vec3_t){ 0.0f, 1.0f, 0.0f };        /* as the game has a tube that says none */
    ss->right = read_vec3(json_get(obj, "right"));

    /* Tractor */
    ss->normal_power = (f32)json_number(json_get(obj, "normal_power"));

    /* Cloak */
    ss->cloak_strength = (f32)json_number(json_get(obj, "cloak_strength"));

    /* Repair */
    ss->max_repair_points = (f32)json_number(json_get(obj, "max_repair_points"));
    ss->num_repair_teams = json_int(json_get(obj, "num_repair_teams"));

    ss->parent_idx = -1; /* set during serialization list loading */

    return true;
}

/* A phaser bank is an arc around the position in the data. It is hit, and fires,
 * from the middle of that arc. */
static void centre_phaser_bank(bc_subsystem_def_t *ss)
{
    if (strcmp(ss->type, "phaser") != 0) return;
    ss->arc_centre = ss->position;
    f32 middle = (ss->arc_width[0] + ss->arc_width[1]) * 0.5f;
    bc_vec3_t right = bc_vec3_cross(ss->forward, ss->up);
    ss->position = bc_vec3_add(ss->position,
        bc_vec3_add(bc_vec3_scale(ss->forward, cosf(middle) * ss->length),
                    bc_vec3_scale(right, sinf(middle) * ss->width)));
    if (!ss->damage_point_known) ss->damage_point = ss->position;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* The points of the hull, a layer's in the order of its filled cells. */
static bool load_points(bc_hull_shape_t *h, const json_value_t *rows)
{
    if (json_array_len(rows) != (size_t)h->cells[2]) return false;
    int layer = h->cells[0] * h->cells[1], n = 0;
    for (int z = 0; z < h->cells[2]; z++) {
        const char *text = json_string(json_array_get(rows, (size_t)z));
        if (!text) return false;
        size_t at = 0, len = strlen(text);
        for (int i = 0; i < layer; i++) {
            int cell = z * layer + i;
            if (cell % 64 == 0) h->points_before[cell / 64] = (u32)n;
            if (!((h->filled[cell / 8] >> (cell % 8)) & 1)) continue;
            if (at + 3 > len || n >= BC_HULL_MAX_POINTS) return false;
            int across = hex_digit(text[at]), forward = hex_digit(text[at + 1]);
            int up = hex_digit(text[at + 2]);
            if (across < 0 || forward < 0 || up < 0) return false;
            h->point[n++] = (u16)((across << 8) | (forward << 4) | up);
            at += 3;
        }
        if (at != len) return false;
    }
    h->points = n;
    h->lies = calloc(n ? (size_t)n : 1, sizeof(h->lies[0]));
    return true;
}

static int base64_digit(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    return c == '+' ? 62 : c == '/' ? 63 : -1;
}

static void fill(bc_hull_shape_t *h, int cell)
{
    h->filled[cell / 8] |= (u8)(1 << (cell % 8));
}

/* A layer as base64 of the lengths of its runs, empty and filled in turn from an empty
 * one, seven bits to a byte with the low ones first and the top bit for more to come.
 * The runs make up the layer exactly. */
static bool load_runs(bc_hull_shape_t *h, int first, int layer, const char *text)
{
    u32 bits = 0, run = 0;
    int held = 0, shift = 0, at = 0;
    bool set = false;
    for (; *text; text++) {
        int digit = base64_digit(*text);
        if (digit < 0) return false;
        bits = ((bits << 6) | (u32)digit) & 0x3FFF;
        held += 6;
        if (held < 8) continue;
        held -= 8;
        u32 byte = (bits >> held) & 0xFF;
        if (shift > 21) return false;
        run |= (byte & 0x7F) << shift;
        shift += 7;
        if (byte & 0x80) continue;
        if (run > (u32)(layer - at)) return false;
        for (u32 i = 0; set && i < run; i++) fill(h, first + at + (int)i);
        at += (int)run;
        set = !set;
        run = 0;
        shift = 0;
    }
    return at == layer && shift == 0;
}

/* A layer as a hex digit for each four cells. */
static bool load_digits(bc_hull_shape_t *h, int first, int layer, const char *text)
{
    if (strlen(text) * 4 != (size_t)layer) return false;
    for (int i = 0; i < layer; i++) {
        int digit = hex_digit(text[i / 4]);
        if (digit < 0) return false;
        if (digit & (8 >> (i % 4))) fill(h, first + i);
    }
    return true;
}

/* hull.json, written by tools/hull_shapes.py. Without it a ship is hit as a ball. */
static bool load_hull(bc_hull_shape_t *h, const json_value_t *obj)
{
    const json_value_t *cells = json_get(obj, "cells"), *rows = json_get(obj, "runs");
    bool packed = rows != NULL;
    if (!packed) rows = json_get(obj, "filled");
    if (!load_vec3(json_get(obj, "low"), &h->low) ||
        !load_vec3(json_get(obj, "high"), &h->high) || json_array_len(cells) != 3)
        return false;
    int total = 1;
    for (int i = 0; i < 3; i++) {
        h->cells[i] = json_int(json_array_get(cells, (size_t)i));
        if (h->cells[i] < 1 || h->cells[i] > BC_HULL_MAX_CELLS / total) return false;
        total *= h->cells[i];
    }
    if (!bc_hull_box_ok(h->low, h->high) ||
        json_array_len(rows) != (size_t)h->cells[2])
        return false;
    int layer = h->cells[0] * h->cells[1];
    for (int z = 0; z < h->cells[2]; z++) {
        const char *text = json_string(json_array_get(rows, (size_t)z));
        if (!text || !(packed ? load_runs : load_digits)(h, z * layer, layer, text))
            return false;
    }
    /* A shape with nothing in it has no place nearest to anything: as no shape. */
    bool any = false;
    for (int i = 0; i < (total + 7) / 8; i++) any = any || h->filled[i] != 0;
    if (!any) return false;
    h->has_shield_box = load_vec3(json_get(obj, "shield_low"), &h->shield_low) &&
                        load_vec3(json_get(obj, "shield_high"), &h->shield_high);
    if (h->has_shield_box && !bc_hull_box_ok(h->shield_low, h->shield_high)) {
        fprintf(stderr, "ship_data: a shield box of no size: the hull's is used\n");
        h->has_shield_box = false;
    }
    const json_value_t *surface = json_get(obj, "surface");
    if (surface && !load_points(h, surface)) {
        fprintf(stderr, "ship_data: the points of a hull do not match its cells\n");
        h->points = 0;
    }
    h->known = true;
    return true;
}

/* Sizes that follow from where the systems are. */
static void finish_geometry(bc_ship_class_t *ship)
{
    f32 max_dist = 0.0f;
    for (int i = 0; i < ship->subsystem_count; i++) {
        f32 d = bc_vec3_len(ship->subsystems[i].position);
        if (d > max_dist) max_dist = d;
    }
    ship->bounding_extent = max_dist > 0.0f ? max_dist : 1.0f;
    if (ship->radius <= 0.0f)
        ship->radius = ship->bounding_extent * BC_SHIP_RADIUS_GUESS;

    /* After the extent, which the banks' arcs have no part in. */
    for (int i = 0; i < ship->subsystem_count; i++)
        centre_phaser_bank(&ship->subsystems[i]);
}

/* 300 ms a torpedo and eight at once are more than any stock ship has. A mod's may have
 * 27 tubes loaded, or tubes that load faster than that. */
static void finish_tubes(bc_ship_class_t *ship)
{
    f32 a_second = 0.0f;
    ship->torpedo_ms = 300;
    ship->torpedo_burst = 0;
    for (int i = 0; i < ship->subsystem_count; i++) {
        const bc_subsystem_def_t *tube = &ship->subsystems[i];
        if (strcmp(tube->type, "torpedo_tube") != 0) continue;
        int ready = tube->max_ready > 1 ? tube->max_ready : 1;
        if (ready > 255) ready = 255;       /* and so no sum of them is too large */
        if (ship->torpedo_burst < 255) ship->torpedo_burst += ready;
        if (tube->reload_delay > 0.0f) a_second += (f32)ready / tube->reload_delay;
    }
    if (ship->torpedo_burst < 8) ship->torpedo_burst = 8;
    if (ship->torpedo_burst > 255) ship->torpedo_burst = 255;
    if (a_second * 300.0f > 1000.0f)
        ship->torpedo_ms = a_second < 100.0f ? (u32)(1000.0f / a_second) : 10;
}

/* Find a subsystem in the flat array by name. Returns index or -1. */
static int find_subsys_by_name(const bc_ship_class_t *ship, const char *name)
{
    for (int i = 0; i < ship->subsystem_count; i++) {
        if (strcmp(ship->subsystems[i].name, name) == 0) return i;
    }
    return -1;
}

/* Parse format string ("base", "powered", "power") to enum. */
static u8 parse_ss_format(const json_value_t *val)
{
    const char *s = json_string(val);
    if (!s) return BC_SS_FORMAT_BASE;
    if (strcmp(s, "powered") == 0) return BC_SS_FORMAT_POWERED;
    if (strcmp(s, "power") == 0)   return BC_SS_FORMAT_POWER;
    return BC_SS_FORMAT_BASE;
}

/* Parse power_mode (0=main-first, 1=backup-first, 2=backup-only).
 * Invalid/missing values default to mode 0. */
static u8 parse_power_mode(const json_value_t *val)
{
    int mode = json_int(val);
    if (mode < BC_POWER_MODE_MAIN_FIRST || mode > BC_POWER_MODE_BACKUP_ONLY)
        return BC_POWER_MODE_MAIN_FIRST;
    return (u8)mode;
}

/* Number the game gives a system, counted from its ship's own object ID. Only
 * classes seen in a stock capture have one; 0 = not known. used[] catches two
 * systems claiming the same number. */
static u8 parse_part(const bc_ship_class_t *ship, const json_value_t *obj,
                     bool used[256])
{
    int part = json_int(json_get(obj, "part"));
    if (part == 0) return 0;
    if (part > BC_MAX_SUBSYSTEMS) over("as a part number", ship->name, part,
                                       BC_MAX_SUBSYSTEMS);
    if (part < 0 || part > BC_MAX_SUBSYSTEMS || used[part]) {
        const char *name = json_string(json_get(obj, "name"));
        fprintf(stderr, "ship_data: '%s' part %d of '%s' is out of range or "
                "taken -- ignored\n", ship->name, part, name ? name : "?");
        return 0;
    }
    used[part] = true;
    return (u8)part;
}

/* A pod or nacelle, or a weapon group that can be hit. Without a place in the data, as
 * in older mods and for the groups of all stock ships, nothing hits it. Returns it if it
 * has one. */
static bc_subsystem_def_t *load_placed(bc_ship_class_t *ship, const json_value_t *obj, int slot)
{
    bc_vec3_t at;
    if (!load_vec3(json_get(obj, "position"), &at)) return NULL;
    if (ship->engine_count >= BC_MAX_ENGINE_PARTS) {
        over("pods, nacelles and weapon groups", ship->name, ship->engine_count + 1,
             BC_MAX_ENGINE_PARTS);
        return NULL;
    }
    load_subsystem(&ship->engines[ship->engine_count], obj);
    ship->engine_slot[ship->engine_count] = slot;
    return &ship->engines[ship->engine_count++];
}

/* Load the serialization list: one entry per top-level system, in JSON order,
 * with weapon mounts and engine nacelles kept as children of their system.
 *
 * The order and the nesting ARE the wire format. A stock client walks its own
 * list from start_index, and start_index counts top-level systems only, so an
 * extra or missing entry here shifts every later value onto the wrong system.
 * Checked against captured stock packets in tests/test_stock_vectors.c. */
/* Does a part end up among its own parts? A mod can write that; what goes through
 * a part's parts would then never end. */
static bool parts_loop(const bc_ship_class_t *ship)
{
    for (int i = 0; i < ship->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++) {
        int at = i, steps = 0;
        while (at >= 0 && at < ship->subsystem_count && at < BC_MAX_SUBSYSTEMS) {
            if (steps++ >= ship->subsystem_count) {
                fprintf(stderr, "ship_data: '%s' system '%s' is a part of itself\n",
                        ship->name, ship->subsystems[i].name);
                return true;
            }
            at = ship->subsystems[at].parent_idx;
        }
    }
    return false;
}

/* A system stands in the list once: a client has it once, and each time in the list would
 * take another of the ship's 255 numbers. */
static bool listed_twice(const bc_ship_class_t *ship, int hp_index, bool listed[])
{
    if (listed[hp_index]) {
        fprintf(stderr, "ship_data: '%s' lists the system '%s' twice\n",
                ship->name, ship->subsystems[hp_index].name);
        s_over = true;
        return true;
    }
    listed[hp_index] = true;
    return false;
}

static void load_serialization_list(bc_ship_class_t *ship, const json_value_t *arr)
{
    bc_ss_list_t *sl = &ship->ser_list;
    memset(sl, 0, sizeof(*sl));
    sl->reactor_entry_idx = -1;

    if (!arr || arr->type != JSON_ARRAY) {
        sl->total_hp_slots = ship->subsystem_count;
        return;
    }

    size_t n = json_array_len(arr);

    /* Next available HP slot for containers not in the flat subsystem array */
    int next_hp_slot = ship->subsystem_count;
    bool part_used[256] = { false };
    bool listed[BC_MAX_SUBSYSTEMS] = { false };

    for (size_t i = 0; i < n; i++) {
        const json_value_t *entry_obj = json_array_get(arr, i);

        u8  format = parse_ss_format(json_get(entry_obj, "format"));
        f32 normal_power = (f32)json_number(json_get(entry_obj, "normal_power"));
        u8  power_mode = BC_POWER_MODE_MAIN_FIRST;
        if (format == BC_SS_FORMAT_POWERED)
            power_mode = parse_power_mode(json_get(entry_obj, "power_mode"));

        /* Resolve the parent's hp_index + canonical max_condition. */
        const char *ename = json_string(json_get(entry_obj, "name"));
        int parent_hp = ename ? find_subsys_by_name(ship, ename) : -1;
        f32 parent_max;
        if (parent_hp >= 0) {
            if (listed_twice(ship, parent_hp, listed)) break;
            /* Use the flat subsystem's max_condition as the canonical value
             * (HP is initialized from the flat array in bc_ship_init, so the
             * serializer must use the same denominator). */
            parent_max = ship->subsystems[parent_hp].max_condition;
            /* The data files call the shield generator "base", but on the wire
             * it has a layout of its own. */
            if (format == BC_SS_FORMAT_BASE &&
                strcmp(ship->subsystems[parent_hp].type, "shield") == 0)
                format = BC_SS_FORMAT_SHIELD;
        } else {
            /* Synthetic container (e.g. weapon-system parent) not in the flat
             * subsystem array -- allocate a new HP slot for it.  If the slots
             * run out, reject the remainder rather than emit an out-of-bounds
             * hp_index. */
            if (next_hp_slot >= BC_MAX_SUBSYSTEMS) {
                fprintf(stderr,
                        "ship_data: '%s' serialization tree exceeds "
                        "BC_MAX_SUBSYSTEMS (%d) at entry '%s'\n",
                        ship->name, BC_MAX_SUBSYSTEMS,
                        ename ? ename : "(synthetic)");
                s_over = true;
                break;
            }
            parent_hp = next_hp_slot;
            parent_max = (f32)json_number(json_get(entry_obj, "max_condition"));
            next_hp_slot++;
        }

        if (sl->count >= BC_SS_MAX_ENTRIES) {
            fprintf(stderr,
                    "ship_data: '%s' has more than %d top-level systems\n",
                    ship->name, BC_SS_MAX_ENTRIES);
            s_over = true;
            break;
        }
        int entry_idx = sl->count++;
        bc_ss_entry_t *e = &sl->entries[entry_idx];
        e->format = format;
        e->hp_index = parent_hp;
        e->max_condition = parent_max;
        e->normal_power = normal_power;
        e->power_mode = power_mode;
        copy_str(e->weapons, sizeof(e->weapons), json_get(entry_obj, "weapons"));
        e->part = parse_part(ship, entry_obj, part_used);

        if (format == BC_SS_FORMAT_POWER)
            sl->reactor_entry_idx = entry_idx;

        /* Children, in child-array order. */
        const json_value_t *children = json_get(entry_obj, "children");
        if (children && children->type == JSON_ARRAY) {
            size_t cn = json_array_len(children);
            for (size_t c = 0; c < cn; c++) {
                if (e->child_count >= BC_SS_MAX_CHILDREN) {
                    fprintf(stderr,
                            "ship_data: '%s' system '%s' has more than %d "
                            "children\n",
                            ship->name, ename ? ename : "(synthetic)",
                            BC_SS_MAX_CHILDREN);
                    s_over = true;
                    break;
                }
                const json_value_t *child_obj = json_array_get(children, c);
                const char *cname = json_string(json_get(child_obj, "name"));
                int cidx = cname ? find_subsys_by_name(ship, cname) : -1;
                f32 cmax;
                if (cidx >= 0) {
                    if (listed_twice(ship, cidx, listed)) break;
                    cmax = ship->subsystems[cidx].max_condition;
                    /* Record the (real) parent's hp_index on the child subsystem. */
                    ship->subsystems[cidx].parent_idx = parent_hp;
                } else {
                    /* Synthetic child -- needs a fresh HP slot.  Reject rather
                     * than emit hp_index == BC_MAX_SUBSYSTEMS (out of bounds). */
                    if (next_hp_slot >= BC_MAX_SUBSYSTEMS) {
                        fprintf(stderr,
                                "ship_data: '%s' serialization tree exceeds "
                                "BC_MAX_SUBSYSTEMS (%d) at child '%s'\n",
                                ship->name, BC_MAX_SUBSYSTEMS,
                                cname ? cname : "(synthetic)");
                        s_over = true;
                        break;
                    }
                    cidx = next_hp_slot;
                    cmax = (f32)json_number(json_get(child_obj, "max_condition"));
                    load_placed(ship, child_obj, cidx);
                    next_hp_slot++;
                }
                e->child_hp_index[e->child_count] = cidx;
                e->child_max_condition[e->child_count] = cmax;
                e->child_part[e->child_count] = parse_part(ship, child_obj, part_used);
                e->child_count++;
            }
        }

        /* A mod's weapon group can be hit itself. It is of its weapons' kind. */
        bc_subsystem_def_t *group = parent_hp >= ship->subsystem_count
                                  ? load_placed(ship, entry_obj, parent_hp) : NULL;
        if (group) {
            int first = e->child_count > 0 ? e->child_hp_index[0] : -1;
            snprintf(group->type, sizeof(group->type), "%s",
                     first >= 0 && first < ship->subsystem_count
                     ? ship->subsystems[first].type : e->weapons);
        }
    }

    sl->total_hp_slots = next_hp_slot;
}

static void load_torpedo_types(bc_ship_class_t *ship, const json_value_t *obj)
{
    f32 types[BC_MAX_AMMO_TYPES] = { 0.0f };
    read_float_array(json_get(obj, "torpedo_types"), types, BC_MAX_AMMO_TYPES);
    for (int i = 0; i < BC_MAX_AMMO_TYPES; i++) {
        if (types[i] > 255.0f) over("as a torpedo type", ship->name, (long)types[i], 255);
        ship->torpedo_types[i] = (u8)types[i];
    }

    /* A slot the list leaves out holds none; without a list nothing is known. */
    const json_value_t *store = json_get(obj, "torpedo_store");
    f32 carried[BC_MAX_AMMO_TYPES] = { 0.0f };
    read_float_array(store, carried, BC_MAX_AMMO_TYPES);
    for (int i = 0; i < BC_MAX_AMMO_TYPES; i++)
        ship->torpedo_store[i] = store ? (i32)carried[i] : -1;
}

static void load_subsystems(bc_ship_class_t *ship, const json_value_t *arr)
{
    size_t n = json_array_len(arr);
    if ((int)n > BC_MAX_SUBSYSTEMS) {
        over("systems", ship->name, (long)n, BC_MAX_SUBSYSTEMS);
        n = BC_MAX_SUBSYSTEMS;
    }
    ship->subsystem_count = (int)n;
    int banks = 0, tubes = 0;
    for (size_t i = 0; i < n; i++) {
        load_subsystem(&ship->subsystems[i], json_array_get(arr, i));
        const char *type = ship->subsystems[i].type;
        banks += !strcmp(type, "phaser") || !strcmp(type, "pulse_weapon");
        tubes += !strcmp(type, "torpedo_tube");
    }
    /* What fire and charge are kept for, phasers and cannons together. */
    if (banks > BC_MAX_PHASER_BANKS)
        over("phaser banks and pulse cannons", ship->name, banks, BC_MAX_PHASER_BANKS);
    if (tubes > BC_MAX_TORPEDO_TUBES)
        over("torpedo tubes", ship->name, tubes, BC_MAX_TORPEDO_TUBES);
}

static void load_aiming(bc_ship_class_t *ship, const json_value_t *obj)
{
    const json_value_t *pulses = json_get(obj, "pulses_aimed"), *torpedoes = json_get(obj, "torpedoes_aimed");
    const bool said[2] = { pulses && pulses->type == JSON_BOOL, torpedoes && torpedoes->type == JSON_BOOL };
    ship->aiming_not_said = !said[0] || !said[1];
    ship->pulses_unaimed = said[0] && !json_bool(pulses);
    ship->torpedoes_unaimed = said[1] && !json_bool(torpedoes);
}

/* Without it, or where it is no blast a ship could have, the server reckons as the unmodded
 * game's scripts do. An endless one would hurt whoever is there without end. */
static void load_blast(bc_ship_class_t *ship, const json_value_t *obj)
{
    static const f64 MOST_DAMAGE = 1e8, MOST_REACH = 1e6;
    const json_value_t *said[2] = { json_get(obj, "blast_damage"), json_get(obj, "blast_reach") };
    if (!said[0] && !said[1]) return;
    f64 v[2] = { -1.0, -1.0 };
    for (int i = 0; i < 2; i++)
        if (said[i] && said[i]->type == JSON_NUMBER) v[i] = json_number(said[i]);
    if (!(v[0] >= 0.0 && v[0] <= MOST_DAMAGE && v[1] >= 0.0 && v[1] <= MOST_REACH)) {
        fprintf(stderr, "ship data: %s: its blast is not used: blast_damage goes from 0 to %.0f, "
                "blast_reach from 0 to %.0f\n", ship->name, MOST_DAMAGE, MOST_REACH);
        return;
    }
    ship->blast_known = true;
    ship->blast_damage = (f32)v[0];
    ship->blast_reach = (f32)v[1];
}

static bool load_ship(bc_ship_class_t *ship, const json_value_t *obj)
{
    copy_str(ship->name, sizeof(ship->name), json_get(obj, "name"));
    ship->species_id = (u16)read_count(obj, "species_id", 255, ship->name);
    ship->data_checksum = (u16)json_int(json_get(obj, "data_checksum"));
    const json_value_t *flyable = json_get(obj, "flyable");
    ship->server_only = flyable && !json_bool(flyable);
    const json_value_t *listed = json_get(obj, "in_menu");
    ship->off_menu = listed && !json_bool(listed);
    copy_str(ship->faction, sizeof(ship->faction), json_get(obj, "faction"));
    ship->species_known = json_get(obj, "species") != NULL;
    ship->species = json_int(json_get(obj, "species"));
    ship->stationary = json_bool(json_get(obj, "stationary"));
    copy_str(ship->attack_script, sizeof(ship->attack_script), json_get(obj, "attack_script"));
    ship->hull_hp = (f32)json_number(json_get(obj, "hull_hp"));
    ship->radius = (f32)json_number(json_get(obj, "radius"));
    ship->mass = (f32)json_number(json_get(obj, "mass"));
    load_blast(ship, obj);
    ship->rotational_inertia = (f32)json_number(json_get(obj, "rotational_inertia"));
    ship->sensor_range = (f32)json_number(json_get(obj, "sensor_range"));
    ship->max_speed = (f32)json_number(json_get(obj, "max_speed"));
    ship->max_accel = (f32)json_number(json_get(obj, "max_accel"));
    ship->max_angular_accel = (f32)json_number(json_get(obj, "max_angular_accel"));
    ship->max_angular_velocity = (f32)json_number(json_get(obj, "max_angular_velocity"));
    read_float_array(json_get(obj, "shield_hp"), ship->shield_hp, BC_MAX_SHIELD_FACINGS);
    read_float_array(json_get(obj, "shield_recharge"), ship->shield_recharge, BC_MAX_SHIELD_FACINGS);
    ship->phasers_single = json_bool(json_get(obj, "phasers_single"));
    ship->pulses_single = json_bool(json_get(obj, "pulses_single"));
    load_aiming(ship, obj);
    ship->can_cloak = json_bool(json_get(obj, "can_cloak"));
    ship->has_tractor = json_bool(json_get(obj, "has_tractor"));
    ship->torpedo_tubes = (u8)read_count(obj, "torpedo_tubes", BC_MAX_TORPEDO_TUBES, ship->name);
    ship->phaser_banks = (u8)read_count(obj, "phaser_banks", BC_MAX_PHASER_BANKS, ship->name);
    ship->pulse_weapons = (u8)read_count(obj, "pulse_weapons", BC_MAX_PHASER_BANKS, ship->name);
    ship->tractor_beams = (u8)read_count(obj, "tractor_beams", 255, ship->name);
    load_torpedo_types(ship, obj);
    ship->max_repair_points = (f32)json_number(json_get(obj, "max_repair_points"));
    ship->num_repair_teams = json_int(json_get(obj, "num_repair_teams"));
    ship->damage_radius_multiplier = 1.0f;
    ship->damage_falloff_multiplier = 1.0f;

    /* Subsystems */
    json_value_t *subs = json_get(obj, "subsystems");
    if (subs && subs->type == JSON_ARRAY) load_subsystems(ship, subs);

    finish_geometry(ship);
    finish_tubes(ship);

    /* Serialization list (must be after subsystems are loaded) */
    load_serialization_list(ship, json_get(obj, "serialization_list"));

    /* Power plant parameters */
    ship->power_output = (f32)json_number(json_get(obj, "power_output"));
    ship->main_battery_limit = (f32)json_number(json_get(obj, "main_battery_limit"));
    ship->backup_battery_limit = (f32)json_number(json_get(obj, "backup_battery_limit"));
    ship->main_conduit_capacity = (f32)json_number(json_get(obj, "main_conduit_capacity"));
    ship->backup_conduit_capacity = (f32)json_number(json_get(obj, "backup_conduit_capacity"));

    return !parts_loop(ship);
}

static bool load_projectile(bc_projectile_def_t *proj, const json_value_t *obj)
{
    memset(proj, 0, sizeof(*proj));
    copy_str(proj->name, sizeof(proj->name), json_get(obj, "name"));
    copy_str(proj->script, sizeof(proj->script), json_get(obj, "script"));
    proj->net_type_id = (u8)read_count(obj, "net_type_id", 255, proj->name);
    proj->wire_kind = (u8)read_count(obj, "wire_kind", 255, proj->name);
    proj->damage = (f32)json_number(json_get(obj, "damage"));
    proj->launch_speed = (f32)json_number(json_get(obj, "launch_speed"));
    proj->power_cost = (f32)json_number(json_get(obj, "power_cost"));
    proj->guidance_lifetime = (f32)json_number(json_get(obj, "guidance_lifetime"));
    proj->max_angular_accel = (f32)json_number(json_get(obj, "max_angular_accel"));
    proj->lifetime = (f32)json_number(json_get(obj, "lifetime"));
    proj->damage_radius_factor = (f32)json_number(json_get(obj, "damage_radius_factor"));
    return true;
}

/* A file that is there but could not be read: the load fails. Taken for missing, it left
 * a ship with no numbers for its systems, and its shots reached nobody. */
static bool s_unread;

static json_value_t *unread(const char *path, const char *why)
{
    fprintf(stderr, "ship_data: %s: %s\n", path, why);
    s_unread = true;
    return NULL;
}

/* Open and parse a JSON file from disk. Returns NULL if there is none, and if it cannot
 * be read or is not JSON, which unread() notes.
 * Caller must call json_free() on the returned value. */
static json_value_t *json_open(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return errno == ENOENT ? NULL : unread(path, strerror(errno));

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size <= 0) { fclose(f); return unread(path, "empty, or its size is not known"); }

    char *text = (char *)malloc((size_t)size + 1);
    if (!text) { fclose(f); return unread(path, "no memory to read it into"); }

    size_t nread = fread(text, 1, (size_t)size, f);
    bool broke = ferror(f) != 0;
    fclose(f);
    if (broke) { free(text); return unread(path, "reading it failed"); }
    text[nread] = '\0';

    json_value_t *root = json_parse(text);
    free(text);
    return root ? root : unread(path, "not JSON");
}

/* Data that does not fit is refused: a ship left out in silence is hard to find. */
static bool too_many(size_t n, int limit, const char *what)
{
    if (n <= (size_t)limit) return false;
    fprintf(stderr, "ship_data: %d %s, and there is room for %d\n", (int)n, what, limit);
    return true;
}

/* Room for that many, all zero, or NULL. A ship is large and most of it stays empty:
 * what is never written to costs no memory, so nothing clears it a second time. */
static void *make_room(size_t n, size_t size, int limit, const char *what)
{
    if (too_many(n, limit, what)) return NULL;
    void *room = calloc(n ? n : 1, size);
    if (!room) fprintf(stderr, "ship_data: no memory for %d %s\n", (int)n, what);
    return room;
}

void bc_registry_free(bc_game_registry_t *reg)
{
    for (int i = 0; i < reg->ship_count; i++) {
        bc_hull_model_free(reg->ships[i].hull.model);
        free(reg->ships[i].hull.lies);
    }
    free(reg->ships);
    free(reg->projectiles);
    memset(reg, 0, sizeof(*reg));
}

/* A modded ship's hull.model, if it has one. One that is no good stops the load. */
static struct bc_hull_model *load_hull_model(const char *path, const bc_hull_shape_t *h,
                                             size_t *left)
{
    enum { MOST = 16 + 12 * (int)(BC_HULL_MODEL_POINTS + BC_HULL_MODEL_TRIANGLES) };
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (errno != ENOENT) unread(path, strerror(errno));
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    const char *why = "empty, or larger than any hull model";
    struct bc_hull_model *model = NULL;
    u8 *data = size > 0 && size <= MOST ? malloc((size_t)size) : NULL;
    if (data) {
        size_t got = fread(data, 1, (size_t)size, f);
        why = "reading it failed";
        if (got == (size_t)size)
            model = bc_hull_model_read(data, got, h->low, h->high, left, &why);
        free(data);
    } else if (size > 0 && size <= MOST) why = "no memory to read it into";
    fclose(f);
    if (!model) unread(path, why);
    return model;
}

/* What a mod's scripts change for all ships alike. Without it, or without one of them,
 * the stock game's. */
static void load_timings(bc_game_registry_t *reg, json_value_t *obj)
{
    static const char *const NAMES[] = { "cloak_seconds", "shields_after_cloak_seconds",
                                         "wreck_burns_seconds", "wreck_burns_longer_seconds" };
    f32 value[4] = { 0.0f, 0.0f, BC_BURN_LEAST, BC_BURN_MORE };
    for (int i = 0; obj && i < 4; i++) {
        const json_value_t *v = json_get(obj, NAMES[i]);
        if (!v) continue;
        if (v->type != JSON_NUMBER) {
            fprintf(stderr, "ship_data: '%s' in the timings is not a number\n", NAMES[i]);
            s_over = true;
            continue;
        }
        f32 seconds = (f32)json_number(v);
        if (!(seconds >= 0.0f && seconds <= 60.0f)) {
            /* As it is: a whole number cannot hold all that a file can say. */
            fprintf(stderr, "ship_data: '%s' has %g seconds, and there is room for "
                    "60\n", NAMES[i], json_number(v));
            s_over = true;
            continue;
        }
        value[i] = seconds > 0.0f || i >= 2 ? seconds : 0.001f;    /* 0 would be stock's */
    }
    for (int i = 0; i < reg->ship_count; i++) {
        reg->ships[i].cloak_time = value[0];
        reg->ships[i].cloak_shield_delay = value[1];
    }
    reg->burn_least = value[2];
    reg->burn_more = value[3];
}

bool bc_registry_load(bc_game_registry_t *reg, const char *path)
{
    bc_registry_free(reg);
    s_over = false;
    s_unread = false;

    json_value_t *root = json_open(path);
    if (!root) return false;

    /* Ships */
    json_value_t *ships = json_get(root, "ships");
    if (ships && ships->type == JSON_ARRAY) {
        size_t n = json_array_len(ships);
        reg->ships = make_room(n, sizeof(*reg->ships), BC_MAX_SHIPS, "ships");
        if (!reg->ships) {
            json_free(root);
            return false;
        }
        reg->ship_count = (int)n;
        for (size_t i = 0; i < n; i++) {
            if (!load_ship(&reg->ships[i], json_array_get(ships, i))) {
                json_free(root);
                return false;
            }
        }
    }

    /* Projectiles */
    json_value_t *projs = json_get(root, "projectiles");
    if (projs && projs->type == JSON_ARRAY) {
        size_t n = json_array_len(projs);
        reg->projectiles = make_room(n, sizeof(*reg->projectiles), BC_MAX_PROJECTILES,
                                     "projectiles");
        if (!reg->projectiles) {
            json_free(root);
            return false;
        }
        reg->projectile_count = (int)n;
        for (size_t i = 0; i < n; i++) {
            load_projectile(&reg->projectiles[i], json_array_get(projs, i));
        }
    }

    load_timings(reg, json_get(root, "timings"));
    json_free(root);
    if (s_over || s_unread) return false;
    if (reg->ship_count == 0) {
        fprintf(stderr, "ship_data: %s has no ships\n", path);
        return false;
    }
    reg->loaded = true;
    return true;
}

/* Load ship identity/physics fields from ship.json into an already-zeroed
 * bc_ship_class_t.  Does not touch subsystems, ser_list, or power fields. */
static void load_ship_identity(bc_ship_class_t *ship, const json_value_t *obj)
{
    copy_str(ship->name, sizeof(ship->name), json_get(obj, "name"));
    ship->species_id = (u16)read_count(obj, "species_id", 255, ship->name);
    ship->data_checksum = (u16)json_int(json_get(obj, "data_checksum"));
    const json_value_t *flyable = json_get(obj, "flyable");
    ship->server_only = flyable && !json_bool(flyable);
    const json_value_t *listed = json_get(obj, "in_menu");
    ship->off_menu = listed && !json_bool(listed);
    copy_str(ship->faction, sizeof(ship->faction), json_get(obj, "faction"));
    ship->species_known = json_get(obj, "species") != NULL;
    ship->species = json_int(json_get(obj, "species"));
    ship->stationary = json_bool(json_get(obj, "stationary"));
    copy_str(ship->attack_script, sizeof(ship->attack_script), json_get(obj, "attack_script"));
    ship->hull_hp = (f32)json_number(json_get(obj, "hull_hp"));
    ship->radius = (f32)json_number(json_get(obj, "radius"));
    ship->mass = (f32)json_number(json_get(obj, "mass"));
    load_blast(ship, obj);
    ship->rotational_inertia = (f32)json_number(json_get(obj, "rotational_inertia"));
    ship->sensor_range = (f32)json_number(json_get(obj, "sensor_range"));
    ship->max_speed = (f32)json_number(json_get(obj, "max_speed"));
    ship->max_accel = (f32)json_number(json_get(obj, "max_accel"));
    ship->max_angular_accel = (f32)json_number(json_get(obj, "max_angular_accel"));
    ship->max_angular_velocity = (f32)json_number(json_get(obj, "max_angular_velocity"));
    read_float_array(json_get(obj, "shield_hp"), ship->shield_hp, BC_MAX_SHIELD_FACINGS);
    read_float_array(json_get(obj, "shield_recharge"), ship->shield_recharge, BC_MAX_SHIELD_FACINGS);
    ship->phasers_single = json_bool(json_get(obj, "phasers_single"));
    ship->pulses_single = json_bool(json_get(obj, "pulses_single"));
    load_aiming(ship, obj);
    ship->can_cloak = json_bool(json_get(obj, "can_cloak"));
    ship->has_tractor = json_bool(json_get(obj, "has_tractor"));
    ship->torpedo_tubes = (u8)read_count(obj, "torpedo_tubes", BC_MAX_TORPEDO_TUBES, ship->name);
    ship->phaser_banks = (u8)read_count(obj, "phaser_banks", BC_MAX_PHASER_BANKS, ship->name);
    ship->pulse_weapons = (u8)read_count(obj, "pulse_weapons", BC_MAX_PHASER_BANKS, ship->name);
    ship->tractor_beams = (u8)read_count(obj, "tractor_beams", 255, ship->name);
    load_torpedo_types(ship, obj);
    ship->max_repair_points = (f32)json_number(json_get(obj, "max_repair_points"));
    ship->num_repair_teams = json_int(json_get(obj, "num_repair_teams"));
    ship->damage_radius_multiplier = 1.0f;
    ship->damage_falloff_multiplier = 1.0f;
}

/* What the data lists and does not have. All of it is named at once, up to here. */
#define MISSING_NAMED 20

static void look_for(const char *dir, const char *folder, const char *name,
                     const char *file, int *missing)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s/%s%s", dir, folder, name, file);
    FILE *f = fopen(path, "rb");
    if (f) { fclose(f); return; }
    if (++*missing <= MISSING_NAMED)
        fprintf(stderr, "ship_data: %s is listed and cannot be read\n", path);
}

/* A server that started without one of them would play a smaller game than the data
 * says, and nobody would be told. A hull's shape alone may be left out. */
static bool all_there(const char *dir, const json_value_t *manifest)
{
    static const struct { const char *list, *folder, *file[4]; } LISTS[] = {
        { "ships", "ships", { "/ship.json", "/subsystems.json", "/serialization.json",
                              "/power.json" } },
        { "projectiles", "projectiles", { ".json" } },
        { "maps", "maps", { ".json" } },
        { "gamemodes", "gamemodes", { ".json" } },
    };
    int missing = 0;
    for (size_t l = 0; l < sizeof(LISTS) / sizeof(LISTS[0]); l++) {
        const json_value_t *list = json_get(manifest, LISTS[l].list);
        if (!list || list->type != JSON_ARRAY) continue;
        for (size_t i = 0; i < json_array_len(list); i++) {
            const char *name = json_string(json_array_get(list, i));
            if (!name) {
                if (++missing <= MISSING_NAMED)
                    fprintf(stderr, "ship_data: %s/manifest.json: entry %d of \"%s\" is no "
                            "name\n", dir, (int)i + 1, LISTS[l].list);
                continue;
            }
            for (int k = 0; k < 4 && LISTS[l].file[k]; k++)
                look_for(dir, LISTS[l].folder, name, LISTS[l].file[k], &missing);
        }
    }
    if (missing > MISSING_NAMED)
        fprintf(stderr, "ship_data: and %d more\n", missing - MISSING_NAMED);
    return missing == 0;
}

bool bc_registry_load_dir(bc_game_registry_t *reg, const char *dir)
{
    bc_registry_free(reg);
    s_over = false;
    s_unread = false;

    /* Load manifest.json */
    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/manifest.json", dir);
    json_value_t *manifest = json_open(manifest_path);
    if (!manifest) return false;
    if (!all_there(dir, manifest)) {
        json_free(manifest);
        return false;
    }

    const char *version = json_string(json_get(manifest, "version"));
    reg->modded = version && strcmp(version, "modded") == 0;  /* as tools/mod_data.py says */

    /* --- Ships --- */
    size_t models_left = BC_HULL_MODELS_BYTES;
    json_value_t *ships_arr = json_get(manifest, "ships");
    if (ships_arr && ships_arr->type == JSON_ARRAY) {
        size_t n = json_array_len(ships_arr);
        reg->ships = make_room(n, sizeof(*reg->ships), BC_MAX_SHIPS, "ships");
        if (!reg->ships) {
            json_free(manifest);
            return false;
        }

        for (size_t i = 0; i < n; i++) {
            const char *folder = json_string(json_array_get(ships_arr, i));
            if (!folder) continue;

            bc_ship_class_t *ship = &reg->ships[reg->ship_count];

            char path[512];

            /* ship.json -- identity + physics */
            snprintf(path, sizeof(path), "%s/ships/%s/ship.json", dir, folder);
            json_value_t *ship_obj = json_open(path);
            if (!ship_obj) continue; /* skip ships with missing ship.json */
            load_ship_identity(ship, ship_obj);
            json_free(ship_obj);

            /* subsystems.json */
            snprintf(path, sizeof(path), "%s/ships/%s/subsystems.json", dir, folder);
            json_value_t *subs_arr = json_open(path);
            if (subs_arr && subs_arr->type == JSON_ARRAY) {
                load_subsystems(ship, subs_arr);
            } else if (subs_arr) {
                unread(path, "no list of systems");
            }
            json_free(subs_arr);

            finish_geometry(ship);
    finish_tubes(ship);

            /* serialization.json -- must come after subsystems are loaded */
            snprintf(path, sizeof(path), "%s/ships/%s/serialization.json", dir, folder);
            json_value_t *ser_arr = json_open(path);
            if (ser_arr) {
                load_serialization_list(ship, ser_arr);
                json_free(ser_arr);
            } else {
                ship->ser_list.total_hp_slots = ship->subsystem_count;
                ship->ser_list.reactor_entry_idx = -1;
            }

            if (parts_loop(ship)) {
                json_free(manifest);
                return false;
            }

            /* hull.json */
            snprintf(path, sizeof(path), "%s/ships/%s/hull.json", dir, folder);
            json_value_t *hull_obj = json_open(path);
            if (hull_obj) {
                if (!load_hull(&ship->hull, hull_obj)) {
                    fprintf(stderr, "ship_data: %s is not a hull shape\n", path);
                    memset(&ship->hull, 0, sizeof(ship->hull));
                }
                json_free(hull_obj);
                bc_hull_place_systems(ship);
                bc_hull_build_solid(&ship->hull);
            }

            /* power.json */
            snprintf(path, sizeof(path), "%s/ships/%s/power.json", dir, folder);
            json_value_t *pow_obj = json_open(path);
            if (pow_obj) {
                ship->power_output =
                    (f32)json_number(json_get(pow_obj, "power_output"));
                ship->main_battery_limit =
                    (f32)json_number(json_get(pow_obj, "main_battery_limit"));
                ship->backup_battery_limit =
                    (f32)json_number(json_get(pow_obj, "backup_battery_limit"));
                ship->main_conduit_capacity =
                    (f32)json_number(json_get(pow_obj, "main_conduit_capacity"));
                ship->backup_conduit_capacity =
                    (f32)json_number(json_get(pow_obj, "backup_conduit_capacity"));
                json_free(pow_obj);
            }

            /* Last, as only a ship that counts gives its model back. */
            if (reg->modded && ship->hull.known) {
                snprintf(path, sizeof(path), "%s/ships/%s/hull.model", dir, folder);
                ship->hull.model = load_hull_model(path, &ship->hull, &models_left);
            }

            reg->ship_count++;
        }
    }

    /* --- Projectiles --- */
    json_value_t *projs_arr = json_get(manifest, "projectiles");
    if (projs_arr && projs_arr->type == JSON_ARRAY) {
        size_t n = json_array_len(projs_arr);
        reg->projectiles = make_room(n, sizeof(*reg->projectiles), BC_MAX_PROJECTILES,
                                     "projectiles");
        if (!reg->projectiles) {
            json_free(manifest);
            return false;
        }

        for (size_t i = 0; i < n; i++) {
            const char *file_base = json_string(json_array_get(projs_arr, i));
            if (!file_base) continue;

            char path[512];
            snprintf(path, sizeof(path), "%s/projectiles/%s.json", dir, file_base);
            json_value_t *proj_obj = json_open(path);
            if (!proj_obj) continue;
            load_projectile(&reg->projectiles[reg->projectile_count], proj_obj);
            json_free(proj_obj);
            reg->projectile_count++;
        }
    }

    load_timings(reg, json_get(manifest, "timings"));
    json_free(manifest);
    if (s_over || s_unread) return false;
    reg->loaded = true;
    return reg->ship_count > 0;
}

const bc_ship_class_t *bc_registry_get_ship(const bc_game_registry_t *reg, int index)
{
    if (!reg || index < 0 || index >= reg->ship_count) return NULL;
    return &reg->ships[index];
}

const bc_ship_class_t *bc_registry_find_ship(const bc_game_registry_t *reg, u16 species_id)
{
    if (!reg) return NULL;
    for (int i = 0; i < reg->ship_count; i++) {
        if (reg->ships[i].species_id == species_id) return &reg->ships[i];
    }
    return NULL;
}

int bc_registry_find_ship_index(const bc_game_registry_t *reg, u16 species_id)
{
    if (!reg) return -1;
    for (int i = 0; i < reg->ship_count; i++) {
        if (reg->ships[i].species_id == species_id) return i;
    }
    return -1;
}

const bc_projectile_def_t *bc_registry_find_projectile(const bc_game_registry_t *reg,
                                                       const char *script)
{
    for (int i = 0; script[0] && i < reg->projectile_count; i++)
        if (strcmp(reg->projectiles[i].script, script) == 0) return &reg->projectiles[i];
    return NULL;
}

const bc_projectile_def_t *bc_registry_get_projectile(const bc_game_registry_t *reg, u8 net_type_id)
{
    if (!reg) return NULL;
    for (int i = 0; i < reg->projectile_count; i++) {
        if (reg->projectiles[i].net_type_id == net_type_id) return &reg->projectiles[i];
    }
    return NULL;
}

const bc_projectile_def_t *bc_registry_get_torpedo(const bc_game_registry_t *reg,
                                                   const bc_ship_class_t *cls, u8 slot)
{
    u8 type = slot < BC_MAX_AMMO_TYPES ? cls->torpedo_types[slot] : 0;
    return bc_registry_get_projectile(reg, type ? type : BC_DEFAULT_TORPEDO);
}
