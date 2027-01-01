/**
 * @file log_bed.c
 * @brief Geometry, light, wood left, fire licks and embers of the log bed (see log_bed.h). Pure logic.
 */

#include "log_bed.h"

#include "config.h"

/* The band, strip row included, must fit in the smallest terminal (render.c: sim height + 1 - rows). */
_Static_assert(FIRE_WOOD_ROWS_FLOOR <= FIRE_WOOD_ROWS_MIN, "the log band floor is above its minimum");
_Static_assert(FIRE_WOOD_ROWS_MIN <= FIRE_WOOD_ROWS_MAX, "the log band minimum is above its maximum");
_Static_assert(FIRE_WOOD_ROWS_MAX < UI_MIN_LINES, "the log band does not fit in the smallest terminal");
_Static_assert(FIRE_LOG_GRAIN_STREAK_CELLS >= 1U, "a bark streak is at least one cell long");
_Static_assert(FIRE_LOG_GLOW_MARGIN >= 2U, "the dim ember needs a margin of two heat units or more");
/* The lick window moves down by STEP per missing log: it must not go below zero (unsigned arithmetic). */
_Static_assert(FIRE_LOG_LICK_HEAT_MIN >= FIRE_MAX_LOGS * FIRE_LOG_LICK_STEP, "the lick window would wrap below zero");
_Static_assert(FIRE_LOG_LICK_HEAT_MIN <= FIRE_LOG_LICK_HEAT_MAX, "the lick window is empty");

/** @brief Narrowest log that has rounded ends. */
#define LOG_BED_MIN_CORNER_WIDTH 3U

/** @brief Full scale of the light before it is divided into LOG_LIGHT_LEVELS levels. */
#define LOG_LIGHT_FULL 1000U

size_t log_bed_rows(size_t x, size_t first, size_t end, size_t terminal_rows)
{
    size_t cap = terminal_rows * FIRE_WOOD_MAX_SHARE_PERCENT / 100U;
    size_t low;
    size_t high;
    size_t width;
    size_t rows;
    uint32_t hash;
    uint32_t jitter;

    if (cap < FIRE_WOOD_ROWS_FLOOR) {
        cap = FIRE_WOOD_ROWS_FLOOR;
    }
    low = (FIRE_WOOD_ROWS_MIN < cap) ? FIRE_WOOD_ROWS_MIN : cap;
    high = (FIRE_WOOD_ROWS_MAX < cap) ? FIRE_WOOD_ROWS_MAX : cap;
    rows = low;
    if (x < first || x >= end) {
        return low;
    }
    width = end - first;
    if (width > 1U) {
        /* The top rises from the left edge to the right edge: the right side is the tallest. */
        rows += (x - first) * (high - low) / (width - 1U);
    }
    /* Knuth's multiplicative hash of the column: one row up, down or none, fixed per column. */
    hash = (uint32_t)x * 2654435761U;
    hash ^= hash >> 16U;
    jitter = (hash >> 8U) % 3U;
    if (jitter == 0U && rows > low) {
        rows--;
    } else if (jitter == 2U && rows < high) {
        rows++;
    }
    return rows;
}

bool log_bed_in_band(size_t x, size_t y, size_t terminal_rows, size_t first, size_t end)
{
    const size_t total = log_bed_rows(x, first, end, terminal_rows);

    return y < terminal_rows && y + total >= terminal_rows;
}

log_part_t log_bed_part(size_t x, size_t first, size_t end, size_t row, size_t rows)
{
    bool side;

    if (rows == 0U || row >= rows || x < first || x >= end) {
        return LOG_PART_NONE;
    }
    side = (x == first) || (x + 1U == end);
    if ((row == 0U || row + 1U == rows) && side && end - first >= LOG_BED_MIN_CORNER_WIDTH) {
        return LOG_PART_NONE; /* rounded corner at the end of the log */
    }
    return LOG_PART_WOOD;
}

/** @brief Fixed pseudo-random offset in [-amplitude, +amplitude] for the pair (a, b). */
static int32_t grain(uint32_t a, uint32_t b, uint32_t amplitude)
{
    uint32_t hash = (a * 2654435761U) ^ (b * 2246822519U);

    hash ^= hash >> 15U;
    hash *= 2654435761U;
    return (int32_t)((hash >> 16U) % (2U * amplitude + 1U)) - (int32_t)amplitude;
}

