/**
 * @file embedded_assets.h
 * @brief Sound files compiled into the executable.
 *
 * The table is generated at build time by tools/bin2c.c from the files in assets/ (see
 * CMakeLists.txt), so the program does not depend on the working directory.
 */
#ifndef LITTLE_FIRE_EMBEDDED_ASSETS_H
#define LITTLE_FIRE_EMBEDDED_ASSETS_H

#include <stddef.h>

/** @brief One embedded file: its base name, its bytes and their count. */
typedef struct {
    const char *name;           /**< Base name, for example "sndFirePop.flac". */
    const unsigned char *data;  /**< File contents (static storage, never freed). */
    size_t size;                /**< Number of bytes in data. */
} embedded_asset_t;

/**
 * @brief Looks up an embedded file by its base name.
 * @return The entry, or NULL if @p name is NULL or no such file was embedded.
 */
const embedded_asset_t *embedded_asset_find(const char *name);

#endif /* LITTLE_FIRE_EMBEDDED_ASSETS_H */
