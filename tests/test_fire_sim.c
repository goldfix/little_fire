/**
 * @file test_fire_sim.c
 * @brief Unit tests for the campfire simulation (specification section 9, plus extra cases).
 *
 * Checks are counted instead of using assert(), so they keep running in Release builds
 * (where NDEBUG disables assert). Exit status is 0 only if every check passes.
 * Every test uses a fixed PRNG seed, so the results are reproducible.
 */

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "fire_sim.h"

#define TEST_WIDTH 24U
#define TEST_HEIGHT 12U
#define TEST_SEED 12345U
#define FRAME_SECONDS (1.0 / 30.0)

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

/* ---------------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------------- */

/** @brief Initializes a standard context; returns false if that fails. */
static bool setup(fire_sim_t *sim, double time_scale)
{
    return fire_sim_init(sim, TEST_WIDTH, TEST_HEIGHT, time_scale, TEST_SEED);
}

/** @brief Initializes a context with the given number of logs and lights it. */
static bool setup_burning(fire_sim_t *sim, size_t width, size_t height, size_t logs)
{
    size_t i;

    if (!fire_sim_init(sim, width, height, 1.0, TEST_SEED)) {
        return false;
    }
    for (i = 0U; i < logs; ++i) {
        if (!fire_sim_add_log(sim)) {
            return false;
        }
    }
    return fire_sim_ignite(sim);
}

/** @brief Simulated seconds of all loaded logs. */
static double total_log_seconds(const fire_sim_t *sim)
{
    double total = 0.0;
    size_t i;

    for (i = 0U; i < sim->log_count; ++i) {
        total += sim->logs[i];
    }
    return total;
}

/** @brief Highest heat value in the whole grid. */
static unsigned int max_heat(const fire_sim_t *sim)
{
    unsigned int highest = 0U;
    size_t i;

    for (i = 0U; i < sim->width * sim->height; ++i) {
        if (sim->heat[i] > highest) {
            highest = sim->heat[i];
        }
    }
    return highest;
}

/** @brief Sum of all heat values in the grid. */
static unsigned long total_heat(const fire_sim_t *sim)
{
    unsigned long total = 0UL;
    size_t i;

    for (i = 0U; i < sim->width * sim->height; ++i) {
        total += sim->heat[i];
    }
    return total;
}

/**
 * @brief Smallest and largest heat value of the bottom row, over the columns under the log bed.
 *
 * The bed is a central band (fire_sim_bed_covers), so the cold edge columns are skipped.
 */
static void bottom_row_range(const fire_sim_t *sim, unsigned int *low, unsigned int *high)
{
    const size_t row = (sim->height - 1U) * sim->width;
    size_t x;

    *low = FIRE_MAX_HEAT;
    *high = 0U;
    for (x = 0U; x < sim->width; ++x) {
        if (!fire_sim_bed_covers(sim, x)) {
            continue;
        }
        if (sim->heat[row + x] < *low) {
            *low = sim->heat[row + x];
        }
        if (sim->heat[row + x] > *high) {
            *high = sim->heat[row + x];
        }
    }
}

/** @brief Runs frames of FRAME_SECONDS each. */
static void run_frames(fire_sim_t *sim, int frames)
{
    int i;

    for (i = 0; i < frames; ++i) {
        fire_sim_update(sim, FRAME_SECONDS);
    }
}

/** @brief Moves a burning single-log fire to DYING, with a fresh 120 s timer. */
static void burn_out(fire_sim_t *sim)
{
    fire_sim_update(sim, total_log_seconds(sim) + 1.0);
}

/* ---------------------------------------------------------------------------
 * 1. Initialization and bounds
 * ------------------------------------------------------------------------- */

/**
 * @brief Values fixed by the specification (sections 4 and 9). Tuning constants such as the
 *        flame shape or the smoke time are deliberately not pinned here.
 */
static void test_spec_constants(void)
{
    const double log_min = FIRE_LOG_MIN_SECONDS;
    const double log_max = FIRE_LOG_MAX_SECONDS;
    const double dying = FIRE_DYING_SECONDS;
    const double embers = FIRE_EMBERS_SECONDS;
    const double fast = FIRE_FAST_TIME_SCALE;

    CHECK(FIRE_MAX_LOGS == 3U);
    CHECK(FIRE_MAX_HEAT == 36U);
    CHECK(log_min == 240.0 && log_max == 360.0); /* 4 to 6 minutes per log */
    CHECK(dying == 120.0 && embers == 180.0);
    CHECK(fast == 30.0); /* 1 simulated minute = 2 real seconds */
}

static void test_init_bounds(void)
{
    fire_sim_t sim;

    CHECK(setup(&sim, 1.0));
    CHECK(sim.heat != NULL);
    CHECK(sim.width == TEST_WIDTH && sim.height == TEST_HEIGHT);
    CHECK(sim.state == FIRE_STATE_OFF && sim.log_count == 0U);
    CHECK(max_heat(&sim) == 0U);
    fire_sim_destroy(&sim);
    CHECK(sim.heat == NULL);
    fire_sim_destroy(&sim); /* second call on a destroyed context is harmless */
    fire_sim_destroy(NULL);

    CHECK(!fire_sim_init(NULL, TEST_WIDTH, TEST_HEIGHT, 1.0, TEST_SEED));
}

static void test_init_rejects_invalid_arguments(void)
{
    fire_sim_t sim;

    CHECK(!fire_sim_init(&sim, 0U, TEST_HEIGHT, 1.0, TEST_SEED));
    CHECK(!fire_sim_init(&sim, TEST_WIDTH, 0U, 1.0, TEST_SEED));
    CHECK(!fire_sim_init(&sim, SIZE_MAX, 2U, 1.0, TEST_SEED));
    CHECK(!fire_sim_init(&sim, 2U, SIZE_MAX, 1.0, TEST_SEED));
    CHECK(!fire_sim_init(&sim, TEST_WIDTH, TEST_HEIGHT, 0.0, TEST_SEED));
    CHECK(!fire_sim_init(&sim, TEST_WIDTH, TEST_HEIGHT, -1.0, TEST_SEED));
    CHECK(!fire_sim_init(&sim, TEST_WIDTH, TEST_HEIGHT, (double)NAN, TEST_SEED));
    CHECK(!fire_sim_init(&sim, TEST_WIDTH, TEST_HEIGHT, (double)INFINITY, TEST_SEED));

    /* After a failed init the context is zeroed, so destroy and update are safe. */
    CHECK(sim.heat == NULL && sim.width == 0U && sim.log_count == 0U);
    fire_sim_update(&sim, 1.0);
    fire_sim_destroy(&sim);
}

static void test_seed_zero_uses_default(void)
{
    fire_sim_t sim;

    CHECK(fire_sim_init(&sim, TEST_WIDTH, TEST_HEIGHT, 1.0, 0U));
    CHECK(sim.rng_state != 0U); /* xorshift32 would stay at zero forever */
    fire_sim_destroy(&sim);
}

/* ---------------------------------------------------------------------------
 * 2. Log capacity and ignition rules
 * ------------------------------------------------------------------------- */

static void test_logs_and_ignition(void)
{
    fire_sim_t sim;
    double before[FIRE_MAX_LOGS];
    size_t i;

    CHECK(setup(&sim, 1.0));
    CHECK(!fire_sim_ignite(&sim));
    CHECK(sim.state == FIRE_STATE_OFF);

    for (i = 1U; i <= FIRE_MAX_LOGS; ++i) {
        CHECK(fire_sim_add_log(&sim));
        CHECK(sim.log_count == i);
        CHECK(sim.logs[i - 1U] >= FIRE_LOG_MIN_SECONDS && sim.logs[i - 1U] <= FIRE_LOG_MAX_SECONDS);
    }
    memcpy(before, sim.logs, sizeof(before));
    CHECK(!fire_sim_add_log(&sim));
    CHECK(sim.log_count == FIRE_MAX_LOGS);
    CHECK(memcmp(before, sim.logs, sizeof(before)) == 0);

    CHECK(fire_sim_ignite(&sim));
    CHECK(sim.state == FIRE_STATE_BURNING);
    CHECK(!fire_sim_ignite(&sim)); /* already burning */
    fire_sim_destroy(&sim);
}

static void test_log_durations_cover_the_range(void)
{
    fire_sim_t sim;
    double lowest = FIRE_LOG_MAX_SECONDS;
    double highest = FIRE_LOG_MIN_SECONDS;
    int i;

    CHECK(setup(&sim, 1.0));
    for (i = 0; i < 300; ++i) {
        sim.log_count = 0U;
        CHECK(fire_sim_add_log(&sim));
        CHECK(sim.logs[0] >= FIRE_LOG_MIN_SECONDS && sim.logs[0] <= FIRE_LOG_MAX_SECONDS);
        if (sim.logs[0] < lowest) {
            lowest = sim.logs[0];
        }
        if (sim.logs[0] > highest) {
            highest = sim.logs[0];
        }
    }
    /* Uniform draws must reach both ends of the interval (coarse check, fixed seed). */
    CHECK(lowest < FIRE_LOG_MIN_SECONDS + 20.0);
    CHECK(highest > FIRE_LOG_MAX_SECONDS - 20.0);
    fire_sim_destroy(&sim);
}

static void test_invalid_commands_change_nothing(void)
{
    fire_sim_t sim;
    double before[FIRE_MAX_LOGS];

    CHECK(setup(&sim, 1.0));
    CHECK(fire_sim_add_log(&sim));
    memcpy(before, sim.logs, sizeof(before));

    /* Water has no effect on an unlit fireplace: the log stays. */
    CHECK(!fire_sim_extinguish(&sim));
    CHECK(sim.state == FIRE_STATE_OFF && sim.log_count == 1U);
    CHECK(memcmp(before, sim.logs, sizeof(before)) == 0);

    /* No logs can be added while the smoke is rising. */
    CHECK(fire_sim_ignite(&sim));
    CHECK(fire_sim_extinguish(&sim));
    CHECK(!fire_sim_add_log(&sim));
    CHECK(!fire_sim_ignite(&sim));
    CHECK(!fire_sim_extinguish(&sim));
    CHECK(sim.log_count == 0U);

    CHECK(!fire_sim_add_log(NULL));
    CHECK(!fire_sim_ignite(NULL));
    CHECK(!fire_sim_extinguish(NULL));
    fire_sim_destroy(&sim);
}

/* ---------------------------------------------------------------------------
 * 3. Log consumption
 * ------------------------------------------------------------------------- */

