/**
 * @file telemetry.c
 * @brief Window averaging of frame times for the --stats option.
 */
#include "telemetry.h"

#include "config.h"

/** @brief Converts seconds to milliseconds, clamping negative values to zero. */
static double milliseconds_of(double seconds)
{
    return (seconds > 0.0) ? seconds * 1000.0 : 0.0;
}

void telemetry_init(telemetry_t *telemetry, bool enabled, double now)
{
    if (telemetry == NULL) {
        return;
    }
    telemetry->enabled = enabled;
    telemetry->fps = 0.0;
    telemetry->update_ms = 0.0;
    telemetry->render_ms = 0.0;
    telemetry->frames = 0U;
    telemetry->window_start = now;
    telemetry->update_sum_ms = 0.0;
    telemetry->render_sum_ms = 0.0;
}

void telemetry_add_frame(telemetry_t *telemetry, double now, double update_seconds, double render_seconds)
{
    double elapsed;

    if (telemetry == NULL || !telemetry->enabled) {
        return;
    }
    telemetry->frames++;
    telemetry->update_sum_ms += milliseconds_of(update_seconds);
    telemetry->render_sum_ms += milliseconds_of(render_seconds);

    elapsed = now - telemetry->window_start;
    if (elapsed >= RENDER_STATS_WINDOW_SECONDS && elapsed > 0.0) {
        const double frames = (double)telemetry->frames;

        telemetry->fps = frames / elapsed;
        telemetry->update_ms = telemetry->update_sum_ms / frames;
        telemetry->render_ms = telemetry->render_sum_ms / frames;
        telemetry->frames = 0U;
        telemetry->update_sum_ms = 0.0;
        telemetry->render_sum_ms = 0.0;
        telemetry->window_start = now;
    }
}
