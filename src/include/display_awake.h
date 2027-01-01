/**
 * @file display_awake.h
 * @brief Keeps the display on, and so the screen saver off, while the program runs.
 *
 * Windows: SetThreadExecutionState() with ES_DISPLAY_REQUIRED. The state belongs to the
 * calling thread, so acquire and release must run on the same thread (the main thread).
 * macOS: an IOPM assertion of type NoDisplaySleep (the same effect as caffeinate -d).
 * Other systems: not supported; the calls do nothing and report false.
 *
 * The display stays on for as long as the lock is held: this also means the monitor does
 * not go to standby. The operating system drops the lock when the process exits, but the
 * program releases it at once.
 */

#ifndef LITTLE_FIRE_DISPLAY_AWAKE_H
#define LITTLE_FIRE_DISPLAY_AWAKE_H

#include <stdbool.h>
#include <stdint.h>

/** @brief State of one keep-awake lock. Initialise it as {0U, false} before the first use. */
typedef struct display_awake {
    uint32_t handle; /**< macOS assertion id; unused on the other systems. */
    bool held;       /**< True while the display is kept on. */
} display_awake_t;

/**
 * @brief Tells whether this system can keep the display on.
 *
 * @return true on Windows and macOS, false elsewhere.
 */
bool display_awake_supported(void);

/**
 * @brief Keeps the display on until display_awake_release() is called.
 *
 * Calling it on a lock that is already held does nothing and returns true.
 *
 * @param lock Lock to acquire; NULL is refused.
 * @return true if the lock is held after the call, false if the system refused it or is not supported.
 *         A false result is not an error: the program keeps running, but the screen saver may start.
 */
bool display_awake_acquire(display_awake_t *lock);

/**
 * @brief Releases a lock taken with display_awake_acquire(). NULL, or a lock not held, is ignored.
 *
 * @param lock Lock to release.
 */
void display_awake_release(display_awake_t *lock);

#endif /* LITTLE_FIRE_DISPLAY_AWAKE_H */
