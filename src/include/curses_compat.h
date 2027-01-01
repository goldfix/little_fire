/**
 * @file curses_compat.h
 * @brief Selects the curses header for the current platform.
 *
 * Windows uses PDCursesMod (<curses.h>); macOS and Linux use ncurses (<ncurses.h>).
 */

#ifndef LITTLE_FIRE_CURSES_COMPAT_H
#define LITTLE_FIRE_CURSES_COMPAT_H

#ifdef _WIN32
#include <curses.h>
#else
#include <ncurses.h>
#endif

#endif /* LITTLE_FIRE_CURSES_COMPAT_H */
