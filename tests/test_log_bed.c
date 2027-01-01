/**
 * @file test_log_bed.c
 * @brief Unit tests for the log bed: shape, light, wood left, fire licks and embers (log_bed.c),
 *        without curses.
 *
 * Checks are counted instead of using assert(), so they keep running in Release builds.
 */

#include <stdio.h>

#include "config.h"
#include "log_bed.h"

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

/** @brief Bed of ten columns [10, 20) with a band of five rows. */
#define BED_FIRST 10U
#define BED_END 20U
#define BAND_ROWS 5U

/** @brief A tall terminal: the band keeps its full height. */
#define TALL_TERMINAL 24U

static void test_outside_the_bed_is_none(void)
{
    CHECK(log_bed_part(9U, BED_FIRST, BED_END, 2U, BAND_ROWS) == LOG_PART_NONE);
    CHECK(log_bed_part(20U, BED_FIRST, BED_END, 2U, BAND_ROWS) == LOG_PART_NONE);
    CHECK(log_bed_part(12U, BED_FIRST, BED_END, BAND_ROWS, BAND_ROWS) == LOG_PART_NONE);
    CHECK(log_bed_part(12U, BED_FIRST, BED_END, 0U, 0U) == LOG_PART_NONE);
}

static void test_one_log_is_wood_between_the_ends(void)
{
    size_t x;
    size_t row;

    for (x = BED_FIRST + 1U; x < BED_END - 1U; ++x) {
        for (row = 0U; row < BAND_ROWS; ++row) {
            CHECK(log_bed_part(x, BED_FIRST, BED_END, row, BAND_ROWS) == LOG_PART_WOOD);
        }
    }
}

static void test_rounded_ends_top_and_bottom(void)
{
    /* The end cells of a log at least three columns wide are not wood on the top and bottom rows. */
    CHECK(log_bed_part(10U, BED_FIRST, BED_END, 0U, BAND_ROWS) == LOG_PART_NONE);
    CHECK(log_bed_part(10U, BED_FIRST, BED_END, BAND_ROWS - 1U, BAND_ROWS) == LOG_PART_NONE);
    CHECK(log_bed_part(19U, BED_FIRST, BED_END, 0U, BAND_ROWS) == LOG_PART_NONE);
    CHECK(log_bed_part(19U, BED_FIRST, BED_END, BAND_ROWS - 1U, BAND_ROWS) == LOG_PART_NONE);
    CHECK(log_bed_part(10U, BED_FIRST, BED_END, 2U, BAND_ROWS) == LOG_PART_WOOD);
    CHECK(log_bed_part(11U, BED_FIRST, BED_END, 0U, BAND_ROWS) == LOG_PART_WOOD);
}

static void test_narrow_bed_has_no_rounded_ends(void)
{
    /* Two columns: too narrow for rounded ends, so the top row is wood. */
    CHECK(log_bed_part(5U, 5U, 7U, 0U, BAND_ROWS) == LOG_PART_WOOD);
    CHECK(log_bed_part(6U, 5U, 7U, 0U, BAND_ROWS) == LOG_PART_WOOD);
}

static void test_top_edge_rises_to_the_right(void)
{
    /* Left and right ends of a wide bed: the right end is taller, and every height is in range. */
    const size_t first = 0U;
    const size_t end = 200U;
    size_t x;
    size_t left_sum = 0U;
    size_t right_sum = 0U;
    size_t changes = 0U;
    size_t previous = log_bed_rows(first, first, end, TALL_TERMINAL);

    for (x = first; x < end; ++x) {
        const size_t rows = log_bed_rows(x, first, end, TALL_TERMINAL);

        CHECK(rows >= FIRE_WOOD_ROWS_MIN && rows <= FIRE_WOOD_ROWS_MAX);
        if (x < 50U) {
            left_sum += rows;
        }
        if (x >= end - 50U) {
            right_sum += rows;
        }
        if (x > first && rows != previous) {
            changes++;
        }
        previous = rows;
    }
    CHECK(right_sum > left_sum);
    CHECK(log_bed_rows(first, first, end, TALL_TERMINAL) <= FIRE_WOOD_ROWS_MIN + 1U);
    CHECK(log_bed_rows(end - 1U, first, end, TALL_TERMINAL) >= FIRE_WOOD_ROWS_MAX - 1U);
    /* Jagged: the height changes from one column to the next in many columns, not as a staircase. */
    CHECK(changes > 60U);
}

