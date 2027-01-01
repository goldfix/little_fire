/**
 * @file test_app.c
 * @brief Unit tests for the key mapping and the command rules of the application (no curses).
 *
 * Checks are counted instead of using assert(), so they keep running in Release builds.
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "config.h"
#include "input.h"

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

#define TERM_COLUMNS 80
#define TERM_LINES 24
#define TEST_SEED 4242U
#define NOW 100.0

/** @brief Returns true if the message is visible and equals @p expected. */
static bool message_is(const app_t *app, const char *expected, double now)
{
    const char *text = ui_message_current(&app->message, now);

    return text != NULL && strcmp(text, expected) == 0;
}

static void test_key_mapping(void)
{
    CHECK(input_from_key('l') == INPUT_ADD_LOG);
    CHECK(input_from_key('L') == INPUT_ADD_LOG);
    CHECK(input_from_key(' ') == INPUT_ADD_LOG);
    CHECK(input_from_key('a') == INPUT_IGNITE);
    CHECK(input_from_key('A') == INPUT_IGNITE);
    CHECK(input_from_key('s') == INPUT_EXTINGUISH);
    CHECK(input_from_key('S') == INPUT_EXTINGUISH);
    CHECK(input_from_key('b') == INPUT_BLOW);
    CHECK(input_from_key('B') == INPUT_BLOW);
    CHECK(input_from_key('c') == INPUT_COPPER);
    CHECK(input_from_key('C') == INPUT_COPPER);
    CHECK(input_from_key('m') == INPUT_MUTE);
    CHECK(input_from_key('M') == INPUT_MUTE);
    CHECK(input_from_key('h') == INPUT_TOGGLE_HELP);
    CHECK(input_from_key('H') == INPUT_TOGGLE_HELP);
    CHECK(input_from_key('?') == INPUT_TOGGLE_HELP);
    CHECK(input_from_key('i') == INPUT_TOGGLE_STATUS);
    CHECK(input_from_key('I') == INPUT_TOGGLE_STATUS);
    CHECK(input_from_key('q') == INPUT_QUIT);
    CHECK(input_from_key('Q') == INPUT_QUIT);
    CHECK(input_from_key(27) == INPUT_QUIT); /* ESC */
}

static void test_unbound_keys(void)
{
    CHECK(input_from_key(-1) == INPUT_NONE); /* ERR: no key pending */
    CHECK(input_from_key('x') == INPUT_NONE);
    CHECK(input_from_key('\n') == INPUT_NONE);
    CHECK(input_from_key(0) == INPUT_NONE);
    CHECK(input_from_key(0x7FFFFFFF) == INPUT_NONE);
}

static void test_init_uses_layout(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    CHECK(app.sim.width == 40U && app.sim.height == 23U);
    CHECK(app.sim.state == FIRE_STATE_OFF);
    CHECK(!app.layout.too_small);
    CHECK(!app.help_visible && !app.quit_requested);
    CHECK(ui_message_current(&app.message, NOW) == NULL);
    app_destroy(&app);
}

static void test_init_too_small_uses_minimum_grid(void)
{
    app_t app;

    CHECK(app_init(&app, 10, 4, 1.0, TEST_SEED));
    CHECK(app.layout.too_small);
    CHECK(app.sim.width == UI_MIN_COLUMNS / 2U && app.sim.height == UI_MIN_LINES - 1U);
    app_destroy(&app);
}

static void test_init_failure_leaves_safe_context(void)
{
    app_t app;

    CHECK(!app_init(&app, TERM_COLUMNS, TERM_LINES, 0.0, TEST_SEED)); /* invalid time scale */
    CHECK(app.sim.heat == NULL);
    app_destroy(&app); /* must be safe */
    CHECK(!app_init(NULL, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
}

static void test_adding_logs_and_the_fourth_is_refused(void)
{
    app_t app;
    int i;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    for (i = 0; i < (int)FIRE_MAX_LOGS; ++i) {
        app_handle_input(&app, INPUT_ADD_LOG, NOW);
    }
    CHECK(app.sim.log_count == FIRE_MAX_LOGS);
    CHECK(ui_message_current(&app.message, NOW) == NULL); /* adding is silent */

    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    CHECK(app.sim.log_count == FIRE_MAX_LOGS);
    CHECK(message_is(&app, "The fireplace is full", NOW));
    app_destroy(&app);
}

static void test_ignite_without_logs(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_IGNITE, NOW);
    CHECK(app.sim.state == FIRE_STATE_OFF);
    CHECK(message_is(&app, "Add a log first", NOW));
    app_destroy(&app);
}

static void test_ignite_and_second_ignite(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    CHECK(app.sim.state == FIRE_STATE_BURNING);

    app_handle_input(&app, INPUT_IGNITE, NOW + 1.0);
    CHECK(app.sim.state == FIRE_STATE_BURNING);
    CHECK(message_is(&app, "The fire is already lit", NOW + 1.0));
    app_destroy(&app);
}

static void test_extinguish_from_off_is_refused(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_EXTINGUISH, NOW);
    CHECK(app.sim.state == FIRE_STATE_OFF);
    CHECK(app.sim.log_count == 1U); /* logs stay: nothing was burning */
    CHECK(message_is(&app, "Nothing to extinguish", NOW));
    app_destroy(&app);
}

