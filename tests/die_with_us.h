/*
 * What a test program starts goes when it goes, also when it crashes or is killed, which
 * atexit does not see. bc_test_take_children_with_us() is called before the first one
 * is started (again does nothing), bc_test_watch_child() with each one after it.
 *
 * Windows: the program puts itself in a job that kills what is left in it when its last
 * handle closes; what it starts is in the job too. Linux: every child asks to be killed
 * when its parent dies, and leaves at once if the parent has gone before it could ask.
 * macOS has neither: there a small process of its own waits for the end of the test or
 * of what it started, and kills the latter if the test goes first.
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
#  include <unistd.h>
#elif defined(__APPLE__)
#  include <errno.h>
#  include <signal.h>
#  include <sys/event.h>
#  include <sys/types.h>
#  include <sys/wait.h>
#  include <time.h>
#  include <unistd.h>
#endif

#ifdef __linux__
static pid_t bc_test_parent;            /* who is about to fork */

static void bc_test_note_parent(void)
{
    bc_test_parent = getpid();
}

/* In the child: ask to be killed with this parent, and go if it has gone already. */
static void bc_test_die_with(pid_t parent)
{
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    if (getppid() != parent) _exit(0);
}

static void bc_test_die_with_parent(void)
{
    bc_test_die_with(bc_test_parent);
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
    pthread_atfork(bc_test_note_parent, NULL, bc_test_die_with_parent);
#endif
}

#ifndef _WIN32
/* Called by the test with each program it has started. Only macOS needs to. */
static inline void bc_test_watch_child(pid_t child)
{
#ifdef __APPLE__
    pid_t test = getpid();
    pid_t between = fork();             /* ends at once, so that nobody is left to collect */
    if (between != 0) {
        if (between > 0)
            while (waitpid(between, NULL, 0) < 0 && errno == EINTR) { }
        else
            kill(child, SIGKILL);       /* nobody would watch it: let the test fail */
        return;
    }
    pid_t watcher = fork();
    if (watcher < 0) kill(child, SIGKILL);
    if (watcher != 0) _exit(0);
    setsid();                           /* a signal to the test's group spares it */
    for (int fd = 0; fd < 1024; fd++) close(fd);
    int kq = kqueue();
    struct kevent ask, got;
    EV_SET(&ask, test, EVFILT_PROC, EV_ADD, NOTE_EXIT, 0, NULL);
    if (kevent(kq, &ask, 1, NULL, 0, NULL) != 0) {
        kill(child, SIGKILL);           /* the test has gone already */
        _exit(0);
    }
    EV_SET(&ask, child, EVFILT_PROC, EV_ADD, NOTE_EXIT, 0, NULL);
    if (kevent(kq, &ask, 1, NULL, 0, NULL) != 0) _exit(0);
    while (kevent(kq, NULL, 0, &got, 1, NULL) < 1)
        if (errno != EINTR) _exit(0);
    if ((pid_t)got.ident == test) {
        /* Not if it has ended as well: its number may be another's by now. */
        const struct timespec now = { 0, 0 };
        if (kevent(kq, NULL, 0, &got, 1, &now) < 1) kill(child, SIGKILL);
    }
    _exit(0);
#else
    (void)child;
#endif
}
#endif

#endif
