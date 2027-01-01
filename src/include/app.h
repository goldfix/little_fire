/**
 * @file app.h
 * @brief Application state: simulation, UI model and the rules behind each command.
 *
 * The app layer connects input, simulation and UI without any curses call, so the
 * command rules (wording of messages, what each key does in each state) are unit-tested.
 */

#ifndef LITTLE_FIRE_APP_H
#define LITTLE_FIRE_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "fire_sim.h"
#include "input.h"
#include "palette.h"
#include "sound_event.h"
#include "spark.h"
#include "ui.h"

/**
 * @brief Whole application state. Owns the simulation's heat buffer.
 */
typedef struct {
    fire_sim_t sim;           /**< Campfire simulation. */
    spark_system_t sparks;    /**< Sparks flying from the flames (drawn over the grid). */
    ui_layout_t layout;       /**< Current terminal layout. */
    ui_message_t message;     /**< Transient status message. */
    bool help_visible;        /**< true while the help overlay is shown. */
    bool status_visible;      /**< true while the status bar is shown (INPUT_TOGGLE_STATUS, or the start). */
    double status_left;       /**< Real seconds the status bar stays on screen; counts down in app_update(). */
    bool status_pinned;       /**< true: the bar never hides (--stats: its figures are in the bar). Set by the caller. */
    bool quit_requested;      /**< Set by INPUT_QUIT; the main loop exits when it is true. */
    flame_mix_t flame;        /**< Flame colour: the colour now and the change in progress (key C); red for a new fire. */
    sound_queue_t sounds;     /**< One-shot sounds waiting for the audio backend (drained each frame by the caller). */
    uint32_t sound_rng;       /**< xorshift32 state of the spark sound choice (sound_spark_event()). */
    bool sound_muted;         /**< true after INPUT_MUTE: no sound event is queued and the crackle is silent. */
} app_t;

/**
 * @brief Initializes the application for a terminal of the given size.
 *
 * On failure the context is left zeroed and app_destroy() remains safe to call.
 *
 * @param app        Context to initialize. Must not be NULL.
 * @param columns    Terminal width (COLS).
 * @param lines      Terminal height (LINES).
 * @param time_scale Simulated seconds per real second (1.0 or FIRE_FAST_TIME_SCALE).
 * @param seed       PRNG seed for the simulation.
 * @return true on success.
 */
bool app_init(app_t *app, int columns, int lines, double time_scale, uint32_t seed);

/** @brief Releases the simulation. Safe to call on a zeroed context. */
void app_destroy(app_t *app);

/**
 * @brief Adapts the simulation to a new terminal size.
 *
 * Keeps the fire state, timers and logs (specification section 6.3, Dynamic Resize).
 * @return false if the simulation could not be resized.
 */
bool app_resize(app_t *app, int columns, int lines);

/**
 * @brief Applies one command and sets the status message when the command is refused.
 * @param now Real time in seconds (monotonic clock) used for message expiry.
 */
void app_handle_input(app_t *app, input_event_t event, double now);

/**
 * @brief Advances the simulation by one real frame.
 *
 * @param real_delta Real seconds since the previous frame. Values above
 *                   FIRE_MAX_FRAME_SECONDS are clamped, so a suspended window does not
 *                   burn all the logs at once. Negative values and NaN count as zero.
 */
void app_update(app_t *app, double real_delta);

/**
 * @brief True when the screen would not change: the fire is out, no spark flies, no status
 *        message is shown and no heat is left to draw.
 *
 * The render loop uses it to skip frames while idle. A NULL @p app is not idle.
 *
 * @param now Real time in seconds, used for message expiry.
 */
bool app_is_idle(const app_t *app, double now);

/**
 * @brief Target sound levels for this frame: the simulation's mix, or silence while muted.
 * @param app May be NULL (silence).
 */
sound_mix_t app_sound_mix(const app_t *app);

/**
 * @brief true if Q or ESC should play the splash: the fire was alive (BURNING, DYING or EMBERS)
 *        and the sound is not muted. An OFF or EXTINGUISHING fire has already had its water.
 * @param app May be NULL (false).
 */
bool app_wants_quit_splash(const app_t *app);


#endif /* LITTLE_FIRE_APP_H */
