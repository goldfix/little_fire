/**
 * @file test_audio.c
 * @brief Tests of the audio backend (audio.c) with a silent engine (no sound card needed).
 *
 * The engine runs with noDevice: nothing is read from it, so a started voice keeps playing. That
 * makes the voice count and the cooldowns deterministic.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "config.h"
#include "embedded_assets.h"
#include "fire_sim.h"
#include "platform.h"
#include "sound_event.h"

#define TEST_SEED 4242U
#define TEST_WIDTH 12U
#define TEST_HEIGHT 9U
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

static int near(double a, double b, double tolerance)
{
    return fabs(a - b) <= tolerance;
}

/** @brief Crackle target of silence (no fire). */
static sound_mix_t silence(void)
{
    sound_mix_t mix;

    mix.volume[SOUND_LOOP_FIRE] = 0.0f;
    return mix;
}

/** @brief Queues one event with the given id and runs one audio update with no fire. */
static void trigger(audio_t *audio, sound_queue_t *queue, sound_event_id_t id, double dt)
{
    sound_queue_push(queue, id, 1.0f, 0.0f);
    audio_update(audio, queue, silence(), dt);
}

/** @brief Runs updates with no event until @p seconds have passed (steps of at most a frame clamp). */
static void advance(audio_t *audio, sound_queue_t *queue, double seconds)
{
    double left;

    for (left = seconds; left > 1e-9; left -= FIRE_MAX_FRAME_SECONDS) {
        audio_update(audio, queue, silence(), left < FIRE_MAX_FRAME_SECONDS ? left : FIRE_MAX_FRAME_SECONDS);
    }
}

static void test_null_arguments_are_safe(void)
{
    sound_queue_t queue;
    sound_event_t event;

    sound_queue_init(&queue);
    sound_queue_push(&queue, SOUND_EVENT_IGNITE, 1.0f, 0.0f);
    sound_queue_push(&queue, SOUND_EVENT_SPARK, 1.0f, 0.0f);
    sound_queue_push(&queue, SOUND_EVENT_BLOW, 1.0f, 0.0f);
    audio_update(NULL, &queue, silence(), FRAME_SECONDS); /* no backend: every event is discarded */
    CHECK(queue.count == 0U);
    CHECK(!sound_queue_pop(&queue, &event));
    audio_update(NULL, NULL, silence(), FRAME_SECONDS);
    audio_quit(NULL, true);
    audio_quit(NULL, false);
    audio_destroy(NULL);
    CHECK(!audio_sound_ready(NULL, SOUND_EVENT_IGNITE));
    CHECK(audio_sound_duration(NULL, SOUND_EVENT_IGNITE) == 0.0);
    CHECK(audio_triggered(NULL, SOUND_EVENT_IGNITE) == 0U);
    CHECK(audio_dropped(NULL, SOUND_EVENT_IGNITE) == 0U);
    CHECK(audio_voices_playing(NULL, SOUND_EVENT_IGNITE) == 0U);
    CHECK(!audio_crackle_ready(NULL));
    CHECK(audio_crackle_gain(NULL) == 0.0f);
    CHECK(!audio_sound_ready(NULL, (sound_event_id_t)999));
}

static void test_embedded_files_are_found(void)
{
    const embedded_asset_t *asset = embedded_asset_find("sndFirePop.flac");

    CHECK(asset != NULL);
    if (asset != NULL) {
        CHECK(asset->size > 4U);
        CHECK(memcmp(asset->data, "fLaC", 4U) == 0); /* FLAC stream marker */
    }
    CHECK(embedded_asset_find("sndDoesNotExist.flac") == NULL);
    CHECK(embedded_asset_find(NULL) == NULL);
}

static void test_every_sound_is_loaded(void)
{
    audio_t *audio = audio_create(false, TEST_SEED);
    sound_event_id_t id;

    CHECK(audio != NULL);
    if (audio == NULL) {
        return;
    }
    for (id = 0; id < SOUND_EVENT_COUNT; ++id) {
        CHECK(audio_sound_ready(audio, id));
        CHECK(audio_sound_duration(audio, id) > 0.0);
    }
    /* Pop: its file is unchanged, so its length is fixed. The wood crunch length depends on its file:
     * it must load with a plausible length. */
    CHECK(near(audio_sound_duration(audio, SOUND_EVENT_SPARK), 1.22, 0.05));
    CHECK(audio_sound_duration(audio, SOUND_EVENT_ADD_LOG) > 0.1 && audio_sound_duration(audio, SOUND_EVENT_ADD_LOG) < 10.0);
    CHECK(audio_crackle_ready(audio));
    CHECK(audio_crackle_gain(audio) == 0.0f);
    audio_destroy(audio);
}

_Static_assert(FIRE_AUDIO_IGNITE_COOLDOWN_MIN_MS > 0U, "test_triggers_and_cooldown needs a cooldown to drop into");

