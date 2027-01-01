/**
 * @file pair_plan.h
 * @brief Budget of the color pairs: how many spark heat levels fit next to the cell colors (no curses dependency).
 *
 * A color pair is a foreground/background combination. The terminal library may allow fewer pairs than
 * the palette needs (ncurses keeps the pair number in 8 bits of chtype, so 255 pairs are usable), so the
 * spark background is quantised to fewer heat levels when the pairs run short.
 */

#ifndef LITTLE_FIRE_PAIR_PLAN_H
#define LITTLE_FIRE_PAIR_PLAN_H

#include <stddef.h>

/**
 * @brief Number of spark heat levels that fit in the pair budget.
 *
 * The cell colors take @p base_colors pairs, and every level takes @p pairs_per_level pairs.
 * The result is at most @p full_levels. It is 0 when fewer than 2 levels fit: sparks are then not drawn.
 *
 * @param base_colors     Pairs used by the cell colors.
 * @param pair_limit      Usable pairs (pair numbers 1..pair_limit).
 * @param full_levels     Levels wanted when there is room for all of them.
 * @param pairs_per_level Pairs of one heat level (fires times stages).
 * @return Number of levels, 0 or 2..full_levels.
 */
size_t pair_plan_spark_levels(size_t base_colors, size_t pair_limit, size_t full_levels, size_t pairs_per_level);

/**
 * @brief Level (0..levels-1) nearest to @p heat, for a heat in 0..max_heat (larger heats are clamped).
 *
 * Returns 0 when @p levels is below 2 or @p max_heat is 0.
 */
size_t pair_plan_level_of_heat(size_t heat, size_t levels, size_t max_heat);

/**
 * @brief Heat of level @p level (0..levels-1), spread evenly over 0..max_heat.
 *
 * A level above levels-1 is clamped to the last one (max_heat). With levels == max_heat + 1 every level
 * is its own heat. Returns 0 when @p levels is below 2.
 */
size_t pair_plan_heat_of_level(size_t level, size_t levels, size_t max_heat);

#endif /* LITTLE_FIRE_PAIR_PLAN_H */