static void test_extinguish_then_smoke_rules(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    app_handle_input(&app, INPUT_EXTINGUISH, NOW);
    CHECK(app.sim.state == FIRE_STATE_EXTINGUISHING);
    CHECK(app.sim.log_count == 0U);

    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    CHECK(app.sim.log_count == 0U);
    CHECK(message_is(&app, "Wait for the smoke to clear", NOW));

    app_handle_input(&app, INPUT_IGNITE, NOW);
    CHECK(app.sim.state == FIRE_STATE_EXTINGUISHING);
    CHECK(message_is(&app, "Wait for the smoke to clear", NOW));

    app_handle_input(&app, INPUT_EXTINGUISH, NOW);
    CHECK(message_is(&app, "Nothing to extinguish", NOW));
    app_destroy(&app);
}

static void test_adding_a_log_to_dying_relights(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    while (app.sim.log_count > 0U) {
        app_update(&app, FIRE_MAX_FRAME_SECONDS);
    }
    CHECK(app.sim.state == FIRE_STATE_DYING);

    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    CHECK(app.sim.state == FIRE_STATE_BURNING);
    CHECK(app.sim.log_count == 1U);
    app_destroy(&app);
}

static void update_n_times(app_t *app, int frames, double dt);

static void test_status_bar_hides_after_five_seconds(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    CHECK(app.status_visible);
    CHECK(!app_is_idle(&app, NOW)); /* the bar is on screen: the frames must keep running */
    app_update(&app, NAN);          /* a bad time step does not count */
    CHECK(app.status_visible);
    update_n_times(&app, 240, 1.0 / 60.0); /* 4 s */
    CHECK(app.status_visible);
    update_n_times(&app, 70, 1.0 / 60.0); /* 5.17 s in all */
    CHECK(!app.status_visible);
    app_destroy(&app);
}

/** @brief I while the bar is shown does nothing: the count of five seconds goes on. */
static void test_status_key_while_shown_is_ignored(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    update_n_times(&app, 120, 1.0 / 60.0); /* 2 s: 3 s left */
    app_handle_input(&app, INPUT_TOGGLE_STATUS, NOW);
    CHECK(app.status_visible);
    update_n_times(&app, 200, 1.0 / 60.0); /* 5.33 s in all: gone; a restarted count would still show it */
    CHECK(!app.status_visible);
    app_destroy(&app);
}

/** @brief I while the bar is hidden shows it for five seconds again. */
static void test_status_key_shows_the_bar_for_five_seconds(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    update_n_times(&app, 310, 1.0 / 60.0);
    CHECK(!app.status_visible);
    CHECK(app_is_idle(&app, NOW)); /* fire out, bar gone: the frames may stop */

    app_handle_input(&app, INPUT_TOGGLE_STATUS, NOW);
    CHECK(app.status_visible);
    CHECK(!app_is_idle(&app, NOW));
    update_n_times(&app, 240, 1.0 / 60.0); /* 4 s */
    CHECK(app.status_visible);
    update_n_times(&app, 70, 1.0 / 60.0); /* 5.17 s in all */
    CHECK(!app.status_visible);
    app_destroy(&app);
}

/** @brief A message brings the bar back for five seconds; a new message restarts the count. */
static void test_message_shows_the_bar(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    update_n_times(&app, 310, 1.0 / 60.0);
    CHECK(!app.status_visible);

    app_handle_input(&app, INPUT_IGNITE, NOW); /* no logs: refused with a message */
    CHECK(message_is(&app, "Add a log first", NOW));
    CHECK(app.status_visible);
    update_n_times(&app, 240, 1.0 / 60.0); /* 4 s: still shown */
    CHECK(app.status_visible);

    app_handle_input(&app, INPUT_IGNITE, NOW + 4.0); /* the refusal again: the count restarts */
    update_n_times(&app, 240, 1.0 / 60.0);             /* 8 s since the first message */
    CHECK(app.status_visible);
    update_n_times(&app, 70, 1.0 / 60.0);
    CHECK(!app.status_visible);

    /* An accepted command with a message (mute) does it too. */
    app_handle_input(&app, INPUT_MUTE, NOW + 10.0);
    CHECK(app.status_visible);
    app_destroy(&app);
}

/** @brief With --stats the bar is pinned: it never hides. */
static void test_status_bar_pinned(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app.status_pinned = true;
    update_n_times(&app, 900, 1.0 / 60.0); /* 15 s */
    CHECK(app.status_visible);
    app_handle_input(&app, INPUT_TOGGLE_STATUS, NOW);
    CHECK(app.status_visible);
    CHECK(!app_is_idle(&app, NOW)); /* the bar is on screen */
    app.status_pinned = false;
    update_n_times(&app, 310, 1.0 / 60.0); /* unpinned: the count of five seconds runs and ends */
    CHECK(!app.status_visible);
    app_destroy(&app);
}

/** @brief Hiding the bar does not touch the fire or resize the grid. */
static void test_status_bar_keeps_the_fire(void)
{
    app_t app;
    size_t width;
    size_t height;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    width = app.sim.width;
    height = app.sim.height;

    /* A resize would reset the fire: the bar going off must not resize the grid. */
    update_n_times(&app, 310, 1.0 / 60.0);
    CHECK(!app.status_visible);
    CHECK(app.sim.state == FIRE_STATE_BURNING && app.sim.log_count == 1U);
    CHECK(app.sim.width == width && app.sim.height == height);

    app_handle_input(&app, INPUT_TOGGLE_STATUS, NOW);
    CHECK(app.status_visible);
    CHECK(app.sim.state == FIRE_STATE_BURNING && app.sim.log_count == 1U);
    CHECK(app.sim.width == width && app.sim.height == height);
    CHECK(!app.help_visible && !app.quit_requested);
    app_destroy(&app);
}

