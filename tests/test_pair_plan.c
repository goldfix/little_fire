/**
 * @file test_pair_plan.c
 * @brief Unit tests for the color pair budget (spark heat levels and their mapping to heat).
 *
 * Checks are counted instead of using assert(), so they keep running in Release builds.
 */

#include <stdio.h>

#include "pair_plan.h"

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

/** @brief Full levels when the pair limit leaves room for all of them (Windows: thousands of pairs). */
static void test_full_levels_when_room(void)
{
    CHECK(pair_plan_spark_levels(61U, 32766U, 37U, 6U) == 37U);
    CHECK(pair_plan_spark_levels(0U, 1000U, 37U, 6U) == 37U);
}

/** @brief ncurses (255 usable pairs) with 61 cell colors: (255 - 61) / 6 = 32 levels. */
static void test_ncurses_budget_gives_32_levels(void)
{
    CHECK(pair_plan_spark_levels(61U, 255U, 37U, 6U) == 32U);
}

/** @brief Fewer than 2 levels fit: sparks are off (0 levels). */
static void test_too_few_pairs_turns_sparks_off(void)
{
    CHECK(pair_plan_spark_levels(61U, 60U, 37U, 6U) == 0U);  /* base does not fit */
    CHECK(pair_plan_spark_levels(61U, 61U, 37U, 6U) == 0U);  /* no room at all */
    CHECK(pair_plan_spark_levels(61U, 72U, 37U, 6U) == 0U);  /* room 11: only 1 level */
    CHECK(pair_plan_spark_levels(61U, 73U, 37U, 6U) == 2U);  /* room 12: exactly 2 levels */
    CHECK(pair_plan_spark_levels(61U, 255U, 37U, 0U) == 0U); /* no pairs per level */
}

/** @brief Levels never exceed the wanted number, even with a huge budget. */
static void test_levels_capped_at_full(void)
{
    CHECK(pair_plan_spark_levels(0U, 100000U, 5U, 6U) == 5U);
    /* The budget allows exactly one level more than wanted: still the wanted number. */
    CHECK(pair_plan_spark_levels(0U, 38U * 6U, 37U, 6U) == 37U);
    CHECK(pair_plan_spark_levels(0U, 37U * 6U, 37U, 6U) == 37U);
    CHECK(pair_plan_spark_levels(0U, 37U * 6U - 1U, 37U, 6U) == 36U);
}

/** @brief The budget always holds: base + levels * pairs_per_level <= pair_limit. */
static void test_budget_never_exceeded(void)
{
    size_t base;
    size_t limit;

    for (base = 0U; base <= 80U; base += 7U) {
        for (limit = 0U; limit <= 300U; limit += 13U) {
            const size_t levels = pair_plan_spark_levels(base, limit, 37U, 6U);

            CHECK(levels == 0U || base + levels * 6U <= limit);
        }
    }
}

/** @brief Full range: level and heat are the same number (the palette is unchanged). */
static void test_identity_when_every_heat_has_a_level(void)
{
    size_t i;

    for (i = 0U; i <= 36U; ++i) {
        CHECK(pair_plan_level_of_heat(i, 37U, 36U) == i);
        CHECK(pair_plan_heat_of_level(i, 37U, 36U) == i);
    }
}

/** @brief Heat to level rounds to the nearest level and clamps heats above the maximum. */
static void test_level_of_heat_rounds_and_clamps(void)
{
    CHECK(pair_plan_level_of_heat(0U, 32U, 36U) == 0U);
    CHECK(pair_plan_level_of_heat(36U, 32U, 36U) == 31U);
    CHECK(pair_plan_level_of_heat(18U, 32U, 36U) == 16U); /* (18 * 31 + 18) / 36 = 16 */
    CHECK(pair_plan_level_of_heat(99U, 32U, 36U) == 31U); /* above the maximum: last level */
}

/** @brief Level to heat spans 0..max_heat, and maps back to the same level. */
static void test_heat_of_level_spans_and_round_trips(void)
{
    size_t level;

    CHECK(pair_plan_heat_of_level(0U, 32U, 36U) == 0U);
    CHECK(pair_plan_heat_of_level(31U, 32U, 36U) == 36U);
    for (level = 0U; level < 32U; ++level) {
        const size_t heat = pair_plan_heat_of_level(level, 32U, 36U);

        CHECK(heat <= 36U);
        CHECK(pair_plan_level_of_heat(heat, 32U, 36U) == level);
    }
}

/** @brief A level beyond the last one maps to the hottest heat, never above the maximum. */
static void test_heat_of_level_clamps(void)
{
    CHECK(pair_plan_heat_of_level(32U, 32U, 36U) == 36U);
    CHECK(pair_plan_heat_of_level(1000U, 32U, 36U) == 36U);
}

/** @brief Degenerate inputs return 0 and never divide by zero. */
static void test_degenerate_inputs(void)
{
    CHECK(pair_plan_level_of_heat(5U, 1U, 36U) == 0U);
    CHECK(pair_plan_level_of_heat(5U, 32U, 0U) == 0U);
    CHECK(pair_plan_heat_of_level(5U, 1U, 36U) == 0U);
    CHECK(pair_plan_heat_of_level(5U, 32U, 0U) == 0U);
}

int main(void)
{
    test_full_levels_when_room();
    test_ncurses_budget_gives_32_levels();
    test_too_few_pairs_turns_sparks_off();
    test_levels_capped_at_full();
    test_budget_never_exceeded();
    test_identity_when_every_heat_has_a_level();
    test_level_of_heat_rounds_and_clamps();
    test_heat_of_level_spans_and_round_trips();
    test_heat_of_level_clamps();
    test_degenerate_inputs();

    printf("test_pair_plan: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
