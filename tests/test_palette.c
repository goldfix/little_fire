/**
 * @file test_palette.c
 * @brief Unit tests for the heat-to-color mapping (palette.c), without curses.
 *
 * Checks are counted instead of using assert(), so they keep running in Release builds.
 */

#include <math.h>
#include <stdio.h>

#include "config.h"
#include "palette.h"

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        ++g_checks;                                                         \
        if (!(condition)) {                                                 \
            ++g_failures;                                                   \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        }                                                                   \
    } while (0)

/**
 * @brief Approximate brightness of a color of the xterm 6x6x6 cube (indices 16..231).
 *
 * Uses the usual luma weights on the cube levels (0..5 per channel).
 */
static double cube_brightness(int color)
{
    /* Channel levels of the xterm 6x6x6 cube (not linear: 0, 95, 135, 175, 215, 255). */
    static const double level[6] = {0.0, 95.0, 135.0, 175.0, 215.0, 255.0};
    const int value = color - 16;
    const double red = level[value / 36];
    const double green = level[(value / 6) % 6];
    const double blue = level[value % 6];

    return 0.3 * red + 0.59 * green + 0.11 * blue;
}

static void test_fire_256_ramp(void)
{
    unsigned int heat;
    double previous = -1.0;

    CHECK(palette_fire_color(0U, true) == 16);
    CHECK(palette_fire_color((uint8_t)FIRE_MAX_HEAT, true) == 230);

    for (heat = 0U; heat <= FIRE_MAX_HEAT; ++heat) {
        const int color = palette_fire_color((uint8_t)heat, true);
        const double brightness = cube_brightness(color);

        CHECK(color >= 16 && color <= 231); /* stays in the cube: black to bright yellow */
        CHECK(brightness >= previous);      /* the ramp never gets darker as heat rises */
        previous = brightness;
    }
}

static void test_fire_256_ramp_has_18_shades(void)
{
    int seen[256] = {0};
    int distinct = 0;
    unsigned int heat;

    for (heat = 0U; heat <= FIRE_MAX_HEAT; ++heat) {
        const int color = palette_fire_color((uint8_t)heat, true);

        if (!seen[color]) {
            seen[color] = 1;
            distinct++;
        }
    }
    CHECK(distinct == 18);
}

static void test_fire_values_above_maximum_are_clamped(void)
{
    CHECK(palette_fire_color(200U, true) == palette_fire_color((uint8_t)FIRE_MAX_HEAT, true));
    CHECK(palette_fire_color(255U, false) == palette_fire_color((uint8_t)FIRE_MAX_HEAT, false));
}

static void test_fire_fallback_bands(void)
{
    CHECK(palette_fire_color(0U, false) == 0);  /* COLOR_BLACK */
    CHECK(palette_fire_color(8U, false) == 0);
    CHECK(palette_fire_color(9U, false) == 1);  /* COLOR_RED */
    CHECK(palette_fire_color(17U, false) == 1);
    CHECK(palette_fire_color(18U, false) == 3); /* COLOR_YELLOW */
    CHECK(palette_fire_color(26U, false) == 3);
    CHECK(palette_fire_color(27U, false) == 7); /* COLOR_WHITE */
    CHECK(palette_fire_color((uint8_t)FIRE_MAX_HEAT, false) == 7);
}

static void test_smoke_palette(void)
{
    unsigned int heat;
    int previous = 231;

    CHECK(palette_smoke_color(0U, true) == 16);
    CHECK(palette_smoke_color(1U, true) == 232);
    CHECK(palette_smoke_color((uint8_t)FIRE_MAX_HEAT, true) == 255);

    for (heat = 1U; heat <= FIRE_MAX_HEAT; ++heat) {
        const int color = palette_smoke_color((uint8_t)heat, true);

        CHECK(color >= 232 && color <= 255); /* grayscale ramp only */
        CHECK(color >= previous);
        previous = color;
    }
}

