/*
 * What a test program starts goes when it goes, also when it crashes or is killed, which
 * atexit does not see. Called before the first one is started; again does nothing.
 *
 * Windows: the program puts itself in a job that kills what is left in it when its last
 * handle closes; what it starts is in the job too. Linux: every child asks to be killed
 * when its parent dies. macOS has neither: there a killed test can leave its server.
 */
#ifndef OPENBC_TEST_DIE_WITH_US_H
#define OPENBC_TEST_DIE_WITH_US_H

#include <stdbool.h>

#ifdef _WIN32
#  include <winsock2.h>                 /* has to come before windows.h */
#  include <windows.h>
#elif defined(__linux__)
#  include <pthread.h>
#  include <signal.h>
#  include <sys/prctl.h>
#endif

#ifdef __linux__
static void bc_test_die_with_parent(void)
{
    prctl(PR_SET_PDEATHSIG, SIGKILL);
}
#endif

static inline void bc_test_take_children_with_us(void)
{
    static bool taken;
    if (taken) return;
    taken = true;
#ifdef _WIN32
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit;
    HANDLE job = CreateJobObjectA(NULL, NULL);
    if (!job) return;
    ZeroMemory(&limit, sizeof(limit));
    limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    /* the handle stays open: it closes with the process */
    if (SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limit,
                                sizeof(limit)))
        AssignProcessToJobObject(job, GetCurrentProcess());
#elif defined(__linux__)
    pthread_atfork(NULL, NULL, bc_test_die_with_parent);
#endif
}

#endif
