#include "tiny_test.h"

#define MAX_TESTS 128

typedef struct {
    const char *name;
    TestFn fn;
} Entry;

static Entry g_tests[MAX_TESTS];
static int g_count = 0;

int tt_failures = 0;
int tt_checks = 0;

void tt_register(const char *name, TestFn fn)
{
    if (g_count < MAX_TESTS) {
        g_tests[g_count].name = name;
        g_tests[g_count].fn = fn;
        g_count++;
    }
}

int main(void)
{
    TT_PRINTF("\n=== running %d test cases ===\n", g_count);

    for (int i = 0; i < g_count; i++) {
        int before = tt_failures;
        TT_PRINTF("  %-28s", g_tests[i].name);
#if !defined(TT_QEMU)
        fflush(stdout);
#endif
        g_tests[i].fn();
        TT_PRINTF("%s\n", (tt_failures == before) ? "ok" : "FAILED");
    }

    TT_PRINTF("\n%d checks, %d failures\n", tt_checks, tt_failures);

    if (tt_failures > 125) {
        TT_EXIT(125);
    }
    TT_EXIT(tt_failures);
    return 0;
}
