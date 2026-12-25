/* Host test for POLYGON/POLYREAL.H, the arithmetic of the polygon fillers'
 * setup: the sums and PolyFistp follow PolyTruncateScope, and the caller's
 * rounding mode is back after it. What the fillers draw with it is
 * compare_draws.cmake's part. */

#include "test_harness.h"

#include <POLYGON/POLYREAL.H>

#include <math.h>
#include <stdio.h>

static U32 rng_state = 0x735977u;
static U32 Next() {
    rng_state = rng_state * 1103515245u + 12345u;
    return rng_state >> 8;
}
static S32 Range(S32 low, S32 high) {
    return low + (S32)(Next() % (U32)(high - low + 1));
}

// volatile, so nothing is folded at compile time in the default mode.
static POLY_REAL Quotient(double a, double b) {
    volatile POLY_REAL x = a;
    volatile POLY_REAL y = b;
    volatile POLY_REAL q = x / y;
    return q;
}

static void test_fistp_follows_the_scope() {
    volatile double values[] = {0.0, -0.0, 0.25, -0.25, 0.75, -0.75, 2.5, -2.5, 3.5, -3.5, 7.99999, -7.99999,
                                -9471.000001, 155477.75, -155477.75, 2147483646.5, -2147483647.5};
    for (double v : values) {
        ASSERT_EQ_INT((S32)llrint(v), PolyFistp((POLY_REAL)v));
    }
    PolyTruncateScope truncate;
    for (double v : values) {
        ASSERT_EQ_INT((S32)v, PolyFistp((POLY_REAL)v));
    }
    for (int i = 0; i < 100000; i++) {
        volatile double v = (double)Range(-8000000, 8000000) / (double)Range(1, 60000);
        ASSERT_EQ_INT((S32)v, PolyFistp((POLY_REAL)v));
    }
}

static void test_sums_are_truncated_in_the_scope() {
    // Of n / d and its negative, round to nearest gives the same size, and so
    // does truncation, which is never the larger. Where the two modes differ is
    // for the nearest one above the true value: about half the quotients.
    int smaller = 0;
    for (int i = 0; i < 1000; i++) {
        const double n = Range(1, 1000000);
        const double d = Range(1, 1000000);
        const POLY_REAL nearest = Quotient(n, d);
        POLY_REAL down;
        POLY_REAL up;
        {
            PolyTruncateScope truncate;
            down = Quotient(n, d);
            up = Quotient(-n, d);
        }
        ASSERT_TRUE(down <= nearest);
        ASSERT_TRUE(up == -down);
        if (down < nearest)
            smaller++;
    }
    printf("  truncation gave a smaller quotient %d times of 1000\n", smaller);
    ASSERT_TRUE(smaller > 300);
}

static void test_scope_gives_the_mode_back() {
    volatile POLY_REAL v = 2.75;
    ASSERT_EQ_INT(3, PolyFistp(v));
    {
        PolyTruncateScope outer;
        ASSERT_EQ_INT(2, PolyFistp(v));
        {
            PolyTruncateScope inner;
            ASSERT_EQ_INT(2, PolyFistp(v));
        }
        ASSERT_EQ_INT(2, PolyFistp(v));
    }
    ASSERT_EQ_INT(3, PolyFistp(v));
    volatile double tie = 3.5;
    ASSERT_EQ_INT(4, (S32)lrint(tie));
}

int main() {
    printf("POLYREAL.H: POLY_REAL is %d bytes\n", (int)sizeof(POLY_REAL));
    RUN_TEST(test_fistp_follows_the_scope);
    RUN_TEST(test_sums_are_truncated_in_the_scope);
    RUN_TEST(test_scope_gives_the_mode_back);
    TEST_SUMMARY();
    return test_failures != 0;
}
