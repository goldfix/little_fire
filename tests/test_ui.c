/**
 * @file test_ui.c
 * @brief Unit tests for the UI model (layout, labels, log indicator, status messages).
 *
 * Checks are counted instead of using assert(), so they keep running in Release builds.
 */

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "ui.h"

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

/** @brief The smallest usable terminal is 24 columns by 10 lines (specification section 6.1). */
static void test_minimum_terminal_is_24_by_10(void)
{
    CHECK(!ui_compute_layout(24, 10).too_small);
    CHECK(ui_compute_layout(23, 10).too_small);
    CHECK(ui_compute_layout(24, 9).too_small);
    CHECK(ui_compute_layout(24, 10).sim_width == 12U);
    CHECK(ui_compute_layout(24, 10).sim_height == 9U);
}

static void test_layout_normal_terminal(void)
{
    const ui_layout_t layout = ui_compute_layout(80, 24);

    CHECK(!layout.too_small);
    CHECK(layout.sim_width == 40U);  /* two columns per cell */
    CHECK(layout.sim_height == 23U); /* last row is the status bar */
}

static void test_layout_odd_width_loses_one_column(void)
{
    const ui_layout_t layout = ui_compute_layout(81, 24);

    CHECK(layout.sim_width == 40U);
    CHECK(!layout.too_small);
}

static void test_layout_too_small_thresholds(void)
{
    CHECK(ui_compute_layout(UI_MIN_COLUMNS - 1, 30).too_small);
    CHECK(ui_compute_layout(100, UI_MIN_LINES - 1).too_small);
    CHECK(!ui_compute_layout(UI_MIN_COLUMNS, UI_MIN_LINES).too_small);
}

static void test_layout_never_below_minimum(void)
{
    const ui_layout_t zero = ui_compute_layout(0, 0);
    const ui_layout_t negative = ui_compute_layout(-5, -7);
    const ui_layout_t tiny = ui_compute_layout(3, 1);

    CHECK(zero.too_small && negative.too_small && tiny.too_small);
    CHECK(zero.sim_width == UI_MIN_COLUMNS / 2U && zero.sim_height == UI_MIN_LINES - 1U);
    CHECK(negative.sim_width == zero.sim_width && negative.sim_height == zero.sim_height);
    CHECK(tiny.sim_width == zero.sim_width && tiny.sim_height == zero.sim_height);
    CHECK(zero.sim_width > 0U && zero.sim_height > 0U);
}

static void test_layout_large_terminal(void)
{
    const ui_layout_t layout = ui_compute_layout(200, 60);

    CHECK(layout.sim_width == 100U);
    CHECK(layout.sim_height == 59U);
    CHECK(!layout.too_small);
}

static void test_state_labels(void)
{
    CHECK(strcmp(ui_state_label(FIRE_STATE_OFF), "OFF") == 0);
    CHECK(strcmp(ui_state_label(FIRE_STATE_BURNING), "BURNING") == 0);
    CHECK(strcmp(ui_state_label(FIRE_STATE_DYING), "DYING") == 0);
    CHECK(strcmp(ui_state_label(FIRE_STATE_EMBERS), "EMBERS") == 0);
    CHECK(strcmp(ui_state_label(FIRE_STATE_EXTINGUISHING), "SMOKE") == 0);
}

static void test_log_indicator(void)
{
    char text[32];

    CHECK(ui_format_logs(text, sizeof(text), 0U) && strcmp(text, "Logs: [---] 0/3") == 0);
    CHECK(ui_format_logs(text, sizeof(text), 1U) && strcmp(text, "Logs: [#--] 1/3") == 0);
    CHECK(ui_format_logs(text, sizeof(text), 2U) && strcmp(text, "Logs: [##-] 2/3") == 0);
    CHECK(ui_format_logs(text, sizeof(text), 3U) && strcmp(text, "Logs: [###] 3/3") == 0);
}

