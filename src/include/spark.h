/**
 * @file spark.h
 * @brief Sparks: short-lived particles that fly up from the flames (no curses dependency).
 *
 * Sparks are kept apart from the heat grid, which the simulation does not know about. A spark
 * starts from a hot cell near the bed, rises in a zig-zag, and fades through three stages
 * that the renderer draws as "@" (birth), "*" (life) and "." (death). Every birth is also queued
 * as an event: the audio layer of a later iteration will read that queue.
 */

#ifndef LITTLE_FIRE_SPARK_H
#define LITTLE_FIRE_SPARK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config.h"

/** @brief Stage of a spark's life, from its life fraction. */
typedef enum {
    SPARK_STAGE_BIRTH, /**< First part of the life: drawn as "@", brightest color. */
    SPARK_STAGE_LIFE,  /**< Middle of the life: drawn as "*". */
    SPARK_STAGE_DEATH  /**< Last part of the life: drawn as ".", dimmest color. */
} spark_stage_t;

/**
 * @brief One live spark. Positions are in grid cells: cell (c, r) spans [c, c+1) x [r, r+1).
 */
typedef struct {
    double x;       /**< Column position. */
    double y;       /**< Row position; smaller values are higher on screen. */
    double vx;      /**< Sideways speed, cells per second; its sign is the current zig-zag direction. */
    double turn_in; /**< Seconds until the next zig-zag turn. */
    double vy;      /**< Rise speed, cells per second (positive: upward). */
    double age;     /**< Seconds since the birth. */
    double life;    /**< Total lifetime in seconds. */
} spark_t;

/** @brief Birth event: a spark started in a cell. Read by the audio layer later. */
typedef struct {
    double time;    /**< Real seconds since spark_init() when the spark was born. */
    size_t column;  /**< Launch cell column. */
    size_t row;     /**< Launch cell row. */
    uint8_t heat;   /**< Heat of the launch cell (intensity). */
} spark_event_t;

/** @brief All sparks of the application: pool, birth-event queue and random state. */
typedef struct {
    spark_t particles[SPARK_MAX_ACTIVE]; /**< Live sparks are particles[0 .. count - 1]. */
    size_t count;                        /**< Number of live sparks. */
    spark_event_t events[SPARK_EVENT_CAPACITY]; /**< Ring buffer of birth events. */
    size_t event_start;                  /**< Index of the oldest queued event. */
    size_t event_count;                  /**< Number of queued events. */
    size_t events_dropped;               /**< Events lost because the queue was full. */
    double elapsed;                      /**< Real seconds since spark_init(). */
    uint32_t rng_state;                  /**< xorshift32 state. */
} spark_system_t;

/**
 * @brief Read-only view of the heat grid that sparks start from.
 *
 * Row 0 is the top. The bottom row holds the wood and never launches sparks; the launch band
 * (spark_band_t) says how many rows above it sparks may start.
 */
typedef struct {
    const uint8_t *heat; /**< width * height cells, row-major. */
    size_t width;        /**< Grid width in cells. */
    size_t height;       /**< Grid height in cells. */
} spark_grid_t;

/**
 * @brief Where sparks may launch: a band of rows above the bed, and the minimum heat of a launch.
 *
 * The default band is SPARK_SPAWN_* (flames above the fireplace). The low band is used when the
 * flames stay close to the bed: while the fire is DYING or in EMBERS, and with one log.
 */
typedef struct {
    size_t first_row; /**< Lowest launch row, counted in rows above the bed (1 = the row just above it). */
    size_t rows;      /**< Number of rows in the band (at least 1). */
    uint8_t min_heat; /**< Launch cells must be at least this hot. */
} spark_band_t;

/** @brief The default band, from SPARK_SPAWN_FIRST_ROW, SPARK_SPAWN_ROWS and FIRE_SPARK_MIN_HEAT. */
spark_band_t spark_default_band(void);

/** @brief The low band, from SPARK_LOW_FIRST_ROW, SPARK_LOW_ROWS and SPARK_LOW_MIN_HEAT. */
spark_band_t spark_low_band(void);

/**
 * @brief Spark birth rate of a burning fire for a number of logs, in sparks per real second.
 *
 * One, two and three logs give FIRE_SPARK_RATE_ONE_LOG, FIRE_SPARK_RATE_TWO_LOGS and
 * FIRE_SPARK_RATE_THREE_LOGS; more logs use the three-log rate. With no log the rate is 0.
 */
double spark_rate_for_logs(size_t log_count);

/** @brief Stage of a spark, from its life fraction. */
spark_stage_t spark_stage(const spark_t *spark);

/** @brief Glyph drawn for a stage: '@', '*' or '.'. */
char spark_glyph(spark_stage_t stage);

/**
 * @brief Clears the pool and the event queue and seeds the random generator.
 *
 * A zero seed is replaced by a fixed non-zero constant. NULL is ignored.
 */
void spark_init(spark_system_t *sys, uint32_t seed);

/** @brief Removes all sparks and queued events; the random state and the elapsed time are kept. */
void spark_clear(spark_system_t *sys);

/**
 * @brief Advances the sparks by one real frame, launching only from @p band.
 *
 * Live sparks rise, drift and age; a spark dies when it ages out, leaves the grid or reaches the
 * top. With probability rate * dt a new spark is launched from a hot cell of the band, in the rows
 * above the bed. Negative and NaN values of @p real_delta count as zero; values above
 * FIRE_MAX_FRAME_SECONDS (including infinity) are clamped to it. A NULL @p grid (or one with a
 * NULL heat buffer) launches nothing and removes every spark. A NULL @p band, or one with
 * first_row 0 or rows 0, launches nothing (the sparks still move).
 *
 * @param sys            Spark system. NULL is ignored.
 * @param grid           Heat grid to launch from.
 * @param band           Where sparks may start (spark_default_band() or spark_low_band()).
 * @param real_delta     Real seconds since the previous frame.
 * @param rate_per_second Births per second (see spark_rate_for_logs()).
 */
void spark_update_band(spark_system_t *sys, const spark_grid_t *grid, const spark_band_t *band,
                       double real_delta, double rate_per_second);

/**
 * @brief Takes the oldest birth event from the queue.
 * @return false if the queue is empty (or @p event is NULL).
 */
bool spark_pop_event(spark_system_t *sys, spark_event_t *event);

#endif /* LITTLE_FIRE_SPARK_H */