static void test_smoke_fallback(void)
{
    CHECK(palette_smoke_color(0U, false) == 0);
    CHECK(palette_smoke_color(1U, false) == 7);
    CHECK(palette_smoke_color((uint8_t)FIRE_MAX_HEAT, false) == 7);
}

static void test_charred_shades(void)
{
    size_t column;

    for (column = 0U; column < 60U; ++column) {
        const int color = palette_charred_color(column, true);

        CHECK(color == 234 || color == 235 || color == 236);
    }
    CHECK(palette_charred_color(0U, false) == 0); /* COLOR_BLACK fallback */
}

/** @brief Embers are red and orange colours the flames already use; the fallback is red. */
static void test_ember_colors(void)
{
    CHECK(palette_ember_color(1U, true) == 124);
    CHECK(palette_ember_color(2U, true) == 166);
    CHECK(palette_ember_color(9U, true) == 166); /* anything above bright is bright */
    CHECK(palette_ember_color(0U, true) == 124);
    CHECK(palette_ember_color(1U, false) == 1);  /* COLOR_RED */
    CHECK(palette_ember_color(2U, false) == 1);
}

/** @brief Log light levels: each level has its own colour; charred wood stays charred; fallback is red and black. */
static void test_log_colors(void)
{
    int levels[LOG_LIGHT_LEVELS];
    size_t level;
    size_t other;

    for (level = 0U; level < LOG_LIGHT_LEVELS; ++level) {
        levels[level] = palette_log_color((uint8_t)level, false, 0U, true);
    }
    for (level = 0U; level < LOG_LIGHT_LEVELS; ++level) {
        for (other = level + 1U; other < LOG_LIGHT_LEVELS; ++other) {
            CHECK(levels[level] != levels[other]);
        }
    }
    CHECK(palette_log_color(LOG_LIGHT_LEVELS - 1U, true, 0U, true) == palette_charred_color(0U, true));
    /* A level past the last one is the lit top, not an out-of-range read. */
    CHECK(palette_log_color(200U, false, 0U, true) == levels[LOG_LIGHT_LEVELS - 1U]);
    CHECK(palette_log_color(200U, false, 0U, false) == 1); /* COLOR_RED */
    CHECK(palette_log_color(0U, false, 0U, false) == 0); /* COLOR_BLACK: deepest shadow */
    CHECK(palette_log_color(LOG_LIGHT_LEVELS - 1U, false, 0U, false) == 1); /* COLOR_RED */
}

static void test_spark_colors(void)
{
    /* 256 colors: near-white yellow, yellow, orange (specification section 5.3 wording). */
    CHECK(palette_spark_color(SPARK_STAGE_BIRTH, true) == 230);
    CHECK(palette_spark_color(SPARK_STAGE_LIFE, true) == 226);
    CHECK(palette_spark_color(SPARK_STAGE_DEATH, true) == 208);

    /* 8-color fallback: white, yellow, red. */
    CHECK(palette_spark_color(SPARK_STAGE_BIRTH, false) == 7);
    CHECK(palette_spark_color(SPARK_STAGE_LIFE, false) == 3);
    CHECK(palette_spark_color(SPARK_STAGE_DEATH, false) == 1);
}

static void test_red_is_the_orange_fire(void)
{
    unsigned int heat;
    int stage;

    for (heat = 0U; heat <= FIRE_MAX_HEAT; ++heat) {
        CHECK(palette_flame_color(FLAME_RED, (uint8_t)heat, true) == palette_fire_color((uint8_t)heat, true));
        CHECK(palette_flame_color(FLAME_RED, (uint8_t)heat, false) == palette_fire_color((uint8_t)heat, false));
    }
    for (stage = 0; stage < 3; ++stage) {
        CHECK(palette_flame_spark_color(FLAME_RED, (spark_stage_t)stage, true)
              == palette_spark_color((spark_stage_t)stage, true));
        CHECK(palette_flame_spark_color(FLAME_RED, (spark_stage_t)stage, false)
              == palette_spark_color((spark_stage_t)stage, false));
    }
}