static void test_help_toggles_and_quit(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_TOGGLE_HELP, NOW);
    CHECK(app.help_visible);
    app_handle_input(&app, INPUT_TOGGLE_HELP, NOW);
    CHECK(!app.help_visible);

    app_handle_input(&app, INPUT_NONE, NOW);
    CHECK(!app.quit_requested);
    app_handle_input(&app, INPUT_QUIT, NOW);
    CHECK(app.quit_requested);
    app_destroy(&app);
}

static void test_null_arguments_are_ignored(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(NULL, INPUT_QUIT, NOW);
    app_update(NULL, 0.1);
    CHECK(!app_resize(NULL, TERM_COLUMNS, TERM_LINES));
    CHECK(!app.quit_requested);
    app_destroy(&app);
    CHECK(!app_resize(&app, TERM_COLUMNS, TERM_LINES)); /* destroyed context */
    app_destroy(NULL);
}

static void test_update_clamps_long_frames(void)
{
    app_t app;
    double first_log;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    first_log = app.sim.logs[0];

    /* A 100 s pause (window dragged or suspended) burns only the clamped frame. */
    app_update(&app, 100.0);
    CHECK(fabs(app.sim.logs[0] - (first_log - FIRE_MAX_FRAME_SECONDS)) < 1e-9);

    first_log = app.sim.logs[0];
    app_update(&app, -5.0);
    CHECK(app.sim.logs[0] == first_log);
    app_update(&app, NAN);
    CHECK(app.sim.logs[0] == first_log);
    app_destroy(&app);
}

static void test_resize_keeps_fire(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);

    CHECK(app_resize(&app, 100, 30));
    CHECK(app.sim.width == 50U && app.sim.height == 29U);
    CHECK(app.sim.state == FIRE_STATE_BURNING && app.sim.log_count == 1U);

    CHECK(app_resize(&app, 5, 2)); /* too small: the grid keeps its minimum size */
    CHECK(app.layout.too_small);
    CHECK(app.sim.width == UI_MIN_COLUMNS / 2U && app.sim.height == UI_MIN_LINES - 1U);
    CHECK(app.sim.state == FIRE_STATE_BURNING && app.sim.log_count == 1U);
    app_destroy(&app);
}

static void test_message_expires(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_IGNITE, NOW); /* no logs: "Add a log first" */
    CHECK(message_is(&app, "Add a log first", NOW + UI_MESSAGE_SECONDS - 0.1));
    CHECK(ui_message_current(&app.message, NOW + UI_MESSAGE_SECONDS) == NULL);
    app_destroy(&app);
}

/** @brief Advances the app by @p seconds of real time in frames of @p frame seconds. */
static void run_frames(app_t *app, double seconds, double frame)
{
    double elapsed;

    for (elapsed = 0.0; elapsed < seconds; elapsed += frame) {
        app_update(app, frame);
    }
}

static void test_app_is_idle_when_the_fire_is_out(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    update_n_times(&app, 310, 1.0 / 60.0); /* the status bar goes off after 5 s */
    CHECK(app_is_idle(&app, NOW)); /* OFF, no message, no heat, no spark */
    CHECK(!app_is_idle(NULL, NOW));

    app_handle_input(&app, INPUT_IGNITE, NOW); /* no logs: refused, but a message appears */
    CHECK(!app_is_idle(&app, NOW));
    CHECK(!app_is_idle(&app, NOW + UI_MESSAGE_SECONDS + 0.01)); /* message gone, but the message brought the bar back */
    update_n_times(&app, 310, 1.0 / 60.0); /* the bar goes off after 5 s */
    CHECK(app_is_idle(&app, NOW + UI_MESSAGE_SECONDS + 0.01)); /* message and bar gone: idle again */
    app_destroy(&app);
}

static void test_app_is_not_idle_while_the_fire_lives(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    CHECK(app.sim.state == FIRE_STATE_BURNING);
    CHECK(!app_is_idle(&app, NOW + UI_MESSAGE_SECONDS + 1.0));

    run_frames(&app, FIRE_LOG_MAX_SECONDS + 1.0, FIRE_MAX_FRAME_SECONDS); /* burns out: DYING */
    CHECK(app.sim.state == FIRE_STATE_DYING);
    CHECK(!app_is_idle(&app, NOW + 1000.0));

    run_frames(&app, FIRE_DYING_SECONDS + 1.0, FIRE_MAX_FRAME_SECONDS); /* EMBERS */
    CHECK(app.sim.state == FIRE_STATE_EMBERS);
    CHECK(!app_is_idle(&app, NOW + 1000.0));
    app_destroy(&app);
}

