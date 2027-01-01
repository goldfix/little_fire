/**
 * @file render.h
 * @brief Curses rendering of the application state (grid, status bar, help overlay).
 *
 * Only this module and main.c call curses for drawing. The simulation and the UI model
 * stay curses-independent.
 */

#ifndef LITTLE_FIRE_RENDER_H
#define LITTLE_FIRE_RENDER_H

#include "app.h"
#include "telemetry.h"

/**
 * @brief Detects the color capabilities and defines the color pairs.
 *
 * Call once, after initscr(). Uses the 256-color palette when COLORS >= 256, the 8-color
 * fallback when only basic colors are available, and no colors at all on a monochrome
 * terminal.
 */
void render_init(void);

/**
 * @brief Draws one frame and refreshes the screen once.
 *
 * @param app   Application state; the grid is drawn only if the terminal is large enough.
 * @param now   Real time in seconds, used to hide expired status messages.
 * @param stats Frame-timing figures for the status bar (--stats); NULL or disabled hides them.
 */
void render_frame(const app_t *app, double now, const telemetry_t *stats);

#endif /* LITTLE_FIRE_RENDER_H */