/** @brief A short terminal keeps the logs to a share of its rows (at least the floor). */
static void test_band_is_capped_on_a_short_terminal(void)
{
    size_t x;

    for (x = 0U; x < 60U; ++x) {
        CHECK(log_bed_rows(x, 0U, 60U, 10U) <= 10U * FIRE_WOOD_MAX_SHARE_PERCENT / 100U);
        CHECK(log_bed_rows(x, 0U, 60U, 10U) >= FIRE_WOOD_ROWS_FLOOR);
        CHECK(log_bed_rows(x, 0U, 60U, 4U) == FIRE_WOOD_ROWS_FLOOR); /* tiny terminal: the floor */
        CHECK(log_bed_rows(x, 0U, 60U, 16U) <= 6U);                  /* 40% of 16 rows */
    }
    CHECK(log_bed_rows(0U, 0U, 60U, 0U) == FIRE_WOOD_ROWS_FLOOR);
}

static void test_in_band(void)
{
    size_t x;

    for (x = BED_FIRST; x < BED_END; ++x) {
        const size_t total = log_bed_rows(x, BED_FIRST, BED_END, TALL_TERMINAL);

        CHECK(log_bed_in_band(x, TALL_TERMINAL - 1U, TALL_TERMINAL, BED_FIRST, BED_END));        /* the strip row */
        CHECK(log_bed_in_band(x, TALL_TERMINAL - total, TALL_TERMINAL, BED_FIRST, BED_END));     /* top row of the band */
        CHECK(!log_bed_in_band(x, TALL_TERMINAL - total - 1U, TALL_TERMINAL, BED_FIRST, BED_END)); /* just above */
        CHECK(!log_bed_in_band(x, TALL_TERMINAL, TALL_TERMINAL, BED_FIRST, BED_END));            /* below the screen */
    }
}

static void test_light_is_in_range(void)
{
    size_t x;
    size_t row;

    for (x = BED_FIRST; x < BED_END; ++x) {
        for (row = 0U; row < BAND_ROWS; ++row) {
            CHECK(log_bed_light(x, BED_FIRST, BED_END, row, BAND_ROWS, 36U) < LOG_LIGHT_LEVELS);
            CHECK(log_bed_light(x, BED_FIRST, BED_END, row, BAND_ROWS, 0U) < LOG_LIGHT_LEVELS);
        }
    }
    CHECK(log_bed_light(9U, BED_FIRST, BED_END, 0U, BAND_ROWS, 36U) == 0U); /* outside: no light */
}

static void test_top_is_lit_bottom_is_in_shadow(void)
{
    /* The top of the log catches the flames' light, the bottom stays dark (no heat). */
    const uint8_t top = log_bed_light(12U, BED_FIRST, BED_END, 0U, BAND_ROWS, 0U);
    const uint8_t bottom = log_bed_light(12U, BED_FIRST, BED_END, BAND_ROWS - 1U, BAND_ROWS, 0U);

    CHECK(top > bottom);
    CHECK(top >= LOG_LIGHT_LEVELS - 2U);
    CHECK(bottom <= 1U);
}

static void test_ends_turn_away_from_the_light(void)
{
    /* At the top row, the end column is darker than the middle of the log. */
    const uint8_t end_cell = log_bed_light(10U, BED_FIRST, BED_END, 1U, BAND_ROWS, 0U);
    const uint8_t middle = log_bed_light(15U, BED_FIRST, BED_END, 1U, BAND_ROWS, 0U);

    CHECK(end_cell < middle);
}

