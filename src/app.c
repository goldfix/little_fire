/**
 * @file app.c
 * @brief Command rules and application lifecycle (no curses).
 */

#include "app.h"

#include <stddef.h>
#include <string.h>

#include "config.h"
#include "palette.h"
#include "sound_event.h"

/* The message is drawn in the status bar, so a message brings the bar back for UI_STATUS_SECONDS
   (the count restarts if the bar is already shown). */
static void show(app_t *app, const char *text, double now)
{
    ui_message_show(&app->message, text, now);
    app->status_visible = true;
    app->status_left = UI_STATUS_SECONDS;
}

/** @brief Queues a one-shot sound, unless the sound is muted. */
static void emit_sound(app_t *app, sound_event_id_t id, float pan)
{
    if (!app->sound_muted) {
        sound_queue_push(&app->sounds, id, 1.0f, pan);
    }
}

static void handle_status(app_t *app)
{
    /* Shown: the key does nothing, so the count of the five seconds is not restarted. */
    if (!app->status_visible) {
        app->status_visible = true;
        app->status_left = UI_STATUS_SECONDS;
    }
}

static void handle_mute(app_t *app, double now)
{
    app->sound_muted = !app->sound_muted;
    show(app, app->sound_muted ? "Sound muted" : "Sound on", now);
}

static void handle_add_log(app_t *app, double now)
{
    if (app->sim.state == FIRE_STATE_EXTINGUISHING) {
        show(app, "Wait for the smoke to clear", now);
        return;
    }
    if (app->sim.log_count >= FIRE_MAX_LOGS) {
        show(app, "The fireplace is full", now);
        return;
    }
    if (fire_sim_add_log(&app->sim)) {
        emit_sound(app, SOUND_EVENT_ADD_LOG, 0.0f);
    }
}

static void handle_ignite(app_t *app, double now)
{
    if (app->sim.state == FIRE_STATE_OFF) {
        if (app->sim.log_count == 0U) {
            show(app, "Add a log first", now);
        } else if (fire_sim_ignite(&app->sim)) {
            emit_sound(app, SOUND_EVENT_IGNITE, 0.0f);
        }
        return;
    }
    if (app->sim.state == FIRE_STATE_EXTINGUISHING) {
        show(app, "Wait for the smoke to clear", now);
    } else {
        show(app, "The fire is already lit", now);
    }
}

static void handle_extinguish(app_t *app, double now)
{
    if (fire_sim_extinguish(&app->sim)) {
        emit_sound(app, SOUND_EVENT_EXTINGUISH, 0.0f);
    } else {
        show(app, "Nothing to extinguish", now);
    }
}

static void handle_blow(app_t *app, double now)
{
    if (fire_sim_blow(&app->sim)) {
        emit_sound(app, SOUND_EVENT_BLOW, 0.0f);
        return; /* the reaction is visible at once: no message */
    }
    if (app->sim.state == FIRE_STATE_OFF) {
        show(app, "Nothing to blow on", now);
    } else if (app->sim.state == FIRE_STATE_EXTINGUISHING) {
        show(app, "Wait for the smoke to clear", now);
    }
}

/** @brief The next flame colour in the cycle red, blue, green, red. */
static flame_color_t next_flame_color(flame_color_t color)
{
    return (flame_color_t)(((int)color + 1) % (int)FLAME_COLOR_COUNT);
}

/** @brief Status message for a change of the flames to @p color. */
static const char *flame_message(flame_color_t color)
{
    switch (color) {
    case FLAME_BLUE:
        return "The flames turn blue";
    case FLAME_GREEN:
        return "The flames turn green";
    case FLAME_RED:
    default:
        return "The flames turn red";
    }
}

/** @brief Key C: starts the change to the next flame colour (red, blue, green, red). */
static void handle_flame_colour(app_t *app, double now)
{
    switch (app->sim.state) {
    case FIRE_STATE_OFF:
        show(app, "Light the fire first", now);
        break;
    case FIRE_STATE_EXTINGUISHING:
        show(app, "Wait for the smoke to clear", now);
        break;
    default:
        if (app->flame.from != app->flame.to) { /* the previous change is still running */
            show(app, "Wait for the flames to change colour", now);
        } else {
            app->flame.to = next_flame_color(app->flame.from);
            app->flame.progress = 0.0;
            emit_sound(app, SOUND_EVENT_COPPER, 0.0f);
            show(app, flame_message(app->flame.to), now);
        }
        break;
    }
}

/**
 * @brief Spark births per real second for the state the frame starts in.
 *
 * A blow adds to the base rate: BURNING keeps the log rate, DYING and EMBERS start from zero.
 */
static double spark_rate(const fire_sim_t *sim)
{
    const double blow = sim->blow_strength;

    switch (sim->state) {
    case FIRE_STATE_BURNING:
        return spark_rate_for_logs(sim->log_count) + blow * FIRE_SPARK_BLOW_BONUS_BURNING;
    case FIRE_STATE_DYING:
        return blow * FIRE_SPARK_BLOW_BONUS_DYING;
    case FIRE_STATE_EMBERS:
        return blow * FIRE_SPARK_BLOW_BONUS_EMBERS;
    case FIRE_STATE_OFF:
    case FIRE_STATE_EXTINGUISHING:
    default:
        return 0.0;
    }
}

