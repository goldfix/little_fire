/**
 * @file platform.h
 * @brief Cross-platform abstraction: monotonic clock and sleep.
 *
 * Platform-specific code lives only in this module and in the render/input modules.
 * The curses header is selected in curses_compat.h, kept apart so that this module
 * does not pull PDCurses into unit tests.
 */

#ifndef LITTLE_FIRE_PLATFORM_H
#define LITTLE_FIRE_PLATFORM_H

/**
 * @brief Returns a monotonic timestamp in seconds.
 *
 * The value is not related to the wall clock and is immune to system clock
 * adjustments. Only differences between two calls are meaningful.
 *
 * @return Seconds since an unspecified fixed point in the past, or 0.0 if the clock fails.
 */
double platform_monotonic_seconds(void);

/**
 * @brief Suspends the calling thread for at least the given duration.
 *
 * On Windows it uses a high-resolution timer, so the real duration stays within about
 * 1 ms of the request (plain Sleep() rounds up to the 15.6 ms system tick).
 *
 * @param milliseconds Duration to sleep, in milliseconds.
 */
void platform_sleep_ms(unsigned int milliseconds);

#endif /* LITTLE_FIRE_PLATFORM_H */
