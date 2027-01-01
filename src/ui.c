/**
 * @file ui.c
 * @brief Curses-independent UI model: layout, labels, log indicator and status messages.
 */

#include "ui.h"

#include <stdio.h>
#include <string.h>

ui_layout_t ui_compute_layout(int columns, int lines)
{
    const size_t cols = (columns > 0) ? (size_t)columns : 0U;
    const size_t rows = (lines > 0) ? (size_t)lines : 0U;
    const size_t min_width = UI_MIN_COLUMNS / 2U;
    const size_t min_height = UI_MIN_LINES - 1U;
    ui_layout_t layout;

    layout.too_small = cols < UI_MIN_COLUMNS || rows < UI_MIN_LINES;
    layout.sim_width = cols / 2U;
    layout.sim_height = (rows > 0U) ? rows - 1U : 0U;
    if (layout.sim_width < min_width) {
        layout.sim_width = min_width;
    }
    if (layout.sim_height < min_height) {
        layout.sim_height = min_height;
    }
    return layout;
}

size_t ui_box_width(const char *const *lines, size_t count, size_t padding)
{
    size_t longest = 0U;
    size_t i;

    if (lines == NULL) {
        return 0U;
    }
    for (i = 0U; i < count; ++i) {
        const size_t length = (lines[i] != NULL) ? strlen(lines[i]) : 0U;

        if (length > longest) {
            longest = length;
        }
    }
    return longest + padding;
}

const char *ui_state_label(fire_state_t state)
{
    switch (state) {
    case FIRE_STATE_OFF:
        return "OFF";
    case FIRE_STATE_BURNING:
        return "BURNING";
    case FIRE_STATE_DYING:
        return "DYING";
    case FIRE_STATE_EMBERS:
        return "EMBERS";
    case FIRE_STATE_EXTINGUISHING:
        return "SMOKE";
    default:
        return "?";
    }
}

bool ui_format_logs(char *buffer, size_t size, size_t log_count)
{
    char bars[FIRE_MAX_LOGS + 1U];
    size_t i;
    int written;

    if (buffer == NULL || size == 0U) {
        return false;
    }
    buffer[0] = '\0'; /* an empty string, never garbage, if anything below fails */
    if (log_count > FIRE_MAX_LOGS) {
        return false;
    }
    for (i = 0U; i < FIRE_MAX_LOGS; ++i) {
        bars[i] = (i < log_count) ? '#' : '-';
    }
    bars[FIRE_MAX_LOGS] = '\0';

    written = snprintf(buffer, size, "Logs: [%s] %u/%u", bars,
                       (unsigned int)log_count, (unsigned int)FIRE_MAX_LOGS);
    if (written < 0 || (size_t)written >= size) {
        buffer[0] = '\0'; /* truncated text would mislead: leave an empty string */
        return false;
    }
    return true;
}

void ui_message_clear(ui_message_t *message)
{
    if (message == NULL) {
        return;
    }
    message->text[0] = '\0';
    message->shown_at = 0.0;
    message->active = false;
}

void ui_message_show(ui_message_t *message, const char *text, double now)
{
    if (message == NULL) {
        return;
    }
    (void)snprintf(message->text, sizeof(message->text), "%s", (text != NULL) ? text : "");
    message->shown_at = now;
    message->active = true;
}

const char *ui_message_current(const ui_message_t *message, double now)
{
    if (message == NULL || !message->active || now - message->shown_at >= UI_MESSAGE_SECONDS) {
        return NULL;
    }
    return message->text;
}