static void test_first_log_burns_first(void)
{
    fire_sim_t sim;
    double first;
    double second;
    double third;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 3U));
    first = sim.logs[0];
    second = sim.logs[1];
    third = sim.logs[2];

    /* Partial burn: only slot 0 shrinks. */
    fire_sim_update(&sim, 10.0);
    CHECK(sim.log_count == 3U);
    CHECK(fabs(sim.logs[0] - (first - 10.0)) < 1e-9);
    CHECK(sim.logs[1] == second && sim.logs[2] == third);

    /* Burning past the first log removes it, shifts the others left and carries the
       leftover time over to the next log within the same update. */
    fire_sim_update(&sim, first - 10.0 + 5.0);
    CHECK(sim.log_count == 2U);
    CHECK(fabs(sim.logs[0] - (second - 5.0)) < 1e-9);
    CHECK(sim.logs[1] == third);
    CHECK(sim.logs[2] == 0.0);
    CHECK(sim.state == FIRE_STATE_BURNING);

    /* One long update burns everything and ends in DYING. */
    fire_sim_update(&sim, 10000.0);
    CHECK(sim.log_count == 0U);
    CHECK(sim.state == FIRE_STATE_DYING);
    fire_sim_destroy(&sim);
}

/* ---------------------------------------------------------------------------
 * 4. Full lifecycle transitions
 * ------------------------------------------------------------------------- */

static void test_full_lifecycle(void)
{
    fire_sim_t sim;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));

    burn_out(&sim);
    CHECK(sim.state == FIRE_STATE_DYING);
    CHECK(sim.state_timer == FIRE_DYING_SECONDS);
    CHECK(sim.log_count == 0U);

    fire_sim_update(&sim, FIRE_DYING_SECONDS);
    CHECK(sim.state == FIRE_STATE_EMBERS);
    CHECK(sim.state_timer == FIRE_EMBERS_SECONDS);

    fire_sim_update(&sim, FIRE_EMBERS_SECONDS);
    CHECK(sim.state == FIRE_STATE_OFF);
    CHECK(max_heat(&sim) == 0U);
    fire_sim_destroy(&sim);
}

static void test_states_do_not_expire_early(void)
{
    fire_sim_t sim;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&sim);
    fire_sim_update(&sim, FIRE_DYING_SECONDS - 1.0);
    CHECK(sim.state == FIRE_STATE_DYING);
    fire_sim_update(&sim, 1.5);
    CHECK(sim.state == FIRE_STATE_EMBERS);
    fire_sim_update(&sim, FIRE_EMBERS_SECONDS - 1.0);
    CHECK(sim.state == FIRE_STATE_EMBERS);
    fire_sim_update(&sim, 1.5);
    CHECK(sim.state == FIRE_STATE_OFF);
    fire_sim_destroy(&sim);
}

/* ---------------------------------------------------------------------------
 * 5. Re-ignition from DYING and EMBERS
 * ------------------------------------------------------------------------- */

static void test_reignition(void)
{
    fire_sim_t sim;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&sim);
    CHECK(sim.state == FIRE_STATE_DYING);
    CHECK(fire_sim_add_log(&sim));
    CHECK(sim.state == FIRE_STATE_BURNING);
    CHECK(sim.log_count == 1U);

    burn_out(&sim);
    fire_sim_update(&sim, FIRE_DYING_SECONDS);
    CHECK(sim.state == FIRE_STATE_EMBERS);
    CHECK(fire_sim_add_log(&sim));
    CHECK(sim.state == FIRE_STATE_BURNING);

    /* The new fire runs its whole course again. */
    burn_out(&sim);
    CHECK(sim.state == FIRE_STATE_DYING);
    CHECK(sim.state_timer == FIRE_DYING_SECONDS);
    fire_sim_destroy(&sim);
}

/* ---------------------------------------------------------------------------
 * 6. Water extinguish and smoke
 * ------------------------------------------------------------------------- */

static void extinguish_from(fire_sim_t *sim, fire_state_t state)
{
    CHECK(fire_sim_add_log(sim));
    CHECK(fire_sim_ignite(sim));
    if (state == FIRE_STATE_DYING || state == FIRE_STATE_EMBERS) {
        burn_out(sim);
    }
    if (state == FIRE_STATE_EMBERS) {
        fire_sim_update(sim, FIRE_DYING_SECONDS);
    }
    CHECK(sim->state == state);

    CHECK(fire_sim_extinguish(sim));
    CHECK(sim->log_count == 0U);
    CHECK(sim->state == FIRE_STATE_EXTINGUISHING);
    CHECK(sim->state_timer == FIRE_SMOKE_SECONDS);

    fire_sim_update(sim, FIRE_SMOKE_SECONDS - 0.5);
    CHECK(sim->state == FIRE_STATE_EXTINGUISHING);
    fire_sim_update(sim, 1.0);
    CHECK(sim->state == FIRE_STATE_OFF);
}

static void test_extinguish(void)
{
    static const fire_state_t states[] = {FIRE_STATE_BURNING, FIRE_STATE_DYING, FIRE_STATE_EMBERS};
    fire_sim_t sim;
    size_t i;

    for (i = 0U; i < sizeof(states) / sizeof(states[0]); ++i) {
        CHECK(setup(&sim, 1.0));
        extinguish_from(&sim, states[i]);
        fire_sim_destroy(&sim);
    }
}

/** @brief Number of cells with heat in 1..FIRE_SMOKE_HOT_HEAT (the grey smoke). */
static size_t smoke_cells(const fire_sim_t *sim)
{
    size_t count = 0U;
    size_t i;

    for (i = 0U; i < sim->width * sim->height; ++i) {
        if (sim->heat[i] > 0U && sim->heat[i] <= FIRE_SMOKE_HOT_HEAT) {
            ++count;
        }
    }
    return count;
}

/**
 * @brief Putting the fire out is gradual: the base keeps glowing and fades over the whole
 *        EXTINGUISHING time, and the smoke is still there in the middle of it.
 */
static void test_smoke_dissipates(void)
{
    fire_sim_t sim;
    unsigned int low;
    unsigned int high;
    unsigned int start_high;
    unsigned int middle_high;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 3U));
    run_frames(&sim, 100);
    CHECK(max_heat(&sim) > 0U);

    CHECK(fire_sim_extinguish(&sim));
    CHECK(sim.logs[0] == 0.0 && sim.log_count == 0U); /* logs go at once */
    fire_sim_update(&sim, 0.001);
    bottom_row_range(&sim, &low, &high);
    start_high = high;
    CHECK(start_high > FIRE_SMOKE_HOT_HEAT); /* the base is still hot: no sudden black */

    /* The base fades linearly: halfway through, it is about half as hot. */
    fire_sim_update(&sim, FIRE_SMOKE_SECONDS / 2.0 - 0.001);
    CHECK(sim.state == FIRE_STATE_EXTINGUISHING);
    bottom_row_range(&sim, &low, &high);
    middle_high = high;
    CHECK(middle_high <= start_high / 2U + 2U);
    CHECK(middle_high > 0U);
    CHECK(max_heat(&sim) > FIRE_SMOKE_HOT_HEAT || smoke_cells(&sim) > 0U); /* flames or smoke */
    CHECK(smoke_cells(&sim) > 0U); /* grey smoke rises from the cooler cells */

    /* Near the end the base is almost out, and at the end the fire is off. */
    fire_sim_update(&sim, FIRE_SMOKE_SECONDS / 2.0 - 2.0);
    bottom_row_range(&sim, &low, &high);
    CHECK(high <= start_high / 10U + 2U);
    fire_sim_update(&sim, 2.5);
    CHECK(sim.state == FIRE_STATE_OFF);
    CHECK(max_heat(&sim) == 0U);
    fire_sim_destroy(&sim);
}

/* ---------------------------------------------------------------------------
 * 7. Resize
 * ------------------------------------------------------------------------- */

static void test_resize_preserves_state(void)
{
    fire_sim_t sim;
    double logs_before[FIRE_MAX_LOGS];
    size_t count_before;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 2U));
    fire_sim_update(&sim, 1.0);
    memcpy(logs_before, sim.logs, sizeof(logs_before));
    count_before = sim.log_count;

    CHECK(fire_sim_resize(&sim, TEST_WIDTH * 2U, TEST_HEIGHT * 2U));
    CHECK(sim.width == TEST_WIDTH * 2U && sim.height == TEST_HEIGHT * 2U);
    CHECK(sim.state == FIRE_STATE_BURNING);
    CHECK(sim.log_count == count_before);
    CHECK(memcmp(logs_before, sim.logs, sizeof(logs_before)) == 0);
    CHECK(max_heat(&sim) == 0U); /* the heat buffer restarts cold */
    run_frames(&sim, 200);
    CHECK(max_heat(&sim) > 0U);

    CHECK(fire_sim_resize(&sim, 5U, 3U));
    CHECK(sim.width == 5U && sim.height == 3U);
    run_frames(&sim, 200);
    CHECK(sim.state == FIRE_STATE_BURNING);
    fire_sim_destroy(&sim);
}

static void test_resize_same_size_keeps_flames(void)
{
    fire_sim_t sim;
    uint8_t snapshot[TEST_WIDTH * TEST_HEIGHT];

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 3U));
    run_frames(&sim, 60);
    memcpy(snapshot, sim.heat, sizeof(snapshot));

    CHECK(fire_sim_resize(&sim, TEST_WIDTH, TEST_HEIGHT));
    CHECK(memcmp(snapshot, sim.heat, sizeof(snapshot)) == 0);
    fire_sim_destroy(&sim);
}

static void test_resize_failures_change_nothing(void)
{
    fire_sim_t sim;
    fire_sim_t unused;
    uint8_t *buffer;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    buffer = sim.heat;

    CHECK(!fire_sim_resize(&sim, 0U, 5U));
    CHECK(!fire_sim_resize(&sim, 5U, 0U));
    CHECK(!fire_sim_resize(&sim, SIZE_MAX, 2U));
    CHECK(!fire_sim_resize(NULL, 5U, 5U));
    CHECK(sim.width == TEST_WIDTH && sim.height == TEST_HEIGHT);
    CHECK(sim.heat == buffer);
    fire_sim_destroy(&sim);

    /* A context that was never initialized must be refused, not half-built. */
    memset(&unused, 0, sizeof(unused));
    CHECK(!fire_sim_resize(&unused, 5U, 5U));
    CHECK(unused.heat == NULL);
}

/* ---------------------------------------------------------------------------
 * 8. Time handling
 * ------------------------------------------------------------------------- */

