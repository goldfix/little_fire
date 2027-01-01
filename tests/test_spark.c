/**
 * @file test_spark.c
 * @brief Unit tests for the spark particles (rate, launch cells, motion, stages, event queue).
 *
 * Checks are counted instead of using assert(), so they keep running in Release builds.
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "spark.h"

#define TEST_SEED 2024U
#define TEST_WIDTH 20U
#define TEST_HEIGHT 14U
#define FRAME_SECONDS (1.0 / 30.0)
/* Taller grid for the zig-zag tests: sparks are born up to 13 rows above the bed and must not reach the top at once. */
#define TALL_HEIGHT 40U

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

/** @brief Grid view over a heat buffer. */
static spark_grid_t grid_of(const uint8_t *heat, size_t width, size_t height)
{
    spark_grid_t grid;

    grid.heat = heat;
    grid.width = width;
    grid.height = height;
    return grid;
}

/** @brief One update that launches from the default band (what the program does above one log). */
static void update_default(spark_system_t *sys, const spark_grid_t *grid, double real_delta,
                           double rate_per_second)
{
    const spark_band_t band = spark_default_band();

    spark_update_band(sys, grid, &band, real_delta, rate_per_second);
}

/** @brief A grid where every cell has the given heat. */
static void fill_heat(uint8_t *heat, size_t count, uint8_t value)
{
    memset(heat, value, count);
}

/* ---------------------------------------------------------------------------
 * Rate and stages
 * ------------------------------------------------------------------------- */

static void test_rate_by_log_count(void)
{
    CHECK(spark_rate_for_logs(0U) == 0.0);
    CHECK(spark_rate_for_logs(1U) == FIRE_SPARK_RATE_ONE_LOG);
    CHECK(spark_rate_for_logs(2U) == FIRE_SPARK_RATE_TWO_LOGS);
    CHECK(spark_rate_for_logs(3U) == FIRE_SPARK_RATE_THREE_LOGS);
    CHECK(spark_rate_for_logs(3U) > spark_rate_for_logs(2U));
    CHECK(spark_rate_for_logs(FIRE_MAX_LOGS + 1U) == FIRE_SPARK_RATE_THREE_LOGS);
    CHECK(spark_rate_for_logs(100U) == FIRE_SPARK_RATE_THREE_LOGS);
}

static void test_stage_and_glyph(void)
{
    spark_t spark;

    memset(&spark, 0, sizeof(spark));
    spark.life = 1.0;

    spark.age = 0.0;
    CHECK(spark_stage(&spark) == SPARK_STAGE_BIRTH);
    CHECK(spark_glyph(spark_stage(&spark)) == '@');

    spark.age = SPARK_BIRTH_FRACTION * 0.99;
    CHECK(spark_stage(&spark) == SPARK_STAGE_BIRTH);

    spark.age = SPARK_BIRTH_FRACTION;
    CHECK(spark_stage(&spark) == SPARK_STAGE_LIFE);
    CHECK(spark_glyph(spark_stage(&spark)) == '*');

    spark.age = SPARK_DEATH_FRACTION;
    CHECK(spark_stage(&spark) == SPARK_STAGE_DEATH);
    CHECK(spark_glyph(spark_stage(&spark)) == '.');

    spark.life = 0.0; /* degenerate: treated as dead */
    CHECK(spark_stage(&spark) == SPARK_STAGE_DEATH);
    CHECK(spark_glyph(SPARK_STAGE_DEATH) == '.');
}

/* ---------------------------------------------------------------------------
 * Launch
 * ------------------------------------------------------------------------- */

static void test_no_launch_from_cold_air(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TEST_HEIGHT];
    int frame;

    fill_heat(heat, sizeof(heat), (uint8_t)(FIRE_SPARK_MIN_HEAT - 1U)); /* just too cold */
    spark_init(&sys, TEST_SEED);
    for (frame = 0; frame < 600; ++frame) {
        update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, FRAME_SECONDS,
                     FIRE_SPARK_RATE_THREE_LOGS);
    }
    CHECK(sys.count == 0U);
    CHECK(sys.event_count == 0U);
}