bool app_init(app_t *app, int columns, int lines, double time_scale, uint32_t seed)
{
    ui_layout_t layout;

    if (app == NULL) {
        return false;
    }
    memset(app, 0, sizeof(*app));
    app->status_visible = true;
    app->status_left = UI_STATUS_SECONDS;
    sound_queue_init(&app->sounds);
    app->sound_rng = seed;
    layout = ui_compute_layout(columns, lines);
    if (!fire_sim_init(&app->sim, layout.sim_width, layout.sim_height, time_scale, seed)) {
        return false;
    }
    app->layout = layout;
    ui_message_clear(&app->message);
    spark_init(&app->sparks, seed);
    return true;
}

void app_destroy(app_t *app)
{
    if (app != NULL) {
        fire_sim_destroy(&app->sim);
        memset(app, 0, sizeof(*app));
    }
}

bool app_resize(app_t *app, int columns, int lines)
{
    ui_layout_t layout;

    if (app == NULL || app->sim.heat == NULL) {
        return false;
    }
    layout = ui_compute_layout(columns, lines);
    if (!fire_sim_resize(&app->sim, layout.sim_width, layout.sim_height)) {
        return false;
    }
    app->layout = layout;
    spark_clear(&app->sparks); /* old positions may lie outside the new grid */
    return true;
}

void app_handle_input(app_t *app, input_event_t event, double now)
{
    if (app == NULL) {
        return;
    }
    switch (event) {
    case INPUT_ADD_LOG:
        handle_add_log(app, now);
        break;
    case INPUT_IGNITE:
        handle_ignite(app, now);
        break;
    case INPUT_EXTINGUISH:
        handle_extinguish(app, now);
        break;
    case INPUT_BLOW:
        handle_blow(app, now);
        break;
    case INPUT_COPPER:
        handle_flame_colour(app, now);
        break;
    case INPUT_TOGGLE_HELP:
        app->help_visible = !app->help_visible;
        break;
    case INPUT_TOGGLE_STATUS:
        handle_status(app);
        break;
    case INPUT_MUTE:
        handle_mute(app, now);
        break;
    case INPUT_QUIT:
        app->quit_requested = true;
        break;
    case INPUT_NONE:
    default:
        break;
    }
}

sound_mix_t app_sound_mix(const app_t *app)
{
    sound_mix_t silence;

    if (app == NULL || app->sound_muted) {
        silence.volume[SOUND_LOOP_FIRE] = 0.0f;
        return silence;
    }
    return sound_compute_mix(&app->sim);
}

bool app_wants_quit_splash(const app_t *app)
{
    if (app == NULL || app->sound_muted) {
        return false;
    }
    switch (app->sim.state) {
    case FIRE_STATE_BURNING:
    case FIRE_STATE_DYING:
    case FIRE_STATE_EMBERS:
        return true;
    case FIRE_STATE_OFF:
    case FIRE_STATE_EXTINGUISHING:
    default:
        return false;
    }
}

bool app_is_idle(const app_t *app, double now)
{
    if (app == NULL) {
        return false;
    }
    return !app->status_visible && app->sim.state == FIRE_STATE_OFF && app->sparks.count == 0U &&
           ui_message_current(&app->message, now) == NULL && fire_sim_is_cold(&app->sim);
}

/**
 * @brief Turns every spark birth of this frame into a queued sound.
 *
 * The birth events are removed here even when no audio backend runs, so the spark queue never fills up.
 */
static void drain_spark_births(app_t *app)
{
    spark_event_t event;

    while (spark_pop_event(&app->sparks, &event)) {
        const sound_event_id_t id = sound_spark_event(app->sim.log_count, app->sim.blow_strength, &app->sound_rng);
        const float pan = sound_pan_for_column(event.column, app->sim.width);

        emit_sound(app, id, pan);
    }
}

void app_update(app_t *app, double real_delta)
{
    if (app == NULL) {
        return;
    }
    /* The status bar goes off UI_STATUS_SECONDS after it appears. Real time: the clamp below is for the simulation only.
       A NaN step does nothing; an infinite one (a suspended window) ends the count. */
    if (app->status_visible && !app->status_pinned && real_delta > 0.0) {
        app->status_left -= real_delta;
        if (app->status_left <= 0.0) {
            app->status_visible = false;
            app->status_left = 0.0;
        }
    }
    /* Negative and NaN values count as zero inside the update functions; only long pauses need a limit. */
    const double delta = (real_delta > FIRE_MAX_FRAME_SECONDS) ? FIRE_MAX_FRAME_SECONDS : real_delta;
    const spark_grid_t grid = {app->sim.heat, app->sim.width, app->sim.height};
    /* DYING, EMBERS and one log keep the flames low (three to four rows): their sparks launch
       from the low band, because the default band is above the reach of these flames. */
    const bool low_flames = (app->sim.state == FIRE_STATE_DYING || app->sim.state == FIRE_STATE_EMBERS ||
                             (app->sim.state == FIRE_STATE_BURNING && app->sim.log_count == 1U));
    const spark_band_t band = low_flames ? spark_low_band() : spark_default_band();
    const double rate = spark_rate(&app->sim); /* the state the frame starts in */

    fire_sim_update(&app->sim, delta);
    spark_update_band(&app->sparks, &grid, &band, delta, rate);
    drain_spark_births(app);

    if (app->sim.state == FIRE_STATE_OFF) {
        /* The fire is out: the next one starts red again. */
        app->flame.from = FLAME_RED;
        app->flame.to = FLAME_RED;
        app->flame.progress = 0.0;
    } else if (app->flame.from != app->flame.to && delta > 0.0) {
        app->flame.progress += delta / FIRE_TINT_SECONDS;
        if (app->flame.progress >= 1.0) {
            /* The change is complete: the new colour is the one at rest, with no visible step. */
            app->flame.from = app->flame.to;
            app->flame.progress = 0.0;
        }
    }
}