/** @brief The two end columns are dimmed in steps: the last one most, the next one less, the middle not. */
static void test_end_columns_are_dimmed_in_steps(void)
{
    const size_t first = 0U;
    const size_t end = 200U;
    const size_t rows = 6U;
    double outer = 0.0;
    double inner = 0.0;
    double middle = 0.0;
    size_t x;
    size_t row;

    for (row = 0U; row < rows; ++row) {
        outer += log_bed_light(first, first, end, row, rows, 0U) + log_bed_light(end - 1U, first, end, row, rows, 0U);
        inner += log_bed_light(first + 1U, first, end, row, rows, 0U) + log_bed_light(end - 2U, first, end, row, rows, 0U);
        for (x = 20U; x < 180U; ++x) {
            middle += log_bed_light(x, first, end, row, rows, 0U);
        }
    }
    outer /= 12.0;
    inner /= 12.0;
    middle /= 160.0 * 6.0;
    CHECK(outer + 0.3 < inner);
    CHECK(inner + 0.3 < middle);
}

static void test_fire_lights_the_wood(void)
{
    /* A hot cell is lit more than a cold one at the same place. */
    CHECK(log_bed_light(15U, BED_FIRST, BED_END, BAND_ROWS - 1U, BAND_ROWS, 36U) >
          log_bed_light(15U, BED_FIRST, BED_END, BAND_ROWS - 1U, BAND_ROWS, 0U));
}

/** @brief The bark runs in streaks: neighbours along a row mostly keep the same light level. */
static void test_bark_grain_runs_along_the_log(void)
{
    size_t row;
    size_t x;
    size_t same = 0U;
    size_t pairs = 0U;

    for (row = 1U; row < 5U; ++row) {
        for (x = 20U; x < 180U; ++x) {
            const uint8_t here = log_bed_light(x, 0U, 200U, row, 6U, 0U);
            const uint8_t next = log_bed_light(x + 1U, 0U, 200U, row, 6U, 0U);

            ++pairs;
            same += (here == next);
        }
    }
    CHECK(same * 100U > pairs * 65U); /* about 78 % with streaks of three cells; about half with noise per cell */
    CHECK(same < pairs);              /* but the grain is not a flat colour */
}

static void test_light_is_stable(void)
{
    /* The same cell, heat and size give the same level: the light does not flicker by itself. */
    CHECK(log_bed_light(13U, BED_FIRST, BED_END, 2U, BAND_ROWS, 20U) ==
          log_bed_light(13U, BED_FIRST, BED_END, 2U, BAND_ROWS, 20U));
}

/** @brief Charred tongues rise from the bottom with uneven tops; the bottom row burns, the top never does. */
static void test_charred_tongues_rise_unevenly(void)
{
    size_t x;
    size_t heights[8] = {0U};
    size_t changes = 0U;
    size_t previous = 0U;

    for (x = 0U; x < 40U; ++x) {
        size_t row;
        size_t height = 0U;

        CHECK(log_bed_burnt(x, 0U, 40U, BAND_ROWS - 1U, BAND_ROWS)); /* the bottom row always burns */
        CHECK(!log_bed_burnt(x, 0U, 40U, 0U, BAND_ROWS));            /* the top row never does */
        for (row = 0U; row < BAND_ROWS; ++row) {
            height += log_bed_burnt(x, 0U, 40U, BAND_ROWS - 1U - row, BAND_ROWS);
        }
        heights[height < 8U ? height : 7U]++;
        if (x > 0U && height != previous) {
            changes++;
        }
        previous = height;
    }
    CHECK(heights[1] + heights[2] + heights[3] + heights[4] + heights[5] == 40U);
    CHECK(changes > 10U); /* not one straight line */
}

