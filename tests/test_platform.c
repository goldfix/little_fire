/**
 * @file test_platform.c
 * @brief Unit tests for the platform layer (monotonic clock and sleep).
 *
 * Checks are counted instead of using assert(), so they keep running in Release builds
 * (where NDEBUG disables assert). Exit status is 0 only if every check passes.
 */

#include <stdio.h>
#include <stdlib.h>

#include "platform.h"

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        ++g_checks;                                                         \
        if (!(condition)) {                                                 \
            ++g_failures;                                                   \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        }                                                                   \
    } while (0)

/** @brief Timestamps must never decrease. */
static void test_clock_is_monotonic(void)
{
    double previous = platform_monotonic_seconds();
    int i;

    for (i = 0; i < 10000; ++i) {
        double current = platform_monotonic_seconds();
        CHECK(current >= previous);
        previous = current;
    }
}

/** @brief A sleep must last at least the requested time (small tolerance for timer resolution). */
static void test_sleep_lasts_requested_time(void)
{
    const unsigned int requested_ms = 50U;
    const double tolerance_s = 0.005;
    double start = platform_monotonic_seconds();
    double elapsed;

    platform_sleep_ms(requested_ms);
    elapsed = platform_monotonic_seconds() - start;
    CHECK(elapsed + tolerance_s >= (double)requested_ms / 1000.0);
}

/** @brief A zero-length sleep must return promptly. */
static void test_zero_sleep_returns(void)
{
    double start = platform_monotonic_seconds();
    double elapsed;

    platform_sleep_ms(0U);
    elapsed = platform_monotonic_seconds() - start;
    CHECK(elapsed < 0.5);
}

static int compare_doubles(const void *a, const void *b)
{
    const double x = *(const double *)a;
    const double y = *(const double *)b;

    return (x > y) - (x < y);
}

/**
 * @brief A frame-sized sleep must stay close to the request.
 *
 * Plain Sleep(33) on Windows lasts about 46 ms (15.6 ms system tick), which would cap the
 * game loop near 21 FPS. The median of several sleeps is used because a single run can be
 * delayed by a busy machine; the limit leaves room for that while still catching the old
 * behaviour.
 */
static void test_frame_sleep_is_accurate(void)
{
    enum { SAMPLES = 15 };
    const unsigned int requested_ms = 33U;
    double elapsed[SAMPLES];
    int i;

    for (i = 0; i < SAMPLES; ++i) {
        const double start = platform_monotonic_seconds();

        platform_sleep_ms(requested_ms);
        elapsed[i] = (platform_monotonic_seconds() - start) * 1000.0;
    }
    qsort(elapsed, SAMPLES, sizeof(elapsed[0]), compare_doubles);
    CHECK(elapsed[SAMPLES / 2] < 40.0);
}

/** @brief The clock returns a usable value and advances over real time. */
static void test_clock_advances(void)
{
    const double first = platform_monotonic_seconds();
    double second;

    platform_sleep_ms(20U);
    second = platform_monotonic_seconds();
    CHECK(first > 0.0);
    CHECK(second > first);
}

int main(void)
{
    test_clock_is_monotonic();
    test_clock_advances();
    test_frame_sleep_is_accurate();
    test_sleep_lasts_requested_time();
    test_zero_sleep_returns();

    printf("test_platform: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
