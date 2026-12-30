/* The track's one death a wreck, whatever came and went between two of its looks. */
#include "test_util.h"
#include "openbc/server_state.h"
#include "openbc/ship_data.h"
#include "openbc/ship_state.h"
#include "openbc/track.h"
#include "server_track.h"

#include <string.h>

#define TRACK "track_wrecks_test.tsv"

/* The seat's player takes a ship, or takes the next one. */
static void take(i32 object_id)
{
    bc_peer_t *p = &g_peers.peers[1];
    bc_ship_init(&p->ship, bc_registry_get_ship(&g_registry, p->class_index), p->class_index,
                 object_id, 1, 0);
    p->has_ship = true;
}

/* What the server does of it when a ship is destroyed. */
static void destroy(void)
{
    bc_peer_t *p = &g_peers.peers[1];
    p->has_ship = false;
    bc_ship_start_dying(&p->ship, bc_registry_get_ship(&g_registry, p->class_index), 9.0f);
    g_ship_losses[1]++;
}

/* The track's rows of one kind about one ship; `detail` NULL for any. */
static int rows(const char *kind, i32 object_id, const char *detail)
{
    static char line[8192];
    char want[64], end[32];
    int found = 0;
    snprintf(want, sizeof(want), "\t%s\t0x%08X\t", kind, (unsigned)object_id);
    snprintf(end, sizeof(end), "\t%s\n", detail ? detail : "");
    FILE *f = fopen(TRACK, "r");
    while (f && fgets(line, sizeof(line), f))
        if (strstr(line, want) && (!detail || strstr(line, end))) found++;
    if (f) fclose(f);
    return found;
}

TEST(every_wreck_has_one_death_whatever_it_replaced)
{
    const i32 a = 0x3FFFFFFF, b = a + 34, c = b + 34, d = c + 34;
    ASSERT(bc_registry_load_dir(&g_registry, "data/vanilla-1.1"));
    memset(&g_peers, 0, sizeof(g_peers));
    g_peers.peers[1].state = PEER_IN_GAME;
    g_peers.peers[1].class_index = bc_registry_find_ship_index(&g_registry, 1);
    ASSERT(bc_track_open(TRACK));

    take(a);
    bc_track_all_peers();
    take(b);                    /* B replaces A, and is lost before the next look */
    destroy();
    bc_track_all_peers();
    bc_track_all_peers();
    take(c);                    /* and C the same, while B still burns */
    destroy();
    bc_track_all_peers();
    bc_track_all_peers();
    take(d);                    /* the usual way: seen flying, then lost */
    bc_track_all_peers();
    destroy();
    bc_track_all_peers();
    bc_track_all_peers();
    bc_track_close();

    ASSERT_EQ_INT(0, rows("death", a, NULL));
    ASSERT_EQ_INT(1, rows("death", b, NULL));
    ASSERT_EQ_INT(1, rows("death", c, NULL));
    ASSERT_EQ_INT(1, rows("death", d, NULL));
    ASSERT_EQ_INT(2, rows("ship", b, BC_TRACK_WRECK));
    ASSERT_EQ_INT(2, rows("ship", d, BC_TRACK_WRECK));
    remove(TRACK);
    bc_registry_free(&g_registry);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    printf("Running %s\n", __FILE__);
    RUN(every_wreck_has_one_death_whatever_it_replaced);
    printf("%d/%d tests passed\n", test_pass, test_pass + test_fail);
    return test_fail || !(test_pass + test_fail) ? 1 : 0;
}
