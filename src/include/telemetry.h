/**
 * @file telemetry.h
 * @brief Frame-timing telemetry for the --stats option (pure, no curses).
 *
 * Frame times are accumulated over RENDER_STATS_WINDOW_SECONDS and published as averages, so
 * the numbers on screen do not jitter from frame to frame.
 */
#ifndef LITTLE_FIRE_TELEMETRY_H
#define LITTLE_FIRE_TELEMETRY_H

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Rolling frame-timing telemetry. Published fields change once per window only.
 */
typedef struct {
    bool enabled;            /**< true when --stats was given: the published fields are meaningful. */
    double fps;              /**< Rendered frames per second over the last window. */
    double update_ms;        /**< Average app_update() time over the last window, in milliseconds. */
    double render_ms;        /**< Average render_frame() time over the last window, in milliseconds. */
    size_t frames;           /**< Frames accumulated in the current window (not yet published). */
    double window_start;     /**< Monotonic time when the current window opened, in seconds. */
    double update_sum_ms;    /**< Sum of update times in the current window, in milliseconds. */
    double render_sum_ms;    /**< Sum of render times in the current window, in milliseconds. */
} telemetry_t;

/**
 * @brief Resets the telemetry. @p enabled selects whether frames are accumulated at all.
 *
 * The first window opens at @p now; every later window opens where the previous one closed.
 *
 * @param now Monotonic time in seconds when the loop starts.
 */
void telemetry_init(telemetry_t *telemetry, bool enabled, double now);

/**
 * @brief Adds one rendered frame. Publishes the averages when the window has elapsed.
 *
 * Negative durations count as zero. Does nothing when telemetry is disabled.
 *
 * @param telemetry       Telemetry state.
 * @param now             Monotonic time at the end of the frame, in seconds.
 * @param update_seconds  Time spent in app_update(), in seconds.
 * @param render_seconds  Time spent in render_frame(), in seconds.
 */
void telemetry_add_frame(telemetry_t *telemetry, double now, double update_seconds, double render_seconds);

#endif /* LITTLE_FIRE_TELEMETRY_H */