static void test_time_scale_applies_to_all_timers(void)
{
    fire_sim_t sim;
    double duration;

    CHECK(setup(&sim, FIRE_FAST_TIME_SCALE));
    CHECK(fire_sim_add_log(&sim));
    CHECK(fire_sim_ignite(&sim));
    duration = sim.logs[0];

    /* Just below one log duration (in real seconds, scaled by 30): still burning. */
    fire_sim_update(&sim, duration / FIRE_FAST_TIME_SCALE - 0.5);
    CHECK(sim.state == FIRE_STATE_BURNING);
    fire_sim_update(&sim, 1.0);
    CHECK(sim.state == FIRE_STATE_DYING);

    fire_sim_update(&sim, FIRE_DYING_SECONDS / FIRE_FAST_TIME_SCALE + 0.1);
    CHECK(sim.state == FIRE_STATE_EMBERS);
    fire_sim_update(&sim, FIRE_EMBERS_SECONDS / FIRE_FAST_TIME_SCALE + 0.1);
    CHECK(sim.state == FIRE_STATE_OFF);
    fire_sim_destroy(&sim);
}

static void test_invalid_delta_time_is_ignored(void)
{
    fire_sim_t sim;
    double before;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    before = sim.logs[0];

    fire_sim_update(&sim, -5.0);
    CHECK(sim.logs[0] == before);
    fire_sim_update(&sim, (double)NAN);
    CHECK(sim.logs[0] == before);
    fire_sim_update(&sim, 0.0);
    CHECK(sim.logs[0] == before);
    CHECK(sim.state == FIRE_STATE_BURNING);

    fire_sim_update(NULL, 1.0); /* must not crash */

    /* Timed states must not run backwards either. */
    burn_out(&sim);
    CHECK(sim.state == FIRE_STATE_DYING);
    fire_sim_update(&sim, -10.0);
    CHECK(sim.state_timer == FIRE_DYING_SECONDS);
    fire_sim_update(&sim, (double)NAN);
    CHECK(sim.state_timer == FIRE_DYING_SECONDS);
    fire_sim_destroy(&sim);
}

/** @brief An infinite or enormous step is finite work: logs burn out, timers expire, nothing hangs. */
static void test_huge_time_step_is_handled(void)
{
    fire_sim_t sim;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, FIRE_MAX_LOGS));
    fire_sim_update(&sim, (double)INFINITY);
    CHECK(sim.state == FIRE_STATE_DYING && sim.log_count == 0U);
    CHECK(sim.state_timer == FIRE_DYING_SECONDS); /* a fresh timer, not NaN or -inf */
    fire_sim_update(&sim, 1e300);
    CHECK(sim.state == FIRE_STATE_EMBERS && sim.state_timer == FIRE_EMBERS_SECONDS);
    fire_sim_update(&sim, (double)INFINITY);
    CHECK(sim.state == FIRE_STATE_OFF);
    CHECK(max_heat(&sim) == 0U);

    CHECK(fire_sim_add_log(&sim) && fire_sim_ignite(&sim) && fire_sim_extinguish(&sim));
    fire_sim_update(&sim, (double)INFINITY);
    CHECK(sim.state == FIRE_STATE_OFF);
    fire_sim_destroy(&sim);
}

/* ---------------------------------------------------------------------------
 * 9. Heat propagation
 * ------------------------------------------------------------------------- */

static void test_heat_never_exceeds_maximum(void)
{
    fire_sim_t sim;
    unsigned int worst = 0U;
    int frame;

    /* Whole life of a three-log fire at 30x speed: BURNING, DYING, EMBERS, OFF. */
    CHECK(fire_sim_init(&sim, TEST_WIDTH, TEST_HEIGHT, FIRE_FAST_TIME_SCALE, TEST_SEED));
    CHECK(fire_sim_add_log(&sim));
    CHECK(fire_sim_add_log(&sim));
    CHECK(fire_sim_add_log(&sim));
    CHECK(fire_sim_ignite(&sim));

    for (frame = 0; frame < 6000 && sim.state != FIRE_STATE_OFF; ++frame) {
        fire_sim_update(&sim, FRAME_SECONDS);
        if (max_heat(&sim) > worst) {
            worst = max_heat(&sim);
        }
    }
    CHECK(sim.state == FIRE_STATE_OFF); /* the whole life fits in the loop */
    CHECK(worst <= FIRE_MAX_HEAT);
    CHECK(worst >= FIRE_BED_3_MIN); /* the three-log bed really got hot */
    fire_sim_destroy(&sim);
}

static void test_bed_heat_follows_log_count(void)
{
    static const unsigned int low_limit[] = {FIRE_BED_1_MIN, FIRE_BED_2_MIN, FIRE_BED_3_MIN};
    static const unsigned int high_limit[] = {FIRE_BED_1_MAX, FIRE_BED_2_MAX, FIRE_BED_3_MAX};
    fire_sim_t sim;
    unsigned int low;
    unsigned int high;
    size_t logs;
    int frame;

    for (logs = 1U; logs <= FIRE_MAX_LOGS; ++logs) {
        CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, logs));
        for (frame = 0; frame < 20; ++frame) {
            fire_sim_update(&sim, FRAME_SECONDS);
            if (frame < 2) {
                continue; /* 2 frames = 0.067 s: the first propagation step (0.05 s) has run */
            }
            bottom_row_range(&sim, &low, &high);
            CHECK(low >= low_limit[logs - 1U]);
            CHECK(high <= high_limit[logs - 1U]);
        }
        fire_sim_destroy(&sim);
    }
}

/**
 * @brief On a two-row grid, row 0 holds exactly "bed heat minus decay": the heat range there
 *        pins down both the bed level and the decay range of each log count.
 */
static void test_decay_depends_on_log_count(void)
{
    static const unsigned int bed_low[] = {FIRE_BED_1_MIN, FIRE_BED_2_MIN, FIRE_BED_3_MIN};
    static const unsigned int bed_high[] = {FIRE_BED_1_MAX, FIRE_BED_2_MAX, FIRE_BED_3_MAX};
    static const unsigned int decay_max[] = {3U, 2U, 1U}; /* 4 - log_count */
    fire_sim_t sim;
    size_t logs;
    int frame;

    for (logs = 1U; logs <= FIRE_MAX_LOGS; ++logs) {
        unsigned int seen_low = FIRE_MAX_HEAT;
        unsigned int seen_high = 0U;

        CHECK(setup_burning(&sim, 64U, 2U, logs));
        run_frames(&sim, 30); /* every cell of row 0 has been written at least once */
        for (frame = 0; frame < 300; ++frame) {
            size_t x;

            fire_sim_update(&sim, FRAME_SECONDS);
            for (x = 28U; x <= 35U; ++x) {
                const unsigned int value = sim.heat[x];

                if (value < seen_low) {
                    seen_low = value;
                }
                if (value > seen_high) {
                    seen_high = value;
                }
            }
        }
        /* Both ends of the range must be reached: it is neither narrower nor wider.
           Only the central columns are measured: they are outside the edge decay and the
           bed ramp, so the expected values are exact. */
        CHECK(seen_low == bed_low[logs - 1U] - decay_max[logs - 1U]);
        CHECK(seen_high == bed_high[logs - 1U]);
        fire_sim_destroy(&sim);
    }
}

/**
 * @brief Mean height, in rows above the bed, of the highest cell with at least @p min_heat, over
 *        60 simulated seconds (after 20 s of warm-up) of a fire with @p logs logs on a 40x60 grid.
 */
static double mean_flame_reach(size_t logs, unsigned int min_heat)
{
    fire_sim_t sim;
    double total = 0.0;
    int step;

    CHECK(setup_burning(&sim, 40U, 60U, logs));
    for (step = 0; step < 400 + 1200; ++step) {
        fire_sim_update(&sim, FIRE_SIM_STEP_SECONDS);
        if (step >= 400) {
            size_t top = 0U;
            size_t y;
            size_t x;

            for (y = 0U; y < sim.height && top == 0U; ++y) {
                for (x = 0U; x < sim.width; ++x) {
                    if (sim.heat[y * sim.width + x] >= min_heat) {
                        top = sim.height - 1U - y;
                        break;
                    }
                }
            }
            total += (double)top;
        }
    }
    fire_sim_destroy(&sim);
    return total / 1200.0;
}

static void test_one_log_flame_is_lifted(void)
{
    /* Measured: 13.0 rows without the easing, about 16.5 with it; 22.9 and 42.7 with two and
       three logs, which the easing must not touch. */
    const double one = mean_flame_reach(1U, 12U);
    const double two = mean_flame_reach(2U, 12U);
    const double three = mean_flame_reach(3U, 12U);

    CHECK(one >= 14.5);          /* taller than the plain one-log flame */
    CHECK(two >= one + 3.0);     /* but still clearly lower than with two logs */
    CHECK(two >= 20.0 && two <= 26.0);
    CHECK(three >= two + 10.0);
    CHECK(three >= 38.0 && three <= 48.0);
}

static void test_dying_bed_cools_down(void)
{
    fire_sim_t sim;
    unsigned int low;
    unsigned int high;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&sim);

    fire_sim_update(&sim, FIRE_SIM_STEP_SECONDS); /* one step: timer still 120 s, bed at the level-1 start value */
    bottom_row_range(&sim, &low, &high);
    CHECK(low >= FIRE_DYING_BED_START - 1U && high <= FIRE_DYING_BED_START + 1U);

    fire_sim_update(&sim, FIRE_DYING_SECONDS - 1.0); /* 1 s left: bed close to the ember heat */
    CHECK(sim.state == FIRE_STATE_DYING);
    bottom_row_range(&sim, &low, &high);
    CHECK(low >= FIRE_DYING_BED_END - 1U && high <= FIRE_DYING_BED_END + 1U);
    fire_sim_destroy(&sim);
}

/** @brief The bed is a central band: its outer columns stay cold and the flame does not cover the window. */
static void test_bed_band_is_central(void)
{
    fire_sim_t sim;
    size_t x;

    CHECK(setup_burning(&sim, 48U, 24U, 3U));
    CHECK(fire_sim_bed_covers(&sim, 24U));
    CHECK(!fire_sim_bed_covers(&sim, 0U));
    CHECK(!fire_sim_bed_covers(&sim, 47U));
    CHECK(!fire_sim_bed_covers(&sim, 48U)); /* out of range */
    CHECK(!fire_sim_bed_covers(NULL, 0U));

    fire_sim_update(&sim, FRAME_SECONDS);
    for (x = 0U; x < 4U; ++x) {
        CHECK(sim.heat[23U * 48U + x] == 0U);          /* left edge of the bed row */
        CHECK(sim.heat[23U * 48U + 47U - x] == 0U);    /* right edge of the bed row */
    }
    fire_sim_destroy(&sim);

    CHECK(setup_burning(&sim, 1U, 4U, 1U)); /* a one-column grid is all centre */
    CHECK(fire_sim_bed_covers(&sim, 0U));
    fire_sim_destroy(&sim);
}

/**
 * @brief The band is symmetric and has a known size for each width (FIRE_BED_WIDTH_RATIO of the
 *        width, rounded; the table is for the ratio 0.65; the cases include widths where a column
 *        lies exactly on the band edge).
 */
