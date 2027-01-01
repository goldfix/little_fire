/**
 * @file log_bed.h
 * @brief Shape, light and fire of the log bed: one log with a jagged top edge that rises to the right,
 *        rounded ends, a cylinder-like light with a streaked bark, a top that lowers as the wood
 *        burns, the fire licking the wood and embers next to it (curses-independent).
 *
 * Only the geometry and the levels live here. The renderer picks the colours (palette_log_color(),
 * palette_ember_color()) and decides what is drawn.
 */

#ifndef LITTLE_FIRE_LOG_BED_H
#define LITTLE_FIRE_LOG_BED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @brief Number of light levels of a log cell: 0 is the deepest shadow, the last one the lit top. */
#define LOG_LIGHT_LEVELS 6U

/** @brief Whether a cell of the log band is wood or empty (outside the log, or a rounded end). */
typedef enum {
    LOG_PART_NONE = 0, /**< Not wood: outside the bed, the band or the wood left, or a rounded end. */
    LOG_PART_WOOD      /**< Wood: drawn with the light level of the cell. */
} log_part_t;

/** @brief What one cell of the log band shows. */
typedef struct {
    log_part_t part; /**< LOG_PART_NONE or LOG_PART_WOOD. */
    uint8_t light;   /**< Light level, 0 to LOG_LIGHT_LEVELS - 1 (0 for no wood). */
    bool burnt;      /**< The cell is in a charred tongue (log_bed_burnt()). */
} log_cell_t;

/**
 * @brief Height of the full log band in column @p x, in terminal rows.
 *
 * The top of the log rises from the left edge of the bed to its right edge, and each column moves
 * one row up or down at random, fixed per column: the top edge is jagged and the right side is the
 * tallest. The height goes from FIRE_WOOD_ROWS_MIN to FIRE_WOOD_ROWS_MAX, but the band takes at most
 * FIRE_WOOD_MAX_SHARE_PERCENT of @p terminal_rows (never fewer than FIRE_WOOD_ROWS_FLOOR rows).
 * Columns outside the bed have the minimum height.
 *
 * @param x             Simulation column.
 * @param first         First column of the bed.
 * @param end           First column after the bed.
 * @param terminal_rows Terminal rows the band stands on (the grid height plus the strip row).
 */
size_t log_bed_rows(size_t x, size_t first, size_t end, size_t terminal_rows);

/**
 * @brief True when row @p y (terminal row, 0 at the top) is inside the full band of column @p x.
 *
 * A cheap test: the renderer asks it before it works out the wood of the column.
 */
bool log_bed_in_band(size_t x, size_t y, size_t terminal_rows, size_t first, size_t end);

/**
 * @brief Part of the log bed at column @p x and row @p row of a band of @p rows rows.
 *
 * The log spans the columns [first, end). Row 0 is the top of the band, row rows - 1 its bottom.
 * The ends of a log at least three columns wide are rounded: their top and bottom cells are not
 * wood.
 *
 * @return LOG_PART_NONE outside the bed, outside the band or at a rounded end; otherwise LOG_PART_WOOD.
 */
log_part_t log_bed_part(size_t x, size_t first, size_t end, size_t row, size_t rows);

/**
 * @brief Light level of the wood cell at column @p x and row @p row (0 to LOG_LIGHT_LEVELS - 1).
 *
 * The top of the log is lit by the flames and the bottom is in shadow; the ends turn away from the
 * light; a hotter cell is lit more by the fire; the bark has fixed streaks along the log and a
 * little noise per cell. The same inputs always give the same level. Outside the log the level is 0.
 *
 * @param heat Heat of the cell (the fire lights the wood).
 */
uint8_t log_bed_light(size_t x, size_t first, size_t end, size_t row, size_t rows, uint8_t heat);

/**
 * @brief What the cell at column @p x and terminal row @p y shows, given the wood left in the column.
 *
 * The log stands on the last terminal row. Its height is log_bed_rows() while the wood is full and
 * falls with @p wood_permille, so the top lowers as the wood burns (the new top is lit like the old
 * one); the rounded ends, the light and the charred tongues follow the lowered log.
 *
 * @param terminal_rows Terminal rows the band stands on (the grid height plus the strip row).
 * @param wood_permille Wood left in the column, 0 to 1000 (fire_sim_wood_permille()); 0 is no wood.
 * @param heat          Heat of the cell.
 */
log_cell_t log_bed_cell(size_t x, size_t y, size_t terminal_rows, size_t first, size_t end,
                        uint32_t wood_permille, uint8_t heat);

/**
 * @brief True when the fire licks the log cell (@p x, @p y) at heat @p heat: the flame shows on the wood.
 *
 * Each cell has a fixed threshold inside a window that depends on the number of logs (see
 * FIRE_LOG_LICK_HEAT_MIN, FIRE_LOG_LICK_STEP). The heat moves, so the licks come and go; the same
 * heat gives the same answer for the same cell and log count.
 *
 * @param logs Logs in the fireplace (0 to FIRE_MAX_LOGS).
 */
bool log_bed_licks(size_t x, size_t y, uint8_t heat, size_t logs);

/**
 * @brief Glow of a wood cell that the fire does not lick yet: 0 none, 1 dim, 2 bright.
 *
 * A cell glows when its heat is within FIRE_LOG_GLOW_MARGIN of its lick threshold (bright at one
 * unit below). A licked cell has no glow: the flame shows there.
 */
uint8_t log_bed_glow(size_t x, size_t y, uint8_t heat, size_t logs);

/**
 * @brief True when the wood cell at column @p x and row @p row is in a charred tongue.
 *
 * The charred tongues rise from the bottom of the log with curved, uneven tops (a fixed shape per
 * column). The bottom row is always inside a tongue, the top row never is. The renderer shows them
 * only on charred columns.
 */
bool log_bed_burnt(size_t x, size_t first, size_t end, size_t row, size_t rows);

#endif /* LITTLE_FIRE_LOG_BED_H */
