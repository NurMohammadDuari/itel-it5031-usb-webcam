/* t_assert.h - minimal test assertions for host tests. */
#ifndef T_ASSERT_H
#define T_ASSERT_H
#include <stdio.h>
extern int test_failures;
#define EQI(a, b) do { \
    long long _a = (long long)(a), _b = (long long)(b); \
    if (_a != _b) { \
        printf("FAIL %s:%d  %s = %lld  expected %lld\n", \
               __FILE__, __LINE__, #a, _a, _b); \
        test_failures++; \
    } \
} while (0)
#define CHECK(c) do { if (!(c)) { \
    printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); \
    test_failures++; } } while (0)
#endif /* T_ASSERT_H */
