/**
 * @file input.h
 * @brief Maps keyboard codes to logical commands (specification section 6.3).
 *
 * Works on plain integers, so it does not depend on curses: the caller passes the value
 * returned by getch(). Resize (KEY_RESIZE) is not a command and is handled by the main loop.
 */

#ifndef LITTLE_FIRE_INPUT_H
#define LITTLE_FIRE_INPUT_H

/** @brief Logical commands the user can issue. */
typedef enum {
    INPUT_NONE = 0,     /**< No key, or a key with no binding. */
    INPUT_ADD_LOG,      /**< L, l, Space: add one log. */
    INPUT_IGNITE,       /**< A, a: light the fire. */
    INPUT_EXTINGUISH,   /**< S, s: put the fire out with water. */
    INPUT_BLOW,         /**< B, b: blow on the fire (bellows). */
    INPUT_COPPER,       /**< C, c: change the flame colour (red, blue, green, red). */
    INPUT_TOGGLE_HELP,  /**< H, h, ?: show or hide the help overlay. */
    INPUT_MUTE,         /**< M, m: mute or unmute the sound (the fire is unchanged). */
    INPUT_TOGGLE_STATUS, /**< I, i: show the status bar for UI_STATUS_SECONDS; ignored while it is shown (the fire is unchanged). */
    INPUT_QUIT          /**< Q, q, ESC: leave the program. */
} input_event_t;

/**
 * @brief Returns the command bound to a key code, or INPUT_NONE.
 * @param key Value returned by getch() (ERR, -1, maps to INPUT_NONE).
 */
input_event_t input_from_key(int key);

#endif /* LITTLE_FIRE_INPUT_H */