static void test_app_is_not_idle_while_smoke_rises(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    app_handle_input(&app, INPUT_EXTINGUISH, NOW);
    CHECK(app.sim.state == FIRE_STATE_EXTINGUISHING);
    CHECK(!app_is_idle(&app, NOW + 1000.0));

    run_frames(&app, FIRE_SMOKE_SECONDS + 1.0, FIRE_MAX_FRAME_SECONDS);
    CHECK(app.sim.state == FIRE_STATE_OFF);
    /* The last step may still leave heat on screen: idle only once the grid is cold. */
    while (!app_is_idle(&app, NOW + 1000.0) && app.sim.state == FIRE_STATE_OFF) {
        app_update(&app, FIRE_MAX_FRAME_SECONDS);
    }
    CHECK(app_is_idle(&app, NOW + 1000.0));
    app_destroy(&app);
}

static size_t drain_spark_sounds(app_t *app);

/** @brief Runs @p seconds of real time in 1/30 s frames and returns the births queued meanwhile. */
static size_t births_while_running(app_t *app, double seconds)
{
    size_t births = 0U;
    int frame;

    for (frame = 0; frame < (int)(seconds * 30.0); ++frame) {
        app_update(app, 1.0 / 30.0);
        births += drain_spark_sounds(app);
    }
    return births;
}

