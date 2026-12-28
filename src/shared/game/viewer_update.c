#include "openbc/viewer_update.h"

#include "openbc/buffer.h"
#include "openbc/movement.h"
#include "openbc/opcodes.h"
#include "openbc/ship_power.h"

#include <string.h>

#define NEAR_DISTANCE    170.0f
#define MIDDLE_DISTANCE  228.0f
#define FAR_DISTANCE     343.0f
#define SLOWEST          1.0f    /* seconds between updates of a ship far away */
#define REPEAT_AFTER     1.0f    /* seconds until everything is said again */

f32 bc_viewer_base_interval(int players, bool viewer_on_modem)
{
    return viewer_on_modem && players > 4 ? 0.125f : 0.1f;
}

f32 bc_viewer_interval(f32 base, f32 distance)
{
    if (distance < NEAR_DISTANCE) return base;
    if (distance < MIDDLE_DISTANCE) return base * 2.0f;
    if (distance < FAR_DISTANCE) return base * 5.0f;
    return SLOWEST;
}

bool bc_viewer_due(bc_viewer_record_t *rec, f32 now, f32 base, f32 interval)
{
    if (now < rec->last_time) memset(rec, 0, sizeof(*rec));     /* the clock restarted */
    if (rec->told && now - rec->last_time < interval) return false;

    /* A late update does not put off the ones after it. */
    f32 rate = 1.0f / base;
    rec->last_time = (f32)(int)(rate * now) / rate;
    return true;
}

/* Append a packed part if it changed or everything is due, and remember it. */
static bool add_part(bc_buffer_t *out, u8 *last, const bc_buffer_t *packed,
                     bool all, u8 flag, u8 *flags)
{
    if (!all && memcmp(last, packed->data, packed->pos) == 0) return true;
    memcpy(last, packed->data, packed->pos);
    *flags |= flag;
    return bc_buf_write_bytes(out, packed->data, packed->pos);
}

static bool add_movement(bc_buffer_t *out, bc_viewer_record_t *rec,
                         const bc_ship_state_t *ship, bool all, bool whole, u8 *flags)
{
    u8 raw[8];
    bc_buffer_t one;

    if (whole) {
        rec->base = ship->pos;
        *flags |= BC_DIRTY_POS_ABS;
        if (!bc_buf_write_f32(out, ship->pos.x) || !bc_buf_write_f32(out, ship->pos.y) ||
            !bc_buf_write_f32(out, ship->pos.z) ||
            !bc_buf_write_bit(out, false)) return false;    /* no hash */
    }
    bc_vec3_t off = bc_vec3_sub(ship->pos, rec->base);
    bc_buf_init(&one, raw, sizeof(raw));
    if (!bc_buf_write_cv4(&one, off.x, off.y, off.z)) return false;
    if (whole) memcpy(rec->offset, raw, sizeof(rec->offset));
    else if (!add_part(out, rec->offset, &one, all, BC_DIRTY_POS_DELTA, flags)) return false;

    bc_buf_init(&one, raw, sizeof(raw));
    if (!bc_buf_write_cv3(&one, ship->fwd.x, ship->fwd.y, ship->fwd.z) ||
        !add_part(out, rec->fwd, &one, all, BC_DIRTY_FWD, flags)) return false;
    bc_buf_init(&one, raw, sizeof(raw));
    if (!bc_buf_write_cv3(&one, ship->up.x, ship->up.y, ship->up.z) ||
        !add_part(out, rec->up, &one, all, BC_DIRTY_UP, flags)) return false;
    bc_buf_init(&one, raw, sizeof(raw));
    return bc_buf_write_cf16(&one, ship->speed) &&
           add_part(out, rec->speed, &one, all, BC_DIRTY_SPEED, flags);
}

int bc_viewer_build_update(bc_viewer_record_t *rec, const bc_ship_state_t *ship,
                           const bc_ship_class_t *cls, bool own, f32 now,
                           u8 *buf, int size)
{
    enum { FLAGS_AT = 9 };
    bool all = !rec->told || now - rec->full_time > REPEAT_AFTER;
    bool whole = !rec->told || now - rec->whole_time > REPEAT_AFTER;
    u8 flags = 0;
    bc_buffer_t b;

    rec->told = true;
    if (all) rec->full_time = now;
    if (whole) rec->whole_time = now;

    bc_buf_init(&b, buf, (size_t)size);
    if (!bc_buf_write_u8(&b, BC_OP_STATE_UPDATE) ||
        !bc_buf_write_i32(&b, ship->object_id) || !bc_buf_write_f32(&b, now) ||
        !bc_buf_write_u8(&b, 0)) return -1;

    if (!own) {
        if (!add_movement(&b, rec, ship, all, whole, &flags)) return -1;
        if (cls->can_cloak && (all || rec->cloaked != ship->cloak_requested)) {
            rec->cloaked = ship->cloak_requested;
            flags |= BC_DIRTY_CLOAK;
            if (!bc_buf_write_bit(&b, rec->cloaked)) return -1;
        }
    }
    if (cls->ser_list.count > 0) {
        flags |= BC_DIRTY_SUBSYS;
        if (!bc_ship_write_health(&b, ship, cls, rec->next_system, &rec->next_system, own))
            return -1;
    }
    if (flags == 0) return 0;
    buf[FLAGS_AT] = flags;
    return (int)b.pos;
}
