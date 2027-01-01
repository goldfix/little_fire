/**
 * @file test_sound.c
 * @brief Unit tests for the pure sound logic (sound_event.c): queue, loop volumes, pan, spark sounds.
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#include "config.h"
#include "fire_sim.h"
#include "sound_event.h"

#define TEST_SEED 12345U
#define TEST_WIDTH 12U
#define TEST_HEIGHT 9U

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

/** @brief Simulation with @p logs logs, lit (BURNING) when @p light is true. */
static bool setup_sim(fire_sim_t *sim, size_t logs, bool light)
{
    size_t i;

    if (!fire_sim_init(sim, TEST_WIDTH, TEST_HEIGHT, 1.0, TEST_SEED)) {
        return false;
    }
    for (i = 0U; i < logs; ++i) {
        (void)fire_sim_add_log(sim);
    }
    if (light) {
        return fire_sim_ignite(sim);
    }
    return true;
}

/** @brief Advances the simulation in 1 s steps until @p wanted; false after @p limit steps. */
static bool run_until(fire_sim_t *sim, fire_state_t wanted, int limit)
{
    int step;

    for (step = 0; step < limit && sim->state != wanted; ++step) {
        fire_sim_update(sim, 1.0);
    }
    return sim->state == wanted;
}

static float loop_volume(const fire_sim_t *sim)
{
    const sound_mix_t mix = sound_compute_mix(sim);

    return mix.volume[SOUND_LOOP_FIRE];
}

/* ---------------------------------------------------------------------------
 * Queue
 * ------------------------------------------------------------------------- */

static void test_queue_fifo_and_drop(void)
{
    sound_queue_t q;
    sound_event_t event;
    size_t i;
    size_t total = SOUND_EVENT_QUEUE_CAP + 8U;

    sound_queue_init(&q);
    for (i = 0U; i < total; ++i) {
        sound_queue_push(&q, SOUND_EVENT_SPARK, 1.0f, (float)i / 100.0f);
    }
    CHECK(q.count == SOUND_EVENT_QUEUE_CAP);
    CHECK(q.dropped == 8U);
    /* The eight oldest were dropped: the first event left is number 8, then strict FIFO order. */
    for (i = 8U; i < total; ++i) {
        CHECK(sound_queue_pop(&q, &event));
        CHECK(event.id == SOUND_EVENT_SPARK);
        CHECK(near(event.pan, (double)i / 100.0, 1e-6));
    }
    CHECK(!sound_queue_pop(&q, &event));
    CHECK(q.count == 0U);
}

static void test_queue_wraps_around(void)
{
    sound_queue_t q;
    sound_event_t event;
    size_t round;
    size_t i;

    sound_queue_init(&q);
    /* Fill and empty several times so that the ring indices wrap past the end of the storage. */
    for (round = 0U; round < 5U; ++round) {
        for (i = 0U; i < SOUND_EVENT_QUEUE_CAP - 3U; ++i) {
            sound_queue_push(&q, SOUND_EVENT_BLOW, 0.5f, 0.0f);
        }
        for (i = 0U; i < SOUND_EVENT_QUEUE_CAP - 3U; ++i) {
            CHECK(sound_queue_pop(&q, &event));
            CHECK(event.id == SOUND_EVENT_BLOW);
        }
    }
    CHECK(q.count == 0U);
    CHECK(q.dropped == 0U);
}

static void test_queue_clamps_and_ignores_nulls(void)
{
    sound_queue_t q;
    sound_event_t event;

    sound_queue_init(&q);
    sound_queue_push(&q, SOUND_EVENT_COPPER, 2.0f, -5.0f);
    CHECK(sound_queue_pop(&q, &event));
    CHECK(near(event.gain, 1.0, 1e-6));
    CHECK(near(event.pan, -1.0, 1e-6));

    sound_queue_push(NULL, SOUND_EVENT_COPPER, 1.0f, 0.0f);
    CHECK(!sound_queue_pop(NULL, &event));
    CHECK(!sound_queue_pop(&q, NULL));
    sound_queue_init(NULL);
    CHECK(q.count == 0U);
}

/* ---------------------------------------------------------------------------
 * Loop volumes
 * ------------------------------------------------------------------------- */