static void test_sparks_by_log_count(void)
{
    app_t one;
    app_t two;

    CHECK(app_init(&one, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    CHECK(app_init(&two, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));

    app_handle_input(&one, INPUT_ADD_LOG, NOW);
    app_handle_input(&one, INPUT_IGNITE, NOW);
    /* One log: about FIRE_SPARK_RATE_ONE_LOG births per second, from the low band. */
    CHECK(births_while_running(&one, 60.0) > 60U);

    app_handle_input(&two, INPUT_ADD_LOG, NOW);
    app_handle_input(&two, INPUT_ADD_LOG, NOW);
    app_handle_input(&two, INPUT_IGNITE, NOW);
    CHECK(births_while_running(&two, 60.0) > 60U * 3U / 2U); /* two logs: about six per second */

    app_destroy(&one);
    app_destroy(&two);
}

static void test_sparks_stop_when_the_fire_is_put_out(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    (void)births_while_running(&app, 20.0);

    app_handle_input(&app, INPUT_EXTINGUISH, NOW);
    (void)births_while_running(&app, SPARK_LIFE_MAX_SECONDS + 1.0); /* let live sparks expire */
    CHECK(app.sparks.count == 0U);
    CHECK(births_while_running(&app, 10.0) == 0U); /* smoke launches no sparks */
    app_destroy(&app);
}

static void test_blow_messages(void)
{
    app_t app;
    double now = NOW;

    /* OFF: refused with a message. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_BLOW, now);
    CHECK(message_is(&app, "Nothing to blow on", now));
    app_destroy(&app);

    /* BURNING: accepted, no message, the blow is on. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, now);
    app_handle_input(&app, INPUT_IGNITE, now);
    app_handle_input(&app, INPUT_BLOW, now);
    CHECK(ui_message_current(&app.message, now) == NULL);
    CHECK(app.sim.blow_strength > 0.0);
    app_destroy(&app);

    /* EXTINGUISHING: refused while the smoke clears. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, now);
    app_handle_input(&app, INPUT_IGNITE, now);
    app_handle_input(&app, INPUT_EXTINGUISH, now);
    app_handle_input(&app, INPUT_BLOW, now);
    CHECK(message_is(&app, "Wait for the smoke to clear", now));
    CHECK(app.sim.blow_strength == 0.0);
    app_destroy(&app);
}

/** @brief Runs frames for @p seconds, pressing B every half second; returns the births. */
static size_t births_while_blowing(app_t *app, double seconds)
{
    size_t births = 0U;
    int frame;

    for (frame = 0; frame < (int)(seconds * 30.0); ++frame) {
        if (frame % 15 == 0) {
            app_handle_input(app, INPUT_BLOW, NOW);
        }
        app_update(app, 1.0 / 30.0);
        births += drain_spark_sounds(app);
    }
    return births;
}

/** @brief Discards the birth events queued so far, so the next count starts clean. */
/**
 * @brief Empties the sound queue and counts the spark sounds (soft and loud) it held.
 *
 * app_update() turns every spark birth into a queued sound, so the births are counted here.
 * Other sounds are discarded.
 */
static size_t drain_spark_sounds(app_t *app)
{
    sound_event_t sound;
    size_t births = 0U;

    while (sound_queue_pop(&app->sounds, &sound)) {
        if (sound.id == SOUND_EVENT_SPARK || sound.id == SOUND_EVENT_SPARK_LOUD) {
            ++births;
        }
    }
    return births;
}

static void drain_sparks(app_t *app)
{
    (void)drain_spark_sounds(app);
}

/* ---------------------------------------------------------------------------
 * Copper salt: the flame colour cycle (red, blue, green, red)
 * ------------------------------------------------------------------------- */

/** @brief Runs frames of @p dt seconds until the state is @p wanted; false after @p limit frames. */
static bool run_until_state(app_t *app, fire_state_t wanted, double dt, int limit)
{
    int frame;

    for (frame = 0; frame < limit && app->sim.state != wanted; ++frame) {
        app_update(app, dt);
    }
    return app->sim.state == wanted;
}

/** @brief Runs @p frames updates of @p dt seconds. */
static void update_n_times(app_t *app, int frames, double dt)
{
    int frame;

    for (frame = 0; frame < frames; ++frame) {
        app_update(app, dt);
    }
}

/** @brief A burning fire with one log. */
static void light_one_log(app_t *app)
{
    app_handle_input(app, INPUT_ADD_LOG, NOW);
    app_handle_input(app, INPUT_IGNITE, NOW);
}

/** @brief Runs frames until a colour change started now has completed (see FIRE_TINT_SECONDS). */
static void finish_colour_change(app_t *app)
{
    update_n_times(app, (int)(FIRE_TINT_SECONDS * 60.0) + 5, 1.0 / 60.0);
}

static void test_flame_colour_messages(void)
{
    app_t app;
    double now = NOW;

    /* OFF: nothing to colour. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_COPPER, now);
    CHECK(message_is(&app, "Light the fire first", now));
    CHECK(app.flame.from == FLAME_RED && app.flame.to == FLAME_RED);
    app_handle_input(&app, INPUT_ADD_LOG, now); /* logs loaded but not lit: still refused */
    app_handle_input(&app, INPUT_COPPER, now);
    CHECK(app.flame.to == FLAME_RED);
    app_destroy(&app);

    /* BURNING: the cycle red, blue, green, red. A press during a change is refused. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    light_one_log(&app);
    app_handle_input(&app, INPUT_COPPER, now);
    CHECK(app.flame.from == FLAME_RED && app.flame.to == FLAME_BLUE);
    CHECK(message_is(&app, "The flames turn blue", now));
    ui_message_clear(&app.message);
    app_handle_input(&app, INPUT_COPPER, now);
    CHECK(app.flame.from == FLAME_RED && app.flame.to == FLAME_BLUE);
    CHECK(message_is(&app, "Wait for the flames to change colour", now));

    finish_colour_change(&app);
    CHECK(app.flame.from == FLAME_BLUE && app.flame.to == FLAME_BLUE);
    app_handle_input(&app, INPUT_COPPER, now);
    CHECK(app.flame.from == FLAME_BLUE && app.flame.to == FLAME_GREEN);
    CHECK(message_is(&app, "The flames turn green", now));

    finish_colour_change(&app);
    CHECK(app.flame.from == FLAME_GREEN && app.flame.to == FLAME_GREEN);
    app_handle_input(&app, INPUT_COPPER, now);
    CHECK(app.flame.from == FLAME_GREEN && app.flame.to == FLAME_RED);
    CHECK(message_is(&app, "The flames turn red", now));

    finish_colour_change(&app);
    CHECK(app.flame.from == FLAME_RED && app.flame.to == FLAME_RED && app.flame.progress == 0.0);
    app_destroy(&app);

    /* DYING and EMBERS are still burning: accepted. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    light_one_log(&app);
    app.sim.state = FIRE_STATE_DYING;
    app.sim.state_timer = FIRE_DYING_SECONDS;
    app_handle_input(&app, INPUT_COPPER, now);
    CHECK(app.flame.to == FLAME_BLUE);
    app_destroy(&app);

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    light_one_log(&app);
    app.sim.state = FIRE_STATE_EMBERS;
    app.sim.state_timer = FIRE_EMBERS_SECONDS;
    app_handle_input(&app, INPUT_COPPER, now);
    CHECK(app.flame.to == FLAME_BLUE);
    app_destroy(&app);

    /* EXTINGUISHING: refused while the smoke clears. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    light_one_log(&app);
    app_handle_input(&app, INPUT_EXTINGUISH, now);
    app_handle_input(&app, INPUT_COPPER, now);
    CHECK(message_is(&app, "Wait for the smoke to clear", now));
    CHECK(app.flame.from == FLAME_RED && app.flame.to == FLAME_RED);
    app_destroy(&app);

    app_handle_input(NULL, INPUT_COPPER, now); /* a NULL app is ignored */
}

static void test_flames_change_gradually(void)
{
    app_t app;
    double previous = 0.0;
    int frame;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    light_one_log(&app);

    /* Without a press the flames stay red. */
    update_n_times(&app, 120, 1.0 / 60.0);
    CHECK(app.flame.from == FLAME_RED && app.flame.progress == 0.0);

    app_handle_input(&app, INPUT_COPPER, NOW);
    CHECK(app.flame.progress == 0.0); /* the change starts with the next frames */

    /* Bad time steps do not move it. */
    app_update(&app, NAN);
    app_update(&app, -1.0);
    app_update(&app, 0.0);
    CHECK(app.flame.progress == 0.0);

    /* Half of the time: about half way, and never going back. */
    for (frame = 0; frame < (int)(FIRE_TINT_SECONDS / 2.0 * 60.0); ++frame) {
        app_update(&app, 1.0 / 60.0);
        CHECK(app.flame.progress >= previous);
        previous = app.flame.progress;
    }
    CHECK(app.flame.progress > 0.45 && app.flame.progress < 0.55);

    /* The whole time: the change completes, and the new colour is the one at rest. */
    update_n_times(&app, (int)(FIRE_TINT_SECONDS * 60.0), 1.0 / 60.0);
    CHECK(app.flame.from == FLAME_BLUE && app.flame.to == FLAME_BLUE && app.flame.progress == 0.0);
    update_n_times(&app, 60, 1.0 / 60.0);
    CHECK(app.flame.from == FLAME_BLUE && app.flame.progress == 0.0);
    app_destroy(&app);
}

static void test_change_uses_the_clamped_frame_time(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    light_one_log(&app);
    app_handle_input(&app, INPUT_COPPER, NOW);
    app_update(&app, 1e9); /* a suspended window: one frame of FIRE_MAX_FRAME_SECONDS only */
    CHECK(app.flame.progress > 0.0);
    CHECK(app.flame.progress <= FIRE_MAX_FRAME_SECONDS / FIRE_TINT_SECONDS + 1e-9);
    app_update(&app, INFINITY);
    CHECK(app.flame.progress <= 2.0 * FIRE_MAX_FRAME_SECONDS / FIRE_TINT_SECONDS + 1e-9);
    app_destroy(&app);
}

static void test_colour_lasts_until_the_fire_is_out(void)
{
    app_t app;

    /* Fast mode: one frame of 1/30 s is one simulated second. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 30.0, TEST_SEED));
    light_one_log(&app);
    app_handle_input(&app, INPUT_COPPER, NOW);
    update_n_times(&app, (int)(FIRE_TINT_SECONDS * 30.0) + 5, 1.0 / 30.0);
    CHECK(app.sim.state == FIRE_STATE_BURNING);
    CHECK(app.flame.from == FLAME_BLUE && app.flame.to == FLAME_BLUE);

    CHECK(run_until_state(&app, FIRE_STATE_DYING, 1.0 / 30.0, 2000));
    CHECK(app.flame.from == FLAME_BLUE);
    CHECK(run_until_state(&app, FIRE_STATE_EMBERS, 1.0 / 30.0, 2000));
    CHECK(app.flame.from == FLAME_BLUE);
    CHECK(run_until_state(&app, FIRE_STATE_OFF, 1.0 / 30.0, 2000));
    CHECK(app.flame.from == FLAME_RED && app.flame.to == FLAME_RED && app.flame.progress == 0.0);

    /* A new fire starts red, and the colour can be changed again. */
    light_one_log(&app);
    app_update(&app, 1.0 / 60.0);
    CHECK(app.sim.state == FIRE_STATE_BURNING && app.flame.from == FLAME_RED);
    app_handle_input(&app, INPUT_COPPER, NOW);
    CHECK(app.flame.to == FLAME_BLUE);
    app_destroy(&app);
}

static void test_colour_survives_the_smoke(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 30.0, TEST_SEED));
    light_one_log(&app);
    app_handle_input(&app, INPUT_COPPER, NOW);
    update_n_times(&app, (int)(FIRE_TINT_SECONDS * 30.0) + 5, 1.0 / 30.0);
    app_handle_input(&app, INPUT_EXTINGUISH, NOW);
    CHECK(app.sim.state == FIRE_STATE_EXTINGUISHING);

    /* The flames fade out still blue: no jump back to red while the smoke rises.
     * 20 frames at time scale 30 are 20 simulated seconds, inside FIRE_SMOKE_SECONDS. */
    update_n_times(&app, 20, 1.0 / 30.0);
    CHECK(app.sim.state == FIRE_STATE_EXTINGUISHING);
    CHECK(app.flame.from == FLAME_BLUE && app.flame.to == FLAME_BLUE);
    CHECK(run_until_state(&app, FIRE_STATE_OFF, 1.0 / 30.0, 2000));
    CHECK(app.flame.from == FLAME_RED && app.flame.progress == 0.0);
    app_destroy(&app);
}

static void test_colour_follows_the_fire_through_a_resize(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    light_one_log(&app);
    app_handle_input(&app, INPUT_COPPER, NOW);
    update_n_times(&app, 180, 1.0 / 60.0); /* 3 s of the 4 s change */
    CHECK(app.flame.from == FLAME_RED && app.flame.to == FLAME_BLUE && app.flame.progress > 0.7);
    CHECK(app_resize(&app, 100, 30));
    CHECK(app.flame.from == FLAME_RED && app.flame.to == FLAME_BLUE && app.flame.progress > 0.7);
    app_destroy(&app);
}

static void test_blow_increases_sparks(void)
{
    app_t app;
    int frame;

    /* One log: a few sparks anyway; blowing on the fire adds more. */
    {
        size_t calm;
        size_t blown;

        CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
        app_handle_input(&app, INPUT_ADD_LOG, NOW);
        app_handle_input(&app, INPUT_IGNITE, NOW);
        calm = births_while_running(&app, 5.0);
        app_destroy(&app);

        CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
        app_handle_input(&app, INPUT_ADD_LOG, NOW);
        app_handle_input(&app, INPUT_IGNITE, NOW);
        blown = births_while_blowing(&app, 5.0);
        app_destroy(&app);

        CHECK(calm > 0U);
        CHECK(blown > calm);
    }

    /* DYING and EMBERS: no sparks without a blow, some with it. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    for (frame = 0; app.sim.state != FIRE_STATE_DYING && frame < 30 * 600; ++frame) {
        app_update(&app, 1.0 / 30.0);
        drain_sparks(&app);
    }
    CHECK(app.sim.state == FIRE_STATE_DYING);
    CHECK(births_while_running(&app, 5.0) == 0U);
    CHECK(births_while_blowing(&app, 10.0) > 0U);
    for (frame = 0; app.sim.state != FIRE_STATE_EMBERS && frame < 30 * 300; ++frame) {
        app_update(&app, 1.0 / 30.0);
        drain_sparks(&app); /* the blow of DYING must not count as EMBERS sparks */
    }
    CHECK(app.sim.state == FIRE_STATE_EMBERS);
    CHECK(births_while_blowing(&app, 10.0) > 0U);
    app_destroy(&app);
}

