/*
 * Event Coverage Tests (Unit)
 *
 * Builder/parser and host repair notification verification.
 * No network access. Host broadcasts are captured in memory.
 *
 * Covers: EndGame, TeamMessage, ObjPtrEvent variants (weapon_fired,
 * phaser_started/stopped, tractor_started/stopped, repair_priority),
 * SubsystemEvent variants (repair_completed, repair_cannot),
 * and StopAtTarget.
 */

#include "test_util.h"
#include "openbc/combat.h"
#include "openbc/game_builders.h"
#include "openbc/game_events.h"
#include "openbc/opcodes.h"
#include <string.h>

static i32 read_i32_le(const u8 *p)
{
    return (i32)((u32)p[0] |
                 ((u32)p[1] << 8) |
                 ((u32)p[2] << 16) |
                 ((u32)p[3] << 24));
}

/* === EndGame builder === */

TEST(end_game_layout)
{
    u8 buf[16];
    int len = bc_build_end_game(buf, sizeof(buf), BC_END_REASON_FRAG_LIMIT);

    ASSERT_EQ_INT(len, 5);
    ASSERT_EQ(buf[0], BC_MSG_END_GAME);
    ASSERT_EQ_INT(read_i32_le(buf + 1), BC_END_REASON_FRAG_LIMIT);
}

TEST(end_game_buffer_too_small)
{
    u8 buf[4];
    int len = bc_build_end_game(buf, sizeof(buf), BC_END_REASON_OVER);
    ASSERT_EQ_INT(len, -1);
}

/* === TeamMessage builder === */

TEST(team_message_layout)
{
    u8 buf[16];
    int len = bc_build_team_message(buf, sizeof(buf), 3, 1);

    ASSERT_EQ_INT(len, 6);
    ASSERT_EQ(buf[0], BC_MSG_TEAM_MESSAGE);
    ASSERT_EQ_INT(read_i32_le(buf + 1), 3);
    ASSERT_EQ(buf[5], 1);
}

TEST(team_message_buffer_too_small)
{
    u8 buf[5];
    int len = bc_build_team_message(buf, sizeof(buf), 1, 0);
    ASSERT_EQ_INT(len, -1);
}

/* === ObjPtrEvent builders (factory=0x010C) === */

TEST(weapon_fired_event_layout)
{
    u8 buf[32];
    i32 src = bc_make_ship_id(1);
    i32 dst = bc_make_ship_id(0);
    i32 weapon = bc_make_object_id(1, 3);
    int len = bc_build_python_obj_ptr_event(buf, sizeof(buf),
                                             BC_EVENT_WEAPON_FIRED,
                                             src, dst, weapon);

    ASSERT_EQ_INT(len, 21);
    ASSERT_EQ(buf[0], BC_OP_PYTHON_EVENT);
    ASSERT_EQ_INT(read_i32_le(buf + 1), BC_FACTORY_OBJ_PTR_EVENT);
    ASSERT_EQ_INT(read_i32_le(buf + 5), BC_EVENT_WEAPON_FIRED);
    ASSERT_EQ_INT(read_i32_le(buf + 9), src);
    ASSERT_EQ_INT(read_i32_le(buf + 13), dst);
    ASSERT_EQ_INT(read_i32_le(buf + 17), weapon);
}

TEST(phaser_started_event_layout)
{
    u8 buf[32];
    i32 src = bc_make_ship_id(2);
    i32 dst = bc_make_ship_id(0);
    i32 target = bc_make_ship_id(1);
    int len = bc_build_python_obj_ptr_event(buf, sizeof(buf),
                                             BC_EVENT_PHASER_STARTED,
                                             src, dst, target);

    ASSERT_EQ_INT(len, 21);
    ASSERT_EQ(buf[0], BC_OP_PYTHON_EVENT);
    ASSERT_EQ_INT(read_i32_le(buf + 1), BC_FACTORY_OBJ_PTR_EVENT);
    ASSERT_EQ_INT(read_i32_le(buf + 5), BC_EVENT_PHASER_STARTED);
}

TEST(phaser_stopped_event_layout)
{
    u8 buf[32];
    int len = bc_build_python_obj_ptr_event(buf, sizeof(buf),
                                             BC_EVENT_PHASER_STOPPED,
                                             bc_make_ship_id(1),
                                             bc_make_ship_id(0),
                                             bc_make_ship_id(2));

    ASSERT_EQ_INT(len, 21);
    ASSERT_EQ_INT(read_i32_le(buf + 5), BC_EVENT_PHASER_STOPPED);
}

