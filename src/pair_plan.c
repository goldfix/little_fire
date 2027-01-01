/**
 * @file pair_plan.c
 * @brief Color pair budget: spark heat levels and their mapping to heat (no curses dependency).
 */

#include "pair_plan.h"

size_t pair_plan_spark_levels(size_t base_colors, size_t pair_limit, size_t full_levels, size_t pairs_per_level)
{
    size_t levels;

    if (pairs_per_level == 0U || base_colors > pair_limit) {
        return 0U;
    }
    levels = (pair_limit - base_colors) / pairs_per_level;
    if (levels > full_levels) {
        levels = full_levels;
    }
    return (levels >= 2U) ? levels : 0U;
}

size_t pair_plan_level_of_heat(size_t heat, size_t levels, size_t max_heat)
{
    if (levels < 2U || max_heat == 0U) {
        return 0U;
    }
    if (heat > max_heat) {
        heat = max_heat;
    }
    /* Rounded to the nearest level: heat * (levels - 1) / max_heat. */
    return (heat * (levels - 1U) + max_heat / 2U) / max_heat;
}

size_t pair_plan_heat_of_level(size_t level, size_t levels, size_t max_heat)
{
    if (levels < 2U || max_heat == 0U) {
        return 0U;
    }
    if (level > levels - 1U) {
        level = levels - 1U;
    }
    /* Rounded to the nearest heat: level * max_heat / (levels - 1). */
    return (level * max_heat + (levels - 1U) / 2U) / (levels - 1U);
}
