/**
 * @file spark.c
 * @brief Implementation of the spark particles (no curses dependency).
 */

#include "spark.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config.h"

#define SPARK_DEFAULT_SEED 0x7F4A7C15U
#define SPARK_RNG_SCALE 4294967296.0 /* 2^32: maps a uint32 to [0, 1) */

/* ---------------------------------------------------------------------------
 * Pseudo-random numbers (xorshift32, same generator as fire_sim.c)
 * ------------------------------------------------------------------------- */

static uint32_t next_random(spark_system_t *sys)
{
    uint32_t x = sys->rng_state;

    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;
    sys->rng_state = x;
    return x;
}

/** @brief Uniform real number in [0, 1). */
static double random_unit(spark_system_t *sys)
{
    return (double)next_random(sys) / SPARK_RNG_SCALE;
}

/** @brief Uniform index in [0, count). Requires count > 0. */
static size_t random_index(spark_system_t *sys, size_t count)
{
    return (size_t)((uint64_t)next_random(sys) % (uint64_t)count);
}

/** @brief Random sideways speed for a zig-zag segment. */
static double zig_zag_speed(spark_system_t *sys)
{
    return SPARK_ZIG_SPEED_MIN_COLUMNS +
           random_unit(sys) * (SPARK_ZIG_SPEED_MAX_COLUMNS - SPARK_ZIG_SPEED_MIN_COLUMNS);
}

/** @brief Random time until the next zig-zag turn, in seconds. */
static double zig_zag_interval(spark_system_t *sys)
{
    return SPARK_ZIG_INTERVAL_MIN_SECONDS +
           random_unit(sys) * (SPARK_ZIG_INTERVAL_MAX_SECONDS - SPARK_ZIG_INTERVAL_MIN_SECONDS);
}

/* ---------------------------------------------------------------------------
 * Pool and event queue
 * ------------------------------------------------------------------------- */

/** @brief Appends a birth event; when the queue is full the oldest event is dropped and counted. */
static void push_event(spark_system_t *sys, size_t column, size_t row, uint8_t heat)
{
    size_t index;

    if (sys->event_count == SPARK_EVENT_CAPACITY) {
        sys->event_start = (sys->event_start + 1U) % SPARK_EVENT_CAPACITY;
        sys->event_count--;
        sys->events_dropped++;
    }
    index = (sys->event_start + sys->event_count) % SPARK_EVENT_CAPACITY;
    sys->events[index].time = sys->elapsed;
    sys->events[index].column = column;
    sys->events[index].row = row;
    sys->events[index].heat = heat;
    sys->event_count++;
}

/**
 * @brief Tries to launch one spark from a random hot cell in @p band.
 *
 * The band is band->rows rows starting band->first_row rows above the bed, clipped so it never
 * reaches the bed row. Only cells at or above band->min_heat qualify, so a launch never starts in
 * cold air. At most SPARK_SPAWN_TRIES cells are tried; if none is hot enough, nothing is launched.
 * The caller guarantees a band that fits the grid.
 */
static void try_launch(spark_system_t *sys, const spark_grid_t *grid, const spark_band_t *band)
{
    const size_t first = band->first_row;
    size_t last = first + band->rows - 1U;
    size_t attempt;

    if (last > grid->height - 2U) {
        last = grid->height - 2U; /* never the bed row (0 rows above it) */
    }
    if (sys->count >= SPARK_MAX_ACTIVE || first > last) {
        return;
    }
    for (attempt = 0U; attempt < SPARK_SPAWN_TRIES; ++attempt) {
        const size_t column = random_index(sys, grid->width);
        const size_t above_bed = first + random_index(sys, last - first + 1U);
        const size_t row = grid->height - 1U - above_bed;
        const uint8_t heat = grid->heat[row * grid->width + column];
        spark_t *spark;

        if (heat < band->min_heat) {
            continue;
        }
        spark = &sys->particles[sys->count];
        spark->x = (double)column + 0.5;
        spark->y = (double)row + 0.5;
        spark->vx = ((random_unit(sys) < 0.5) ? -1.0 : 1.0) * zig_zag_speed(sys);
        spark->turn_in = zig_zag_interval(sys);
        spark->vy = SPARK_RISE_MIN_ROWS + random_unit(sys) * (SPARK_RISE_MAX_ROWS - SPARK_RISE_MIN_ROWS);
        spark->age = 0.0;
        spark->life = SPARK_LIFE_MIN_SECONDS +
                      random_unit(sys) * (SPARK_LIFE_MAX_SECONDS - SPARK_LIFE_MIN_SECONDS);
        sys->count++;
        push_event(sys, column, row, heat);
        return;
    }
}

/** @brief Turns the spark: the sideways direction flips and the speed is drawn again. */
static void zig_zag_turn(spark_system_t *sys, spark_t *spark)
{
    const double direction = (spark->vx < 0.0) ? 1.0 : -1.0;

    spark->vx = direction * zig_zag_speed(sys);
    spark->turn_in += zig_zag_interval(sys);
}

/** @brief Reflects a spark that went past a side of the grid, so it stays inside. */
static void bounce_off_sides(spark_t *spark, double width)
{
    if (spark->x < 0.0) {
        spark->x = -spark->x;
        spark->vx = -spark->vx;
    }
    if (spark->x >= width) {
        spark->x = 2.0 * width - spark->x;
        spark->vx = -spark->vx;
    }
    if (spark->x < 0.0) {
        spark->x = 0.0; /* a step longer than the grid: clamp */
    }
    if (spark->x >= width) {
        spark->x = width * 0.999999;
    }
}

