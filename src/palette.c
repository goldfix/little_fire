/**
 * @file palette.c
 * @brief Heat-to-color tables for the fire, the smoke and the wood bed.
 */

#include "palette.h"

#include "config.h"
#include "spark.h"

/* Standard curses color numbers, repeated here so this file does not include curses. */
#define ANSI_BLACK 0
#define ANSI_RED 1
#define ANSI_GREEN 2
#define ANSI_YELLOW 3
#define ANSI_BLUE 4
#define ANSI_CYAN 6
#define ANSI_WHITE 7

/**
 * @brief 256-color fire ramp: FIRE_MAX_HEAT + 1 heat levels over 18 shades.
 *
 * The shades are ordered by luminance, so the flame never gets darker as the heat rises (the
 * tests check this). Each shade lasts two heat levels; black lasts three.
 */
static const uint8_t fire_ramp_256[FIRE_MAX_HEAT + 1U] = {
    16, 16, 16,                             /* 0..2:   black */
    52, 52,                                 /* 3..4:   very dark red */
    88, 88,                                 /* 5..6:   dark red */
    124, 124,                               /* 7..8:   deep red */
    160, 160,                               /* 9..10:  red */
    196, 196,                               /* 11..12: bright red */
    166, 166,                               /* 13..14: burnt orange */
    202, 202,                               /* 15..16: red-orange */
    172, 172,                               /* 17..18: dark amber */
    208, 208,                               /* 19..20: orange */
    178, 178,                               /* 21..22: gold */
    214, 214,                               /* 23..24: amber */
    220, 220,                               /* 25..26: golden yellow */
    226, 226,                               /* 27..28: bright yellow */
    227, 227,                               /* 29..30: light yellow */
    228, 228,                               /* 31..32: pale yellow */
    229, 229,                               /* 33..34: warm yellow-white */
    230, 230                                /* 35..36: bright yellow-white */
};

/**
 * @brief 256-color blue fire ramp: same layout as fire_ramp_256 (black three levels, 17 shades of
 *        two levels), from navy through azure and cyan to white. Ordered by luminance.
 */
static const uint8_t fire_ramp_blue_256[FIRE_MAX_HEAT + 1U] = {
    16, 16, 16,     /* 0..2:   black */
    17, 17,         /* 3..4:   navy */
    18, 18,         /* 5..6 */
    19, 19,         /* 7..8 */
    20, 20,         /* 9..10 */
    21, 21,         /* 11..12: blue */
    26, 26,         /* 13..14 */
    27, 27,         /* 15..16 */
    33, 33,         /* 17..18: azure */
    39, 39,         /* 19..20 */
    45, 45,         /* 21..22 */
    51, 51,         /* 23..24: cyan */
    81, 81,         /* 25..26 */
    87, 87,         /* 27..28 */
    123, 123,       /* 29..30: pale cyan */
    159, 159,       /* 31..32 */
    195, 195,       /* 33..34 */
    231, 231        /* 35..36: white */
};

/**
 * @brief 256-color green fire ramp: same layout as fire_ramp_blue_256 (black three levels, 17 shades
 *        of two levels), from dark green through lime and pale green to white. Ordered by luminance.
 */
static const uint8_t fire_ramp_green_256[FIRE_MAX_HEAT + 1U] = {
    16, 16, 16,     /* 0..2:   black */
    22, 22,         /* 3..4:   dark green */
    28, 28,         /* 5..6 */
    34, 34,         /* 7..8 */
    40, 40,         /* 9..10 */
    46, 46,         /* 11..12: green */
    47, 47,         /* 13..14 */
    82, 82,         /* 15..16: lime */
    83, 83,         /* 17..18 */
    118, 118,       /* 19..20 */
    119, 119,       /* 21..22 */
    120, 120,       /* 23..24: pale green */
    157, 157,       /* 25..26 */
    158, 158,       /* 27..28 */
    194, 194,       /* 29..30: very pale green */
    195, 195,       /* 31..32 */
    230, 230,       /* 33..34: pale yellow-white */
    231, 231        /* 35..36: white */
};