static void test_resize_clears_sparks(void)
{
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    (void)births_while_running(&app, 5.0);
    CHECK(app_resize(&app, 60, 20));
    CHECK(app.sparks.count == 0U);
    app_destroy(&app);
}

/* ---------------------------------------------------------------------------
 * Sound events
 * ------------------------------------------------------------------------- */

/**
 * @brief Pops every queued sound and checks that they are exactly @p expected, in order.
 *
 * Spark sounds are excluded from the comparison: their number depends on the simulation, so
 * the caller drains them with drain_spark_sounds() when needed.
 */
static bool sounds_are(app_t *app, const sound_event_id_t *expected, size_t count)
{
    sound_event_t sound;
    size_t i = 0U;
    bool same = true;

    while (sound_queue_pop(&app->sounds, &sound)) {
        if (sound.id == SOUND_EVENT_SPARK || sound.id == SOUND_EVENT_SPARK_LOUD) {
            continue;
        }
        if (i >= count || sound.id != expected[i]) {
            same = false;
        }
        ++i;
    }
    return same && i == count;
}

/** @brief Discards every queued sound. */
static void drain_sounds(app_t *app)
{
    sound_event_t sound;

    while (sound_queue_pop(&app->sounds, &sound)) {
        ; /* nothing: the sounds are only removed */
    }
}

