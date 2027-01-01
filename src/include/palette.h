/**
 * @file palette.h
 * @brief Maps heat values to terminal color numbers (curses-independent).
 *
 * Every function returns a color number that the renderer passes to init_pair(). With
 * 256 colors the numbers are xterm-256 indices. In the 8-color fallback they are the
 * standard curses color numbers (COLOR_BLACK 0, COLOR_RED 1, COLOR_YELLOW 3, COLOR_WHITE 7).
 * Keeping the numbers here, without including curses, makes the mapping unit-testable.
 */

#ifndef LITTLE_FIRE_PALETTE_H
#define LITTLE_FIRE_PALETTE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "log_bed.h"
#include "spark.h"

/**
 * @brief Flame color of the orange fire for a heat value (black, red, orange, yellow, bright
 *        yellow-white). palette_flame_color() gives the blue and green ones.
 * @param heat    Heat value; values above FIRE_MAX_HEAT are treated as FIRE_MAX_HEAT.
 * @param use256  true for the 256-color palette, false for the 8-color fallback.
 */
int palette_fire_color(uint8_t heat, bool use256);

/**
 * @brief Smoke color for a heat value during EXTINGUISHING (grayscale ramp, 232..255).
 *
 * Heat 0 is black. In the fallback every non-zero heat is white.
 */
int palette_smoke_color(uint8_t heat, bool use256);

/**
 * @brief Color of charred wood (near-black greys 234, 235, 236), varied by column.
 *
 * In the fallback it is COLOR_BLACK: charred wood then looks like no wood at all.
 */
int palette_charred_color(size_t column, bool use256);

/**
 * @brief Color of one log light level (see log_bed_light()): from the deepest shadow (level 0)
 *        to the lit top. Charred logs use the charred colours at every level.
 *
 * In the fallback the logs are red, the deepest shadow and charred wood are black.
 *
 * @param level   Light level, 0 to LOG_LIGHT_LEVELS - 1.
 * @param charred true for a column whose wood is charred.
 * @param column  Bed column (varies the charred shade).
 */
int palette_log_color(uint8_t level, bool charred, size_t column, bool use256);

/**
 * @brief Color of an ember on the wood (see log_bed_glow()): 1 is a dim red, 2 a bright orange.
 *        Both are colours the flames already use, so they cost no extra colour pair.
 *
 * In the fallback an ember is COLOR_RED, like the logs.
 *
 * @param glow 1 (dim) or 2 (bright); other values are the dim one.
 */
int palette_ember_color(uint8_t glow, bool use256);

/**
 * @brief Spark color for a stage: near-white yellow at birth (230), yellow in life (226), orange
 *        at death (208). In the fallback: white, yellow and red.
 */
int palette_spark_color(spark_stage_t stage, bool use256);

/** @brief The colour of the flames: red (the fire as lit), blue and green (copper salt, key C). */
typedef enum {
    FLAME_RED = 0, /**< Orange-red flames: the colour of a new fire. */
    FLAME_BLUE,    /**< Blue flames. */
    FLAME_GREEN,   /**< Green flames. */
    FLAME_COLOR_COUNT
} flame_color_t;

/**
 * @brief A change of flame colour, from the colour now to the next one.
 *
 * At rest @p from equals @p to and @p progress is 0. A press of key C starts a change: @p to is the
 * next colour of the cycle red, blue, green, red, and @p progress grows to 1.0. When it reaches 1.0
 * the change is complete and @p from takes the value of @p to.
 */
typedef struct {
    flame_color_t from; /**< Colour of the flames before the change (every cell, at progress 0). */
    flame_color_t to;   /**< Colour the flames turn to (equal to @p from at rest). */
    double progress;    /**< 0.0 to 1.0; NaN and values below 0 count as 0, values above 1 as 1. */
} flame_mix_t;

/**
 * @brief Flame color of a flame colour for a heat value.
 *
 * FLAME_RED gives palette_fire_color(). Heat above FIRE_MAX_HEAT counts as FIRE_MAX_HEAT.
 *
 * @param flame   Flame colour; unknown values give the red colour.
 * @param heat    Heat value.
 * @param use256 true for the 256-color palette, false for the 8-color fallback.
 */
int palette_flame_color(flame_color_t flame, uint8_t heat, bool use256);

/**
 * @brief Spark color of a flame colour for a stage.
 *
 * FLAME_RED gives palette_spark_color(). Blue and green sparks are white at birth, then a pale
 * tint of their colour, then the colour itself. In the fallback: white, then the basic colour.
 */
int palette_flame_spark_color(flame_color_t flame, spark_stage_t stage, bool use256);

/**
 * @brief Flame colour shown in a cell during a change of colour.
 *
 * With progress 0.0 every cell shows @p mix->from; with 1.0 every cell shows @p mix->to. Between the
 * two, the cells hotter than a falling threshold show @p to: the new colour starts at the hot core and
 * climbs to the cooler tips. A fixed jitter per cell (FIRE_TINT_JITTER heat units) makes the edge
 * ragged. Cells with heat 0 are black in every palette.
 *
 * @param mix   Change in progress (must not be NULL).
 * @param x     Column of the cell.
 * @param y     Row of the cell (only used for the jitter).
 * @param heat  Heat shown in the cell; values above FIRE_MAX_HEAT count as FIRE_MAX_HEAT.
 */
flame_color_t palette_flame_at(const flame_mix_t *mix, size_t x, size_t y, uint8_t heat);

#endif /* LITTLE_FIRE_PALETTE_H */