static void test_green_fire_ramp(void)
{
    unsigned int heat;
    double previous = -1.0;

    CHECK(palette_flame_color(FLAME_GREEN, 0U, true) == 16);
    CHECK(palette_flame_color(FLAME_GREEN, (uint8_t)FIRE_MAX_HEAT, true) == 231); /* white core */
    for (heat = 0U; heat <= FIRE_MAX_HEAT; ++heat) {
        const int color = palette_flame_color(FLAME_GREEN, (uint8_t)heat, true);
        const int value = color - 16;

        CHECK(color >= 16 && color <= 231);                  /* stays in the cube */
        if (color != 16) {
            CHECK(value / 6 % 6 >= value / 36);              /* green is never less than red */
            CHECK(value / 6 % 6 >= value % 6);               /* green is never less than blue */
        }
        CHECK(cube_brightness(color) >= previous);           /* never darker as the heat rises */
        previous = cube_brightness(color);
        if (heat >= 3U) {
            CHECK(color != palette_fire_color((uint8_t)heat, true)); /* really another fire */
        }
        if (heat >= 3U && heat < 35U) { /* the white core (35..36) is shared by the coloured fires */
            CHECK(color != palette_flame_color(FLAME_BLUE, (uint8_t)heat, true));
        }
    }
    CHECK(palette_flame_color(FLAME_GREEN, 200U, true) == palette_flame_color(FLAME_GREEN, (uint8_t)FIRE_MAX_HEAT, true));
}

static void test_green_fire_fallback(void)
{
    CHECK(palette_flame_color(FLAME_GREEN, 0U, false) == 0);  /* COLOR_BLACK */
    CHECK(palette_flame_color(FLAME_GREEN, 8U, false) == 0);
    CHECK(palette_flame_color(FLAME_GREEN, 9U, false) == 2);  /* COLOR_GREEN */
    CHECK(palette_flame_color(FLAME_GREEN, 26U, false) == 2);
    CHECK(palette_flame_color(FLAME_GREEN, 27U, false) == 7); /* COLOR_WHITE */
    CHECK(palette_flame_color(FLAME_GREEN, (uint8_t)FIRE_MAX_HEAT, false) == 7);
}

static void test_green_spark_colors(void)
{
    CHECK(palette_flame_spark_color(FLAME_GREEN, SPARK_STAGE_BIRTH, true) == 231); /* white */
    CHECK(palette_flame_spark_color(FLAME_GREEN, SPARK_STAGE_LIFE, true) == 157);  /* pale green */
    CHECK(palette_flame_spark_color(FLAME_GREEN, SPARK_STAGE_DEATH, true) == 46);  /* green */
    CHECK(palette_flame_spark_color(FLAME_GREEN, SPARK_STAGE_BIRTH, false) == 7);
    CHECK(palette_flame_spark_color(FLAME_GREEN, SPARK_STAGE_LIFE, false) == 2);
    CHECK(palette_flame_spark_color(FLAME_GREEN, SPARK_STAGE_DEATH, false) == 2);
}

static void test_mix_at_the_ends(void)
{
    const flame_mix_t at_rest = {FLAME_GREEN, FLAME_GREEN, 0.0};
    const flame_mix_t blue_to_green_start = {FLAME_BLUE, FLAME_GREEN, 0.0};
    const flame_mix_t blue_to_green_end = {FLAME_BLUE, FLAME_GREEN, 1.0};
    const flame_mix_t blue_to_green_nan = {FLAME_BLUE, FLAME_GREEN, NAN};
    size_t x;
    size_t y;
    unsigned int heat;

    for (x = 0U; x < 5U; ++x) {
        for (y = 0U; y < 5U; ++y) {
            for (heat = 0U; heat <= FIRE_MAX_HEAT; heat += 4U) {
                CHECK(palette_flame_at(&at_rest, x, y, (uint8_t)heat) == FLAME_GREEN);
                CHECK(palette_flame_at(&blue_to_green_start, x, y, (uint8_t)heat) == FLAME_BLUE);
                CHECK(palette_flame_at(&blue_to_green_end, x, y, (uint8_t)heat) == FLAME_GREEN);
                CHECK(palette_flame_at(&blue_to_green_nan, x, y, (uint8_t)heat) == FLAME_BLUE);
            }
        }
    }
}

