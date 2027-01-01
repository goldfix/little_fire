/**
 * @file embedded_assets.c
 * @brief Lookup of the embedded sound files (the table itself is generated, see tools/bin2c.c).
 */

#include "embedded_assets.h"

#include <string.h>

/* Defined by the generated file (build/generated/embedded_assets_data.c). */
extern const embedded_asset_t g_embedded_assets[];
extern const size_t g_embedded_asset_count;

const embedded_asset_t *embedded_asset_find(const char *name)
{
    size_t i;

    if (name == NULL) {
        return NULL;
    }
    for (i = 0U; i < g_embedded_asset_count; ++i) {
        if (strcmp(g_embedded_assets[i].name, name) == 0) {
            return &g_embedded_assets[i];
        }
    }
    return NULL;
}
