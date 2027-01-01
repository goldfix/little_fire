/**
 * @file platform.c
 * @brief Monotonic clock and sleep implementation for Windows and POSIX systems.
 */

#ifndef _WIN32
/* Must precede every include: exposes clock_gettime() and nanosleep() under -std=c11. */
#define _POSIX_C_SOURCE 200809L
#endif

#include "platform.h"

#include <stdbool.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* Older SDK headers may not define this flag (Windows 10 1803 and later honor it). */
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#else
#include <errno.h>
#include <time.h>
#endif

double platform_monotonic_seconds(void)
{
#ifdef _WIN32
    /* The counter frequency is fixed at boot: query it once. */
    static double frequency = 0.0;
    LARGE_INTEGER counter;

    if (frequency == 0.0) {
        LARGE_INTEGER value;

        if (!QueryPerformanceFrequency(&value) || value.QuadPart <= 0) {
            return 0.0;
        }
        frequency = (double)value.QuadPart;
    }
    if (!QueryPerformanceCounter(&counter)) {
        return 0.0;
    }
    return (double)counter.QuadPart / frequency;
#else
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0.0;
    }
    return (double)now.tv_sec + (double)now.tv_nsec / 1000000000.0;
#endif
}

#ifdef _WIN32
/**
 * @brief Sleeps with the high-resolution waitable timer.
 *
 * Plain Sleep() follows the 15.6 ms system tick: Sleep(33) lasts about 46 ms (measured),
 * which would cap the main loop near 21 FPS. The high-resolution timer keeps it near 33.3 ms.
 * The timer is created on first use and lives until the process ends.
 *
 * @return true if the sleep was done, false if the timer is unavailable (caller falls back).
 */
static bool sleep_high_resolution(unsigned int milliseconds)
{
    static HANDLE timer = NULL;
    static bool unavailable = false;
    LARGE_INTEGER due;

    if (unavailable) {
        return false;
    }
    if (timer == NULL) {
        timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                       TIMER_ALL_ACCESS);
        if (timer == NULL) {
            unavailable = true;
            return false;
        }
    }
    /* A negative due time is relative, in units of 100 ns. */
    due.QuadPart = -(LONGLONG)milliseconds * 10000;
    if (!SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE) ||
        WaitForSingleObject(timer, INFINITE) != WAIT_OBJECT_0) {
        return false;
    }
    return true;
}
#endif

void platform_sleep_ms(unsigned int milliseconds)
{
#ifdef _WIN32
    if (milliseconds == 0U) {
        return;
    }
    if (!sleep_high_resolution(milliseconds)) {
        Sleep((DWORD)milliseconds);
    }
#else
    struct timespec request;
    struct timespec remaining;

    request.tv_sec = (time_t)(milliseconds / 1000U);
    request.tv_nsec = (long)(milliseconds % 1000U) * 1000000L;
    /* Resume the sleep if a signal interrupts it. */
    while (nanosleep(&request, &remaining) != 0 && errno == EINTR) {
        request = remaining;
    }
#endif
}
