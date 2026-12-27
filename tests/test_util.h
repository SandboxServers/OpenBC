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

/* OBC_TEST_FILTER=substring runs only the matching cases. A filter that matches
 * nothing fails the suite, so a typo cannot pass as a clean run. */
static int test_selected(const char *name)
{
    const char *filter = getenv("OBC_TEST_FILTER");
    return !filter || !*filter || strstr(name, filter) != NULL;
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
    printf("Running %s\n", __FILE__);

#define TEST_MAIN_END() \
    printf("%d/%d tests passed", test_pass, test_count); \
    if (test_gaps > 0) printf(", %d known gap(s)", test_gaps); \
    printf("\n"); \
    if (test_count == 0) { \
        printf("FAIL: no test case matched OBC_TEST_FILTER\n"); \
        return 1; \
    } \
    return test_fail > 0 ? 1 : 0; \
}

#endif /* TEST_UTIL_H */