/** @brief A full log is the band of log_bed_rows(), standing on the last terminal row. */
static void test_cell_of_a_full_log(void)
{
    size_t x;

    for (x = BED_FIRST + 1U; x < BED_END - 1U; ++x) {
        const size_t total = log_bed_rows(x, BED_FIRST, BED_END, TALL_TERMINAL);
        const log_cell_t bottom = log_bed_cell(x, TALL_TERMINAL - 1U, TALL_TERMINAL, BED_FIRST, BED_END, 1000U, 0U);
        const log_cell_t top = log_bed_cell(x, TALL_TERMINAL - total, TALL_TERMINAL, BED_FIRST, BED_END, 1000U, 0U);
        const log_cell_t above = log_bed_cell(x, TALL_TERMINAL - total - 1U, TALL_TERMINAL, BED_FIRST, BED_END, 1000U, 0U);

        CHECK(bottom.part == LOG_PART_WOOD && top.part == LOG_PART_WOOD);
        CHECK(above.part == LOG_PART_NONE);
        CHECK(top.light == log_bed_light(x, BED_FIRST, BED_END, 0U, total, 0U));
        CHECK(bottom.light == log_bed_light(x, BED_FIRST, BED_END, total - 1U, total, 0U));
        CHECK(bottom.burnt == log_bed_burnt(x, BED_FIRST, BED_END, total - 1U, total));
    }
}

/** @brief The top of the log lowers with the wood left; the new top is lit; a little wood is one row. */
static void test_cell_of_a_burning_log(void)
{
    const size_t x = 15U;
    const size_t total = log_bed_rows(x, BED_FIRST, BED_END, TALL_TERMINAL);
    size_t y;
    size_t kept = 0U;
    size_t previous_kept = total + 1U;
    uint32_t permille;

    CHECK(total >= 4U);
    for (permille = 1000U; permille > 0U; permille -= 50U) {
        kept = 0U;
        for (y = 0U; y < TALL_TERMINAL; ++y) {
            kept += (log_bed_cell(x, y, TALL_TERMINAL, BED_FIRST, BED_END, permille, 0U).part == LOG_PART_WOOD);
        }
        CHECK(kept <= previous_kept); /* never taller as the wood goes */
        CHECK(kept >= 1U);            /* a log with wood left has a row at least */
        CHECK(kept * 1000U >= total * permille && kept * 1000U < total * permille + 1000U); /* rounded up */
        previous_kept = kept;
    }
    CHECK(log_bed_cell(x, TALL_TERMINAL - 1U, TALL_TERMINAL, BED_FIRST, BED_END, 1U, 0U).part == LOG_PART_WOOD);
    CHECK(log_bed_cell(x, TALL_TERMINAL - 2U, TALL_TERMINAL, BED_FIRST, BED_END, 1U, 0U).part == LOG_PART_NONE);
    CHECK(log_bed_cell(x, TALL_TERMINAL - 1U, TALL_TERMINAL, BED_FIRST, BED_END, 0U, 0U).part == LOG_PART_NONE);
    CHECK(log_bed_cell(x, TALL_TERMINAL, TALL_TERMINAL, BED_FIRST, BED_END, 1000U, 0U).part == LOG_PART_NONE);
    /* Half the wood: the new top row is lit like the top of a log of that height. */
    {
        const size_t half = (total * 500U + 999U) / 1000U;
        const log_cell_t top = log_bed_cell(x, TALL_TERMINAL - half, TALL_TERMINAL, BED_FIRST, BED_END, 500U, 0U);

        CHECK(top.part == LOG_PART_WOOD);
        CHECK(top.light == log_bed_light(x, BED_FIRST, BED_END, 0U, half, 0U));
        CHECK(log_bed_cell(x, TALL_TERMINAL - half - 1U, TALL_TERMINAL, BED_FIRST, BED_END, 500U, 0U).part == LOG_PART_NONE);
    }
}

static void test_licks_stay_in_range(void)
{
    size_t x;
    size_t y;
    size_t hits_low = 0U;
    size_t hits_mid = 0U;

    for (x = 0U; x < 40U; ++x) {
        for (y = 0U; y < 10U; ++y) {
            /* Three logs: below the window nothing licks; at the top of the window every cell does. */
            CHECK(!log_bed_licks(x, y, (uint8_t)(FIRE_LOG_LICK_HEAT_MIN - 1U), FIRE_MAX_LOGS));
            CHECK(log_bed_licks(x, y, (uint8_t)FIRE_LOG_LICK_HEAT_MAX, FIRE_MAX_LOGS));
            hits_low += log_bed_licks(x, y, (uint8_t)FIRE_LOG_LICK_HEAT_MIN, FIRE_MAX_LOGS);
            hits_mid += log_bed_licks(x, y, (uint8_t)FIRE_LOG_LICK_HEAT_MAX, FIRE_MAX_LOGS);
        }
    }
    /* The threshold is not the same for every cell: part of the window licks, not all of it. */
    CHECK(hits_low > 0U && hits_low < hits_mid);
    CHECK(hits_mid == 400U);
}

