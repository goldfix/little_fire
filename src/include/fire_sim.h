/**
 * @file fire_sim.h
 * @brief Campfire simulation: lifecycle state machine, log management and heat propagation.
 *
 * The simulation has no dependency on curses or on the operating system, so it can be
 * unit-tested in isolation. Time is expressed in simulated seconds: the caller passes the
 * real frame time and the context multiplies it by time_scale.
 */

#ifndef LITTLE_FIRE_FIRE_SIM_H
#define LITTLE_FIRE_FIRE_SIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config.h"

/**
 * @brief Finite state machine states for the campfire lifecycle.
 */
typedef enum {
    FIRE_STATE_OFF = 0,      /**< Unlit; any loaded logs are visible but cold. */
    FIRE_STATE_BURNING,      /**< At least one log burns; flames rise. */
    FIRE_STATE_DYING,        /**< Logs are gone; flames shrink for FIRE_DYING_SECONDS. */
    FIRE_STATE_EMBERS,       /**< Only pulsing embers at the base for FIRE_EMBERS_SECONDS. */
    FIRE_STATE_EXTINGUISHING /**< Water was used; the smoke lasts FIRE_SMOKE_SECONDS. */
} fire_state_t;

/** @brief Wood state of one bed cell: none (the flame base shows), charred (darkening) or full. */
typedef enum {
    FIRE_WOOD_NONE = 0, /**< No wood in this column. */
    FIRE_WOOD_CHARRED,  /**< Charred: dark wood that is about to vanish. */
    FIRE_WOOD_FULL      /**< Full wood. */
} fire_wood_t;

/**
 * @brief Core simulation context (curses-independent).
 *
 * The heat buffer is a flat row-major array: cell (x, y) is heat[y * width + x], with
 * y = 0 at the top and y = height - 1 at the bottom (the wood bed).
 */
typedef struct {
    size_t width;                     /**< Grid width in cells. */
    size_t height;                    /**< Grid height in cells. */
    uint8_t *heat;                    /**< Contiguous heat buffer [width * height], values 0..FIRE_MAX_HEAT. */
    uint8_t *prev_heat;               /**< Heat before the last propagation step [width * height]; used for interpolation. */
    double step_accum;                /**< Real time not yet propagated, in [0, FIRE_SIM_STEP_SECONDS) between calls. */

    fire_state_t state;               /**< Current lifecycle state. */
    double logs[FIRE_MAX_LOGS];       /**< Remaining burn time (simulated seconds) per log slot; slot 0 burns first. */
    size_t log_count;                 /**< Number of loaded logs, 0..FIRE_MAX_LOGS. */
    double wood_total;                /**< Sum of the log burn times at the last addition (seconds): the full wood. */

    double state_timer;               /**< Remaining simulated time in DYING, EMBERS or EXTINGUISHING. */
    uint32_t smoke_bed_heat;          /**< Bed heat when the fire was put out; fades to zero during EXTINGUISHING. */
    double time_scale;                /**< 1.0 normal, FIRE_FAST_TIME_SCALE in --fast mode. */
    double blow_strength;             /**< Current blow intensity in [0.0, 1.0]; fades in real time. */
    int blow_dir;                     /**< Direction of the current blow: -1 (left) or +1 (right). */
    uint32_t rng_state;               /**< Deterministic xorshift32 state; never zero. */
} fire_sim_t;

/**
 * @brief Initializes the simulation and allocates the zeroed heat buffer.
 *
 * Any previous content of the context is discarded without being freed: do not call it on
 * a context that still owns a heat buffer. On failure the context is left zeroed, so
 * fire_sim_destroy() remains safe to call.
 *
 * @param sim        Context to initialize. Must not be NULL.
 * @param width      Grid width in cells; must be greater than zero.
 * @param height     Grid height in cells; must be greater than zero.
 * @param time_scale Simulated seconds per real second; must be finite and greater than zero.
 * @param seed       PRNG seed; zero selects a fixed default.
 * @return true on success, false on invalid arguments or allocation failure.
 */
bool fire_sim_init(fire_sim_t *sim, size_t width, size_t height, double time_scale, uint32_t seed);

/**
 * @brief Frees the heat buffer and resets the context. Safe to call on a zeroed context.
 */
void fire_sim_destroy(fire_sim_t *sim);

/**
 * @brief Resizes the heat buffer while preserving FSM state, timers and logs.
 *
 * The heat buffer is cleared: the flames are rebuilt within a few frames. If the size does
 * not change, nothing happens and the flames are kept. On failure the context is left unchanged.
 *
 * @return true on success, false on an uninitialized context, invalid dimensions or
 *         allocation failure.
 */
bool fire_sim_resize(fire_sim_t *sim, size_t new_width, size_t new_height);

/**
 * @brief Adds a log with a burn time uniformly distributed in [240, 360] seconds.
 *
 * Adding a log during DYING or EMBERS restarts the fire (BURNING) immediately.
 *
 * @return false if the fireplace already holds FIRE_MAX_LOGS logs, or during EXTINGUISHING.
 */
bool fire_sim_add_log(fire_sim_t *sim);

/**
 * @brief Lights the fire with a match. Valid only in OFF with at least one log.
 * @return true if the state changed to BURNING.
 */
bool fire_sim_ignite(fire_sim_t *sim);

/**
 * @brief Blows air onto the fire: the flames grow, brighten, sway and burn the wood faster.
 *
 * Valid in BURNING, DYING and EMBERS. Adds FIRE_BLOW_IMPULSE to blow_strength (clamped to 1.0) and
 * draws a new blow_dir at random. Blowing never lights an unlit or extinguished fire.
 *
 * @param sim Simulation context.
 * @return true if the blow was applied; false in OFF or EXTINGUISHING, or if @p sim is NULL.
 */
