#ifndef TINY_TEST_H
#define TINY_TEST_H

#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef void (*TestFn)(void);

void tt_register(const char *name, TestFn fn);

extern int tt_failures;
extern int tt_checks;

#if defined(__GNUC__)
#define TT_CTOR __attribute__((constructor))
#else
#error "This project assumes GCC or Clang (constructor attribute)."
#endif

#if defined(TT_QEMU)
#include "../platform/qemu/semihost.h"
#define TT_PRINTF sh_printf
#define TT_EXIT(code) sh_exit(code)
#else
#define TT_PRINTF printf
#include <stdlib.h>
#define TT_EXIT(code) exit(code)
#endif

#define TEST(name)                                                        \
    static void test_##name(void);                                        \
    static void TT_CTOR tt_reg_##name(void)                               \
    {                                                                     \
        tt_register(#name, test_##name);                                  \
    }                                                                     \
    static void test_##name(void)

#define CHECK(cond)                                                       \
    do {                                                                  \
        tt_checks++;                                                      \
        if (!(cond)) {                                                    \
            TT_PRINTF("    FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);    \
            tt_failures++;                                                \
        }                                                                 \
    } while (0)

#define CHECK_EQ(a, b)                                                    \
    do {                                                                  \
        tt_checks++;                                                      \
        long long _a = (long long)(a);                                    \
        long long _b = (long long)(b);                                    \
        if (_a != _b) {                                                   \
            TT_PRINTF("    FAIL %s:%d  %s == %s  (%lld vs %lld)\n", __FILE__, \
                   __LINE__, #a, #b, _a, _b);                             \
            tt_failures++;                                                \
        }                                                                 \
    } while (0)

#define CHECK_MEM(a, b, n)                                                \
    do {                                                                  \
        tt_checks++;                                                      \
        if (memcmp((a), (b), (n)) != 0) {                                 \
            TT_PRINTF("    FAIL %s:%d  memory differs: %s vs %s (%s bytes)\n", \
                   __FILE__, __LINE__, #a, #b, #n);                       \
            tt_failures++;                                                \
        }                                                                 \
    } while (0)

#define CHECK_NE(a, b)                                                    \
    do {                                                                  \
        tt_checks++;                                                      \
        if ((a) == (b)) {                                                 \
            TT_PRINTF("    FAIL %s:%d  %s != %s (both %lld)\n", __FILE__,    \
                   __LINE__, #a, #b, (long long)(a));                     \
            tt_failures++;                                                \
        }                                                                 \
    } while (0)

#endif
