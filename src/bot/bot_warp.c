#include "bot_warp.h"
#include "openbc/telemetry.h"

#include <string.h>

#include "openbc/buffer.h"
#include "openbc/game_builders.h"
#include "openbc/opcodes.h"

#define PATIENCE_LEAST 15000u
#define PATIENCE_MORE  30000u       /* up to so much longer */
#define UNDER_FIRE_MS  5000u        /* so long after the last hit */
#define FIRE_MOST_MS   60000u       /* and it goes even so, this much later */
#define STAYS_MS       60000u       /* where it has come to, at the least */

int bot_warp_choose(const bot_crowd_t *crowd, int places, int roll)
{
    int best = -1, equals = 0;
    for (int i = 0; i < places && i < BC_MAX_PLACES; i++) {
        if (crowd->people[i] <= 0) continue;
        const int less = best < 0 ? -1 : crowd->captains[i] * crowd->people[best] -
                                         crowd->captains[best] * crowd->people[i];
        if (less > 0) continue;
        equals = less < 0 ? 1 : equals + 1;
        /* The k-th equal takes the place with a chance of one in k. */
        if (less < 0 || (u32)roll % (u32)equals == 0) best = i;
    }
    return best;
}

/* The original's scripts: a map's places are modules of its folder, "Albirea1" of
 * "Albirea", and the maps made for multiplayer have the folder's name themselves. So
 * has Starbase12, a system of the single-player game. */
static int folder_len(const char *region)
{
    int n = (int)strlen(region);
    if (strncmp(region, "Multi", 5) == 0 || strcmp(region, "Starbase12") == 0) return n;
    while (n > 0 && region[n - 1] >= '0' && region[n - 1] <= '9') n--;
    return n;
}

int bot_build_warp(i32 ship, const char *region, bc_vec3_t out, u8 *buf, int size)
{
    static const char TOP[] = "Systems.";
    const int top = (int)sizeof(TOP) - 1, folder = folder_len(region);
    const int whole = (int)strlen(region), name = top + folder + 1 + whole;
    if (whole == 0 || folder == 0 || name > 127) return 0;
    bc_buffer_t b;
    bc_buf_init(&b, buf, (size_t)size);
    bool ok = bc_buf_write_u8(&b, BC_OP_START_WARP) &&
              bc_buf_write_i32(&b, BC_FACTORY_START_WARP_EVENT) &&
              bc_buf_write_i32(&b, BC_EVENT_START_WARP) &&
              bc_buf_write_i32(&b, 0) && bc_buf_write_i32(&b, ship) &&
              bc_buf_write_u8(&b, (u8)name) &&
              bc_buf_write_bytes(&b, (const u8 *)TOP, (size_t)top) &&
              bc_buf_write_bytes(&b, (const u8 *)region, (size_t)folder) &&
              bc_buf_write_u8(&b, '.') &&
              bc_buf_write_bytes(&b, (const u8 *)region, (size_t)whole) &&
              bc_buf_write_f32(&b, out.x) && bc_buf_write_f32(&b, out.y) &&
              bc_buf_write_f32(&b, out.z) && bc_buf_write_f32(&b, BOT_WARP_SECONDS);
    if (ok) TEL("bot.warp", -1, TEL_N("object", ship), TEL_DATA("region", region));
    return ok ? (int)b.pos : 0;
}

bool bot_warp_time_to_go(bot_stay_t *s, bool people_here, int roll, u32 now)
{
    if (people_here) {
        s->alone_ms = 0;
        return false;
    }
    if (!s->alone_ms) {
        s->alone_ms = now ? now : 1;
        s->patience_ms = PATIENCE_LEAST + (u32)roll % PATIENCE_MORE;
    }
    const u32 alone = now - s->alone_ms;
    if (alone < s->patience_ms || (s->came_ms && now - s->came_ms < STAYS_MS)) return false;
    return !s->hurt_ms || now - s->hurt_ms >= UNDER_FIRE_MS ||
           alone >= s->patience_ms + FIRE_MOST_MS;
}

bool bot_warp_due(u32 *due_ms, u32 every_ms, int roll, u32 now)
{
    const bool due = *due_ms && (i32)(now - *due_ms) >= 0;
    if (!*due_ms || due) {
        *due_ms = now + every_ms / 2 + (u32)roll % (every_ms + 1);
        if (!*due_ms) *due_ms = 1;
    }
    return due;
}

bool bot_warp_able(const bot_ship_t *s)
{
    if (s->cloak_on || s->st.cloak_state != BC_CLOAK_DECLOAKED) return false;
    for (int i = 0; i < s->cls->subsystem_count && i < BC_MAX_SUBSYSTEMS; i++)
        if (strcmp(s->cls->subsystems[i].type, "warp_engine") == 0)
            return s->st.subsystem_hp[i] > s->cls->subsystems[i].disabled_pct *
                                           s->cls->subsystems[i].max_condition;
    return false;
}