/** @brief Charred wood shades, varied by column. */
static const uint8_t charred_256[3] = {234U, 235U, 236U};

/** @brief Map a heat value onto a range of 8 basic colors; the boundaries are split evenly. */
static int fallback_fire_color(uint8_t heat)
{
    if (heat <= 8U) {
        return ANSI_BLACK;
    }
    if (heat <= 17U) {
        return ANSI_RED;
    }
    if (heat <= 26U) {
        return ANSI_YELLOW;
    }
    return ANSI_WHITE;
}

/** @brief Blue fire in the 8-color fallback: black, blue, cyan, white. */
static int fallback_blue_color(uint8_t heat)
{
    if (heat <= 8U) {
        return ANSI_BLACK;
    }
    if (heat <= 17U) {
        return ANSI_BLUE;
    }
    if (heat <= 26U) {
        return ANSI_CYAN;
    }
    return ANSI_WHITE;
}

/** @brief Green fire in the 8-color fallback: black, green, white. */
static int fallback_green_color(uint8_t heat)
{
    if (heat <= 8U) {
        return ANSI_BLACK;
    }
    if (heat <= 26U) {
        return ANSI_GREEN;
    }
    return ANSI_WHITE;
}

static uint8_t clamp_heat(uint8_t heat)
{
    return (heat > FIRE_MAX_HEAT) ? (uint8_t)FIRE_MAX_HEAT : heat;
}

int palette_fire_color(uint8_t heat, bool use256)
{
    heat = clamp_heat(heat);
    if (!use256) {
        return fallback_fire_color(heat);
    }
    return fire_ramp_256[heat];
}

int palette_smoke_color(uint8_t heat, bool use256)
{
    heat = clamp_heat(heat);
    if (heat == 0U) {
        return use256 ? 16 : ANSI_BLACK;
    }
    if (!use256) {
        return ANSI_WHITE;
    }
    /* Heat 1..FIRE_MAX_HEAT spans the grayscale ramp 232..255 (24 steps). */
    return 232 + (int)(((unsigned int)heat - 1U) * 23U / (FIRE_MAX_HEAT - 1U));
}

int palette_charred_color(size_t column, bool use256)
{
    if (!use256) {
        return ANSI_BLACK;
    }
    return charred_256[(column * 5U) % 3U];
}

/** @brief Log colours per light level, from the deepest shadow to the lit top (xterm-256). */
static const uint8_t log_levels_256[LOG_LIGHT_LEVELS] = {233U, 52U, 88U, 94U, 130U, 137U};

int palette_log_color(uint8_t level, bool charred, size_t column, bool use256)
{
    const uint8_t last = (uint8_t)(LOG_LIGHT_LEVELS - 1U);

    if (level > last) {
        level = last;
    }
    if (!use256) {
        return (charred || level == 0U) ? ANSI_BLACK : ANSI_RED;
    }
    if (charred) {
        return palette_charred_color(column, true);
    }
    return log_levels_256[level];
}

/** @brief Ember colours: dim red (124) and bright orange (166), both used by the flames. */
static const uint8_t ember_256[2] = {124U, 166U};

int palette_ember_color(uint8_t glow, bool use256)
{
    if (!use256) {
        return ANSI_RED;
    }
    return ember_256[(glow >= 2U) ? 1 : 0];
}

/** @brief Spark colors of the orange fire. */
static int orange_spark_color(spark_stage_t stage, bool use256)
{
    if (!use256) {
        switch (stage) {
        case SPARK_STAGE_BIRTH:
            return ANSI_WHITE;
        case SPARK_STAGE_LIFE:
            return ANSI_YELLOW;
        case SPARK_STAGE_DEATH:
        default:
            return ANSI_RED;
        }
    }
    switch (stage) {
    case SPARK_STAGE_BIRTH:
        return 230; /* very light yellow, almost white */
    case SPARK_STAGE_LIFE:
        return 226; /* yellow */
    case SPARK_STAGE_DEATH:
    default:
        return 208; /* orange */
    }
}