static void test_log_indicator_bounds(void)
{
    char text[32];
    char small[16];

    CHECK(!ui_format_logs(text, sizeof(text), FIRE_MAX_LOGS + 1U)); /* more logs than slots */
    CHECK(!ui_format_logs(NULL, sizeof(text), 1U));
    CHECK(!ui_format_logs(text, 0U, 1U));
    /* "Logs: [###] 3/3" needs 15 characters plus the NUL: 15 bytes are too few. */
    CHECK(!ui_format_logs(small, 15U, 3U));
    CHECK(ui_format_logs(small, 16U, 3U));
}

static void test_message_lifecycle(void)
{
    ui_message_t message;

    ui_message_clear(&message);
    CHECK(ui_message_current(&message, 0.0) == NULL);

    ui_message_show(&message, "Add a log first", 10.0);
    CHECK(ui_message_current(&message, 10.0) != NULL);
    CHECK(strcmp(ui_message_current(&message, 12.0), "Add a log first") == 0);
    CHECK(ui_message_current(&message, 10.0 + UI_MESSAGE_SECONDS - 0.01) != NULL);
    CHECK(ui_message_current(&message, 10.0 + UI_MESSAGE_SECONDS) == NULL); /* expired */

    ui_message_show(&message, "Wait", 20.0);
    CHECK(strcmp(ui_message_current(&message, 20.5), "Wait") == 0);

    ui_message_clear(&message);
    CHECK(ui_message_current(&message, 20.5) == NULL);
}

static void test_message_is_truncated_safely(void)
{
    char long_text[UI_MESSAGE_MAX * 3U];
    ui_message_t message;

    memset(long_text, 'x', sizeof(long_text) - 1U);
    long_text[sizeof(long_text) - 1U] = '\0';
    ui_message_show(&message, long_text, 0.0);

    CHECK(strlen(ui_message_current(&message, 0.0)) == UI_MESSAGE_MAX - 1U);
}

static void test_null_and_failure_handling(void)
{
    ui_message_t message;
    char buffer[16];

    ui_message_clear(NULL);
    ui_message_show(NULL, "x", 0.0);
    CHECK(ui_message_current(NULL, 0.0) == NULL);

    ui_message_clear(&message);
    ui_message_show(&message, NULL, 1.0); /* NULL text counts as empty */
    CHECK(ui_message_current(&message, 1.0) != NULL);
    CHECK(strlen(ui_message_current(&message, 1.0)) == 0U);

    /* A failed format leaves an empty string, never garbage or a truncated text. */
    memset(buffer, 'z', sizeof(buffer));
    CHECK(!ui_format_logs(buffer, sizeof(buffer), FIRE_MAX_LOGS + 1U));
    CHECK(buffer[0] == '\0');
    memset(buffer, 'z', sizeof(buffer));
    CHECK(!ui_format_logs(buffer, 4U, 1U));
    CHECK(buffer[0] == '\0');
    CHECK(!ui_format_logs(NULL, 16U, 1U));
    CHECK(!ui_format_logs(buffer, 0U, 1U));
}

static void test_box_width_fits_the_longest_line(void)
{
    const char *const lines[] = {"ab", "abcde", NULL, "abc"};

    CHECK(ui_box_width(lines, 4U, 2U) == 7U); /* longest 5, plus padding 2; NULL counts as empty */
    CHECK(ui_box_width(lines, 1U, 0U) == 2U);
    CHECK(ui_box_width(lines, 0U, 2U) == 2U);  /* no lines: just the padding */
    CHECK(ui_box_width(NULL, 3U, 2U) == 0U);
}

int main(void)
{
    test_minimum_terminal_is_24_by_10();
    test_layout_normal_terminal();
    test_layout_odd_width_loses_one_column();
    test_layout_too_small_thresholds();
    test_layout_never_below_minimum();
    test_layout_large_terminal();
    test_state_labels();
    test_log_indicator();
    test_log_indicator_bounds();
    test_message_lifecycle();
    test_message_is_truncated_safely();
    test_null_and_failure_handling();
    test_box_width_fits_the_longest_line();

    printf("test_ui: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