static void test_bed_band_size_and_symmetry(void)
{
    static const size_t widths[][2] = {{1U, 1U}, {2U, 2U}, {3U, 3U}, {4U, 4U}, {5U, 3U},
                                       {24U, 16U}, {25U, 17U}, {26U, 18U}};
    size_t k;
    size_t width;

    for (k = 0U; k < sizeof(widths) / sizeof(widths[0]); ++k) {
        fire_sim_t sim;
        size_t covered = 0U;
        size_t x;

        CHECK(fire_sim_init(&sim, widths[k][0], 2U, 1.0, TEST_SEED));
        for (x = 0U; x < sim.width; ++x) {
            covered += fire_sim_bed_covers(&sim, x) ? 1U : 0U;
        }
        CHECK(covered == widths[k][1]);
        fire_sim_destroy(&sim);
    }
    for (width = 1U; width <= 64U; ++width) {
        fire_sim_t sim;
        size_t x;

        CHECK(fire_sim_init(&sim, width, 2U, 1.0, TEST_SEED));
        for (x = 0U; x < width; ++x) {
            CHECK(fire_sim_bed_covers(&sim, x) == fire_sim_bed_covers(&sim, width - 1U - x));
        }
        fire_sim_destroy(&sim);
    }
}

/**
 * @brief The flame is centred: over time the central third of the flame is much hotter than
 *        the outer sixths of the grid, so it looks like a fireplace tongue, not a wall.
 */
static void test_flame_is_centred(void)
{
    const size_t width = 48U;
    const size_t height = 24U;
    fire_sim_t sim;
    double centre_sum = 0.0;
    double edge_sum = 0.0;
    size_t centre_cells;
    size_t edge_cells;
    int frame;

    CHECK(setup_burning(&sim, width, height, FIRE_MAX_LOGS));
    run_frames(&sim, 100); /* warm-up */
    for (frame = 0; frame < 300; ++frame) {
        size_t x;
        size_t y;

        fire_sim_update(&sim, FRAME_SECONDS);
        for (y = 0U; y + 1U < height; ++y) { /* the bed row itself is excluded */
            for (x = 0U; x < width; ++x) {
                const double value = (double)sim.heat[y * width + x];

                if (x >= width / 3U && x < 2U * width / 3U) {
                    centre_sum += value;
                } else if (x < width / 6U || x >= width - width / 6U) {
                    edge_sum += value;
                }
            }
        }
    }
    centre_cells = (height - 1U) * (2U * width / 3U - width / 3U);
    edge_cells = (height - 1U) * (2U * (width / 6U));
    /* Averages per cell and frame. With the bed at 0.65 of the width the ratio is about 20 (it was about
     * 250 at 0.5: the flame is wider now, the edges warm up). 10 keeps a margin and still shows a tongue. */
    CHECK(centre_sum / (double)(centre_cells * 300U) > 10.0 * (edge_sum / (double)(edge_cells * 300U)));
    fire_sim_destroy(&sim);
}

/**
 * @brief During EXTINGUISHING the smoke climbs to the top rows of a 23-row grid while the
 *        flames below fade. With the fast flame decay it would stop about halfway up.
 */
static void test_smoke_rises_to_the_top(void)
{
    fire_sim_t sim;
    int frames_with_top_smoke = 0;
    int frame;
    const int window_start = 10 * 30;
    const int window_end = 25 * 30; /* the bed is out after about 40 s at 45 s of smoke */

    CHECK(setup_burning(&sim, 40U, 23U, FIRE_MAX_LOGS));
    run_frames(&sim, 100);
    CHECK(fire_sim_extinguish(&sim));
    for (frame = 0; frame < window_end + 30; ++frame) {
        size_t x;
        bool top_smoke = false;

        fire_sim_update(&sim, FRAME_SECONDS);
        for (x = 0U; x < sim.width; ++x) {
            const uint8_t heat = sim.heat[x]; /* row 0 */

            top_smoke = top_smoke || (heat > 0U && heat <= FIRE_SMOKE_HOT_HEAT);
        }
        frames_with_top_smoke += (frame >= window_start && frame < window_end && top_smoke) ? 1 : 0;
    }
    /* Most of the time between 10 s and 25 s: the smoke has reached the top row and stays there. */
    CHECK(frames_with_top_smoke > (window_end - window_start) * 6 / 10);
    fire_sim_destroy(&sim);
}

static void test_embers_stay_at_the_base(void)
{
    fire_sim_t sim;
    const size_t base = TEST_HEIGHT - FIRE_EMBER_ROWS;
    bool seen_ember = false;
    int frame;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&sim);
    fire_sim_update(&sim, FIRE_DYING_SECONDS);
    CHECK(sim.state == FIRE_STATE_EMBERS);

    for (frame = 0; frame < 60; ++frame) {
        size_t i;

        fire_sim_update(&sim, FRAME_SECONDS);
        for (i = 0U; i < base * sim.width; ++i) {
            CHECK(sim.heat[i] == 0U); /* nothing rises above the two ember rows */
        }
        for (i = base * sim.width; i < sim.width * sim.height; ++i) {
            CHECK(sim.heat[i] == 0U || (sim.heat[i] >= FIRE_EMBER_MIN && sim.heat[i] <= FIRE_EMBER_MAX));
            if (sim.heat[i] != 0U) {
                seen_ember = true;
            }
        }
    }
    CHECK(seen_ember);
    fire_sim_destroy(&sim);
}

/**
 * @brief The embers keep the size of the fireplace: no ember outside the band where the logs were,
 *        in the ember rows (regression: they used to spread across the whole width).
 */
static void test_embers_stay_under_the_fireplace(void)
{
    fire_sim_t sim;
    const size_t base = TEST_HEIGHT - FIRE_EMBER_ROWS;
    size_t band_embers = 0U;
    int frame;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, FIRE_MAX_LOGS));
    burn_out(&sim);
    fire_sim_update(&sim, FIRE_DYING_SECONDS);
    CHECK(sim.state == FIRE_STATE_EMBERS);

    for (frame = 0; frame < 120; ++frame) {
        size_t x;
        size_t y;

        fire_sim_update(&sim, FRAME_SECONDS);
        for (y = base; y < sim.height; ++y) {
            for (x = 0U; x < sim.width; ++x) {
                const bool inside = fire_sim_bed_covers(&sim, x);

                if (!inside) {
                    CHECK(sim.heat[y * sim.width + x] == 0U);
                } else if (sim.heat[y * sim.width + x] != 0U) {
                    ++band_embers;
                }
            }
        }
    }
    CHECK(band_embers > 0U); /* the band does glow */
    fire_sim_destroy(&sim);
}

/** @brief Number of lit cells over @p frames frames of an EMBERS fire. */
static size_t lit_embers(fire_sim_t *sim, int frames)
{
    size_t lit = 0U;
    int frame;

    for (frame = 0; frame < frames; ++frame) {
        size_t i;

        fire_sim_update(sim, FRAME_SECONDS);
        for (i = 0U; i < sim->width * sim->height; ++i) {
            lit += (sim->heat[i] != 0U) ? 1U : 0U;
        }
    }
    return lit;
}

/** @brief The embers go out slowly: far fewer cells glow just before the state ends. */
static void test_embers_fade_out(void)
{
    fire_sim_t sim;
    size_t early;
    size_t late;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&sim);
    fire_sim_update(&sim, FIRE_DYING_SECONDS);
    CHECK(sim.state == FIRE_STATE_EMBERS);

    early = lit_embers(&sim, 20);
    fire_sim_update(&sim, FIRE_EMBERS_SECONDS - 2.0);
    late = lit_embers(&sim, 20);
    CHECK(sim.state == FIRE_STATE_EMBERS);
    CHECK(early > 100U);
    CHECK(late * 5U < early);
    fire_sim_destroy(&sim);
}

static void test_off_fireplace_stays_cold(void)
{
    fire_sim_t sim;

    CHECK(setup(&sim, 1.0));
    CHECK(fire_sim_add_log(&sim));
    CHECK(fire_sim_add_log(&sim));
    run_frames(&sim, 30);
    CHECK(sim.state == FIRE_STATE_OFF);
    CHECK(sim.log_count == 2U); /* logs wait, unlit, and do not burn */
    CHECK(max_heat(&sim) == 0U);
    fire_sim_destroy(&sim);
}

/* ---------------------------------------------------------------------------
 * 10. Determinism and tiny grids
 * ------------------------------------------------------------------------- */

static void test_same_seed_same_fire(void)
{
    fire_sim_t a;
    fire_sim_t b;
    fire_sim_t c;

    CHECK(setup_burning(&a, TEST_WIDTH, TEST_HEIGHT, 3U));
    CHECK(setup_burning(&b, TEST_WIDTH, TEST_HEIGHT, 3U));
    CHECK(fire_sim_init(&c, TEST_WIDTH, TEST_HEIGHT, 1.0, TEST_SEED + 1U));
    CHECK(fire_sim_add_log(&c) && fire_sim_add_log(&c) && fire_sim_add_log(&c) && fire_sim_ignite(&c));

    run_frames(&a, 100);
    run_frames(&b, 100);
    run_frames(&c, 100);
    CHECK(memcmp(a.heat, b.heat, a.width * a.height) == 0);
    CHECK(memcmp(a.heat, c.heat, a.width * a.height) != 0);
    fire_sim_destroy(&a);
    fire_sim_destroy(&b);
    fire_sim_destroy(&c);
}

/** @brief Runs a complete fire life on a very small grid; ASan/UBSan catch out-of-bounds access. */
static void test_tiny_grids_are_safe(void)
{
    static const size_t sizes[][2] = {{1U, 1U}, {1U, 2U}, {2U, 1U}, {1U, 3U}, {3U, 1U}, {2U, 2U}, {3U, 3U}};
    size_t k;
    int frame;

    for (k = 0U; k < sizeof(sizes) / sizeof(sizes[0]); ++k) {
        fire_sim_t sim;

        CHECK(fire_sim_init(&sim, sizes[k][0], sizes[k][1], FIRE_FAST_TIME_SCALE, TEST_SEED));
        CHECK(fire_sim_add_log(&sim) && fire_sim_add_log(&sim) && fire_sim_add_log(&sim));
        CHECK(fire_sim_ignite(&sim));
        for (frame = 0; frame < 6000 && sim.state != FIRE_STATE_OFF; ++frame) {
            fire_sim_update(&sim, FRAME_SECONDS);
            CHECK(max_heat(&sim) <= FIRE_MAX_HEAT);
        }
        CHECK(sim.state == FIRE_STATE_OFF);
        fire_sim_destroy(&sim);
    }
}