static void test_blue_fire_ramp(void)
{
    int seen[256] = {0};
    int distinct = 0;
    unsigned int heat;
    double previous = -1.0;

    CHECK(palette_flame_color(FLAME_BLUE, 0U, true) == 16);
    CHECK(palette_flame_color(FLAME_BLUE, (uint8_t)FIRE_MAX_HEAT, true) == 231); /* white core */
    for (heat = 0U; heat <= FIRE_MAX_HEAT; ++heat) {
        const int color = palette_flame_color(FLAME_BLUE, (uint8_t)heat, true);
        const int value = color - 16;

        CHECK(color >= 16 && color <= 231);                  /* stays in the cube */
        CHECK(value % 6 >= value / 36);                      /* never more red than blue */
        CHECK(cube_brightness(color) >= previous);           /* never darker as the heat rises */
        previous = cube_brightness(color);
        if (!seen[color]) {
            seen[color] = 1;
            distinct++;
        }
        if (heat >= 3U) {
            CHECK(color != palette_fire_color((uint8_t)heat, true)); /* really another fire */
        }
    }
    CHECK(distinct == 18); /* same number of shades as the orange fire */
    CHECK(palette_flame_color(FLAME_BLUE, 200U, true) == palette_flame_color(FLAME_BLUE, (uint8_t)FIRE_MAX_HEAT, true));
}

static void test_blue_fire_fallback(void)
{
    CHECK(palette_flame_color(FLAME_BLUE, 0U, false) == 0);  /* COLOR_BLACK */
    CHECK(palette_flame_color(FLAME_BLUE, 8U, false) == 0);
    CHECK(palette_flame_color(FLAME_BLUE, 9U, false) == 4);  /* COLOR_BLUE */
    CHECK(palette_flame_color(FLAME_BLUE, 17U, false) == 4);
    CHECK(palette_flame_color(FLAME_BLUE, 18U, false) == 6); /* COLOR_CYAN */
    CHECK(palette_flame_color(FLAME_BLUE, 26U, false) == 6);
    CHECK(palette_flame_color(FLAME_BLUE, 27U, false) == 7); /* COLOR_WHITE */
    CHECK(palette_flame_color(FLAME_BLUE, (uint8_t)FIRE_MAX_HEAT, false) == 7);
}

static void test_blue_spark_colors(void)
{
    CHECK(palette_flame_spark_color(FLAME_BLUE, SPARK_STAGE_BIRTH, true) == 231); /* white */
    CHECK(palette_flame_spark_color(FLAME_BLUE, SPARK_STAGE_LIFE, true) == 123);  /* pale cyan */
    CHECK(palette_flame_spark_color(FLAME_BLUE, SPARK_STAGE_DEATH, true) == 39);  /* azure */
    CHECK(palette_flame_spark_color(FLAME_BLUE, SPARK_STAGE_BIRTH, false) == 7);
    CHECK(palette_flame_spark_color(FLAME_BLUE, SPARK_STAGE_LIFE, false) == 6);
    CHECK(palette_flame_spark_color(FLAME_BLUE, SPARK_STAGE_DEATH, false) == 4);
}

/** @brief True if the cell takes the blue colour when the flames change from red to blue at @p tint. */
static bool is_blue(size_t x, size_t y, uint8_t heat, double tint)
{
    const flame_mix_t mix = {FLAME_RED, FLAME_BLUE, tint};

    return palette_flame_at(&mix, x, y, heat) == FLAME_BLUE;
}