/** @brief Fewer logs, cooler fire: the same heat licks fewer cells with three logs than with one. */
static void test_fewer_logs_lick_more_at_low_heat(void)
{
    size_t x;
    size_t y;
    size_t one = 0U;
    size_t three = 0U;

    for (x = 0U; x < 40U; ++x) {
        for (y = 0U; y < 10U; ++y) {
            one += log_bed_licks(x, y, 27U, 1U);
            three += log_bed_licks(x, y, 27U, FIRE_MAX_LOGS);
        }
    }
    CHECK(three == 0U); /* 27 is below the window of three logs */
    CHECK(one > 0U);
}

static void test_licks_are_stable(void)
{
    /* The same cell, heat and logs give the same answer: no flicker from the function itself. */
    CHECK(log_bed_licks(7U, 3U, 35U, 2U) == log_bed_licks(7U, 3U, 35U, 2U));
    CHECK(log_bed_licks(12U, 5U, 36U, 3U) == log_bed_licks(12U, 5U, 36U, 3U));
}

/** @brief Embers: a cell glows just below its lick threshold, brightest one unit below, and not when licked. */
static void test_embers_glow_below_the_lick_threshold(void)
{
    size_t x;
    size_t y;
    size_t bright = 0U;
    size_t dim = 0U;

    for (x = 0U; x < 40U; ++x) {
        for (y = 0U; y < 10U; ++y) {
            uint8_t heat = 0U;
            uint8_t threshold;

            while (!log_bed_licks(x, y, heat, FIRE_MAX_LOGS) && heat < FIRE_MAX_HEAT) {
                ++heat;
            }
            threshold = heat; /* the first heat that licks this cell */
            CHECK(log_bed_licks(x, y, threshold, FIRE_MAX_LOGS));
            CHECK(log_bed_glow(x, y, threshold, FIRE_MAX_LOGS) == 0U);  /* licked: the flame shows, no ember */
            CHECK(log_bed_glow(x, y, (uint8_t)(threshold - 1U), FIRE_MAX_LOGS) == 2U);
            CHECK(log_bed_glow(x, y, (uint8_t)(threshold - FIRE_LOG_GLOW_MARGIN), FIRE_MAX_LOGS) >= 1U);
            CHECK(log_bed_glow(x, y, (uint8_t)(threshold - FIRE_LOG_GLOW_MARGIN - 1U), FIRE_MAX_LOGS) == 0U);
            bright += (log_bed_glow(x, y, (uint8_t)(threshold - 1U), FIRE_MAX_LOGS) == 2U);
            dim += (log_bed_glow(x, y, (uint8_t)(threshold - 2U), FIRE_MAX_LOGS) == 1U);
        }
    }
    CHECK(bright == 400U && dim == 400U);
}

int main(void)
{
    test_outside_the_bed_is_none();
    test_one_log_is_wood_between_the_ends();
    test_rounded_ends_top_and_bottom();
    test_narrow_bed_has_no_rounded_ends();
    test_top_edge_rises_to_the_right();
    test_band_is_capped_on_a_short_terminal();
    test_in_band();
    test_light_is_in_range();
    test_top_is_lit_bottom_is_in_shadow();
    test_ends_turn_away_from_the_light();
    test_end_columns_are_dimmed_in_steps();
    test_fire_lights_the_wood();
    test_bark_grain_runs_along_the_log();
    test_light_is_stable();
    test_charred_tongues_rise_unevenly();
    test_cell_of_a_full_log();
    test_cell_of_a_burning_log();
    test_licks_stay_in_range();
    test_fewer_logs_lick_more_at_low_heat();
    test_licks_are_stable();
    test_embers_glow_below_the_lick_threshold();

    printf("test_log_bed: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