static void test_triggers_and_cooldown(void)
{
    audio_t *audio = audio_create(false, TEST_SEED);
    sound_queue_t queue;

    CHECK(audio != NULL);
    if (audio == NULL) {
        return;
    }
    sound_queue_init(&queue);
    trigger(audio, &queue, SOUND_EVENT_IGNITE, 0.0);
    CHECK(audio_triggered(audio, SOUND_EVENT_IGNITE) == 1U);
    CHECK(audio_voices_playing(audio, SOUND_EVENT_IGNITE) == 1U);

    /* Inside the cooldown (half of its shortest value): dropped, not queued for later. */
    trigger(audio, &queue, SOUND_EVENT_IGNITE, FIRE_AUDIO_IGNITE_COOLDOWN_MIN_MS / 2000.0);
    CHECK(audio_triggered(audio, SOUND_EVENT_IGNITE) == 1U);
    CHECK(audio_dropped(audio, SOUND_EVENT_IGNITE) == 1U);

    /* After the longest cooldown it plays again; one voice, so the trigger cuts the first one. */
    advance(audio, &queue, FIRE_AUDIO_IGNITE_COOLDOWN_MAX_MS / 1000.0 + 0.05);
    trigger(audio, &queue, SOUND_EVENT_IGNITE, 0.0);
    CHECK(audio_triggered(audio, SOUND_EVENT_IGNITE) == 2U);
    CHECK(audio_dropped(audio, SOUND_EVENT_IGNITE) == 1U);
    CHECK(audio_voices_playing(audio, SOUND_EVENT_IGNITE) == 1U);
    audio_destroy(audio);
}

/** @brief Voices the backend allows for one sound (AUDIO_MAX_VOICES in audio.c). */
#define TEST_MAX_VOICES 4U

static void test_wait_until_end_drops_when_voices_are_busy(void)
{
    audio_t *audio = audio_create(false, TEST_SEED);
    sound_queue_t queue;
    const size_t voices = (FIRE_AUDIO_SPARK_VOICES > TEST_MAX_VOICES) ? TEST_MAX_VOICES : FIRE_AUDIO_SPARK_VOICES;
    size_t i;

    CHECK(audio != NULL);
    if (audio == NULL) {
        return;
    }
    sound_queue_init(&queue);
    /* Sparks wait until the end of their sound; the silent engine never ends them, so every voice
     * stays busy. Each trigger is followed by more than the longest cooldown. */
    for (i = 0U; i < voices; ++i) {
        trigger(audio, &queue, SOUND_EVENT_SPARK, 0.0);
        advance(audio, &queue, FIRE_AUDIO_SPARK_COOLDOWN_MAX_MS / 1000.0 + 0.05);
    }
    CHECK(audio_triggered(audio, SOUND_EVENT_SPARK) == voices);
    CHECK(audio_voices_playing(audio, SOUND_EVENT_SPARK) == voices);
    trigger(audio, &queue, SOUND_EVENT_SPARK, 0.0); /* every voice busy: dropped, not cut */
    CHECK(audio_triggered(audio, SOUND_EVENT_SPARK) == voices);
    CHECK(audio_dropped(audio, SOUND_EVENT_SPARK) == 1U);
    CHECK(audio_voices_playing(audio, SOUND_EVENT_SPARK) == voices);
    audio_destroy(audio);
}

static void test_crackle_follows_the_fire(void)
{
    audio_t *audio = audio_create(false, TEST_SEED);
    sound_queue_t queue;
    fire_sim_t sim;
    const float expected = FIRE_AUDIO_LOOP_LOGS_3 * FIRE_AUDIO_CRACKLE_VOLUME;
    int frame;

    CHECK(audio != NULL);
    if (audio == NULL) {
        return;
    }
    sound_queue_init(&queue);
    CHECK(fire_sim_init(&sim, TEST_WIDTH, TEST_HEIGHT, 1.0, TEST_SEED));
    (void)fire_sim_add_log(&sim);
    (void)fire_sim_add_log(&sim);
    (void)fire_sim_add_log(&sim);
    CHECK(fire_sim_ignite(&sim));

    /* Two seconds are enough for the gain to reach its target (fade 1.2 per second). */
    for (frame = 0; frame < 60; ++frame) {
        audio_update(audio, &queue, sound_compute_mix(&sim), FRAME_SECONDS);
    }
    CHECK(near(audio_crackle_gain(audio), expected, 1e-4));
    CHECK(audio_crackle_gain(audio) < 1.0f);

    /* Fire out: the crackle falls to silence, without a jump. */
    fire_sim_extinguish(&sim);
    audio_update(audio, &queue, sound_compute_mix(&sim), FRAME_SECONDS);
    CHECK(audio_crackle_gain(audio) > 0.0f);
    for (frame = 0; frame < 60; ++frame) {
        audio_update(audio, &queue, sound_compute_mix(&sim), FRAME_SECONDS);
    }
    CHECK(audio_crackle_gain(audio) == 0.0f);

    fire_sim_destroy(&sim);
    audio_destroy(audio);
}