static void test_silence_when_not_burning(void)
{
    fire_sim_t sim;

    CHECK(setup_sim(&sim, 3U, false));
    CHECK(sim.state == FIRE_STATE_OFF);
    CHECK(loop_volume(&sim) == 0.0f);

    CHECK(setup_sim(&sim, 3U, true));
    fire_sim_extinguish(&sim);
    CHECK(sim.state == FIRE_STATE_EXTINGUISHING);
    CHECK(loop_volume(&sim) == 0.0f);
    CHECK(run_until(&sim, FIRE_STATE_OFF, 5000));
    CHECK(loop_volume(&sim) == 0.0f);
    fire_sim_destroy(&sim);

    CHECK(setup_sim(&sim, 1U, true));
    CHECK(run_until(&sim, FIRE_STATE_EMBERS, 5000));
    CHECK(loop_volume(&sim) == 0.0f);
    fire_sim_destroy(&sim);

    CHECK(loop_volume(NULL) == 0.0f);
}

static void test_burning_grows_with_logs(void)
{
    fire_sim_t sim;
    float one;
    float two;
    float three;

    CHECK(setup_sim(&sim, 1U, true));
    one = loop_volume(&sim);
    fire_sim_destroy(&sim);
    CHECK(setup_sim(&sim, 2U, true));
    two = loop_volume(&sim);
    fire_sim_destroy(&sim);
    CHECK(setup_sim(&sim, 3U, true));
    three = loop_volume(&sim);
    fire_sim_destroy(&sim);

    CHECK(one > 0.0f);
    CHECK(one < two);
    CHECK(two < three);
    CHECK(near(one, FIRE_AUDIO_LOOP_LOGS_1, 1e-6));
    CHECK(near(three, FIRE_AUDIO_LOOP_LOGS_3, 1e-6));
}

static void test_blow_boosts_the_crackle(void)
{
    fire_sim_t sim;
    float calm;
    float blown;

    CHECK(setup_sim(&sim, 1U, true));
    calm = loop_volume(&sim);
    CHECK(fire_sim_blow(&sim));
    blown = loop_volume(&sim);
    CHECK(blown > calm);
    CHECK(blown <= 1.0f);
    fire_sim_destroy(&sim);
}

static void test_dying_falls_to_silence(void)
{
    fire_sim_t sim;
    float previous = 2.0f;
    float first = -1.0f;
    float volume;
    int step;

    CHECK(setup_sim(&sim, 1U, true));
    CHECK(run_until(&sim, FIRE_STATE_DYING, 5000));
    first = loop_volume(&sim);
    CHECK(near(first, FIRE_AUDIO_LOOP_DYING, 0.05));
    for (step = 0; step < 200 && sim.state == FIRE_STATE_DYING; ++step) {
        volume = loop_volume(&sim);
        CHECK(volume <= previous); /* monotonic: never rises while dying */
        previous = volume;
        fire_sim_update(&sim, 1.0);
    }
    CHECK(sim.state == FIRE_STATE_DYING || sim.state == FIRE_STATE_EMBERS);
    CHECK(loop_volume(&sim) <= previous);
    fire_sim_destroy(&sim);
}

static void test_dying_volume_is_linear_in_the_timer(void)
{
    fire_sim_t sim;

    CHECK(setup_sim(&sim, 2U, true));
    CHECK(run_until(&sim, FIRE_STATE_DYING, 5000));
    sim.state_timer = FIRE_DYING_SECONDS / 2.0;
    CHECK(near(loop_volume(&sim), FIRE_AUDIO_LOOP_DYING / 2.0, 1e-4));
    sim.state_timer = 0.0;
    CHECK(loop_volume(&sim) == 0.0f);
    sim.state_timer = -1.0; /* out of range: silence, not negative */
    CHECK(loop_volume(&sim) == 0.0f);
    fire_sim_destroy(&sim);
}

/* ---------------------------------------------------------------------------
 * Pan
 * ------------------------------------------------------------------------- */

static void test_pan_for_column_bounds(void)
{
    const size_t width = 9U;

    CHECK(near(sound_pan_for_column(0U, width), -FIRE_AUDIO_PAN_LIMIT, 1e-6));
    CHECK(near(sound_pan_for_column(4U, width), 0.0, 1e-6));
    CHECK(near(sound_pan_for_column(8U, width), FIRE_AUDIO_PAN_LIMIT, 1e-6));
    CHECK(sound_pan_for_column(2U, width) < 0.0f);
    CHECK(sound_pan_for_column(6U, width) > 0.0f);
    CHECK(near(sound_pan_for_column(99U, width), FIRE_AUDIO_PAN_LIMIT, 1e-6)); /* clamped */
    CHECK(sound_pan_for_column(0U, 0U) == 0.0f);
    CHECK(sound_pan_for_column(0U, 1U) == 0.0f);
}

/* ---------------------------------------------------------------------------
 * Spark sounds
 * ------------------------------------------------------------------------- */