bool fire_sim_blow(fire_sim_t *sim);

/**
 * @brief Extinguishes the fire with water. Valid in BURNING, DYING and EMBERS.
 *
 * Removes all logs and starts the smoke state (EXTINGUISHING).
 * @return true if the fire was extinguished.
 */
bool fire_sim_extinguish(fire_sim_t *sim);

/**
 * @brief Tells whether column @p x lies under the log bed (the central band of the grid).
 *
 * The renderer uses this to draw the wood only where the flame base is.
 *
 * @return false if @p x is outside the grid or the context is uninitialized.
 */
bool fire_sim_bed_covers(const fire_sim_t *sim, size_t x);

/**
 * @brief Share of the logs' wood left, in [0.0, 1.0].
 *
 * The sum of the burn times left divided by the sum at the last addition. Every added log refills
 * the wood to 1.0; with no logs it is 0.0. Blowing burns faster, so the wood goes faster too.
 */
double fire_sim_wood_fraction(const fire_sim_t *sim);

/**
 * @brief Wood state of bed column @p x. Columns outside the log bed are FIRE_WOOD_NONE.
 *
 * Each column has a fixed threshold: its wood is full while the share is above the threshold plus
 * FIRE_WOOD_CHAR_BAND, charred inside that band, and gone at or below the threshold.
 */
fire_wood_t fire_sim_wood_at(const fire_sim_t *sim, size_t x);

/**
 * @brief Wood left in bed column @p x, in thousandths: 1000 while it is full, then falling to 0 over
 *        the charred band (FIRE_WOOD_CHAR_BAND) until the column is gone. The renderer lowers the top
 *        of the log with it, so a log burns down instead of vanishing at once.
 *
 * It agrees with fire_sim_wood_at(): 1000 is FIRE_WOOD_FULL, 1 to 999 is FIRE_WOOD_CHARRED, 0 is
 * FIRE_WOOD_NONE (outside the bed too). It never increases while the logs burn.
 */
uint32_t fire_sim_wood_permille(const fire_sim_t *sim, size_t x);

/**
 * @brief Interpolation weight of the current sub-frame, in [0, 256].
 *
 * 0 means the display shows prev_heat, 256 means it shows heat. The weight is the fraction of
 * the current propagation step already elapsed (step_accum / FIRE_SIM_STEP_SECONDS).
 *
 * @return 256 if @p sim is NULL or uninitialized.
 */
uint32_t fire_sim_interp_weight(const fire_sim_t *sim);

/**
 * @brief Blends two heat values with a weight from fire_sim_interp_weight().
 *
 * Pure integer arithmetic, rounded to nearest. Used by the renderer once per frame.
 *
 * @param prev   Heat before the last step.
 * @param curr   Heat after the last step.
 * @param weight Weight in [0, 256]; values above 256 are treated as 256.
 * @return Blended heat, never above FIRE_MAX_HEAT.
 */
uint8_t fire_sim_blend_heat(uint8_t prev, uint8_t curr, uint32_t weight);

/**
 * @brief Interpolated heat to draw at (x, y) in the current sub-frame.
 *
 * @return 0 if @p sim is NULL or uninitialized, or if (x, y) is outside the grid.
 */
uint8_t fire_sim_display_heat(const fire_sim_t *sim, size_t x, size_t y);

/**
 * @brief Rows the view lifts the flames: FIRE_FLAME_RISE_PERCENT of the grid height, rounded, at
 *        most FIRE_FLAME_RISE_MAX_ROWS.
 *
 * @return 0 if @p sim is NULL or empty.
 */
size_t fire_sim_view_rise(const fire_sim_t *sim);

/**
 * @brief Heat drawn at column @p x on display row @p display_row, for the sub-frame @p weight.
 *
 * The view stretches the grid upwards by fire_sim_view_rise() rows, the base row staying put, and
 * blends the two simulation rows around each display row (no repeated rows). The heat is also
 * interpolated in time between the last two steps, like fire_sim_blend_heat(). Pure view mapping;
 * the simulation itself is not changed.
 *
 * @param weight Sub-frame weight, 0 to 256 (see fire_sim_interp_weight()).
 * @return 0 if @p sim is NULL or uninitialized or if (x, display_row) is outside the grid.
 */
uint8_t fire_sim_view_heat(const fire_sim_t *sim, size_t x, size_t display_row, uint32_t weight);

/**
 * @brief Display row of simulation row @p sim_row (rounded): where the view draws that row.
 *
 * @return false if @p sim_row is outside the grid or lies above the view (cut off).
 */
bool fire_sim_view_display_row(const fire_sim_t *sim, size_t sim_row, size_t *display_row);
bool fire_sim_view_display_row(const fire_sim_t *sim, size_t sim_row, size_t *display_row);

/**
 * @brief True when no heat is left in either buffer (nothing to draw).
 *
 * @return false if @p sim is NULL or uninitialized.
 */
bool fire_sim_is_cold(const fire_sim_t *sim);

/**
 * @brief Advances timers, FSM transitions, blow decay and the heat propagation.
 *
 * Timers and the blow advance by the scaled (or real) time at once. Heat propagation runs on a
 * fixed FIRE_SIM_HZ step: real time accumulates in step_accum, and each full step copies heat
 * to prev_heat and propagates. At most FIRE_SIM_MAX_STEPS_PER_FRAME steps run per call; a larger
 * backlog is dropped. time_scale does not change the number of steps.
 *
 * @param sim        Context. Ignored if NULL or not initialized.
 * @param delta_time Real time elapsed since the previous call, in seconds. Negative values count as zero.
 */
void fire_sim_update(fire_sim_t *sim, double delta_time);

#endif /* LITTLE_FIRE_FIRE_SIM_H */