static void test_quit_splash_waits_at_most_the_limit(void)
{
    audio_t *audio = audio_create(false, TEST_SEED);
    double start;
    double elapsed;

    CHECK(audio != NULL);
    if (audio == NULL) {
        return;
    }
    start = platform_monotonic_seconds();
    audio_quit(audio, true);
    elapsed = platform_monotonic_seconds() - start;
    /* The silent engine never ends the splash, so the wait runs to its limit (3 s). */
    CHECK(elapsed >= (FIRE_AUDIO_QUIT_WAIT_MS / 1000.0) - 0.05);
    CHECK(elapsed <= (FIRE_AUDIO_QUIT_WAIT_MS / 1000.0) + 0.25);
    CHECK(audio_triggered(audio, SOUND_EVENT_EXTINGUISH) == 1U);
    audio_destroy(audio);
}

static void test_quit_finishes_a_splash_that_is_already_playing(void)
{
    audio_t *audio = audio_create(false, TEST_SEED);
    sound_queue_t queue;
    double start;
    double elapsed;

    CHECK(audio != NULL);
    if (audio == NULL) {
        return;
    }
    /* Nothing is playing and no splash is asked for: the call returns at once. */
    start = platform_monotonic_seconds();
    audio_quit(audio, false);
    CHECK(platform_monotonic_seconds() - start < 0.1);
    CHECK(audio_triggered(audio, SOUND_EVENT_EXTINGUISH) == 0U);

    /* The S key started the splash; Q right after must not cut it, and must not restart it. */
    sound_queue_init(&queue);
    trigger(audio, &queue, SOUND_EVENT_EXTINGUISH, 0.0);
    CHECK(audio_voices_playing(audio, SOUND_EVENT_EXTINGUISH) == 1U);
    start = platform_monotonic_seconds();
    audio_quit(audio, false);
    elapsed = platform_monotonic_seconds() - start;
    CHECK(elapsed >= (FIRE_AUDIO_QUIT_WAIT_MS / 1000.0) - 0.05); /* waited (the silent engine never ends it) */
    CHECK(audio_triggered(audio, SOUND_EVENT_EXTINGUISH) == 1U);
    audio_destroy(audio);
}

static void test_a_stall_moves_the_fade_by_one_clamped_frame(void)
{
    audio_t *audio = audio_create(false, TEST_SEED);
    sound_queue_t queue;
    sound_mix_t loud;
    const float clamped_step = (float)(FIRE_AUDIO_FADE_PER_SECOND * FIRE_MAX_FRAME_SECONDS);

    CHECK(audio != NULL);
    if (audio == NULL) {
        return;
    }
    sound_queue_init(&queue);
    loud.volume[SOUND_LOOP_FIRE] = 1.0f;
    CHECK(clamped_step < FIRE_AUDIO_CRACKLE_VOLUME); /* the target is farther than one clamped step */

    audio_update(audio, &queue, loud, 10.0); /* a ten-second stall counts as one clamped frame */
    CHECK(near(audio_crackle_gain(audio), clamped_step, 1e-4));
    audio_update(audio, &queue, loud, (double)INFINITY);
    CHECK(near(audio_crackle_gain(audio), 2.0f * clamped_step, 1e-4));
    audio_destroy(audio);

    /* NaN and negative time steps do not move the fade at all. */
    audio = audio_create(false, TEST_SEED);
    CHECK(audio != NULL);
    if (audio == NULL) {
        return;
    }
    audio_update(audio, &queue, loud, (double)NAN);
    CHECK(audio_crackle_gain(audio) == 0.0f);
    audio_update(audio, &queue, loud, -1.0);
    CHECK(audio_crackle_gain(audio) == 0.0f);
    audio_destroy(audio);
}

static void test_unknown_event_ids_are_ignored(void)
{
    audio_t *audio = audio_create(false, TEST_SEED);
    sound_queue_t queue;
    sound_event_id_t id;

    CHECK(audio != NULL);
    if (audio == NULL) {
        return;
    }
    sound_queue_init(&queue);
    trigger(audio, &queue, (sound_event_id_t)SOUND_EVENT_COUNT, 0.0);
    trigger(audio, &queue, (sound_event_id_t)999, 0.0);
    CHECK(queue.count == 0U);
    for (id = 0; id < SOUND_EVENT_COUNT; ++id) {
        CHECK(audio_triggered(audio, id) == 0U);
        CHECK(audio_dropped(audio, id) == 0U);
    }
    audio_destroy(audio);
}

int main(void)
{
    test_null_arguments_are_safe();
    test_embedded_files_are_found();
    test_every_sound_is_loaded();
    test_triggers_and_cooldown();
    test_wait_until_end_drops_when_voices_are_busy();
    test_crackle_follows_the_fire();
    test_quit_splash_waits_at_most_the_limit();
    test_quit_finishes_a_splash_that_is_already_playing();
    test_a_stall_moves_the_fade_by_one_clamped_frame();
    test_unknown_event_ids_are_ignored();

    printf("test_audio: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
