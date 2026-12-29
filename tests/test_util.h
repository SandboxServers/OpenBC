#ifndef TEST_UTIL_H
#define TEST_UTIL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int test_count = 0;
static int test_pass  = 0;
static int test_fail  = 0;
__attribute__((unused)) static int test_gaps = 0;

#define TEST(name) \
    static void test_##name(void); \
    static void run_test_##name(void) { \
        test_count++; \
        printf("  [%d] %s... ", test_count, #name); \
        int fails_before = test_fail; \
        test_##name(); \
        if (test_fail == fails_before) { test_pass++; printf("ok\n"); } \
    } \
    static void test_##name(void)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        test_fail++; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("FAIL\n    %s:%d: %s == 0x%X, expected 0x%X\n", \
               __FILE__, __LINE__, #a, (unsigned)(a), (unsigned)(b)); \
        test_fail++; \
        return; \
    } \
} while(0)

#define ASSERT_EQ_INT(a, b) do { \
    if ((a) != (b)) { \
        printf("FAIL\n    %s:%d: %s == %d, expected %d\n", \
               __FILE__, __LINE__, #a, (int)(a), (int)(b)); \
        test_fail++; \
        return; \
    } \
} while(0)

/* OPENBC_TEST_PART=k/n runs every n-th case, from the k-th: the n parts together
 * run each case once, and may run side by side. A part that runs nothing fails. Only for
 * suites that define TEST_CAN_SPLIT, as each of their cases sets up what it needs. */
static int test_part = 1, test_parts = 1, test_seen = 0;

__attribute__((unused)) static void test_read_part(void)
{
    const char *part = getenv("OPENBC_TEST_PART");
    if (!part || !*part) return;
    char after;
    if (sscanf(part, "%d/%d%c", &test_part, &test_parts, &after) != 2 ||
        test_part < 1 || test_part > test_parts) {
        printf("FAIL: OPENBC_TEST_PART is k/n with 1 <= k <= n, not \"%s\"\n", part);
        exit(1);
    }
#ifndef TEST_CAN_SPLIT
    if (test_parts > 1) {
        printf("FAIL: the cases of this suite lean on each other, it runs in one piece\n");
        exit(1);
    }
#endif
}

/* This part's own port for a suite's port, so that parts side by side do not meet. */
__attribute__((unused)) static int test_part_port(int port)
{
    return port + 300 * (test_part - 1);
}

/* Goes into the name of every file a case writes, so that parts side by side
 * keep their own. Empty without parts. */
__attribute__((unused)) static const char *test_part_tag(void)
{
    static char tag[16];
    if (test_parts > 1) snprintf(tag, sizeof(tag), "_part%d", test_part);
    return tag;
}

/* OBC_TEST_FILTER=substring runs only the matching cases. A filter that matches
 * nothing fails the suite, so a typo cannot pass as a clean run. */
static int test_selected(const char *name)
{
    const char *filter = getenv("OBC_TEST_FILTER");
    if (filter && *filter && strstr(name, filter) == NULL) return 0;
    return test_seen++ % test_parts == test_part - 1;
}

#define RUN(name) do { \
    if (test_selected(#name)) run_test_##name(); \
} while(0)

/* A case that is right about stock behaviour but that the server does not meet
 * yet. Its failure is reported as a gap and does not fail the suite. If it
 * starts to pass, the suite fails until it is changed to RUN(), so a gap that
 * has been closed stays closed. */
#define RUN_KNOWN_GAP(name, why) do { \
    if (test_selected(#name)) { \
        int gap_fails = test_fail; \
        run_test_##name(); \
        if (test_fail > gap_fails) { \
            test_fail = gap_fails; \
            test_gaps++; \
            printf("    KNOWN GAP: %s\n", why); \
        } else { \
            test_pass--; \
            test_fail++; \
            printf("    FAIL: %s passes now, change it to RUN()\n", #name); \
        } \
    } \
} while(0)

#define TEST_MAIN_BEGIN() int main(void) { \
    printf("Running %s\n", __FILE__); \
    test_read_part();

#define TEST_MAIN_END() \
    printf("%d/%d tests passed", test_pass, test_count); \
    if (test_gaps > 0) printf(", %d known gap(s)", test_gaps); \
    printf("\n"); \
    if (test_parts > 1) \
        printf("part %d/%d: ran %d of %d\n", test_part, test_parts, test_count, test_seen); \
    if (test_count == 0) { \
        printf("FAIL: no test case ran (OBC_TEST_FILTER, OPENBC_TEST_PART)\n"); \
        return 1; \
    } \
    return test_fail > 0 ? 1 : 0; \
}

#endif /* TEST_UTIL_H */
