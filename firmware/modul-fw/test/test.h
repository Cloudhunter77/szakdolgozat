/* Közös mini tesztkeret: CHECK(feltétel), a végén test_summary() */
#ifndef TEST_H
#define TEST_H

#include <stdio.h>
#include <stdlib.h>

static int g_checks, g_fails;
#define CHECK(cond)                                                                                         \
    do {                                                                                                    \
        g_checks++;                                                                                         \
        if (!(cond)) {                                                                                      \
            g_fails++;                                                                                      \
            printf("  HIBA %s:%d: %s\n", __FILE__, __LINE__, #cond);                                        \
        }                                                                                                   \
    } while (0)

static inline int test_summary(void)
{
    printf("\n%d ellenőrzés, %d hiba\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}

#endif