static void test_launch_only_from_hot_rows_above_bed(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TEST_HEIGHT];
    size_t i;
    int frame;
    int launched = 0;

    /* Hot everywhere, including the bed row, which must never launch. */
    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    spark_init(&sys, TEST_SEED);
    for (frame = 0; frame < 900; ++frame) {
        update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, FRAME_SECONDS,
                     FIRE_SPARK_RATE_THREE_LOGS);
        {
            spark_event_t event;

            while (spark_pop_event(&sys, &event)) {
                ++launched;
                CHECK(event.row <= TEST_HEIGHT - 1U - SPARK_SPAWN_FIRST_ROW); /* above the band start */
                CHECK(event.row >= TEST_HEIGHT - 1U - (SPARK_SPAWN_FIRST_ROW + SPARK_SPAWN_ROWS - 1U));
                CHECK(event.row < TEST_HEIGHT - 1U);                         /* never the bed row */
                CHECK(event.column < TEST_WIDTH);
                CHECK(event.heat == FIRE_MAX_HEAT);
            }
        }
    }
    CHECK(launched > 0);
    for (i = 0U; i < sys.count; ++i) {
        CHECK(sys.particles[i].y < (double)(TEST_HEIGHT - 1U)); /* never from the bed row */
    }
}

static void test_zero_rate_means_no_launch(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TEST_HEIGHT];
    int frame;

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    spark_init(&sys, TEST_SEED);
    for (frame = 0; frame < 300; ++frame) {
        update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, FRAME_SECONDS, 0.0);
    }
    CHECK(sys.count == 0U);
    CHECK(sys.event_count == 0U);
}

/** @brief Births over 60 simulated seconds at the three-log rate, drained every frame. */
static size_t births_in_a_minute(uint32_t seed, double rate)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TEST_HEIGHT];
    size_t births = 0U;
    int frame;

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    spark_init(&sys, seed);
    for (frame = 0; frame < 60 * 30; ++frame) {
        spark_event_t event;

        update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, FRAME_SECONDS, rate);
        while (spark_pop_event(&sys, &event)) {
            ++births;
        }
    }
    return births;
}

static void test_rate_is_respected(void)
{
    /* Over 60 s a rate of R per second gives about 60 R births; the seed is fixed, 10 % margin. */
    const size_t births = births_in_a_minute(TEST_SEED, FIRE_SPARK_RATE_THREE_LOGS);
    const size_t two_logs = births_in_a_minute(TEST_SEED, FIRE_SPARK_RATE_TWO_LOGS);
    const size_t three_expected = (size_t)(FIRE_SPARK_RATE_THREE_LOGS * 60.0);
    const size_t two_expected = (size_t)(FIRE_SPARK_RATE_TWO_LOGS * 60.0);

    CHECK(births >= three_expected * 9U / 10U && births <= three_expected * 11U / 10U);
    CHECK(two_logs >= two_expected * 9U / 10U && two_logs <= two_expected * 11U / 10U);
    CHECK(two_logs < births);
}

static void test_same_seed_same_births(void)
{
    CHECK(births_in_a_minute(77U, FIRE_SPARK_RATE_THREE_LOGS) ==
          births_in_a_minute(77U, FIRE_SPARK_RATE_THREE_LOGS));
}

/* ---------------------------------------------------------------------------
 * Motion and lifetime
 * ------------------------------------------------------------------------- */

/**
 * @brief A spark zig-zags: its sideways direction changes several times during its life, and
 *        it stays inside the grid horizontally.
 */
static void test_sparks_zig_zag_inside_the_grid(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TALL_HEIGHT];
    uint8_t cold[TEST_WIDTH * TALL_HEIGHT];
    int flips = 0;
    int frame;
    double previous_sign;

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    fill_heat(cold, sizeof(cold), 0U);
    spark_init(&sys, TEST_SEED);
    update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TALL_HEIGHT}, FRAME_SECONDS, 1e9);
    CHECK(sys.count == 1U); /* a single spark: index 0 is the only one */

    previous_sign = sys.particles[0].vx;
    for (frame = 0; frame < 60 && sys.count > 0U; ++frame) {
        update_default(&sys, &(const spark_grid_t){cold, TEST_WIDTH, TALL_HEIGHT}, FRAME_SECONDS, 0.0);
        if (sys.count == 0U) {
            break;
        }
        if ((sys.particles[0].vx < 0.0) != (previous_sign < 0.0)) {
            ++flips;
        }
        previous_sign = sys.particles[0].vx;
        CHECK(sys.particles[0].x >= 0.0 && sys.particles[0].x < (double)TEST_WIDTH);
        CHECK(fabs(sys.particles[0].vx) >= SPARK_ZIG_SPEED_MIN_COLUMNS - 1e-9);
        CHECK(fabs(sys.particles[0].vx) <= SPARK_ZIG_SPEED_MAX_COLUMNS + 1e-9);
    }
    CHECK(flips >= 3); /* with 0.12 to 0.35 s segments a spark of about 2 s turns several times */
}