/* ---------------------------------------------------------------------------
 * 10. Blow on the fire
 * ------------------------------------------------------------------------- */

/** @brief Mean heat of the bottom row, over the columns under the log bed. */
static double bed_mean(const fire_sim_t *sim)
{
    const size_t row = (sim->height - 1U) * sim->width;
    unsigned long total = 0UL;
    size_t count = 0U;
    size_t x;

    for (x = 0U; x < sim->width; ++x) {
        if (fire_sim_bed_covers(sim, x)) {
            total += sim->heat[row + x];
            ++count;
        }
    }
    return (count > 0U) ? (double)total / (double)count : 0.0;
}

/** @brief Mean heat of the upper half of the grid. */
static double upper_half_mean(const fire_sim_t *sim)
{
    const size_t cells = (sim->height / 2U) * sim->width;
    unsigned long total = 0UL;
    size_t i;

    for (i = 0U; i < cells; ++i) {
        total += sim->heat[i];
    }
    return (cells > 0U) ? (double)total / (double)cells : 0.0;
}

/** @brief Heat-weighted mean column of the whole grid (the centre of mass of the flames). */
static double heat_centre_x(const fire_sim_t *sim)
{
    double weighted = 0.0;
    double total = 0.0;
    size_t x;
    size_t y;

    for (y = 0U; y < sim->height; ++y) {
        for (x = 0U; x < sim->width; ++x) {
            const double heat = (double)sim->heat[y * sim->width + x];

            weighted += heat * (double)x;
            total += heat;
        }
    }
    return (total > 0.0) ? weighted / total : -1.0;
}

/** @brief Rows above the bed holding any heat, counted from the bed (the tallest tongue). */
static size_t tallest_tongue(const fire_sim_t *sim)
{
    size_t best = 0U;
    size_t x;
    size_t y;

    for (y = 0U; y + 1U < sim->height; ++y) {
        for (x = 0U; x < sim->width; ++x) {
            if (sim->heat[y * sim->width + x] > 0U && sim->height - 1U - y > best) {
                best = sim->height - 1U - y;
            }
        }
    }
    return best;
}

static void test_blow_rejected_in_off_and_extinguishing(void)
{
    fire_sim_t sim;

    CHECK(!fire_sim_blow(NULL));
    CHECK(setup(&sim, 1.0));
    CHECK(!fire_sim_blow(&sim)); /* OFF, no logs */
    CHECK(sim.blow_strength == 0.0);
    CHECK(fire_sim_add_log(&sim));
    CHECK(!fire_sim_blow(&sim)); /* OFF with a log, not lit */
    CHECK(sim.blow_strength == 0.0);
    CHECK(fire_sim_ignite(&sim));
    CHECK(fire_sim_extinguish(&sim)); /* EXTINGUISHING */
    CHECK(!fire_sim_blow(&sim));
    CHECK(sim.blow_strength == 0.0);
    fire_sim_destroy(&sim);
}

static void test_blow_impulse_clamping_and_decay(void)
{
    fire_sim_t sim;
    int frames;

    /* FAST mode: the blow must still fade in real time, not in simulated time. */
    CHECK(fire_sim_init(&sim, TEST_WIDTH, TEST_HEIGHT, FIRE_FAST_TIME_SCALE, TEST_SEED));
    CHECK(fire_sim_add_log(&sim));
    CHECK(fire_sim_ignite(&sim));

    CHECK(fire_sim_blow(&sim));
    CHECK(sim.blow_strength == FIRE_BLOW_IMPULSE);
    CHECK(sim.blow_dir == 1 || sim.blow_dir == -1);
    CHECK(fire_sim_blow(&sim));
    CHECK(fire_sim_blow(&sim)); /* three quick puffs saturate the blow */
    CHECK(sim.blow_strength == 1.0);
    CHECK(fire_sim_blow(&sim));
    CHECK(sim.blow_strength == 1.0); /* no stacking beyond 1.0 */

    for (frames = 0; frames < 30; ++frames) { /* one real second */
        fire_sim_update(&sim, FRAME_SECONDS);
    }
    CHECK(sim.blow_strength > 0.55 && sim.blow_strength < 0.65); /* 1 - 1 / 2.5 */
    for (frames = 0; frames < 60; ++frames) { /* three real seconds in all */
        fire_sim_update(&sim, FRAME_SECONDS);
    }
    CHECK(sim.blow_strength == 0.0);
    CHECK(sim.state == FIRE_STATE_BURNING); /* 90 simulated seconds: the log still burns */
    fire_sim_destroy(&sim);
}

