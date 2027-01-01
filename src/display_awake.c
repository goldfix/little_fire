/**
 * @file display_awake.c
 * @brief Display keep-awake lock: Windows (SetThreadExecutionState), macOS (IOPM assertion), other systems (no-op).
 *
 * The public functions check the arguments and track the held state. Only the backend
 * functions below touch the operating system. The Windows and macOS backends are selected
 * by the compiler macros _WIN32 and __APPLE__.
 */

#include "display_awake.h"

#include <stddef.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#endif

bool display_awake_supported(void)
{
#if defined(_WIN32) || defined(__APPLE__)
    return true;
#else
    return false;
#endif
}

#if defined(_WIN32)

/* ES_CONTINUOUS makes the state last until it is set again. ES_DISPLAY_REQUIRED keeps the display
 * on, which also stops the screen saver. SetThreadExecutionState() returns the previous state,
 * or 0 (NULL) on failure. */
static bool backend_acquire(display_awake_t *lock)
{
    (void)lock;
    return SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED) != 0;
}

static void backend_release(display_awake_t *lock)
{
    (void)lock;
    (void)SetThreadExecutionState(ES_CONTINUOUS);
}

#elif defined(__APPLE__)

/* NoDisplaySleep keeps the display on and so stops the screen saver. The assertion name is
 * shown by pmset -g assertions. */
static bool backend_acquire(display_awake_t *lock)
{
    IOPMAssertionID id = 0;
    const IOReturn result = IOPMAssertionCreateWithName(
        kIOPMAssertionTypeNoDisplaySleep, kIOPMAssertionLevelOn,
        CFSTR("little_fire: display kept on while the fire burns"), &id);

    if (result != kIOReturnSuccess) {
        return false;
    }
    lock->handle = (uint32_t)id;
    return true;
}

static void backend_release(display_awake_t *lock)
{
    (void)IOPMAssertionRelease((IOPMAssertionID)lock->handle);
}

#else

/* No supported keep-awake call: the lock is never held. */
static bool backend_acquire(display_awake_t *lock)
{
    (void)lock;
    return false;
}

static void backend_release(display_awake_t *lock)
{
    (void)lock;
}

#endif

bool display_awake_acquire(display_awake_t *lock)
{
    if (lock == NULL) {
        return false;
    }
    if (lock->held) {
        return true;
    }
    if (!backend_acquire(lock)) {
        lock->held = false;
        return false;
    }
    lock->held = true;
    return true;
}

void display_awake_release(display_awake_t *lock)
{
    if (lock == NULL || !lock->held) {
        return;
    }
    backend_release(lock);
    lock->handle = 0U;
    lock->held = false;
}