/** @brief Two sparks born in the same grid do not move in lockstep: their paths differ. */
static void test_sparks_are_unpredictable(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TALL_HEIGHT];
    spark_event_t event;
    size_t launched = 0U;
    int frame;
    double first_x = -1.0;
    int differing = 0;

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    spark_init(&sys, TEST_SEED);
    for (frame = 0; frame < 30; ++frame) {
        update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TALL_HEIGHT}, FRAME_SECONDS, 1e9);
        while (spark_pop_event(&sys, &event)) {
            ++launched;
        }
    }
    CHECK(sys.count >= 2U);
    if (sys.count >= 2U) {
        first_x = sys.particles[0].vx;
        for (frame = 1; frame < (int)sys.count; ++frame) {
            differing += (sys.particles[frame].vx != first_x) ? 1 : 0;
        }
    }
    CHECK(launched > 2U);
    CHECK(differing > 0); /* not all sparks share the same speed and direction */
}

static void test_sparks_rise_and_die(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TEST_HEIGHT];
    uint8_t cold[TEST_WIDTH * TEST_HEIGHT];
    double before;
    int frame;

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    fill_heat(cold, sizeof(cold), 0U);
    spark_init(&sys, TEST_SEED);

    /* One frame with a high rate and a hot grid: at least one spark is born. */
    update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, 0.25, 1000.0);
    CHECK(sys.count > 0U);

    before = sys.particles[0].y;
    update_default(&sys, &(const spark_grid_t){cold, TEST_WIDTH, TEST_HEIGHT}, FRAME_SECONDS, 0.0);
    CHECK(sys.particles[0].y < before); /* the spark moved up */
    CHECK(sys.particles[0].vy >= SPARK_RISE_MIN_ROWS && sys.particles[0].vy <= SPARK_RISE_MAX_ROWS);
    CHECK(sys.particles[0].life >= SPARK_LIFE_MIN_SECONDS && sys.particles[0].life <= SPARK_LIFE_MAX_SECONDS);

    /* No new births: after the longest lifetime every spark is gone. */
    for (frame = 0; frame < (int)(SPARK_LIFE_MAX_SECONDS * 30.0) + 5; ++frame) {
        update_default(&sys, &(const spark_grid_t){cold, TEST_WIDTH, TEST_HEIGHT}, FRAME_SECONDS, 0.0);
    }
    CHECK(sys.count == 0U);
}

static void test_pool_is_bounded(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TALL_HEIGHT];
    size_t most = 0U;
    int frame;

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    spark_init(&sys, TEST_SEED);
    for (frame = 0; frame < 3000; ++frame) {
        /* A rate so high that every frame tries to launch, and frames short enough (1/120 s) that
           more sparks are born in one lifetime than the pool holds: it must stop at its capacity.
           On the tall grid the sparks live their whole life. */
        update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TALL_HEIGHT}, FRAME_SECONDS / 4.0, 1e9);
        CHECK(sys.count <= SPARK_MAX_ACTIVE);
        if (sys.count > most) {
            most = sys.count;
        }
    }
    CHECK(most == SPARK_MAX_ACTIVE); /* the pool did fill up, so the bound was really tested */
}

/* ---------------------------------------------------------------------------
 * Event queue (for the audio layer)
 * ------------------------------------------------------------------------- */

static void test_event_queue_order_and_overflow(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TEST_HEIGHT];
    spark_event_t event;
    double previous = -1.0;
    size_t popped = 0U;
    int frame;

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    spark_init(&sys, TEST_SEED);
    for (frame = 0; frame < 300; ++frame) {
        /* Not drained: the queue overflows and keeps the newest events. */
        update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, FRAME_SECONDS, 1e9);
    }
    CHECK(sys.event_count == SPARK_EVENT_CAPACITY);
    CHECK(sys.events_dropped > 0U);

    while (spark_pop_event(&sys, &event)) {
        CHECK(event.time > previous); /* oldest first; every frame has its own birth time */
        previous = event.time;
        ++popped;
    }
    CHECK(popped == SPARK_EVENT_CAPACITY);
    CHECK(sys.event_count == 0U);
    CHECK(!spark_pop_event(&sys, &event));
    CHECK(previous > 0.0);
}

/* ---------------------------------------------------------------------------
 * Robustness
 * ------------------------------------------------------------------------- */