/** @brief Spark colors of the blue fire. */
static int blue_spark_color(spark_stage_t stage, bool use256)
{
    if (!use256) {
        switch (stage) {
        case SPARK_STAGE_BIRTH:
            return ANSI_WHITE;
        case SPARK_STAGE_LIFE:
            return ANSI_CYAN;
        case SPARK_STAGE_DEATH:
        default:
            return ANSI_BLUE;
        }
    }
    switch (stage) {
    case SPARK_STAGE_BIRTH:
        return 231; /* white */
    case SPARK_STAGE_LIFE:
        return 123; /* pale cyan */
    case SPARK_STAGE_DEATH:
    default:
        return 39; /* azure */
    }
}

/** @brief Spark colors of the green fire. */
static int green_spark_color(spark_stage_t stage, bool use256)
{
    if (!use256) {
        switch (stage) {
        case SPARK_STAGE_BIRTH:
            return ANSI_WHITE;
        case SPARK_STAGE_LIFE:
        case SPARK_STAGE_DEATH:
        default:
            return ANSI_GREEN;
        }
    }
    switch (stage) {
    case SPARK_STAGE_BIRTH:
        return 231; /* white */
    case SPARK_STAGE_LIFE:
        return 157; /* pale green */
    case SPARK_STAGE_DEATH:
    default:
        return 46; /* green */
    }
}

int palette_spark_color(spark_stage_t stage, bool use256)
{
    return orange_spark_color(stage, use256);
}

/* ---------------------------------------------------------------------------
 * Coloured flames (copper salt): blue and green
 * ------------------------------------------------------------------------- */

int palette_flame_color(flame_color_t flame, uint8_t heat, bool use256)
{
    heat = clamp_heat(heat);
    switch (flame) {
    case FLAME_BLUE:
        return use256 ? fire_ramp_blue_256[heat] : fallback_blue_color(heat);
    case FLAME_GREEN:
        return use256 ? fire_ramp_green_256[heat] : fallback_green_color(heat);
    case FLAME_RED:
    default:
        return palette_fire_color(heat, use256);
    }
}

int palette_flame_spark_color(flame_color_t flame, spark_stage_t stage, bool use256)
{
    switch (flame) {
    case FLAME_BLUE:
        return blue_spark_color(stage, use256);
    case FLAME_GREEN:
        return green_spark_color(stage, use256);
    case FLAME_RED:
    default:
        return palette_spark_color(stage, use256);
    }
}

/** @brief Fixed pseudo-random jitter of a cell, in [0, FIRE_TINT_JITTER): a hash of its position. */
static uint32_t tint_jitter(size_t x, size_t y)
{
    uint32_t h = ((uint32_t)x * 73856093U) ^ ((uint32_t)y * 19349663U);

    h ^= h >> 15U;
    h *= 2246822519U;
    h ^= h >> 13U;
    return h % FIRE_TINT_JITTER;
}

/** @brief True if a cell takes the new colour at @p progress (see palette_flame_at()). */
static bool takes_new_colour(size_t x, size_t y, uint8_t heat, double progress)
{
    double threshold;

    if (!(progress > 0.0)) { /* also NaN */
        return false;
    }
    if (progress >= 1.0) {
        return true;
    }
    /* The threshold falls from FIRE_MAX_HEAT + FIRE_TINT_JITTER (nothing is new) to 0 (all is new):
       the hottest cells cross it first, so the new colour starts at the core and climbs to the tips. */
    threshold = (1.0 - progress) * (double)(FIRE_MAX_HEAT + FIRE_TINT_JITTER);
    return (double)(clamp_heat(heat) + tint_jitter(x, y)) >= threshold;
}

flame_color_t palette_flame_at(const flame_mix_t *mix, size_t x, size_t y, uint8_t heat)
{
    return takes_new_colour(x, y, heat, mix->progress) ? mix->to : mix->from;
}