/** @brief Fraction of loud sounds in @p rolls births. */
static double loud_fraction(size_t logs, double blow, uint32_t seed, int rolls)
{
    uint32_t state = seed;
    int loud = 0;
    int i;

    for (i = 0; i < rolls; ++i) {
        if (sound_spark_event(logs, blow, &state) == SOUND_EVENT_SPARK_LOUD) {
            ++loud;
        }
    }
    return (double)loud / (double)rolls;
}

static void test_spark_loud_share_follows_logs(void)
{
    const int rolls = 20000;
    const double tolerance = 0.006; /* about 2 standard deviations for 20000 rolls */

    CHECK(near(loud_fraction(1U, 0.0, TEST_SEED, rolls), FIRE_AUDIO_LOUD_PERCENT_LOGS_1 / 100.0, tolerance));
    CHECK(near(loud_fraction(2U, 0.0, TEST_SEED, rolls), FIRE_AUDIO_LOUD_PERCENT_LOGS_2 / 100.0, tolerance));
    CHECK(near(loud_fraction(3U, 0.0, TEST_SEED, rolls), FIRE_AUDIO_LOUD_PERCENT_LOGS_3 / 100.0, tolerance));
    CHECK(loud_fraction(1U, 0.0, TEST_SEED, rolls) < loud_fraction(3U, 0.0, TEST_SEED, rolls));
}

static void test_spark_blow_raises_the_loud_share(void)
{
    const int rolls = 20000;
    const double full = FIRE_AUDIO_LOUD_BLOW_PERCENT / 100.0;

    CHECK(near(loud_fraction(1U, 1.0, TEST_SEED, rolls),
               (FIRE_AUDIO_LOUD_PERCENT_LOGS_1 + FIRE_AUDIO_LOUD_BLOW_PERCENT) / 100.0, 0.02));
    CHECK(loud_fraction(1U, 1.0, TEST_SEED, rolls) > loud_fraction(1U, 0.0, TEST_SEED, rolls) + full / 2.0);
    /* Never more than 100 percent, whatever the blow (also NaN and out of range). */
    CHECK(loud_fraction(3U, 5.0, TEST_SEED, rolls) <= 1.0);
    CHECK(loud_fraction(3U, HUGE_VAL, TEST_SEED, rolls) <= 1.0);
}

static void test_spark_without_logs_or_rng(void)
{
    uint32_t state = TEST_SEED;
    uint32_t zero = 0U;
    int i;
    int loud = 0;

    /* No logs and no blow: the loud chance is zero, every spark is the soft pop. */
    for (i = 0; i < 2000; ++i) {
        if (sound_spark_event(0U, 0.0, &state) == SOUND_EVENT_SPARK_LOUD) {
            ++loud;
        }
    }
    CHECK(loud == 0);
    CHECK(sound_spark_event(3U, 0.0, NULL) == SOUND_EVENT_SPARK);
    /* A zero state is replaced: the sequence still moves and yields both sounds. */
    CHECK(loud_fraction(2U, 0.0, 0U, 2000) > 0.0);
    CHECK(loud_fraction(2U, 0.0, 0U, 2000) < 1.0);
    (void)sound_spark_event(2U, 0.0, &zero);
    CHECK(zero != 0U);
}

static void test_rng_is_xorshift_and_never_zero(void)
{
    uint32_t state = TEST_SEED;
    uint32_t zero = 0U;
    uint32_t replay = TEST_SEED;
    uint32_t first;
    int i;

    /* The sequence is deterministic and never reaches zero (xorshift32 has no zero cycle). */
    first = sound_rng_next(&state);
    CHECK(first == sound_rng_next(&replay));
    CHECK(state == replay);
    for (i = 0; i < 100000; ++i) {
        CHECK(sound_rng_next(&state) != 0U);
    }
    /* A zero state is replaced by a fixed non-zero one, so the generator still moves. */
    CHECK(sound_rng_next(&zero) != 0U);
    CHECK(zero != 0U);
    CHECK(sound_rng_next(NULL) != 0U);
}

int main(void)
{
    test_queue_fifo_and_drop();
    test_queue_wraps_around();
    test_queue_clamps_and_ignores_nulls();
    test_silence_when_not_burning();
    test_burning_grows_with_logs();
    test_blow_boosts_the_crackle();
    test_dying_falls_to_silence();
    test_dying_volume_is_linear_in_the_timer();
    test_pan_for_column_bounds();
    test_spark_loud_share_follows_logs();
    test_spark_blow_raises_the_loud_share();
    test_spark_without_logs_or_rng();
    test_rng_is_xorshift_and_never_zero();

    printf("test_sound: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