uint8_t log_bed_light(size_t x, size_t first, size_t end, size_t row, size_t rows, uint8_t heat)
{
    const uint32_t full = LOG_LIGHT_FULL;
    uint32_t share = full;
    uint32_t lit;
    uint32_t from_end;
    uint32_t streak;
    int32_t value;

    if (rows == 0U || row >= rows || x < first || x >= end) {
        return 0U;
    }
    if (rows > 1U) {
        share = (uint32_t)(rows - 1U - row) * full / (uint32_t)(rows - 1U);
    }
    /* The top is lit by the flames (full light), the bottom stays in shadow (a fifth of it). */
    lit = 200U + share * 800U / full;
    /* The ends turn away from the light. */
    from_end = (uint32_t)((x - first < end - 1U - x) ? x - first : end - 1U - x);
    if (from_end == 0U) {
        lit = lit * 6U / 10U;
    } else if (from_end == 1U) {
        lit = lit * 8U / 10U;
    }
    /* The hotter the cell, the more the fire lights it. */
    value = (int32_t)lit + (int32_t)heat * 8;
    /* Bark: streaks along the log, shifted two cells per row so they do not line up, plus a little noise. */
    streak = ((uint32_t)x + (uint32_t)row * 2U) / FIRE_LOG_GRAIN_STREAK_CELLS;
    value += grain(streak, (uint32_t)row, FIRE_LOG_GRAIN_STREAK);
    value += grain((uint32_t)x + 7919U, (uint32_t)row, FIRE_LOG_GRAIN_NOISE);
    if (value < 0) {
        value = 0;
    }
    if (value > (int32_t)full) {
        value = (int32_t)full;
    }
    return (uint8_t)((uint32_t)value * LOG_LIGHT_LEVELS / (full + 1U));
}

bool log_bed_burnt(size_t x, size_t first, size_t end, size_t row, size_t rows)
{
    /* Heights of the tongues (bottom rows) along the log, a curve that repeats every eight columns. */
    static const uint32_t tongue[8] = {1U, 3U, 4U, 3U, 1U, 2U, 4U, 2U};
    uint32_t hash;
    uint32_t height;

    if (rows == 0U || row >= rows || x < first || x >= end) {
        return false;
    }
    /* One row more or less per column, fixed by a hash: the tops are uneven, not a smooth arc. */
    hash = (uint32_t)x * 2654435761U;
    hash ^= hash >> 16U;
    height = tongue[(x - first) % 8U] + ((hash >> 8U) % 2U);
    if (height > rows - 1U) {
        height = (uint32_t)(rows - 1U); /* the top row never burns */
    }
    return (uint32_t)(rows - 1U - row) < height;
}

log_cell_t log_bed_cell(size_t x, size_t y, size_t terminal_rows, size_t first, size_t end,
                        uint32_t wood_permille, uint8_t heat)
{
    log_cell_t cell = {LOG_PART_NONE, 0U, false};
    size_t total;
    size_t kept;
    size_t top;
    size_t row;

    if (y >= terminal_rows) {
        return cell; /* below the screen; with no wood left the log has no rows and nothing is shown */
    }
    total = log_bed_rows(x, first, end, terminal_rows);
    /* The wood left lowers the top of the log: rounded up, so a log never has less than one row. */
    kept = (wood_permille >= 1000U) ? total : (total * wood_permille + 999U) / 1000U;
    top = terminal_rows - kept;
    if (y < top) {
        return cell;
    }
    row = y - top;
    cell.part = log_bed_part(x, first, end, row, kept);
    if (cell.part != LOG_PART_NONE) {
        cell.light = log_bed_light(x, first, end, row, kept, heat);
        cell.burnt = log_bed_burnt(x, first, end, row, kept);
    }
    return cell;
}

/** @brief Lick threshold of the cell (x, y) for @p logs logs: a fixed value inside the window. */
static uint32_t lick_threshold(size_t x, size_t y, size_t logs)
{
    const size_t missing = (logs < FIRE_MAX_LOGS) ? FIRE_MAX_LOGS - logs : 0U;
    /* Fewer logs, cooler fire: the window of thresholds moves down by STEP per missing log. */
    const uint32_t low = FIRE_LOG_LICK_HEAT_MIN - (uint32_t)missing * FIRE_LOG_LICK_STEP;
    const uint32_t span = FIRE_LOG_LICK_HEAT_MAX - FIRE_LOG_LICK_HEAT_MIN + 1U;
    uint32_t hash = ((uint32_t)x * 2654435761U) ^ ((uint32_t)y * 2246822519U);

    /* Knuth's multiplicative hash, mixed once more: a spread-out, fixed threshold per cell. */
    hash ^= hash >> 15U;
    hash *= 2654435761U;
    return low + ((hash >> 16U) % span);
}

bool log_bed_licks(size_t x, size_t y, uint8_t heat, size_t logs)
{
    return (uint32_t)heat >= lick_threshold(x, y, logs);
}

uint8_t log_bed_glow(size_t x, size_t y, uint8_t heat, size_t logs)
{
    const uint32_t threshold = lick_threshold(x, y, logs);
    uint32_t deficit;

    if ((uint32_t)heat >= threshold) {
        return 0U; /* the flame shows here */
    }
    deficit = threshold - (uint32_t)heat;
    if (deficit <= 1U) {
        return 2U;
    }
    return (deficit <= FIRE_LOG_GLOW_MARGIN) ? 1U : 0U;
}