static void test_sound_events_on_successful_actions(void)
{
    static const sound_event_id_t log_ignite_out[] = {SOUND_EVENT_ADD_LOG, SOUND_EVENT_ADD_LOG, SOUND_EVENT_IGNITE,
                                                      SOUND_EVENT_EXTINGUISH};
    static const sound_event_id_t copper_blow[] = {SOUND_EVENT_ADD_LOG, SOUND_EVENT_IGNITE, SOUND_EVENT_COPPER,
                                                  SOUND_EVENT_BLOW};
    app_t app;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    app_handle_input(&app, INPUT_EXTINGUISH, NOW);
    CHECK(sounds_are(&app, log_ignite_out, sizeof(log_ignite_out) / sizeof(log_ignite_out[0])));
    app_destroy(&app);

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    app_handle_input(&app, INPUT_COPPER, NOW);
    app_handle_input(&app, INPUT_BLOW, NOW);
    CHECK(sounds_are(&app, copper_blow, sizeof(copper_blow) / sizeof(copper_blow[0])));
    app_destroy(&app);
}

static void test_no_sound_on_refused_actions(void)
{
    app_t app;
    size_t i;

    /* Fresh fire, OFF: nothing to ignite, extinguish, blow or salt. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_IGNITE, NOW);
    app_handle_input(&app, INPUT_EXTINGUISH, NOW);
    app_handle_input(&app, INPUT_BLOW, NOW);
    app_handle_input(&app, INPUT_COPPER, NOW);
    CHECK(app.sounds.count == 0U);
    app_destroy(&app);

    /* Full fireplace: the fourth log is refused, so it makes no sound. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    for (i = 0; i < FIRE_MAX_LOGS; ++i) {
        app_handle_input(&app, INPUT_ADD_LOG, NOW);
    }
    CHECK(app.sounds.count == FIRE_MAX_LOGS);
    drain_sounds(&app);
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    CHECK(app.sounds.count == 0U);
    app_destroy(&app);

    /* Second copper salt press during the change: refused, no second sound. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    app_handle_input(&app, INPUT_COPPER, NOW);
    app_handle_input(&app, INPUT_COPPER, NOW);
    CHECK(app.sounds.count == 3U); /* add, ignite and one copper */
    app_destroy(&app);

    /* Smoke clearing: refused add, ignite and blow make no sound. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    app_handle_input(&app, INPUT_EXTINGUISH, NOW);
    drain_sounds(&app);
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    app_handle_input(&app, INPUT_BLOW, NOW);
    CHECK(app.sounds.count == 0U);
    app_destroy(&app);
}

static void test_spark_births_become_sounds(void)
{
    app_t app;
    size_t soft = 0U;
    size_t loud = 0U;
    bool left = false;
    bool right = false;
    sound_event_t sound;
    int frame;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    for (frame = 0; frame < 30 * 10; ++frame) {
        app_update(&app, 1.0 / 30.0);
        while (sound_queue_pop(&app.sounds, &sound)) {
            if (sound.id == SOUND_EVENT_SPARK) {
                ++soft;
            } else if (sound.id == SOUND_EVENT_SPARK_LOUD) {
                ++loud;
            } else {
                continue;
            }
            CHECK(sound.pan >= -FIRE_AUDIO_PAN_LIMIT - 1e-6f && sound.pan <= FIRE_AUDIO_PAN_LIMIT + 1e-6f);
            left = left || sound.pan < -0.1f;
            right = right || sound.pan > 0.1f;
        }
    }
    /* Three logs: about 50 percent loud, so both kinds appear; the births themselves are not kept. */
    CHECK(soft > 0U);
    CHECK(loud > 0U);
    CHECK(left && right); /* the pan follows the column: births on both sides */
    CHECK(app.sparks.events_dropped == 0U);
    CHECK(app.sparks.event_count == 0U);
    app_destroy(&app);
}