static void test_flame_is_blue_at_the_ends(void)
{
    size_t x;
    size_t y;
    unsigned int heat;

    for (x = 0U; x < 40U; ++x) {
        for (y = 0U; y < 30U; ++y) {
            for (heat = 0U; heat <= FIRE_MAX_HEAT; heat += 6U) {
                CHECK(!is_blue(x, y, (uint8_t)heat, 0.0));
                CHECK(is_blue(x, y, (uint8_t)heat, 1.0));
            }
        }
    }
    /* Out of range and NaN: below zero and NaN count as zero, above one as one. */
    CHECK(!is_blue(3U, 4U, 30U, -1.0));
    CHECK(!is_blue(3U, 4U, 30U, NAN));
    CHECK(is_blue(3U, 4U, 30U, 7.0));
    CHECK(is_blue(3U, 4U, 30U, INFINITY));
}

static void test_blue_starts_at_the_hot_core(void)
{
    /* The threshold is (1 - tint) * (FIRE_MAX_HEAT + FIRE_TINT_JITTER). A cell at or above it is
       blue whatever its jitter; a cell more than FIRE_TINT_JITTER - 1 below it never is. */
    const double tint = 0.5;
    const double threshold = (1.0 - tint) * (double)(FIRE_MAX_HEAT + FIRE_TINT_JITTER);
    size_t x;
    size_t y;
    unsigned int heat;
    int blue_at_edge = 0;
    int orange_at_edge = 0;

    for (x = 0U; x < 60U; ++x) {
        for (y = 0U; y < 40U; ++y) {
            for (heat = 0U; heat <= FIRE_MAX_HEAT; ++heat) {
                const bool blue = is_blue(x, y, (uint8_t)heat, tint);

                if ((double)heat >= threshold) {
                    CHECK(blue);
                } else if ((double)(heat + FIRE_TINT_JITTER - 1U) < threshold) {
                    CHECK(!blue);
                } else if (blue) {
                    blue_at_edge++;
                } else {
                    orange_at_edge++;
                }
            }
        }
    }
    /* The edge is ragged: at the border heat both colors appear. */
    CHECK(blue_at_edge > 0 && orange_at_edge > 0);
    /* Heat above the maximum counts as the maximum: the cell (0, 0) has no jitter, so at tint 0.05
       (threshold 39.9) the maximum heat 36 is not enough. */
    CHECK(!is_blue(0U, 0U, 255U, 0.05));
}

static void test_blue_only_grows_with_the_tint(void)
{
    size_t x;
    size_t y;
    unsigned int heat;

    for (x = 0U; x < 20U; ++x) {
        for (y = 0U; y < 20U; ++y) {
            for (heat = 0U; heat <= FIRE_MAX_HEAT; heat += 3U) {
                bool was_blue = false;
                int step;

                for (step = 0; step <= 20; ++step) {
                    const bool blue = is_blue(x, y, (uint8_t)heat, step / 20.0);

                    CHECK(blue || !was_blue); /* once blue, it stays blue as the tint grows */
                    was_blue = blue;
                }
            }
        }
    }
}

int main(void)
{
    test_fire_256_ramp();
    test_fire_256_ramp_has_18_shades();
    test_fire_values_above_maximum_are_clamped();
    test_fire_fallback_bands();
    test_smoke_palette();
    test_smoke_fallback();
    test_log_colors();
    test_ember_colors();
    test_charred_shades();
    test_spark_colors();
    test_blue_fire_ramp();
    test_blue_fire_fallback();
    test_blue_spark_colors();
    test_flame_is_blue_at_the_ends();
    test_blue_starts_at_the_hot_core();
    test_blue_only_grows_with_the_tint();
    test_red_is_the_orange_fire();
    test_green_fire_ramp();
    test_green_fire_fallback();
    test_green_spark_colors();
    test_mix_at_the_ends();

    printf("test_palette: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
