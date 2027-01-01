/**
 * @file miniaudio_impl.c
 * @brief Compilation unit of miniaudio (source_app/miniaudio, read-only submodule).
 *
 * LITTLE_FIRE PATCH: none. This file only switches the miniaudio implementation on. It is built
 * with relaxed warnings (MSVC /W3, never /WX), see CMakeLists.txt (target little_fire_miniaudio).
 * Encoding is not used, so it is left out.
 */
#define MA_NO_ENCODING
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