TEST(tractor_started_event_layout)
{
    u8 buf[32];
    int len = bc_build_python_obj_ptr_event(buf, sizeof(buf),
                                             BC_EVENT_TRACTOR_STARTED,
                                             bc_make_ship_id(0),
                                             bc_make_ship_id(1),
                                             bc_make_ship_id(1));

    ASSERT_EQ_INT(len, 21);
    ASSERT_EQ_INT(read_i32_le(buf + 5), BC_EVENT_TRACTOR_STARTED);
}

TEST(tractor_stopped_event_layout)
{
    u8 buf[32];
    int len = bc_build_python_obj_ptr_event(buf, sizeof(buf),
                                             BC_EVENT_TRACTOR_STOPPED,
                                             bc_make_ship_id(0),
                                             bc_make_ship_id(1),
                                             bc_make_ship_id(1));

    ASSERT_EQ_INT(len, 21);
    ASSERT_EQ_INT(read_i32_le(buf + 5), BC_EVENT_TRACTOR_STOPPED);
}

TEST(repair_priority_event_layout)
{
    u8 buf[32];
    i32 src = bc_make_ship_id(0);
    i32 dst = bc_make_ship_id(0);
    i32 subsys = bc_make_object_id(0, 5);
    int len = bc_build_python_obj_ptr_event(buf, sizeof(buf),
                                             BC_EVENT_REPAIR_PRIORITY,
                                             src, dst, subsys);

    ASSERT_EQ_INT(len, 21);
    ASSERT_EQ_INT(read_i32_le(buf + 5), BC_EVENT_REPAIR_PRIORITY);
    ASSERT_EQ_INT(read_i32_le(buf + 17), subsys);
}

/* === Host repair notifications (factory=0x010C) === */

static u8 repair_events[3][21];
static int repair_event_count;

static void capture_repair_event(const u8 *payload, int len, bool reliable)
{
    ASSERT(reliable);
    ASSERT_EQ_INT(len, 21);
    ASSERT(repair_event_count < 3);
    memcpy(repair_events[repair_event_count], payload, sizeof(repair_events[0]));
    repair_event_count++;
}

TEST(repair_terminal_notifications)
{
    static const bc_ship_class_t cls = {
        .max_repair_points = 10.0f,
        .num_repair_teams = 1,
        .subsystem_count = 5,
        .subsystems = {
            { .type = "repair", .max_condition = 100.0f },
            { .max_condition = 100.0f },
            { .max_condition = 100.0f, .repair_complexity = 1.0f },
            { .max_condition = 100.0f, .repair_complexity = 1.0f },
            { .max_condition = 100.0f }
        }
    };
    bc_ship_state_t ship = {
        .alive = true,
        .object_id = 0x3FFFFFFF,
        .subsystem_hp = { 100.0f, 20.0f, 85.0f, 50.0f, 30.0f },
        .subsys_obj_id = { 0x123401, 0x123402, 0x123403, 0x123404, 0x123405 },
        .repair_subsys_obj_id = 0x123401
    };
    repair_event_count = 0;
    ASSERT(bc_repair_add(&ship, 1));
    ASSERT(bc_repair_add(&ship, 2));
    ASSERT(bc_repair_add(&ship, 3));
    ASSERT(bc_repair_add(&ship, 4));

    /* Destroy both the active entry and one waiting behind live work. */
    ship.subsystem_hp[1] = 0.0f;
    ship.subsystem_hp[4] = -1.0f;
    bc_repair_tick_host(&ship, &cls, 1.0f, capture_repair_event);
    ASSERT_EQ_INT(repair_event_count, 2);
    ASSERT_EQ_INT(ship.repair_count, 2);
    ASSERT_EQ(ship.repair_queue[0], 2);
    ASSERT_EQ(ship.repair_queue[1], 3);
    ASSERT(ship.subsystem_hp[1] == 0.0f);
    ASSERT(ship.subsystem_hp[2] == 95.0f);
    ASSERT(ship.subsystem_hp[3] == 50.0f);
    ASSERT(ship.subsystem_hp[4] == -1.0f);

    /* The next tick overshoots maximum HP and must emit exactly once. */
    bc_repair_tick_host(&ship, &cls, 1.0f, capture_repair_event);
    ASSERT_EQ_INT(repair_event_count, 3);
    ASSERT(ship.subsystem_hp[2] == 100.0f);
    ASSERT_EQ_INT(ship.repair_count, 1);
    ASSERT_EQ(ship.repair_queue[0], 3);

    const u8 targets[] = { 1, 4, 2 };
    for (int i = 0; i < 3; i++) {
        const u8 *evt = repair_events[i];
        i32 target = ship.subsys_obj_id[targets[i]];
        i32 type = i == 2 ? BC_EVENT_REPAIR_COMPLETED : BC_EVENT_REPAIR_CANNOT;
        ASSERT_EQ(evt[0], BC_OP_PYTHON_EVENT);
        ASSERT_EQ_INT(read_i32_le(evt + 1), BC_FACTORY_OBJ_PTR_EVENT);
        ASSERT_EQ_INT(read_i32_le(evt + 5), type);
        ASSERT_EQ_INT(read_i32_le(evt + 9), ship.repair_subsys_obj_id);
        ASSERT_EQ_INT(read_i32_le(evt + 13), target);
        ASSERT_EQ_INT(read_i32_le(evt + 17), target);
    }

    bc_repair_auto_queue(&ship, &cls);
    bc_repair_tick_host(&ship, &cls, 1.0f, capture_repair_event);
    ASSERT_EQ_INT(repair_event_count, 3);
    ASSERT(ship.subsystem_hp[3] == 60.0f);

    /* The original standalone API still advances and removes repairs. */
    bc_repair_tick(&ship, &cls, 4.0f);
    ASSERT_EQ_INT(ship.repair_count, 0);
    ASSERT(ship.subsystem_hp[3] == 100.0f);
    ASSERT_EQ_INT(repair_event_count, 3);
}

