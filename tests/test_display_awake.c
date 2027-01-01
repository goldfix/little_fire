/**
 * @file test_display_awake.c
 * @brief Unit tests for the display keep-awake lock.
 *
 * The checks hold on every system: where the lock is not supported, acquire reports false and
 * nothing is held. On Windows and macOS the real lock is taken and released. The effect on the
 * screen saver is checked by hand (Windows console; macOS: pmset -g assertions).
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "display_awake.h"

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/pwr_mgt/IOPMLib.h>

/**
 * @brief True if the system no longer knows the assertion: releasing it again fails.
 *
 * A released assertion id is unknown to the system, so a second IOPMAssertionRelease() returns an error.
 * (This probe releases a live assertion, so call it only on an id that should already be gone.)
 */
static bool assertion_is_gone(uint32_t handle)
{
    return IOPMAssertionRelease((IOPMAssertionID)handle) != kIOReturnSuccess;
}
#endif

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

/** @brief NULL is refused and releasing it is harmless. */
static void test_null_lock(void)
{
    CHECK(!display_awake_acquire(NULL));
    display_awake_release(NULL);
}

/** @brief A lock that was never acquired is not held, and releasing it changes nothing. */
static void test_release_without_acquire(void)
{
    display_awake_t lock = {0U, false};

    display_awake_release(&lock);
    CHECK(!lock.held);
    CHECK(lock.handle == 0U);
}

/** @brief Acquire then release: held follows the result of acquire; the second release is a no-op. */
static void test_acquire_and_release(void)
{
    display_awake_t lock = {0U, false};
    const bool supported = display_awake_supported();
    const bool ok = display_awake_acquire(&lock);
#if defined(__APPLE__)
    const uint32_t handle = lock.handle;
#endif

    CHECK(ok == supported);
    CHECK(lock.held == supported);
#if defined(__APPLE__)
    CHECK(lock.handle != 0U); /* the IOPM assertion id */
#endif

    display_awake_release(&lock);
    CHECK(!lock.held);
    CHECK(lock.handle == 0U);
#if defined(__APPLE__)
    CHECK(assertion_is_gone(handle)); /* the system really dropped it */
#endif

    display_awake_release(&lock); /* second release: nothing to do */
    CHECK(!lock.held);
}

/** @brief A second acquire on a held lock keeps it held and does not take another one. */
static void test_acquire_twice(void)
{
    display_awake_t lock = {0U, false};
    const bool supported = display_awake_supported();

    CHECK(display_awake_acquire(&lock) == supported);
#if defined(__APPLE__)
    const uint32_t first = lock.handle;
#endif
    CHECK(display_awake_acquire(&lock) == supported);
    CHECK(lock.held == supported);
#if defined(__APPLE__)
    CHECK(lock.handle == first); /* no second assertion was taken (it would leak) */
#endif

    display_awake_release(&lock);
    CHECK(!lock.held);
#if defined(__APPLE__)
    CHECK(assertion_is_gone(first)); /* one release is enough: the system holds nothing */
#endif
}

/** @brief The lock can be taken again after a release. */
static void test_reacquire_after_release(void)
{
    display_awake_t lock = {0U, false};
    const bool supported = display_awake_supported();

    CHECK(display_awake_acquire(&lock) == supported);
    display_awake_release(&lock);
    CHECK(display_awake_acquire(&lock) == supported);
    display_awake_release(&lock);
    CHECK(!lock.held);
}

int main(void)
{
    test_null_lock();
    test_release_without_acquire();
    test_acquire_and_release();
    test_acquire_twice();
    test_reacquire_after_release();

    printf("test_display_awake: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