/** @brief Ages and moves every live spark, removing the ones that are finished. */
static void move_sparks(spark_system_t *sys, double dt, size_t width, size_t height)
{
    size_t i = 0U;

    while (i < sys->count) {
        spark_t *spark = &sys->particles[i];
        bool finished;

        spark->age += dt;
        spark->turn_in -= dt;
        while (spark->turn_in <= 0.0) {
            zig_zag_turn(sys, spark);
        }
        spark->x += spark->vx * dt;
        spark->y -= spark->vy * dt;
        if (width > 0U && (spark->x < 0.0 || spark->x >= (double)width)) {
            bounce_off_sides(spark, (double)width);
        }
        finished = spark->age >= spark->life || spark->y < 0.0 || width == 0U ||
                   (size_t)spark->y >= height;
        if (finished) {
            /* Swap-remove: the last live spark takes this slot, and is examined next. */
            sys->particles[i] = sys->particles[sys->count - 1U];
            sys->count--;
        } else {
            ++i;
        }
    }
}

/* ---------------------------------------------------------------------------
 * Public functions
 * ------------------------------------------------------------------------- */

double spark_rate_for_logs(size_t log_count)
{
    if (log_count >= 3U) { /* the rates are defined for one, two and three logs, whatever FIRE_MAX_LOGS is */
        return FIRE_SPARK_RATE_THREE_LOGS;
    }
    if (log_count == 2U) {
        return FIRE_SPARK_RATE_TWO_LOGS;
    }
    if (log_count == 1U) {
        return FIRE_SPARK_RATE_ONE_LOG;
    }
    return 0.0;
}

spark_stage_t spark_stage(const spark_t *spark)
{
    const double fraction = (spark->life > 0.0) ? spark->age / spark->life : 1.0;

    if (fraction < SPARK_BIRTH_FRACTION) {
        return SPARK_STAGE_BIRTH;
    }
    if (fraction < SPARK_DEATH_FRACTION) {
        return SPARK_STAGE_LIFE;
    }
    return SPARK_STAGE_DEATH;
}

char spark_glyph(spark_stage_t stage)
{
    switch (stage) {
    case SPARK_STAGE_BIRTH:
        return '@';
    case SPARK_STAGE_LIFE:
        return '*';
    case SPARK_STAGE_DEATH:
    default:
        return '.';
    }
}

void spark_init(spark_system_t *sys, uint32_t seed)
{
    if (sys == NULL) {
        return;
    }
    spark_clear(sys);
    sys->elapsed = 0.0;
    sys->events_dropped = 0U;
    sys->rng_state = (seed != 0U) ? seed : SPARK_DEFAULT_SEED;
}

void spark_clear(spark_system_t *sys)
{
    if (sys == NULL) {
        return;
    }
    sys->count = 0U;
    sys->event_start = 0U;
    sys->event_count = 0U;
}

spark_band_t spark_default_band(void)
{
    spark_band_t band;

    band.first_row = SPARK_SPAWN_FIRST_ROW;
    band.rows = SPARK_SPAWN_ROWS;
    band.min_heat = (uint8_t)FIRE_SPARK_MIN_HEAT;
    return band;
}

spark_band_t spark_low_band(void)
{
    spark_band_t band;

    band.first_row = SPARK_LOW_FIRST_ROW;
    band.rows = SPARK_LOW_ROWS;
    band.min_heat = (uint8_t)SPARK_LOW_MIN_HEAT;
    return band;
}

void spark_update_band(spark_system_t *sys, const spark_grid_t *grid, const spark_band_t *band,
                       double real_delta, double rate_per_second)
{
    /* NaN and negatives count as zero. Long pauses (and infinity) are clamped: the zig-zag loop
       in move_sparks() turns once per interval, so an unbounded step would never end. */
    double dt = (real_delta > 0.0) ? real_delta : 0.0;
    const bool usable = (grid != NULL && grid->heat != NULL);
    const size_t width = usable ? grid->width : 0U;
    const size_t height = usable ? grid->height : 0U;

    if (dt > FIRE_MAX_FRAME_SECONDS) {
        dt = FIRE_MAX_FRAME_SECONDS;
    }

    if (sys == NULL) {
        return;
    }
    sys->elapsed += dt;
    move_sparks(sys, dt, width, height);

    if (!usable || width == 0U || band == NULL || band->first_row == 0U || band->rows == 0U ||
        height < band->first_row + 2U) {
        return;
    }
    if (rate_per_second > 0.0 && dt > 0.0) {
        double chance = rate_per_second * dt;

        if (chance > 1.0) {
            chance = 1.0;
        }
        if (random_unit(sys) < chance) {
            try_launch(sys, grid, band);
        }
    }
}

bool spark_pop_event(spark_system_t *sys, spark_event_t *event)
{
    if (sys == NULL || event == NULL || sys->event_count == 0U) {
        return false;
    }
    *event = sys->events[sys->event_start];
    sys->event_start = (sys->event_start + 1U) % SPARK_EVENT_CAPACITY;
    sys->event_count--;
    return true;
}