/* === Generic base-event builder coverage (factory=0x101).
 * Terminal repair broadcasts use the ObjPtrEvent path tested above. === */

TEST(repair_completed_event_layout)
{
    u8 buf[32];
    i32 src = bc_make_ship_id(1);
    i32 dst = bc_make_ship_id(1);
    int len = bc_build_python_subsystem_event(buf, sizeof(buf),
                                               BC_EVENT_REPAIR_COMPLETED,
                                               src, dst);

    ASSERT_EQ_INT(len, 17);
    ASSERT_EQ(buf[0], BC_OP_PYTHON_EVENT);
    ASSERT_EQ_INT(read_i32_le(buf + 1), BC_FACTORY_SUBSYSTEM_EVENT);
    ASSERT_EQ_INT(read_i32_le(buf + 5), BC_EVENT_REPAIR_COMPLETED);
    ASSERT_EQ_INT(read_i32_le(buf + 9), src);
    ASSERT_EQ_INT(read_i32_le(buf + 13), dst);
}

TEST(repair_cannot_event_layout)
{
    u8 buf[32];
    i32 src = bc_make_ship_id(2);
    i32 dst = bc_make_ship_id(2);
    int len = bc_build_python_subsystem_event(buf, sizeof(buf),
                                               BC_EVENT_REPAIR_CANNOT,
                                               src, dst);

    ASSERT_EQ_INT(len, 17);
    ASSERT_EQ_INT(read_i32_le(buf + 5), BC_EVENT_REPAIR_CANNOT);
}

/* === StopAtTarget (ObjPtrEvent with factory=0x010C) === */

TEST(stop_at_target_event_layout)
{
    u8 buf[32];
    i32 src = bc_make_ship_id(0);
    i32 dst = bc_make_ship_id(0);
    i32 target = bc_make_ship_id(1);
    int len = bc_build_python_obj_ptr_event(buf, sizeof(buf),
                                             BC_EVENT_STOP_AT_TARGET,
                                             src, dst, target);

    ASSERT_EQ_INT(len, 21);
    ASSERT_EQ(buf[0], BC_OP_PYTHON_EVENT);
    ASSERT_EQ_INT(read_i32_le(buf + 1), BC_FACTORY_OBJ_PTR_EVENT);
    ASSERT_EQ_INT(read_i32_le(buf + 5), BC_EVENT_STOP_AT_TARGET);
    ASSERT_EQ_INT(read_i32_le(buf + 17), target);
}

/* === Run all tests === */

TEST_MAIN_BEGIN()
    /* EndGame */
    RUN(end_game_layout);
    RUN(end_game_buffer_too_small);

    /* TeamMessage */
    RUN(team_message_layout);
    RUN(team_message_buffer_too_small);

    /* ObjPtrEvent variants */
    RUN(weapon_fired_event_layout);
    RUN(phaser_started_event_layout);
    RUN(phaser_stopped_event_layout);
    RUN(tractor_started_event_layout);
    RUN(tractor_stopped_event_layout);
    RUN(repair_priority_event_layout);
    RUN(repair_terminal_notifications);

    /* SubsystemEvent variants */
    RUN(repair_completed_event_layout);
    RUN(repair_cannot_event_layout);

    /* StopAtTarget */
    RUN(stop_at_target_event_layout);
TEST_MAIN_END()