static void test_blow_accelerates_log_burn(void)
{
    fire_sim_t calm;
    fire_sim_t blown;
    double calm_used;
    double blown_used;
    double before_calm;
    double before_blown;
    int frame;

    CHECK(setup_burning(&calm, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(setup_burning(&blown, TEST_WIDTH, TEST_HEIGHT, 1U));
    before_calm = total_log_seconds(&calm);
    before_blown = total_log_seconds(&blown);
    for (frame = 0; frame < 30; ++frame) { /* one real second */
        CHECK(fire_sim_blow(&blown)); /* keeps the blow at full strength */
        fire_sim_update(&blown, FRAME_SECONDS);
        fire_sim_update(&calm, FRAME_SECONDS);
    }
    calm_used = before_calm - total_log_seconds(&calm);
    blown_used = before_blown - total_log_seconds(&blown);
    CHECK(blown_used > calm_used * 1.5); /* 1.8 times faster at full blow */
    fire_sim_destroy(&calm);
    fire_sim_destroy(&blown);
}

static void test_blow_makes_flame_hotter_and_taller(void)
{
    fire_sim_t calm;
    fire_sim_t blown;
    unsigned int calm_low;
    unsigned int calm_high;
    unsigned int blown_low;
    unsigned int blown_high;
    int frame;

    CHECK(setup_burning(&calm, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(setup_burning(&blown, TEST_WIDTH, TEST_HEIGHT, 1U));
    for (frame = 0; frame < 60; ++frame) {
        CHECK(fire_sim_blow(&blown));
        fire_sim_update(&blown, FRAME_SECONDS);
        fire_sim_update(&calm, FRAME_SECONDS);
    }
    CHECK(upper_half_mean(&blown) > upper_half_mean(&calm));
    bottom_row_range(&calm, &calm_low, &calm_high);
    bottom_row_range(&blown, &blown_low, &blown_high);
    CHECK(blown_high > calm_high); /* brighter bed: the peak rises */
    CHECK(blown_low > calm_low);
    CHECK(blown_high <= FIRE_MAX_HEAT);
    fire_sim_destroy(&calm);
    fire_sim_destroy(&blown);
}

static void test_one_puff_raises_the_bed_like_a_log(void)
{
    fire_sim_t calm;
    fire_sim_t puffed;
    double calm_bed;
    double puffed_bed;
    double step;

    CHECK(setup_burning(&calm, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(setup_burning(&puffed, TEST_WIDTH, TEST_HEIGHT, 1U));
    run_frames(&calm, 90);
    run_frames(&puffed, 90);
    CHECK(fire_sim_blow(&puffed)); /* one puff, no more */
    /* One whole propagation step each: a single 1/30 s frame may or may not contain a step. */
    fire_sim_update(&puffed, FIRE_SIM_STEP_SECONDS);
    fire_sim_update(&calm, FIRE_SIM_STEP_SECONDS);
    calm_bed = bed_mean(&calm);
    puffed_bed = bed_mean(&puffed);
    /* One puff gives about the step from one log to two (about +5 heat). */
    step = puffed_bed - calm_bed;
    CHECK(step > 3.0 && step < 6.5);
    {
        /* Both bounds of the bed rise: the lower one as well, not only the upper one. */
        unsigned int calm_low;
        unsigned int calm_high;
        unsigned int puffed_low;
        unsigned int puffed_high;

        bottom_row_range(&calm, &calm_low, &calm_high);
        bottom_row_range(&puffed, &puffed_low, &puffed_high);
        CHECK(puffed_low >= calm_low + 3U);
        CHECK(puffed_high >= calm_high + 3U);
    }
    fire_sim_destroy(&calm);
    fire_sim_destroy(&puffed);
}

static void test_blow_shifts_flame_horizontally(void)
{
    fire_sim_t right;
    fire_sim_t left;
    int frame;

    CHECK(setup_burning(&right, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(setup_burning(&left, TEST_WIDTH, TEST_HEIGHT, 1U));
    for (frame = 0; frame < 60; ++frame) {
        CHECK(fire_sim_blow(&right));
        right.blow_dir = 1;
        CHECK(fire_sim_blow(&left));
        left.blow_dir = -1;
        fire_sim_update(&right, FRAME_SECONDS);
        fire_sim_update(&left, FRAME_SECONDS);
    }
    CHECK(heat_centre_x(&right) > heat_centre_x(&left) + 0.25);
    fire_sim_destroy(&right);
    fire_sim_destroy(&left);
}

static void test_blow_revives_dying_and_embers_without_reigniting(void)
{
    fire_sim_t calm;
    fire_sim_t blown;
    int frame;

    /* DYING: blowing adds heat and keeps the state. */
    CHECK(setup_burning(&calm, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(setup_burning(&blown, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&calm);
    burn_out(&blown);
    CHECK(calm.state == FIRE_STATE_DYING && blown.state == FIRE_STATE_DYING);
    for (frame = 0; frame < 30; ++frame) {
        CHECK(fire_sim_blow(&blown));
        fire_sim_update(&blown, FRAME_SECONDS);
        fire_sim_update(&calm, FRAME_SECONDS);
    }
    CHECK(blown.state == FIRE_STATE_DYING);
    CHECK(total_heat(&blown) > total_heat(&calm));
    fire_sim_destroy(&calm);
    fire_sim_destroy(&blown);

    /* EMBERS: blowing revives the embers and keeps the state. */
    CHECK(setup_burning(&calm, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(setup_burning(&blown, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&calm);
    burn_out(&blown);
    fire_sim_update(&calm, FIRE_DYING_SECONDS + 1.0); /* DYING ends: EMBERS */
    fire_sim_update(&blown, FIRE_DYING_SECONDS + 1.0);
    CHECK(calm.state == FIRE_STATE_EMBERS && blown.state == FIRE_STATE_EMBERS);
    for (frame = 0; frame < 30; ++frame) {
        CHECK(fire_sim_blow(&blown));
        fire_sim_update(&blown, FRAME_SECONDS);
        fire_sim_update(&calm, FRAME_SECONDS);
    }
    CHECK(blown.state == FIRE_STATE_EMBERS);
    CHECK(total_heat(&blown) > total_heat(&calm));
    fire_sim_destroy(&calm);
    fire_sim_destroy(&blown);
}

/** @brief Number of lit cells in the bottom row: only seed_embers() writes that row in EMBERS. */
static size_t lit_ember_cells(const fire_sim_t *sim)
{
    const size_t row = (sim->height - 1U) * sim->width;
    size_t x;
    size_t lit = 0U;

    for (x = 0U; x < sim->width; ++x) {
        if (sim->heat[row + x] > 0U) {
            ++lit;
        }
    }
    return lit;
}

static void test_blow_revives_embers_more_often(void)
{
    fire_sim_t calm;
    fire_sim_t blown;
    size_t calm_lit = 0U;
    size_t blown_lit = 0U;
    int step;

    CHECK(setup_burning(&calm, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(setup_burning(&blown, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&calm);
    burn_out(&blown);
    fire_sim_update(&calm, FIRE_DYING_SECONDS + 1.0);
    fire_sim_update(&blown, FIRE_DYING_SECONDS + 1.0);
    CHECK(calm.state == FIRE_STATE_EMBERS && blown.state == FIRE_STATE_EMBERS);

    /* Sixty whole steps: the lit probability with a held blow is higher, so more embers light. */
    for (step = 0; step < 60; ++step) {
        blown.blow_strength = FIRE_BLOW_IMPULSE;
        fire_sim_update(&blown, FIRE_SIM_STEP_SECONDS);
        fire_sim_update(&calm, FIRE_SIM_STEP_SECONDS);
        calm_lit += lit_ember_cells(&calm);
        blown_lit += lit_ember_cells(&blown);
    }
    CHECK(blown_lit * 100U > calm_lit * 115U); /* measured +25 %; a 15 % margin is not chance */
    fire_sim_destroy(&calm);
    fire_sim_destroy(&blown);
}

static void test_tongues_rise_with_each_puff(void)
{
    /* In EMBERS the tongues reach 2, 3 and 4 rows above the bed for strengths of one, two and
       three puffs (see FIRE_BLOW_TONGUE_STEPS). */
    static const double strengths[3] = {FIRE_BLOW_IMPULSE, 2.0 * FIRE_BLOW_IMPULSE, 1.0};
    static const size_t expected[3] = {2U, 3U, 4U};
    size_t k;

    for (k = 0U; k < 3U; ++k) {
        fire_sim_t sim;
        size_t tallest = 0U;
        int frame;

        CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
        burn_out(&sim);
        fire_sim_update(&sim, FIRE_DYING_SECONDS + 1.0);
        CHECK(sim.state == FIRE_STATE_EMBERS);
        for (frame = 0; frame < 60; ++frame) {
            size_t reach;

            sim.blow_strength = strengths[k]; /* held steady (the decay of 0.02 per step is small) */
            fire_sim_update(&sim, FIRE_SIM_STEP_SECONDS); /* one step per frame: the propagation runs */
            reach = tallest_tongue(&sim);
            if (reach > tallest) {
                tallest = reach;
            }
        }
        CHECK(tallest == expected[k]);
        fire_sim_destroy(&sim);
    }
}

static void test_extinguish_resets_blow(void)
{
    fire_sim_t sim;
    int frame;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(fire_sim_blow(&sim));
    CHECK(sim.blow_strength > 0.0);
    CHECK(fire_sim_extinguish(&sim));
    CHECK(sim.blow_strength == 0.0);
    CHECK(!fire_sim_blow(&sim));
    fire_sim_destroy(&sim);

    /* The end of EMBERS also clears the blow, even when it was held to the last frame. */
    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&sim);
    fire_sim_update(&sim, FIRE_DYING_SECONDS + 1.0);
    for (frame = 0; sim.state != FIRE_STATE_OFF && frame < 30 * 400; ++frame) {
        (void)fire_sim_blow(&sim);
        fire_sim_update(&sim, FRAME_SECONDS);
    }
    CHECK(sim.state == FIRE_STATE_OFF);
    CHECK(sim.blow_strength == 0.0);
    fire_sim_destroy(&sim);
}


static void test_blow_embers_glow_brighter(void)
{
    fire_sim_t calm;
    fire_sim_t blown;
    unsigned int calm_peak = 0U;
    unsigned int blown_peak = 0U;
    int frame;

    CHECK(setup_burning(&calm, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(setup_burning(&blown, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&calm);
    burn_out(&blown);
    fire_sim_update(&calm, FIRE_DYING_SECONDS + 1.0); /* EMBERS */
    fire_sim_update(&blown, FIRE_DYING_SECONDS + 1.0);
    for (frame = 0; frame < 120; ++frame) {
        const unsigned int calm_now = max_heat(&calm);
        const unsigned int blown_now = max_heat(&blown);

        CHECK(fire_sim_blow(&blown));
        if (calm_now > calm_peak) {
            calm_peak = calm_now;
        }
        if (blown_now > blown_peak) {
            blown_peak = blown_now;
        }
        fire_sim_update(&blown, FRAME_SECONDS);
        fire_sim_update(&calm, FRAME_SECONDS);
        if (max_heat(&calm) > calm_peak) {
            calm_peak = max_heat(&calm);
        }
        if (max_heat(&blown) > blown_peak) {
            blown_peak = max_heat(&blown);
        }
    }
    CHECK(calm_peak <= FIRE_EMBER_MAX); /* without a blow the embers stay in their range */
    CHECK(blown_peak > FIRE_EMBER_MAX); /* a full blow lifts the maximum towards orange */
    CHECK(blown_peak <= FIRE_MAX_HEAT);
    fire_sim_destroy(&calm);
    fire_sim_destroy(&blown);
}

static void test_weak_blow_lifts_no_tongue(void)
{
    /* 0.18 is below FIRE_BLOW_TONGUE_THRESHOLD (0.2): the tongues stay in the embers rows. */
    fire_sim_t sim;
    size_t tallest = 0U;
    int frame;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    burn_out(&sim);
    fire_sim_update(&sim, FIRE_DYING_SECONDS + 1.0);
    CHECK(sim.state == FIRE_STATE_EMBERS);
    for (frame = 0; frame < 60; ++frame) {
        size_t reach;

        sim.blow_strength = 0.18;
        fire_sim_update(&sim, FIRE_SIM_STEP_SECONDS); /* one step per frame, so the tongues can grow */
        reach = tallest_tongue(&sim);
        if (reach > tallest) {
            tallest = reach;
        }
    }
    CHECK(tallest <= 1U);
    fire_sim_destroy(&sim);
}

static void test_each_blow_draws_a_direction(void)
{
    fire_sim_t sim;
    int left = 0;
    int right = 0;
    int puff;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    for (puff = 0; puff < 40; ++puff) {
        CHECK(fire_sim_blow(&sim));
        CHECK(sim.blow_dir == 1 || sim.blow_dir == -1);
        if (sim.blow_dir > 0) {
            ++right;
        } else {
            ++left;
        }
    }
    CHECK(left > 0 && right > 0); /* random, not fixed */
    fire_sim_destroy(&sim);
}


/* ---------------------------------------------------------------------------
 * Fixed 20 Hz propagation step and display interpolation
 * ------------------------------------------------------------------------- */

static void test_fixed_step_accumulator_and_interpolation(void)
{
    fire_sim_t sim;
    size_t i;

    static uint8_t before[TEST_WIDTH * TEST_HEIGHT];

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    fire_sim_update(&sim, FIRE_SIM_STEP_SECONDS); /* exactly one step */
    memcpy(before, sim.heat, sizeof(before));
    fire_sim_update(&sim, FIRE_SIM_STEP_SECONDS); /* second step: prev_heat must hold the first step */
    CHECK(memcmp(sim.prev_heat, before, sizeof(before)) == 0);
    CHECK(sim.step_accum == 0.0);
    CHECK(fire_sim_interp_weight(&sim) == 0U);

    fire_sim_update(&sim, FIRE_SIM_STEP_SECONDS * 0.5); /* half a step: no new propagation */
    CHECK(fabs(sim.step_accum - FIRE_SIM_STEP_SECONDS * 0.5) < 1e-12);
    CHECK(fire_sim_interp_weight(&sim) == 128U);

    for (i = 0U; i < sim.width * sim.height; ++i) {
        const uint8_t expected = (uint8_t)((sim.prev_heat[i] + sim.heat[i] + 1U) / 2U);
        const size_t x = i % sim.width;
        const size_t y = i / sim.width;

        CHECK(fire_sim_display_heat(&sim, x, y) == expected); /* midpoint, rounded up */
    }
    fire_sim_destroy(&sim);
}

static void test_fast_mode_does_not_accelerate_heat(void)
{
    fire_sim_t normal;
    fire_sim_t fast;
    int frame;

    CHECK(fire_sim_init(&normal, TEST_WIDTH, TEST_HEIGHT, 1.0, TEST_SEED));
    CHECK(fire_sim_init(&fast, TEST_WIDTH, TEST_HEIGHT, FIRE_FAST_TIME_SCALE, TEST_SEED));
    CHECK(fire_sim_add_log(&normal) && fire_sim_add_log(&fast));
    CHECK(fire_sim_ignite(&normal) && fire_sim_ignite(&fast));

    /* One second of real time in 50 frames: the same 20 steps, the same heat, in both modes. */
    for (frame = 0; frame < 50; ++frame) {
        fire_sim_update(&normal, 0.02);
        fire_sim_update(&fast, 0.02);
    }
    CHECK(fabs(normal.step_accum - fast.step_accum) < 1e-12);
    CHECK(memcmp(normal.heat, fast.heat, normal.width * normal.height) == 0);
    CHECK(memcmp(normal.prev_heat, fast.prev_heat, normal.width * normal.height) == 0);
    fire_sim_destroy(&normal);
    fire_sim_destroy(&fast);
}

static void test_step_catchup_is_capped(void)
{
    fire_sim_t big;
    fire_sim_t small;
    int k;

    /* 10 s owe 200 steps; only FIRE_SIM_MAX_STEPS_PER_FRAME run and the rest is dropped, so the
       heat equals that of exactly that many single steps (heat depends on the steps, not time). */
    CHECK(setup_burning(&big, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(setup_burning(&small, TEST_WIDTH, TEST_HEIGHT, 1U));
    fire_sim_update(&big, 10.0);
    CHECK(big.step_accum < FIRE_SIM_STEP_SECONDS);
    CHECK(big.state == FIRE_STATE_BURNING);
    CHECK(FIRE_SIM_MAX_STEPS_PER_FRAME == 4U); /* the literal below must match config.h */
    for (k = 0; k < 4; ++k) {
        fire_sim_update(&small, FIRE_SIM_STEP_SECONDS);
    }
    CHECK(memcmp(big.heat, small.heat, big.width * big.height) == 0);
    fire_sim_destroy(&big);
    fire_sim_destroy(&small);
}

static void test_resize_keeps_both_buffers_consistent(void)
{
    fire_sim_t sim;
    uint8_t *old_heat;
    uint8_t *old_prev;
    size_t i;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    fire_sim_update(&sim, 0.1);
    old_heat = sim.heat;
    old_prev = sim.prev_heat;
    CHECK(old_heat != NULL && old_prev != NULL);

    /* Invalid sizes: nothing changes, buffers and contents included. */
    CHECK(!fire_sim_resize(&sim, 0U, 5U));
    CHECK(!fire_sim_resize(&sim, SIZE_MAX, 2U));
    CHECK(sim.heat == old_heat && sim.prev_heat == old_prev);
    CHECK(sim.width == TEST_WIDTH && sim.height == TEST_HEIGHT);

    CHECK(fire_sim_resize(&sim, 10U, 6U));
    CHECK(sim.heat != NULL && sim.prev_heat != NULL);
    CHECK(sim.step_accum == 0.0);
    for (i = 0U; i < sim.width * sim.height; ++i) {
        CHECK(sim.heat[i] == 0U && sim.prev_heat[i] == 0U);
    }
    fire_sim_destroy(&sim);
}

static void test_display_heat_bounds_and_null(void)
{
    fire_sim_t sim;
    size_t x;
    size_t y;

    CHECK(fire_sim_display_heat(NULL, 0U, 0U) == 0U);
    CHECK(fire_sim_interp_weight(NULL) == 256U);
    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 3U));
    fire_sim_update(&sim, 1.0);
    CHECK(fire_sim_display_heat(&sim, sim.width, 0U) == 0U);
    CHECK(fire_sim_display_heat(&sim, 0U, sim.height) == 0U);
    for (y = 0U; y < sim.height; ++y) {
        for (x = 0U; x < sim.width; ++x) {
            CHECK(fire_sim_display_heat(&sim, x, y) <= FIRE_MAX_HEAT);
        }
    }
    fire_sim_destroy(&sim);
}

static void test_blend_heat_arithmetic(void)
{
    CHECK(fire_sim_blend_heat(10U, 20U, 0U) == 10U);
    CHECK(fire_sim_blend_heat(10U, 20U, 256U) == 20U);
    CHECK(fire_sim_blend_heat(10U, 20U, 999U) == 20U); /* weight clamped to 256 */
    CHECK(fire_sim_blend_heat(1U, 2U, 128U) == 2U);    /* (1 + 2) / 2 rounded up */
    CHECK(fire_sim_blend_heat(0U, (uint8_t)FIRE_MAX_HEAT, 256U) == FIRE_MAX_HEAT);
    CHECK(fire_sim_blend_heat((uint8_t)FIRE_MAX_HEAT, (uint8_t)FIRE_MAX_HEAT, 128U) == FIRE_MAX_HEAT);
}

static void test_off_clears_both_buffers(void)
{
    fire_sim_t sim;
    size_t i;
    int frame;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    fire_sim_update(&sim, 1.0);
    CHECK(fire_sim_extinguish(&sim));
    for (frame = 0; frame < 6000 && sim.state != FIRE_STATE_OFF; ++frame) {
        fire_sim_update(&sim, FRAME_SECONDS);
    }
    CHECK(sim.state == FIRE_STATE_OFF);
    fire_sim_update(&sim, FRAME_SECONDS);
    for (i = 0U; i < sim.width * sim.height; ++i) {
        CHECK(sim.heat[i] == 0U && sim.prev_heat[i] == 0U); /* no ghost heat */
    }
    fire_sim_destroy(&sim);
}

static void test_off_step_clears_previous_heat(void)
{
    fire_sim_t sim;
    size_t i;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    fire_sim_update(&sim, 1.0);
    CHECK(!fire_sim_is_cold(&sim));
    sim.state = FIRE_STATE_OFF; /* forced: leftover heat, the step must clear both buffers */
    fire_sim_update(&sim, FIRE_SIM_STEP_SECONDS);
    for (i = 0U; i < sim.width * sim.height; ++i) {
        CHECK(sim.heat[i] == 0U && sim.prev_heat[i] == 0U);
    }
    fire_sim_destroy(&sim);
}

static void test_is_cold_only_without_heat(void)
{
    fire_sim_t sim;

    CHECK(!fire_sim_is_cold(NULL));
    CHECK(fire_sim_init(&sim, TEST_WIDTH, TEST_HEIGHT, 1.0, TEST_SEED));
    CHECK(fire_sim_is_cold(&sim)); /* fresh grid */
    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    fire_sim_update(&sim, 1.0);
    CHECK(!fire_sim_is_cold(&sim)); /* the bed is hot */
    fire_sim_destroy(&sim);
}

/** @brief Bottom-row columns in the given wood state. */
static size_t count_wood(const fire_sim_t *sim, fire_wood_t kind)
{
    size_t x;
    size_t count = 0U;

    for (x = 0U; x < sim->width; ++x) {
        if (fire_sim_wood_at(sim, x) == kind) {
            ++count;
        }
    }
    return count;
}

/** @brief Bottom-row columns under the log bed (the only ones that can hold wood). */
static size_t count_band(const fire_sim_t *sim)
{
    size_t x;
    size_t count = 0U;

    for (x = 0U; x < sim->width; ++x) {
        if (fire_sim_bed_covers(sim, x)) {
            ++count;
        }
    }
    return count;
}

static void test_wood_is_full_after_each_addition(void)
{
    fire_sim_t sim;
    size_t logs;

    for (logs = 1U; logs <= FIRE_MAX_LOGS; ++logs) {
        CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, logs));
        CHECK(count_band(&sim) > 0U && count_band(&sim) < TEST_WIDTH);
        CHECK(count_wood(&sim, FIRE_WOOD_FULL) == count_band(&sim));
        CHECK(count_wood(&sim, FIRE_WOOD_CHARRED) == 0U);
        CHECK(fire_sim_wood_fraction(&sim) == 1.0);
        fire_sim_destroy(&sim);
    }
}

static void test_addition_refills_the_whole_bed(void)
{
    fire_sim_t sim;
    size_t band;
    int seconds;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    band = count_band(&sim);
    for (seconds = 0; seconds < 100; ++seconds) {
        fire_sim_update(&sim, 1.0); /* 100 s of a 240-360 s log: still burning */
    }
    CHECK(sim.state == FIRE_STATE_BURNING);
    CHECK(fire_sim_wood_fraction(&sim) < 1.0);
    CHECK(count_wood(&sim, FIRE_WOOD_FULL) < band);
    CHECK(fire_sim_add_log(&sim));
    CHECK(fire_sim_wood_fraction(&sim) == 1.0);
    CHECK(count_wood(&sim, FIRE_WOOD_FULL) == band);
    CHECK(count_wood(&sim, FIRE_WOOD_CHARRED) == 0U);
    fire_sim_destroy(&sim);
}

static void test_charred_wood_is_between_full_and_gone(void)
{
    fire_sim_t sim;
    int seconds;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    for (seconds = 0; seconds < 180; ++seconds) {
        fire_sim_update(&sim, 1.0); /* about half of the log */
    }
    CHECK(count_wood(&sim, FIRE_WOOD_CHARRED) > 0U);
    CHECK(count_wood(&sim, FIRE_WOOD_NONE) > TEST_WIDTH - count_band(&sim)); /* some bed cells are gone */
    fire_sim_destroy(&sim);
}

/** @brief The wood left per column agrees with the wood states and only ever goes down while the log burns. */
static void test_wood_permille_follows_the_states(void)
{
    fire_sim_t sim;
    uint32_t last[TEST_WIDTH];
    size_t x;
    size_t seen_charred = 0U;
    size_t bucket[10] = {0U};
    size_t buckets_hit = 0U;
    size_t k;
    int seconds;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    CHECK(fire_sim_wood_permille(NULL, 0U) == 0U);
    for (x = 0U; x < sim.width; ++x) {
        last[x] = fire_sim_wood_permille(&sim, x);
        CHECK(last[x] == (fire_sim_bed_covers(&sim, x) ? 1000U : 0U)); /* full wood under the bed, none elsewhere */
    }
    CHECK(fire_sim_wood_permille(&sim, sim.width) == 0U);
    for (seconds = 0; seconds < 400; ++seconds) {
        fire_sim_update(&sim, 1.0);
        for (x = 0U; x < sim.width; ++x) {
            const uint32_t permille = fire_sim_wood_permille(&sim, x);
            const fire_wood_t wood = fire_sim_wood_at(&sim, x);

            CHECK(permille <= last[x]); /* never grows back */
            CHECK((permille == 1000U) == (wood == FIRE_WOOD_FULL));
            CHECK((permille == 0U) == (wood == FIRE_WOOD_NONE));
            seen_charred += (wood == FIRE_WOOD_CHARRED && permille > 0U && permille < 1000U);
            bucket[permille / 100U > 9U ? 9U : permille / 100U]++;
            last[x] = permille;
        }
    }
    CHECK(seen_charred > 0U); /* the level takes values between full and gone */
    for (k = 0U; k < 10U; ++k) {
        buckets_hit += (bucket[k] > 0U);
    }
    CHECK(buckets_hit >= 8U); /* and it falls gradually: every tenth of the scale is visited, not one value */
    fire_sim_destroy(&sim);
}

static void test_wood_vanishes_with_the_last_log(void)
{
    fire_sim_t sim;
    size_t previous = TEST_WIDTH + 1U;
    int guard = 0;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 1U));
    /* The full wood never comes back while the log burns, and it is all gone when the log is. */
    while (sim.log_count > 0U && guard < 1000) {
        size_t full;

        fire_sim_update(&sim, 1.0);
        full = count_wood(&sim, FIRE_WOOD_FULL);
        CHECK(full <= previous);
        previous = full;
        ++guard;
    }
    CHECK(sim.log_count == 0U);
    CHECK(fire_sim_wood_fraction(&sim) == 0.0);
    CHECK(count_wood(&sim, FIRE_WOOD_FULL) == 0U);
    CHECK(count_wood(&sim, FIRE_WOOD_CHARRED) == 0U);
    fire_sim_destroy(&sim);
}

static void test_three_logs_consume_the_wood_more_slowly(void)
{
    fire_sim_t sim;
    double before;
    double drop;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, FIRE_MAX_LOGS));
    before = fire_sim_wood_fraction(&sim);
    fire_sim_update(&sim, 1.0);
    drop = before - fire_sim_wood_fraction(&sim);
    /* One second of burning takes 1 / wood_total of the wood: three logs last three times one log. */
    CHECK(fabs(drop * sim.wood_total - 1.0) < 1e-6);
    CHECK(drop < 1.0 / 240.0); /* shorter than the shortest single log */
    fire_sim_destroy(&sim);
}

/** @brief The wood goes down evenly while the logs burn one after the other: no jump when one ends. */
static void test_wood_fraction_is_continuous_across_log_ends(void)
{
    fire_sim_t sim;
    const double step = 0.5;
    double previous;
    int guard = 0;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, FIRE_MAX_LOGS));
    previous = fire_sim_wood_fraction(&sim);
    while (sim.log_count > 0U && guard < 4000) {
        const size_t logs_before = sim.log_count;
        double now;

        fire_sim_update(&sim, step);
        now = fire_sim_wood_fraction(&sim);
        CHECK(now <= previous);
        CHECK(previous - now <= step / sim.wood_total + 1e-9);
        if (sim.log_count < logs_before && sim.log_count > 0U) {
            CHECK(now > 0.0); /* a log ended, the others still hold wood */
        }
        previous = now;
        ++guard;
    }
    CHECK(sim.log_count == 0U);
    CHECK(previous == 0.0);
    fire_sim_destroy(&sim);
}

static void test_resize_keeps_the_wood(void)
{
    fire_sim_t sim;
    double before;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 2U));
    fire_sim_update(&sim, 30.0);
    before = fire_sim_wood_fraction(&sim);
    CHECK(before > 0.0 && before < 1.0);
    CHECK(fire_sim_resize(&sim, TEST_WIDTH * 2U, TEST_HEIGHT + 3U));
    CHECK(fire_sim_wood_fraction(&sim) == before);
    CHECK(count_wood(&sim, FIRE_WOOD_FULL) + count_wood(&sim, FIRE_WOOD_CHARRED) > 0U);
    fire_sim_destroy(&sim);
}

static void test_extinguish_removes_all_wood(void)
{
    fire_sim_t sim;

    CHECK(setup_burning(&sim, TEST_WIDTH, TEST_HEIGHT, 2U));
    fire_sim_update(&sim, 50.0);
    CHECK(fire_sim_extinguish(&sim));
    CHECK(sim.wood_total == 0.0);
    CHECK(fire_sim_wood_fraction(&sim) == 0.0);
    CHECK(count_wood(&sim, FIRE_WOOD_FULL) == 0U);
    CHECK(count_wood(&sim, FIRE_WOOD_CHARRED) == 0U);
    fire_sim_destroy(&sim);
}

static void test_wood_queries_handle_null(void)
{
    CHECK(fire_sim_wood_fraction(NULL) == 0.0);
    CHECK(fire_sim_wood_at(NULL, 0U) == FIRE_WOOD_NONE);
}

/** @brief Independent copy of the view position, in 1/256 rows: the base stays, the top is stretched. */
static size_t test_view_position(size_t base, size_t rise, size_t display_row)
{
    return base * 256U - (base - display_row) * base * 256U / (base + rise);
}

/** @brief The view lifts the flames by a share of the height, with the base fixed. */
static void test_view_rise_by_height(void)
{
    static const size_t cases[][2] = {{9U, 1U}, {12U, 1U}, {24U, 3U}, {50U, FIRE_FLAME_RISE_MAX_ROWS}, {200U, FIRE_FLAME_RISE_MAX_ROWS}};
    size_t k;

    CHECK(fire_sim_view_rise(NULL) == 0U);
    for (k = 0U; k < sizeof(cases) / sizeof(cases[0]); ++k) {
        fire_sim_t sim;

        CHECK(fire_sim_init(&sim, 4U, cases[k][0], 1.0, 1U));
        CHECK(fire_sim_view_rise(&sim) == cases[k][1]);
        fire_sim_destroy(&sim);
    }
}

/** @brief view_heat follows the stretch: base fixed, rows blended, top cut; NULL and bounds are 0. */
static void test_view_heat_stretches_and_blends(void)
{
    fire_sim_t sim;
    const size_t width = 6U;
    const size_t height = 24U;
    size_t base;
    size_t rise;
    size_t row;
    size_t x;
    uint32_t previous = 0U;

    CHECK(fire_sim_init(&sim, width, height, 1.0, 1U));
    base = height - 1U;
    rise = fire_sim_view_rise(&sim);
    CHECK(rise == 3U);
    for (row = 0U; row < height; ++row) {
        for (x = 0U; x < width; ++x) {
            sim.heat[row * width + x] = (uint8_t)row; /* a ramp: heat 1 per simulation row (the heat is capped at 36) */
            sim.prev_heat[row * width + x] = (uint8_t)row;
        }
    }
    CHECK(fire_sim_view_heat(&sim, 0U, base, 256U) == base); /* the base row is the base row */
    for (row = 0U; row < height; ++row) {
        const uint32_t heat = fire_sim_view_heat(&sim, 2U, row, 256U);
        const size_t position = test_view_position(base, rise, row);

        CHECK(heat >= previous); /* hotter towards the base, never backwards */
        CHECK(heat == (position + 128U) / 256U); /* the ramp is 1 per row: the blend, rounded to nearest */
        previous = heat;
    }
    CHECK(fire_sim_view_heat(&sim, 0U, 0U, 256U) >= 2U); /* the top rows of the simulation are cut off */
    CHECK(fire_sim_view_heat(NULL, 0U, 0U, 256U) == 0U);
    CHECK(fire_sim_view_heat(&sim, width, 0U, 256U) == 0U);
    CHECK(fire_sim_view_heat(&sim, 0U, height, 256U) == 0U);

    /* Alternating rows 0 and 30: the blend gives values between them (no repeated rows). */
    {
        size_t between = 0U;

        for (row = 0U; row < height; ++row) {
            for (x = 0U; x < width; ++x) {
                sim.heat[row * width + x] = (row % 2U == 0U) ? 0U : 30U;
                sim.prev_heat[row * width + x] = sim.heat[row * width + x];
            }
        }
        for (row = 0U; row < height; ++row) {
            const uint32_t heat = fire_sim_view_heat(&sim, 1U, row, 256U);

            between += (heat > 0U && heat < 30U);
        }
        CHECK(between >= 8U);
    }
    /* In time: the weight moves from the previous step to the current one. */
    for (row = 0U; row < height; ++row) {
        sim.heat[row * width] = 30U;
        sim.prev_heat[row * width] = 0U;
    }
    CHECK(fire_sim_view_heat(&sim, 0U, base, 0U) == 0U);
    CHECK(fire_sim_view_heat(&sim, 0U, base, 256U) == 30U);
    CHECK(fire_sim_view_heat(&sim, 0U, base, 128U) == 15U);
    fire_sim_destroy(&sim);
}

/** @brief display_row is the inverse of the stretch within one row; the cut rows have none. */
static void test_view_display_row(void)
{
    fire_sim_t sim;
    const size_t height = 24U;
    size_t base;
    size_t rise;
    size_t display = 0U;
    size_t row;

    CHECK(fire_sim_init(&sim, 4U, height, 1.0, 1U));
    base = height - 1U;
    rise = fire_sim_view_rise(&sim);
    CHECK(fire_sim_view_display_row(&sim, base, &display) && display == base);
    CHECK(!fire_sim_view_display_row(&sim, base + 1U, &display)); /* outside the grid */
    CHECK(!fire_sim_view_display_row(&sim, 0U, &display));        /* above the view: cut off */
    CHECK(!fire_sim_view_display_row(NULL, 0U, &display));
    CHECK(!fire_sim_view_display_row(&sim, 0U, NULL));
    for (row = 0U; row < height; ++row) {
        const size_t source = (test_view_position(base, rise, row) + 128U) / 256U;

        if (fire_sim_view_display_row(&sim, source, &display)) {
            CHECK(display + 1U >= row && row + 1U >= display);
        }
    }
    CHECK(fire_sim_view_display_row(&sim, (test_view_position(base, rise, 0U) + 255U) / 256U, &display));
    CHECK(display <= 1U); /* the first visible row is drawn at the top */
    fire_sim_destroy(&sim);
}

int main(void)
{
    test_wood_is_full_after_each_addition();
    test_addition_refills_the_whole_bed();
    test_charred_wood_is_between_full_and_gone();
    test_wood_vanishes_with_the_last_log();
    test_wood_permille_follows_the_states();
    test_three_logs_consume_the_wood_more_slowly();
    test_wood_fraction_is_continuous_across_log_ends();
    test_resize_keeps_the_wood();
    test_extinguish_removes_all_wood();
    test_wood_queries_handle_null();
    test_spec_constants();
    test_init_bounds();
    test_init_rejects_invalid_arguments();
    test_seed_zero_uses_default();
    test_logs_and_ignition();
    test_log_durations_cover_the_range();
    test_invalid_commands_change_nothing();
    test_first_log_burns_first();
    test_full_lifecycle();
    test_states_do_not_expire_early();
    test_reignition();
    test_extinguish();
    test_smoke_dissipates();
    test_resize_preserves_state();
    test_resize_same_size_keeps_flames();
    test_resize_failures_change_nothing();
    test_time_scale_applies_to_all_timers();
    test_invalid_delta_time_is_ignored();
    test_huge_time_step_is_handled();
    test_heat_never_exceeds_maximum();
    test_bed_heat_follows_log_count();
    test_decay_depends_on_log_count();
    test_one_log_flame_is_lifted();
    test_bed_band_is_central();
    test_bed_band_size_and_symmetry();
    test_flame_is_centred();
    test_smoke_rises_to_the_top();
    test_dying_bed_cools_down();
    test_embers_stay_at_the_base();
    test_embers_fade_out();
    test_embers_stay_under_the_fireplace();
    test_off_fireplace_stays_cold();
    test_same_seed_same_fire();
    test_tiny_grids_are_safe();
    test_blow_rejected_in_off_and_extinguishing();
    test_blow_impulse_clamping_and_decay();
    test_blow_accelerates_log_burn();
    test_blow_makes_flame_hotter_and_taller();
    test_one_puff_raises_the_bed_like_a_log();
    test_blow_shifts_flame_horizontally();
    test_blow_revives_dying_and_embers_without_reigniting();
    test_blow_revives_embers_more_often();
    test_tongues_rise_with_each_puff();
    test_extinguish_resets_blow();
    test_blow_embers_glow_brighter();
    test_weak_blow_lifts_no_tongue();
    test_each_blow_draws_a_direction();
    test_fixed_step_accumulator_and_interpolation();
    test_fast_mode_does_not_accelerate_heat();
    test_step_catchup_is_capped();
    test_resize_keeps_both_buffers_consistent();
    test_display_heat_bounds_and_null();
    test_blend_heat_arithmetic();
    test_off_clears_both_buffers();
    test_is_cold_only_without_heat();
    test_off_step_clears_previous_heat();
    test_view_rise_by_height();
    test_view_heat_stretches_and_blends();
    test_view_display_row();

    printf("test_fire_sim: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
