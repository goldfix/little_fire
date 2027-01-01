/**
 * @file ui.h
 * @brief Curses-independent UI model: terminal layout, state labels, log indicator and messages.
 */

#ifndef LITTLE_FIRE_UI_H
#define LITTLE_FIRE_UI_H

#include <stdbool.h>
#include <stddef.h>

#include "config.h"
#include "fire_sim.h"

/**
 * @brief Terminal layout derived from COLS and LINES (specification section 6.1).
 *
 * The simulation grid is sized so that each heat cell is two terminal columns wide and
 * the last terminal row is reserved for the status bar. Sizes never drop below the
 * minimum terminal size, so the simulation always has a valid grid.
 */
typedef struct {
    size_t sim_width;   /**< Grid width in cells: columns / 2. */
    size_t sim_height;  /**< Grid height in cells: lines - 1. */
    bool too_small;     /**< true if the terminal is below UI_MIN_COLUMNS x UI_MIN_LINES. */
} ui_layout_t;

/** @brief Transient status message shown in the status bar. */
typedef struct {
    char text[UI_MESSAGE_MAX]; /**< Message text, always NUL-terminated. */
    double shown_at;           /**< Real time (seconds) when the message was shown. */
    bool active;               /**< false when no message was ever shown. */
} ui_message_t;

/**
 * @brief Computes the layout for a terminal of the given size.
 * @param columns Terminal width (COLS); negative values count as zero.
 * @param lines   Terminal height (LINES); negative values count as zero.
 */
ui_layout_t ui_compute_layout(int columns, int lines);

/**
 * @brief Status-bar label of a state: OFF, BURNING, DYING, EMBERS or SMOKE.
 */
const char *ui_state_label(fire_state_t state);

/**
 * @brief Formats the log indicator, for example "Logs: [##-] 2/3".
 * On failure (and for a truncated result) the buffer holds an empty string.
 * @return false if the buffer is too small or the count is above FIRE_MAX_LOGS.
 */
bool ui_format_logs(char *buffer, size_t size, size_t log_count);

/**
 * @brief Width of a text box that fits its longest line plus @p padding columns.
 *
 * A NULL entry counts as empty; a NULL @p lines gives 0. Lengths are measured with strlen().
 */
size_t ui_box_width(const char *const *lines, size_t count, size_t padding);

/** @brief Clears the message. A NULL @p message is ignored, like in the other message functions. */
void ui_message_clear(ui_message_t *message);

/** @brief Replaces the message; the text is truncated to UI_MESSAGE_MAX - 1 characters. NULL text counts as empty. */
void ui_message_show(ui_message_t *message, const char *text, double now);

/**
 * @brief Returns the message text if it is still visible at time @p now, otherwise NULL.
 *
 * A message is visible for UI_MESSAGE_SECONDS after it was shown.
 */
const char *ui_message_current(const ui_message_t *message, double now);

#endif /* LITTLE_FIRE_UI_H */
