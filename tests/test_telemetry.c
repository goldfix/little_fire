/**
 * @file test_telemetry.c
 * @brief Unit tests for the --stats window averaging (telemetry.c).
 */
#include <math.h>
#include <stdio.h>

#include "config.h"
#include "telemetry.h"

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        ++g_checks;                                                               \
        if (!(condition)) {                                                       \
            ++g_failures;                                                         \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);  \
        }                                                                         \
    } while (0)

static int near(double a, double b, double tolerance)
{
    return fabs(a - b) <= tolerance;
}

static void test_disabled_telemetry_publishes_nothing(void)
{
    telemetry_t t;
    int i;

    telemetry_init(&t, false, 0.0);
    for (i = 1; i <= 100; ++i) {
        telemetry_add_frame(&t, i * RENDER_FRAME_SECONDS, 0.001, 0.002);
    }
    CHECK(!t.enabled);
    CHECK(t.fps == 0.0 && t.update_ms == 0.0 && t.render_ms == 0.0);
    CHECK(t.frames == 0U);
}

static void test_window_publishes_fps_and_averages(void)
{
    telemetry_t t;
    int i;
    double now = 10.0;

    telemetry_init(&t, true, now);
    /* Frames ending every 1/60 s from the start: 30 of them fill the first 0.5 s window. */
    for (i = 0; i < 60 && t.fps == 0.0; ++i) {
        now += RENDER_FRAME_SECONDS;
        telemetry_add_frame(&t, now, 0.0004, 0.0020);
    }
    CHECK(t.fps > 0.0);
    CHECK(near(t.fps, 60.0, 1e-6));
    CHECK(near(t.update_ms, 0.4, 1e-9));
    CHECK(near(t.render_ms, 2.0, 1e-9));
    CHECK(t.frames == 0U); /* the next window starts empty */
}

static void test_values_do_not_change_inside_a_window(void)
{
    telemetry_t t;

    telemetry_init(&t, true, 0.9);
    telemetry_add_frame(&t, 1.0, 0.001, 0.001);
    telemetry_add_frame(&t, 1.1, 0.001, 0.001);
    CHECK(t.fps == 0.0); /* 0.1 s into a 0.5 s window: nothing published yet */
    CHECK(t.frames == 2U);
}

static void test_negative_durations_count_as_zero(void)
{
    telemetry_t t;
    int i;

    telemetry_init(&t, true, 0.0);
    for (i = 1; i <= 40; ++i) {
        telemetry_add_frame(&t, i * 0.02, -1.0, -5.0);
    }
    CHECK(near(t.update_ms, 0.0, 1e-12));
    CHECK(near(t.render_ms, 0.0, 1e-12));
}

static void test_null_and_stale_clock_are_safe(void)
{
    telemetry_t t;

    telemetry_init(NULL, true, 0.0); /* must not crash */
    telemetry_add_frame(NULL, 1.0, 0.0, 0.0);
    telemetry_init(&t, true, 5.0);
    telemetry_add_frame(&t, 5.0, 0.001, 0.001); /* zero elapsed: nothing published */
    telemetry_add_frame(&t, 4.0, 0.001, 0.001); /* clock went backwards: no division by zero */
    CHECK(t.fps == 0.0);
}

int main(void)
{
    test_disabled_telemetry_publishes_nothing();
    test_window_publishes_fps_and_averages();
    test_values_do_not_change_inside_a_window();
    test_negative_durations_count_as_zero();
    test_null_and_stale_clock_are_safe();

    printf("test_telemetry: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