static void test_sound_queue_is_bounded_without_a_backend(void)
{
    app_t app;

    /* Nobody drains the queue (no audio): it stays bounded and counts what it drops. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    run_frames(&app, 20.0, 1.0 / 30.0);
    CHECK(app.sounds.count == SOUND_EVENT_QUEUE_CAP);
    CHECK(app.sounds.dropped > 0U);
    CHECK(app.sparks.event_count == 0U);
    app_destroy(&app);
}

/** @brief Crackle target of the frame: the loop level of app_sound_mix(). */
static float crackle_target(const app_t *app)
{
    const sound_mix_t mix = app_sound_mix(app);

    return mix.volume[SOUND_LOOP_FIRE];
}

static void test_mute_silences_the_sound(void)
{
    app_t app;
    sound_event_t sound;

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    drain_sounds(&app);
    CHECK(crackle_target(&app) > 0.0f);

    app_handle_input(&app, INPUT_MUTE, NOW);
    CHECK(app.sound_muted);
    CHECK(message_is(&app, "Sound muted", NOW));
    CHECK(crackle_target(&app) == 0.0f); /* the crackle fades out */
    app_handle_input(&app, INPUT_EXTINGUISH, NOW);              /* the splash is not queued */
    app_handle_input(&app, INPUT_BLOW, NOW);
    CHECK(app.sounds.count == 0U);
    CHECK(!sound_queue_pop(&app.sounds, &sound));
    app_destroy(&app);

    /* Unmuting brings the sounds and the crackle back. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_MUTE, NOW);
    app_handle_input(&app, INPUT_MUTE, NOW);
    CHECK(!app.sound_muted);
    CHECK(message_is(&app, "Sound on", NOW));
    app_handle_input(&app, INPUT_IGNITE, NOW);
    CHECK(app.sounds.count == 2U); /* add and ignite */
    CHECK(crackle_target(&app) > 0.0f); /* lit again: the crackle is back */
    app_destroy(&app);

    CHECK(crackle_target(NULL) == 0.0f);
}

static void test_quit_splash_only_while_the_fire_is_alive(void)
{
    app_t app;

    CHECK(!app_wants_quit_splash(NULL));

    /* OFF: the water was never thrown here. */
    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    CHECK(!app_wants_quit_splash(&app));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    CHECK(app_wants_quit_splash(&app)); /* BURNING */
    app_handle_input(&app, INPUT_MUTE, NOW);
    CHECK(!app_wants_quit_splash(&app)); /* muted */
    app_handle_input(&app, INPUT_MUTE, NOW);
    app_handle_input(&app, INPUT_EXTINGUISH, NOW);
    CHECK(!app_wants_quit_splash(&app)); /* EXTINGUISHING: the water is already on the fire */
    app_destroy(&app);

    CHECK(app_init(&app, TERM_COLUMNS, TERM_LINES, 1.0, TEST_SEED));
    app_handle_input(&app, INPUT_ADD_LOG, NOW);
    app_handle_input(&app, INPUT_IGNITE, NOW);
    CHECK(run_until_state(&app, FIRE_STATE_DYING, 1.0 / 30.0, 30 * 600));
    CHECK(app_wants_quit_splash(&app)); /* DYING */
    CHECK(run_until_state(&app, FIRE_STATE_EMBERS, 1.0 / 30.0, 30 * 300));
    CHECK(app_wants_quit_splash(&app)); /* EMBERS */
    app_destroy(&app);
}

int main(void)
{
    test_key_mapping();
    test_unbound_keys();
    test_init_uses_layout();
    test_init_too_small_uses_minimum_grid();
    test_init_failure_leaves_safe_context();
    test_adding_logs_and_the_fourth_is_refused();
    test_ignite_without_logs();
    test_ignite_and_second_ignite();
    test_extinguish_from_off_is_refused();
    test_extinguish_then_smoke_rules();
    test_adding_a_log_to_dying_relights();
    test_help_toggles_and_quit();
    test_status_bar_hides_after_five_seconds();
    test_status_key_while_shown_is_ignored();
    test_status_key_shows_the_bar_for_five_seconds();
    test_message_shows_the_bar();
    test_status_bar_pinned();
    test_status_bar_keeps_the_fire();
    test_null_arguments_are_ignored();
    test_update_clamps_long_frames();
    test_resize_keeps_fire();
    test_message_expires();
    test_sparks_by_log_count();
    test_flame_colour_messages();
    test_flames_change_gradually();
    test_change_uses_the_clamped_frame_time();
    test_colour_lasts_until_the_fire_is_out();
    test_colour_survives_the_smoke();
    test_colour_follows_the_fire_through_a_resize();
    test_sparks_stop_when_the_fire_is_put_out();
    test_resize_clears_sparks();
    test_blow_messages();
    test_blow_increases_sparks();
    test_app_is_idle_when_the_fire_is_out();
    test_app_is_not_idle_while_the_fire_lives();
    test_app_is_not_idle_while_smoke_rises();
    test_sound_events_on_successful_actions();
    test_no_sound_on_refused_actions();
    test_spark_births_become_sounds();
    test_sound_queue_is_bounded_without_a_backend();
    test_mute_silences_the_sound();
    test_quit_splash_only_while_the_fire_is_alive();

    printf("test_app: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
