/**
 * @file input.c
 * @brief Key-to-command table.
 */

#include "input.h"

#define ASCII_ESC 27

input_event_t input_from_key(int key)
{
    switch (key) {
    case 'l':
    case 'L':
    case ' ':
        return INPUT_ADD_LOG;
    case 'a':
    case 'A':
        return INPUT_IGNITE;
    case 's':
    case 'S':
        return INPUT_EXTINGUISH;
    case 'b':
    case 'B':
        return INPUT_BLOW;
    case 'c':
    case 'C':
        return INPUT_COPPER;
    case 'h':
    case 'H':
    case '?':
        return INPUT_TOGGLE_HELP;
    case 'm':
    case 'M':
        return INPUT_MUTE;
    case 'i':
    case 'I':
        return INPUT_TOGGLE_STATUS;
    case 'q':
    case 'Q':
    case ASCII_ESC:
        return INPUT_QUIT;
    default:
        return INPUT_NONE;
    }
}