/** @brief A spark that reaches a side of the grid bounces back inside it. */
static void test_sparks_bounce_off_the_sides(void)
{
    spark_system_t sys;
    uint8_t cold[TEST_WIDTH * TALL_HEIGHT];

    fill_heat(cold, sizeof(cold), 0U);
    spark_init(&sys, TEST_SEED);
    /* Put one spark just inside the left side, moving out fast. */
    sys.particles[0].x = 0.05;
    sys.particles[0].y = 20.0;
    sys.particles[0].vx = -3.0;
    sys.particles[0].vy = 0.0;
    sys.particles[0].age = 0.0;
    sys.particles[0].life = 10.0;
    sys.particles[0].turn_in = 100.0; /* no zig-zag turn in this frame */
    sys.count = 1U;

    update_default(&sys, &(const spark_grid_t){cold, TEST_WIDTH, TALL_HEIGHT}, FRAME_SECONDS, 0.0);
    CHECK(sys.count == 1U); /* bounced, not removed */
    CHECK(sys.particles[0].x >= 0.0);
    CHECK(sys.particles[0].vx > 0.0); /* now moving back inside */

    /* Same at the right side. */
    sys.particles[0].x = (double)TEST_WIDTH - 0.05;
    sys.particles[0].vx = 3.0;
    update_default(&sys, &(const spark_grid_t){cold, TEST_WIDTH, TALL_HEIGHT}, FRAME_SECONDS, 0.0);
    CHECK(sys.count == 1U);
    CHECK(sys.particles[0].x < (double)TEST_WIDTH);
    CHECK(sys.particles[0].vx < 0.0);
}

/** @brief Seed 0 is replaced by a non-zero state: the generator still launches sparks. */
static void test_zero_seed_still_launches(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TALL_HEIGHT];

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    spark_init(&sys, 0U);
    CHECK(sys.rng_state != 0U);
    update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TALL_HEIGHT}, FRAME_SECONDS, 1e9);
    CHECK(sys.count == 1U);
}

static void test_bad_input_is_harmless(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TEST_HEIGHT];
    spark_event_t event;

    spark_init(NULL, TEST_SEED);
    spark_clear(NULL);
    update_default(NULL, NULL, 1.0, 1.0);
    CHECK(!spark_pop_event(NULL, &event));
    CHECK(!spark_pop_event(&sys, NULL));

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    spark_init(&sys, TEST_SEED);
    update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, 0.25, 1000.0);
    CHECK(sys.count > 0U);

    /* Negative and NaN deltas do not move anything, and do not launch. */
    {
        const size_t before = sys.count;
        const double y = sys.particles[0].y;
        const size_t events = sys.event_count;
        volatile double zero = 0.0;
        const double nan_delta = zero / zero;

        update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, -1.0, 1000.0);
        CHECK(sys.count == before);
        CHECK(sys.particles[0].y == y);
        update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, nan_delta, 1000.0);
        CHECK(sys.count == before);
        CHECK(sys.particles[0].y == y);
        CHECK(sys.event_count == events);
    }

    /* No grid: every spark is removed, nothing is launched. */
    update_default(&sys, NULL, FRAME_SECONDS, 1000.0);
    CHECK(sys.count == 0U);

    /* A grid without a heat buffer does the same (the sparks must exist first, or the check is vacuous). */
    update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, FRAME_SECONDS, 1000.0);
    CHECK(sys.count > 0U);
    update_default(&sys, &(const spark_grid_t){NULL, TEST_WIDTH, TEST_HEIGHT}, FRAME_SECONDS, 1000.0);
    CHECK(sys.count == 0U);
}

/**
 * @brief A huge or infinite time step must end (it used to loop forever in the zig-zag turns)
 *        and behaves like one clamped frame.
 */
static void test_huge_time_step_is_clamped(void)
{
    static const double steps[] = {1e12, 1e300, (double)INFINITY};
    uint8_t heat[TEST_WIDTH * TALL_HEIGHT];
    size_t k;

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    for (k = 0U; k < sizeof(steps) / sizeof(steps[0]); ++k) {
        spark_system_t sys;
        spark_system_t reference;
        size_t frame;

        spark_init(&sys, TEST_SEED);
        spark_init(&reference, TEST_SEED);
        for (frame = 0U; frame < 100U; ++frame) {
            update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TALL_HEIGHT}, FRAME_SECONDS, 1e9);
            update_default(&reference, &(const spark_grid_t){heat, TEST_WIDTH, TALL_HEIGHT}, FRAME_SECONDS, 1e9);
        }
        CHECK(sys.count > 0U);
        update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TALL_HEIGHT}, steps[k], 0.0);
        update_default(&reference, &(const spark_grid_t){heat, TEST_WIDTH, TALL_HEIGHT}, FIRE_MAX_FRAME_SECONDS,
                     0.0);
        /* Same result as the longest allowed frame: the same sparks, at the same places. */
        CHECK(sys.count == reference.count);
        CHECK(sys.elapsed == reference.elapsed);
    }
}

static void test_clear_keeps_the_clock(void)
{
    spark_system_t sys;
    uint8_t heat[TEST_WIDTH * TEST_HEIGHT];

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    spark_init(&sys, TEST_SEED);
    update_default(&sys, &(const spark_grid_t){heat, TEST_WIDTH, TEST_HEIGHT}, 0.5, 1000.0);
    CHECK(sys.elapsed > 0.0);
    spark_clear(&sys);
    CHECK(sys.count == 0U && sys.event_count == 0U);
    CHECK(sys.elapsed > 0.0); /* the clock of the audio events is not reset */
}

static void test_low_band_launches_where_the_default_does_not(void)
{
    uint8_t heat[TEST_WIDTH * TEST_HEIGHT];
    spark_system_t low;
    spark_system_t standard;
    const spark_band_t low_band = spark_low_band();
    const spark_band_t default_band = spark_default_band();
    const spark_grid_t grid = grid_of(heat, TEST_WIDTH, TEST_HEIGHT);
    size_t row;
    int frame;

    /* Warm layer in the three rows right above the bed (heat 12), cold everywhere else. */
    memset(heat, 0, sizeof(heat));
    for (row = TEST_HEIGHT - 4U; row < TEST_HEIGHT - 1U; ++row) {
        memset(&heat[row * TEST_WIDTH], SPARK_LOW_MIN_HEAT, TEST_WIDTH);
    }
    spark_init(&low, TEST_SEED);
    spark_init(&standard, TEST_SEED);
    for (frame = 0; frame < 300; ++frame) {
        spark_update_band(&low, &grid, &low_band, FRAME_SECONDS, 1000.0);
        spark_update_band(&standard, &grid, &default_band, FRAME_SECONDS, 1000.0);
    }
    CHECK(low.count > 0U);
    CHECK(standard.count == 0U); /* 12 is below the default minimum (20), and the band is above */
}

static void test_bands_are_read_from_config(void)
{
    const spark_band_t standard = spark_default_band();
    const spark_band_t low = spark_low_band();

    CHECK(standard.first_row == SPARK_SPAWN_FIRST_ROW);
    CHECK(standard.rows == SPARK_SPAWN_ROWS);
    CHECK(standard.min_heat == FIRE_SPARK_MIN_HEAT);
    CHECK(low.first_row == SPARK_LOW_FIRST_ROW);
    CHECK(low.rows == SPARK_LOW_ROWS);
    CHECK(low.min_heat == SPARK_LOW_MIN_HEAT);
}

static void test_invalid_bands_launch_nothing(void)
{
    uint8_t heat[TEST_WIDTH * TEST_HEIGHT];
    const spark_grid_t grid = grid_of(heat, TEST_WIDTH, TEST_HEIGHT);
    spark_band_t band = spark_default_band();
    spark_system_t sys;
    int frame;

    fill_heat(heat, sizeof(heat), FIRE_MAX_HEAT);
    spark_init(&sys, TEST_SEED);
    for (frame = 0; frame < 60; ++frame) {
        spark_update_band(&sys, &grid, NULL, FRAME_SECONDS, 1000.0);
    }
    CHECK(sys.count == 0U);
    band.first_row = 0U; /* would start at the bed row */
    for (frame = 0; frame < 60; ++frame) {
        spark_update_band(&sys, &grid, &band, FRAME_SECONDS, 1000.0);
    }
    CHECK(sys.count == 0U);
    band = spark_default_band();
    band.rows = 0U;
    for (frame = 0; frame < 60; ++frame) {
        spark_update_band(&sys, &grid, &band, FRAME_SECONDS, 1000.0);
    }
    CHECK(sys.count == 0U);
}

int main(void)
{
    test_rate_by_log_count();
    test_stage_and_glyph();
    test_no_launch_from_cold_air();
    test_launch_only_from_hot_rows_above_bed();
    test_zero_rate_means_no_launch();
    test_rate_is_respected();
    test_same_seed_same_births();
    test_sparks_zig_zag_inside_the_grid();
    test_sparks_are_unpredictable();
    test_sparks_rise_and_die();
    test_pool_is_bounded();
    test_event_queue_order_and_overflow();
    test_sparks_bounce_off_the_sides();
    test_zero_seed_still_launches();
    test_bad_input_is_harmless();
    test_huge_time_step_is_clamped();
    test_clear_keeps_the_clock();
    test_low_band_launches_where_the_default_does_not();
    test_bands_are_read_from_config();
    test_invalid_bands_launch_nothing();

    printf("test_spark: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
