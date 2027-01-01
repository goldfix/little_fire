"""Mutation harness: injects one deliberate bug at a time and checks that a test catches it.

Run from the repository root with the MSVC environment loaded (`source py_env.sh active`):

    python -B tests/mutation/mutate.py [id-prefix ...]

Working copies and the results go to tmp/mutation/ (not versioned). A survivor is a bug no test
catches: decide whether it is an equivalent mutant or a real gap.
"""

import json
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path.cwd()
WORK = ROOT / "tmp" / "mutation" / "work"
CORE = ["fire_sim.c", "spark.c", "palette.c", "log_bed.c", "pair_plan.c", "ui.c", "input.c", "app.c", "telemetry.c", "sound_event.c"]
TESTS = ["test_fire_sim", "test_app", "test_ui", "test_palette", "test_log_bed", "test_pair_plan", "test_spark", "test_telemetry", "test_sound"]

# (id, file under src/ or src/include/, old, new)
M = []


def m(i, f, old, new):
    M.append((i, f, old, new))


# ---- fire_sim.c
F = "fire_sim.c"
m("f01_rng_range_off", F, "return low + rng_next(sim) % (high - low + 1U);", "return low + rng_next(sim) % (high - low + 2U);")
m("f02_rng_unit_scale", F, "(double)rng_next(sim) / FIRE_RNG_SCALE", "(double)rng_next(sim) / 2147483648.0")
m("f03_remove_log_no_zero", F, "        sim->logs[sim->log_count - 1U] = 0.0;\n", "")
m("f04_distance_centre", F, "const size_t centre2 = width - 1U;\n    const size_t twice_x", "const size_t centre2 = width;\n    const size_t twice_x")
m("f06_scale_full_strict", F, "if (distance <= full) {", "if (distance < full) {")
m("f07_edge_decay_zero", F, "* FIRE_EDGE_EXTRA_DECAY) / span", "* 0U) / span")
m("f08_covers_strict", F, "<= bed_band_doubled(sim->width);", "< bed_band_doubled(sim->width);")
m("f09_smoke_fade_reversed", F, "double fraction = sim->state_timer / FIRE_SMOKE_SECONDS;", "double fraction = 1.0 - sim->state_timer / FIRE_SMOKE_SECONDS;")
m("f10_dying_fade_reversed", F, "double fraction = 1.0 - sim->state_timer / FIRE_DYING_SECONDS;", "double fraction = sim->state_timer / FIRE_DYING_SECONDS;")
m("f11_bed3_threshold", F, "if (sim->log_count >= 3U) {", "if (sim->log_count > 3U) {")
m("f12_bed2_range", F, "low = FIRE_BED_2_MIN;", "low = FIRE_BED_1_MIN;")
m("f13_no_band_scale", F, "(uint8_t)(heat * bed_scale_percent(x, sim->width) / 100U)", "(uint8_t)heat")
m("f14_wind_left_edge", F, "wind == 0U && x > 0U", "wind == 0U && x > 1U")
m("f15_wind_right_edge", F, "wind == 2U && x + 1U < width", "wind == 2U && x + 2U < width")
m("f16_decay_plus_one", F, "value = (source > decay) ? (source - decay) : 0U;", "value = (source > decay + 1U) ? (source - decay - 1U) : 0U;")
m("f17_cool_strict", F, "slow_smoke && source <= FIRE_SMOKE_HOT_HEAT;", "slow_smoke && source < FIRE_SMOKE_HOT_HEAT;")
m("f18_never_cool", F, "slow_smoke && source <= FIRE_SMOKE_HOT_HEAT;", "false;")
m("f22_ember_rows", F, "rows_from_bottom >= FIRE_EMBER_ROWS", "rows_from_bottom > FIRE_EMBER_ROWS")
m("f23_ember_constant", F, "(sim->state_timer / FIRE_EMBERS_SECONDS)", "1.0")
m("f24_burn_le", F, "if (remaining < sim->logs[0]) {", "if (remaining <= sim->logs[0]) {")
m("f25_no_carry_over", F, "remaining -= sim->logs[0];", "remaining = 0.0;")
m(
    "f26_dying_timer",
    F,
    "sim->state = FIRE_STATE_DYING;\n        sim->state_timer = FIRE_DYING_SECONDS;",
    "sim->state = FIRE_STATE_DYING;\n        sim->state_timer = FIRE_EMBERS_SECONDS;",
)
m("f27_timer_ge", F, "if (sim->state_timer > 0.0) {\n        return;", "if (sim->state_timer >= 0.0) {\n        return;")
m("f28_embers_timer", F, "sim->state_timer = FIRE_EMBERS_SECONDS;\n        break;", "sim->state_timer = FIRE_DYING_SECONDS;\n        break;")
m(
    "f29_smoke_to_embers",
    F,
    "    case FIRE_STATE_EMBERS:\n    case FIRE_STATE_EXTINGUISHING:\n        sim->state = FIRE_STATE_OFF;",
    "    case FIRE_STATE_EMBERS:\n    case FIRE_STATE_EXTINGUISHING:\n        sim->state = (sim->state == FIRE_STATE_EXTINGUISHING) ? FIRE_STATE_EMBERS : FIRE_STATE_OFF;",
)
m("f70_seed_zero", F, "(seed != 0U) ? seed : FIRE_DEFAULT_SEED", "seed")
m("f71_scale_zero_ok", F, "time_scale > 0.0 && time_scale <= DBL_MAX", "time_scale >= 0.0 && time_scale <= DBL_MAX")
m("f72_resize_same_size", F, "if (new_width == sim->width && new_height == sim->height) {", "if (false) {")
m(
    "f73_log_limit",
    F,
    "sim->log_count >= FIRE_MAX_LOGS) {\n        return false;\n    }\n    if (sim->state == FIRE_STATE_EXTINGUISHING) {",
    "sim->log_count > FIRE_MAX_LOGS) {\n        return false;\n    }\n    if (sim->state == FIRE_STATE_EXTINGUISHING) {",
)
m("f74_add_in_smoke", F, "    if (sim->state == FIRE_STATE_EXTINGUISHING) {\n        return false;\n    }\n\n    sim->logs", "    sim->logs")
m("f75_add_in_embers", F, "if (sim->state == FIRE_STATE_DYING || sim->state == FIRE_STATE_EMBERS) {", "if (sim->state == FIRE_STATE_DYING) {")
m("f76_ignite_no_logs", F, "sim->state != FIRE_STATE_OFF || sim->log_count == 0U", "sim->state != FIRE_STATE_OFF")
m(
    "f37_extinguish_embers",
    F,
    "sim->state != FIRE_STATE_DYING &&\n        sim->state != FIRE_STATE_EMBERS) {\n        return false;\n    }\n\n    /* The fade",
    "sim->state != FIRE_STATE_DYING) {\n        return false;\n    }\n\n    /* The fade",
)
m("f78_smoke_bed_zero", F, "sim->smoke_bed_heat = hottest;", "sim->smoke_bed_heat = 0U;")
m(
    "f39_logs_kept",
    F,
    "    memset(sim->logs, 0, sizeof(sim->logs));\n    sim->log_count = 0U;\n    sim->wood_total = 0.0;\n    sim->blow_strength = 0.0;\n    sim->state = FIRE_STATE_EXTINGUISHING;",
    "    sim->wood_total = 0.0;\n    sim->blow_strength = 0.0;\n    sim->state = FIRE_STATE_EXTINGUISHING;",
)
m("f80_negative_dt", F, "sim_dt = real_dt * sim->time_scale;", "sim_dt = delta_time * sim->time_scale;")
m(
    "f81_smoke_not_ticked",
    F,
    "    case FIRE_STATE_EMBERS:\n    case FIRE_STATE_EXTINGUISHING:\n        tick_timer(sim, sim_dt);",
    "    case FIRE_STATE_EMBERS:\n        tick_timer(sim, sim_dt);",
)
m("f82_off_not_cleared", F, "memset(sim->heat, 0, sim->width * sim->height);", "(void)0;")
m("f86_resize_no_heat_check", F, "if (sim == NULL || sim->heat == NULL || sim->prev_heat == NULL || new_width == 0U ||", "if (sim == NULL || new_width == 0U ||")
m("f87_destroy_no_reset", F, "    free(sim->prev_heat);\n    memset(sim, 0, sizeof(*sim));", "    free(sim->prev_heat);")
m("f88_smoke_decay_max", F, "#define FIRE_SMOKE_DECAY_MAX 1U", "#define FIRE_SMOKE_DECAY_MAX 4U")
m("f89_extinguish_fade_floor", F, "center = (uint32_t)((double)sim->smoke_bed_heat * fraction + 0.5);", "center = sim->smoke_bed_heat;")
# ---- wood of the log bed (fraction, per-column thresholds, charred band, extinguish)
m("w01_wood_not_refilled", F, "    sim->wood_total = logs_remaining(sim); /* every addition refills the whole bed */", "    sim->wood_total = 2.0 * logs_remaining(sim);")
m("w02_wood_threshold_unscaled", F, "    return unit * (1.0 - FIRE_WOOD_CHAR_BAND);", "    return unit;")
m("w03_no_charred_band", F, "    if (share >= threshold + FIRE_WOOD_CHAR_BAND) {\n        return FIRE_WOOD_FULL;", "    if (share >= threshold) {\n        return FIRE_WOOD_FULL;")
m("w04_extinguish_keeps_wood_total", F, "    sim->wood_total = 0.0;\n", "")
m("w06_resize_drops_wood", F, "    sim->height = new_height;\n    sim->step_accum = 0.0;\n    return true;", "    sim->height = new_height;\n    sim->step_accum = 0.0;\n    sim->wood_total = 0.0;\n    return true;")
m("w07_wood_total_not_summed_over_logs", F, "    sim->wood_total = logs_remaining(sim); /* every addition refills the whole bed */", "    sim->wood_total = sim->logs[sim->log_count - 1U];")
m("w05_wood_fraction_ignores_logs", F, "    if (remaining >= sim->wood_total) {", "    if (sim->log_count > 99U) {")

m("f50_extinguish_band_only", F, "if (fire_sim_bed_covers(sim, x) && sim->heat[row + x] > hottest) {", "if (sim->heat[row + x] > hottest) {")
m("f51_init_overflow", F, "width > SIZE_MAX / height", "width > SIZE_MAX / height + 1U")
m("f52_burning_decay", F, "        spread_heat(sim, 0U, decay_max, false);", "        spread_heat(sim, 0U, FIRE_BURNING_DECAY_BASE - 1U, false);")
m(
    "f53_resize_resets_state",
    F,
    "    sim->prev_heat = grown_prev;\n    sim->width = new_width;",
    "    sim->prev_heat = grown_prev;\n    sim->state = FIRE_STATE_OFF;\n    sim->width = new_width;",
)
m("f54_off_seeds_bed", F, "        memset(sim->heat, 0, sim->width * sim->height);\n        memset(sim->prev_heat", "        seed_bed(sim);\n        memset(sim->prev_heat")
m(
    "f55_dying_smoke_slow",
    F,
    "spread_heat(sim, FIRE_DYING_DECAY_MIN, FIRE_DYING_DECAY_MAX, false);",
    "spread_heat(sim, FIRE_DYING_DECAY_MIN, FIRE_DYING_DECAY_MAX, true);",
)
# ---- config.h
C = "include/config.h"
m("c01_max_logs", C, "#define FIRE_MAX_LOGS 3U", "#define FIRE_MAX_LOGS 4U")
m("c02_log_min", C, "#define FIRE_LOG_MIN_SECONDS 240.0", "#define FIRE_LOG_MIN_SECONDS 200.0")
m("c03_log_max", C, "#define FIRE_LOG_MAX_SECONDS 360.0", "#define FIRE_LOG_MAX_SECONDS 400.0")
m("c04_max_heat", C, "#define FIRE_MAX_HEAT 36U", "#define FIRE_MAX_HEAT 37U")
m("c05_frame_clamp", C, "#define FIRE_MAX_FRAME_SECONDS 0.25", "#define FIRE_MAX_FRAME_SECONDS 0.5")
m("c06_msg_seconds", C, "#define UI_MESSAGE_SECONDS 2.5", "#define UI_MESSAGE_SECONDS 3.5")
m("c07_smoke_hot_heat", C, "#define FIRE_SMOKE_HOT_HEAT 10U", "#define FIRE_SMOKE_HOT_HEAT 14U")
m("c08_edge_decay", C, "#define FIRE_EDGE_EXTRA_DECAY 5U", "#define FIRE_EDGE_EXTRA_DECAY 0U")
m("c09_bed_ratio", C, "#define FIRE_BED_WIDTH_RATIO 0.65", "#define FIRE_BED_WIDTH_RATIO 1.0")
m("c11_ember_rows", C, "#define FIRE_EMBER_ROWS 2U", "#define FIRE_EMBER_ROWS 3U")
m("c12_dying_end", C, "#define FIRE_DYING_BED_END 12U", "#define FIRE_DYING_BED_END 26U")
m("c13_smoke_seconds", C, "#define FIRE_SMOKE_SECONDS 45.0", "#define FIRE_SMOKE_SECONDS 22.5")
m("c14_dying_seconds", C, "#define FIRE_DYING_SECONDS 120.0", "#define FIRE_DYING_SECONDS 100.0")
m("c15_embers_seconds", C, "#define FIRE_EMBERS_SECONDS 180.0", "#define FIRE_EMBERS_SECONDS 150.0")
m("c16_min_columns", C, "#define UI_MIN_COLUMNS 24", "#define UI_MIN_COLUMNS 26")
m("c17_min_lines", C, "#define UI_MIN_LINES 10", "#define UI_MIN_LINES 11")
m("c18_msg_max", C, "#define UI_MESSAGE_MAX 64U", "#define UI_MESSAGE_MAX 16U")
# ---- ui.c
U = "ui.c"
m("u01_cols_le", U, "cols < UI_MIN_COLUMNS", "cols <= UI_MIN_COLUMNS")
m("u02_rows_le", U, "rows < UI_MIN_LINES", "rows <= UI_MIN_LINES")
m("u03_width_round", U, "layout.sim_width = cols / 2U;", "layout.sim_width = (cols + 1U) / 2U;")
m("u04_height", U, "layout.sim_height = (rows > 0U) ? rows - 1U : 0U;", "layout.sim_height = rows;")
m("u05_min_width", U, "layout.sim_width = min_width;", "layout.sim_width = min_width + 1U;")
m("u06_min_height", U, "layout.sim_height = min_height;", "layout.sim_height = min_height + 1U;")
m("u07_bars_le", U, "bars[i] = (i < log_count)", "bars[i] = (i <= log_count)")
m("u08_logs_bound", U, "log_count > FIRE_MAX_LOGS", "log_count >= FIRE_MAX_LOGS")
m("u09_written_le", U, "(size_t)written >= size", "(size_t)written > size")
m("u10_expiry_strict", U, "now - message->shown_at >= UI_MESSAGE_SECONDS", "now - message->shown_at > UI_MESSAGE_SECONDS")
m("u11_label_smoke", U, 'return "SMOKE";', 'return "OFF";')
m("u12_show_inactive", U, "message->active = true;", "message->active = false;")
m("u13_show_time", U, "message->shown_at = now;", "message->shown_at = 0.0;")
m("u14_clear_active", U, "message->active = false;\n}", "message->active = true;\n}")
m("u15_label_embers", U, 'return "EMBERS";', 'return "DYING";')
m("u16_msg_overflow", U, 'sizeof(message->text), "%s"', 'sizeof(message->text) * 2U, "%s"')
m("u17_format_no_clear", U, "    buffer[0] = '\\0'; /* an empty string", "    /* an empty string")
m("u18_trunc_no_clear", U, "        buffer[0] = '\\0'; /* truncated", "        /* truncated")
m("u19_null_message", U, "message == NULL || !message->active", "!message->active")
m("u20_null_text", U, '(text != NULL) ? text : ""', "text")
# ---- input.c
INP = "input.c"
m("i01_no_space", INP, "    case ' ':\n", "")
m("i02_no_question", INP, "    case '?':\n", "")
m("i03_esc", INP, "case ASCII_ESC:", "case 28:")
m("i04_no_lower_a", INP, "    case 'a':\n", "")
m("i05_no_upper_q", INP, "    case 'Q':\n", "")
m("i06_s_ignites", INP, "return INPUT_EXTINGUISH;", "return INPUT_IGNITE;")
m("i07_no_upper_h", INP, "    case 'H':\n", "")
m("i08_no_lower_l", INP, "    case 'l':\n", "")
m("i30_blow_key_lower_missing", INP, "    case 'b':\n    case 'B':\n        return INPUT_BLOW;", "    case 'B':\n        return INPUT_BLOW;")
# ---- palette.c
P = "palette.c"
L = "log_bed.c"
m("p01_fb_black", P, "heat <= 8U) {\n        return ANSI_BLACK;\n    }\n    if (heat <= 17U) {\n        return ANSI_RED;", "heat <= 9U) {\n        return ANSI_BLACK;\n    }\n    if (heat <= 17U) {\n        return ANSI_RED;")
m("p02_fb_red", P, "heat <= 17U) {\n        return ANSI_RED;", "heat <= 16U) {\n        return ANSI_RED;")
m("p49_fb_blue", P, "heat <= 17U) {\n        return ANSI_BLUE;", "heat <= 16U) {\n        return ANSI_BLUE;")
m("p50_fb_blue_black", P, "heat <= 8U) {\n        return ANSI_BLACK;\n    }\n    if (heat <= 17U) {\n        return ANSI_BLUE;", "heat <= 9U) {\n        return ANSI_BLACK;\n    }\n    if (heat <= 17U) {\n        return ANSI_BLUE;")
m("p03_fb_yellow", P, "heat <= 26U) {\n        return ANSI_YELLOW;", "heat <= 27U) {\n        return ANSI_YELLOW;")
m("p51_fb_cyan", P, "heat <= 26U) {\n        return ANSI_CYAN;", "heat <= 27U) {\n        return ANSI_CYAN;")
m("p04_smoke_base", P, "return 232 + (int)", "return 231 + (int)")
m("p05_smoke_span", P, "* 23U /", "* 22U /")
m("p07_no_clamp", P, "(heat > FIRE_MAX_HEAT) ? (uint8_t)FIRE_MAX_HEAT : heat", "heat")
m("p08_last_ramp", P, "230, 230                                /* 35..36: bright yellow-white */", "229, 230                                /* 35..36: bright yellow-white */")
m("p09_smoke_fb", P, "return ANSI_WHITE;\n    }\n    /* Heat 1", "return ANSI_RED;\n    }\n    /* Heat 1")
m("p10_smoke_zero", P, "return use256 ? 16 : ANSI_BLACK;", "return use256 ? 17 : ANSI_BLACK;")
m("p12_fb_red_color", P, "heat <= 17U) {\n        return ANSI_RED;", "heat <= 17U) {\n        return ANSI_BLACK;")
m("p13_ramp_start", P, "16, 16, 16,                             /* 0..2:   black */", "16, 16, 52,                             /* 0..2:   black */")
# ---- app.c
A = "app.c"
m("a01_full_message", A, 'show(app, "The fireplace is full", now);', 'show(app, "full", now);')
m(
    "a02_add_in_smoke_silent",
    A,
    '    if (app->sim.state == FIRE_STATE_EXTINGUISHING) {\n        show(app, "Wait for the smoke to clear", now);\n        return;\n    }\n    if (app->sim.log_count >= FIRE_MAX_LOGS) {',
    "    if (app->sim.log_count >= FIRE_MAX_LOGS) {",
)
m("a03_add_log_first", A, 'show(app, "Add a log first", now);', 'show(app, "Add a log", now);')
m("a04_ignite_noop", A, "} else if (fire_sim_ignite(&app->sim)) {", "} else if (false) {")
m("a05_lit_silent", A, 'show(app, "The fire is already lit", now);', "(void)now;")
m("a06_extinguish_inverted", A, "    if (fire_sim_extinguish(&app->sim)) {\n        emit_sound", "    if (!fire_sim_extinguish(&app->sim)) {\n        emit_sound")
m("a07_help_stuck", A, "app->help_visible = !app->help_visible;", "app->help_visible = true;")
m("a08_quit_noop", A, "app->quit_requested = true;", "app->quit_requested = false;")
m("a10_clamp_double", A, "? FIRE_MAX_FRAME_SECONDS : real_delta", "? FIRE_MAX_FRAME_SECONDS * 2.0 : real_delta")
m("a15_no_clamp", A, "(real_delta > FIRE_MAX_FRAME_SECONDS) ? FIRE_MAX_FRAME_SECONDS : real_delta", "real_delta")
m("a11_resize_layout", A, "    app->layout = layout;\n    spark_clear(&app->sparks);", "    spark_clear(&app->sparks);")
m(
    "a12_smoke_ignite_msg",
    A,
    '    if (app->sim.state == FIRE_STATE_EXTINGUISHING) {\n        show(app, "Wait for the smoke to clear", now);\n    } else {',
    '    if (false) {\n        show(app, "Wait for the smoke to clear", now);\n    } else {',
)
m("a13_init_layout", A, "    app->layout = layout;\n    ui_message_clear", "    ui_message_clear")
m("a14_extinguish_msg", A, 'show(app, "Nothing to extinguish", now);', "(void)now;")
m("a30_blow_no_message_off", A, '        show(app, "Nothing to blow on", now);', '        show(app, "", now);')
m(
    "a31_blow_message_burning",
    A,
    "    if (fire_sim_blow(&app->sim)) {\n        emit_sound(app, SOUND_EVENT_BLOW, 0.0f);\n        return; /* the reaction is visible at once: no message */\n    }",
    '    if (fire_sim_blow(&app->sim)) {\n        emit_sound(app, SOUND_EVENT_BLOW, 0.0f);\n        show(app, "blown", now);\n        return;\n    }',
)
m("a32_rate_dying_zero", A, "        return blow * FIRE_SPARK_BLOW_BONUS_DYING;", "        return 0.0;")
m("a33_rate_embers_zero", A, "        return blow * FIRE_SPARK_BLOW_BONUS_EMBERS;", "        return 0.0;")
m(
    "a34_rate_burning_no_blow",
    A,
    "        return spark_rate_for_logs(sim->log_count) + blow * FIRE_SPARK_BLOW_BONUS_BURNING;",
    "        return spark_rate_for_logs(sim->log_count);",
)
m(
    "a35_band_default_always",
    A,
    "    const spark_band_t band = low_flames ? spark_low_band() : spark_default_band();",
    "    const spark_band_t band = spark_default_band();",
)

# ---- ember band (regression: embers used to spread over the whole width)
m("f58_ember_whole_width", F, "const bool lit = fire_sim_bed_covers(sim, x) && rng_unit(sim) < probability;", "const bool lit = rng_unit(sim) < probability;")
m("f90_blow_impulse_double", F, "sim->blow_strength += FIRE_BLOW_IMPULSE;", "sim->blow_strength += 2.0 * FIRE_BLOW_IMPULSE;")
m("f91_blow_no_clamp", F, "    if (sim->blow_strength > 1.0) {\n        sim->blow_strength = 1.0;\n    }\n    sim->blow_dir", "    sim->blow_dir")
m(
    "f92_blow_decay_scaled",
    F,
    "sim->blow_strength -= real_dt / FIRE_BLOW_DECAY_SECONDS;",
    "sim->blow_strength -= sim_dt / FIRE_BLOW_DECAY_SECONDS;",
)
m("f93_blow_no_decay", F, "sim->blow_strength -= real_dt / FIRE_BLOW_DECAY_SECONDS;", "sim->blow_strength -= 0.0;")
m("f94_burn_no_boost", F, "burn_logs(sim, sim_dt * (1.0 + sim->blow_strength * FIRE_BLOW_BURN_BOOST));", "burn_logs(sim, sim_dt);")
m("f95_bed_no_boost", F, "        low = (low + boost < FIRE_MAX_HEAT) ? low + boost : FIRE_MAX_HEAT;", "        low = low;")
m("f96_bed_boost_unclamped", F, "        high = (high + boost < FIRE_MAX_HEAT) ? high + boost : FIRE_MAX_HEAT;", "        high = high + boost;")
m("f97_wind_no_bias", F, "        if (rng_range(sim, 0U, 99U) < bias) {", "        if (rng_range(sim, 0U, 99U) < 0U) {")
m("f98_wind_wrong_side", F, "            return (sim->blow_dir < 0) ? 0U : 2U;", "            return (sim->blow_dir < 0) ? 2U : 0U;")
m("f99_tall_decay_not_reduced", F, "            decay_max = less_decay(decay_max);\n            if (decay_max < 1U) {", "            if (decay_max < 1U) {")
m("f100_tall_min_clamp_gone", F, "            if (decay_max < 1U) {\n                decay_max = 1U; /* never a solid wall of white */\n            }", "")
m(
    "f101_dying_decay_min_kept",
    F,
    "            spread_heat(sim, 0U, less_decay(FIRE_DYING_DECAY_MAX), false);",
    "            spread_heat(sim, FIRE_DYING_DECAY_MIN, less_decay(FIRE_DYING_DECAY_MAX), false);",
)
m(
    "f102_ember_no_revive",
    F,
    "    const double probability = base + (1.0 - base) * FIRE_BLOW_EMBER_BOOST * sim->blow_strength;",
    "    const double probability = base;",
)
m(
    "f103_ember_max_no_boost",
    F,
    "    uint32_t ember_max = FIRE_EMBER_MAX + (uint32_t)(FIRE_BLOW_EMBER_HEAT_BOOST * sim->blow_strength + 0.5);",
    "    uint32_t ember_max = FIRE_EMBER_MAX;",
)
m(
    "f104_tongue_passes_zero",
    F,
    "            const uint32_t passes = (uint32_t)(FIRE_BLOW_TONGUE_STEPS * sim->blow_strength + 0.5);",
    "            const uint32_t passes = 1U;",
)
m("f105_tongue_threshold_gone", F, "        if (sim->blow_strength > FIRE_BLOW_TONGUE_THRESHOLD) {", "        if (sim->blow_strength >= 0.0) {")
m(
    "f106_blow_allowed_extinguishing",
    F,
    "    if (sim->state != FIRE_STATE_BURNING && sim->state != FIRE_STATE_DYING &&\n        sim->state != FIRE_STATE_EMBERS) {\n        return false;\n    }\n    sim->blow_strength += FIRE_BLOW_IMPULSE;",
    "    sim->blow_strength += FIRE_BLOW_IMPULSE;",
)
m("f107_extinguish_keeps_blow", F, "    sim->blow_strength = 0.0;\n    sim->state = FIRE_STATE_EXTINGUISHING;", "    sim->state = FIRE_STATE_EXTINGUISHING;")
m(
    "f108_off_keeps_blow",
    F,
    "        sim->state_timer = 0.0;\n        sim->blow_strength = 0.0;\n        break;",
    "        sim->state_timer = 0.0;\n        break;",
)
m("f109_blow_dir_fixed", F, "    sim->blow_dir = (rng_next(sim) & 1U) ? 1 : -1;", "    sim->blow_dir = 1;")

# ---- spark.c (sparks as particles)
S = "spark.c"
m("s01_rate_two_logs_zero", S, "return FIRE_SPARK_RATE_TWO_LOGS;", "return 0.0;")
m("s02_rate_one_log", S, "if (log_count == 2U) {", "if (log_count >= 1U) {")
m("s03_birth_fraction", S, "if (fraction < SPARK_BIRTH_FRACTION) {", "if (fraction < SPARK_BIRTH_FRACTION * 0.5) {")
m("s04_glyph_birth", S, "        return '@';", "        return '*';")
m("s05_glyph_death", S, "        return '.';", "        return ',';")
m("s06_min_heat", S, "if (heat < band->min_heat) {", "if (heat < 1U) {")
m("s07_first_row", S, "const size_t first = band->first_row;", "const size_t first = 1U;")
m("s08_bed_row_allowed", S, "const size_t above_bed = first + random_index(sys, last - first + 1U);", "const size_t above_bed = random_index(sys, last + 1U);")
m("s09_no_zig_zag_turns", S, "while (spark->turn_in <= 0.0) {", "if (false) {")
m("s10_always_left", S, "const double direction = (spark->vx < 0.0) ? 1.0 : -1.0;", "const double direction = -1.0;")
m("s11_no_bounce", S, "bounce_off_sides(spark, (double)width);", "(void)width;")
m("s12_event_time_zero", S, "sys->events[index].time = sys->elapsed;", "sys->events[index].time = 0.0;")
m("s13_pool_unbounded", S, "if (sys->count >= SPARK_MAX_ACTIVE || first > last) {", "if (first > last) {")
m("s14_zero_seed", S, "sys->rng_state = (seed != 0U) ? seed : SPARK_DEFAULT_SEED;", "sys->rng_state = seed;")
m("s15_nan_dt", S, "double dt = (real_delta > 0.0) ? real_delta : 0.0;", "double dt = real_delta;")
m("s16_no_event_drop_count", S, "sys->events_dropped++;", "(void)0;")
m("s17_pop_wrong_end", S, "*event = sys->events[sys->event_start];", "*event = sys->events[(sys->event_start + sys->event_count - 1U) % SPARK_EVENT_CAPACITY];")
m("s18_no_clear_on_clear", S, "    sys->count = 0U;\n    sys->event_start = 0U;", "    sys->event_start = 0U;")
m("s19_no_grid_removes_all", S, "    move_sparks(sys, dt, width, height);", "    if (grid != NULL) {\n        move_sparks(sys, dt, width, height);\n    }")

m("s20_no_step_clamp", S, "    if (dt > FIRE_MAX_FRAME_SECONDS) {\n        dt = FIRE_MAX_FRAME_SECONDS;\n    }\n", "")
m("s21_null_heat_is_usable", S, "const bool usable = (grid != NULL && grid->heat != NULL);", "const bool usable = (grid != NULL);")
m("s22_rate_three_strict", S, "if (log_count >= 3U) {", "if (log_count > 3U) {")
m("s23_rate_three_is_max_logs", S, "if (log_count >= 3U) {", "if (log_count >= 4U) {")
m(
    "s31_band_first_row_zero_ok",
    S,
    "    if (!usable || width == 0U || band == NULL || band->first_row == 0U || band->rows == 0U ||",
    "    if (!usable || width == 0U || band == NULL || band->rows == 0U ||",
)
m("s33_band_min_heat_ignored", S, "        if (heat < band->min_heat) {", "        if (heat < FIRE_SPARK_MIN_HEAT) {")

# ---- palette.c (spark colors)
m("p15_birth_color", P, "return 230; /* very light yellow, almost white */", "return 226; /* very light yellow, almost white */")
m(
    "p16_fallback_birth",
    P,
    "        case SPARK_STAGE_BIRTH:\n            return ANSI_WHITE;\n        case SPARK_STAGE_LIFE:\n            return ANSI_YELLOW;",
    "        case SPARK_STAGE_BIRTH:\n            return ANSI_YELLOW;\n        case SPARK_STAGE_LIFE:\n            return ANSI_YELLOW;",
)

# ---- config.h (spark tuning)
m("c19_life_min", C, "#define SPARK_LIFE_MIN_SECONDS 1.8", "#define SPARK_LIFE_MIN_SECONDS 0.6")
m("c20_spawn_first_row", C, "#define SPARK_SPAWN_FIRST_ROW 6U", "#define SPARK_SPAWN_FIRST_ROW 1U")
m("c21_spawn_rows", C, "#define SPARK_SPAWN_ROWS 8U", "#define SPARK_SPAWN_ROWS 4U")
m("c22_rate_two_logs", C, "#define FIRE_SPARK_RATE_TWO_LOGS 10.0", "#define FIRE_SPARK_RATE_TWO_LOGS 0.0")
m("c42_rate_one_log_zero", C, "#define FIRE_SPARK_RATE_ONE_LOG 4.0", "#define FIRE_SPARK_RATE_ONE_LOG 0.0")
m("f110_ease_all_logs", F, "sim->log_count == 1U) ? FIRE_ONE_LOG_EASE_PERCENT : 0U;", "sim->log_count >= 1U) ? FIRE_ONE_LOG_EASE_PERCENT : 0U;")
m("f111_ease_never", F, "sim->log_count == 1U) ? FIRE_ONE_LOG_EASE_PERCENT : 0U;", "sim->log_count == 1U) ? 0U : 0U;")
m("f112_ease_removes_all_decay", F, "                decay--; /* one log: a taller flame */", "                decay = 0U; /* one log: a taller flame */")
m("f113_ease_no_edge_decay", F, "            decay += edge_extra_decay(x, width);\n", "            decay += 0U;\n")
m("c43_ease_zero", C, "#define FIRE_ONE_LOG_EASE_PERCENT 40U", "#define FIRE_ONE_LOG_EASE_PERCENT 0U")
m("s40_rate_one_log_zero", S, "        return FIRE_SPARK_RATE_ONE_LOG;", "        return 0.0;")
m("a40_one_log_default_band", A, "app->sim.log_count == 1U));", "app->sim.log_count == 9U));")

# ---- copper salt (blue flames)
m("i40_no_upper_c", INP, "    case 'C':\n", "")
m("i41_no_lower_c", INP, "    case 'c':\n", "")
m("p40_blue_core_not_white", P, "    195, 195,       /* 33..34 */\n    231, 231        /* 35..36: white */", "    195, 195,       /* 33..34 */\n    195, 195        /* 35..36: white */")
m("p41_blue_ramp_gap", P, "    21, 21,         /* 11..12: blue */", "    20, 20,         /* 11..12: blue */")
m("p42_blue_fallback_blue", P, "        return ANSI_BLUE;\n    }\n    if (heat <= 26U) {\n        return ANSI_CYAN;", "        return ANSI_RED;\n    }\n    if (heat <= 26U) {\n        return ANSI_CYAN;")
m("p43_blue_spark_death", P, "        return 39; /* azure */", "        return 40; /* azure */")
m("p44_tint_no_jitter", P, "return h % FIRE_TINT_JITTER;", "return 0U;")
m("p45_tint_strict", P, "return (double)(clamp_heat(heat) + tint_jitter(x, y)) >= threshold;", "return (double)(clamp_heat(heat) + tint_jitter(x, y)) > threshold;")
m("p46_tint_no_clamp", P, "return (double)(clamp_heat(heat) + tint_jitter(x, y)) >= threshold;", "return (double)(heat + tint_jitter(x, y)) >= threshold;")
m("p47_tint_threshold_no_jitter", P, "threshold = (1.0 - progress) * (double)(FIRE_MAX_HEAT + FIRE_TINT_JITTER);", "threshold = (1.0 - progress) * (double)FIRE_MAX_HEAT;")
m("p48_tint_nan_blue", P, "if (!(progress > 0.0)) { /* also NaN */", "if (progress < 0.0) {")
m("a41_copper_message", A, 'return "The flames turn blue";', 'return "blue";')
m("a42_copper_already", A, 'show(app, "Wait for the flames to change colour", now);', 'show(app, "blue", now);')
m("a43_copper_off_message", A, 'show(app, "Light the fire first", now);', 'show(app, "no", now);')
m("a44_copper_smoke_accepts", A, "    case FIRE_STATE_EXTINGUISHING:\n        show(app, \"Wait for the smoke to clear\", now);\n        break;\n    default:\n        if (app->flame.from != app->flame.to)", "    case FIRE_STATE_BURNING:\n        show(app, \"Wait for the smoke to clear\", now);\n        break;\n    default:\n        if (app->flame.from != app->flame.to)")
m("a45_tint_kept_when_off", A, "        app->flame.from = FLAME_RED;\n        app->flame.to = FLAME_RED;\n        app->flame.progress = 0.0;\n", "")
m("a46_tint_half_speed", A, "app->flame.progress += delta / FIRE_TINT_SECONDS;", "app->flame.progress += delta / FIRE_TINT_SECONDS / 2.0;")
m("a47_tint_no_cap", A, "            app->flame.from = app->flame.to;\n            app->flame.progress = 0.0;\n", "")
m("a48_tint_nan", A, "} else if (app->flame.from != app->flame.to && delta > 0.0) {", "} else if (app->flame.from != app->flame.to) {")
m("a49_tint_without_salt", A, "} else if (app->flame.from != app->flame.to && delta > 0.0) {", "} else if (delta > 0.0) {")
m("a50_tint_clamp_lost", A, "const double delta = (real_delta > FIRE_MAX_FRAME_SECONDS) ? FIRE_MAX_FRAME_SECONDS : real_delta;", "const double delta = real_delta;")

m("c23_zig_interval", C, "#define SPARK_ZIG_INTERVAL_MIN_SECONDS 0.12", "#define SPARK_ZIG_INTERVAL_MIN_SECONDS 0.5")
m("c24_event_capacity", C, "#define SPARK_EVENT_CAPACITY 32U", "#define SPARK_EVENT_CAPACITY 8U")
m("c30_blow_impulse_small", C, "#define FIRE_BLOW_IMPULSE 0.34", "#define FIRE_BLOW_IMPULSE 0.1")
m("c31_blow_decay_long", C, "#define FIRE_BLOW_DECAY_SECONDS 2.5", "#define FIRE_BLOW_DECAY_SECONDS 25.0")
m("c32_blow_bed_boost_small", C, "#define FIRE_BLOW_BED_HEAT_BOOST 15U", "#define FIRE_BLOW_BED_HEAT_BOOST 6U")
m("c33_blow_burn_boost_zero", C, "#define FIRE_BLOW_BURN_BOOST 0.8", "#define FIRE_BLOW_BURN_BOOST 0.0")
m("c34_blow_wind_zero", C, "#define FIRE_BLOW_WIND_BIAS_PERCENT 55U", "#define FIRE_BLOW_WIND_BIAS_PERCENT 0U")
m("c35_tongue_steps_one", C, "#define FIRE_BLOW_TONGUE_STEPS 3.0", "#define FIRE_BLOW_TONGUE_STEPS 1.0")
m("c36_spark_bonus_burning_zero", C, "#define FIRE_SPARK_BLOW_BONUS_BURNING 8.0", "#define FIRE_SPARK_BLOW_BONUS_BURNING 0.0")


# Fixed 20 Hz propagation step, display interpolation (fire_sim.c) and telemetry.c.
m("g01_accum_scaled_by_time", F, "sim->step_accum += real_dt;", "sim->step_accum += real_dt * sim->time_scale;")
m("g02_no_prev_copy", F, "        memcpy(sim->prev_heat, sim->heat, cells);", "        (void)cells;")
m("g03_step_cap_removed", F, "steps < FIRE_SIM_MAX_STEPS_PER_FRAME) {", "steps < 1000U) {")
m("g04_backlog_not_dropped", F, "    if (sim->step_accum >= FIRE_SIM_STEP_SECONDS) {\n        sim->step_accum = 0.0;\n    }", "    (void)0;")
m("g05_blend_no_rounding", F, "+ 128U) >> 8U;", "+ 0U) >> 8U;")
m("g06_weight_half_scale", F, "return (uint32_t)(alpha * 256.0 + 0.5);", "return (uint32_t)(alpha * 128.0 + 0.5);")
m("g07_off_prev_kept", F, "        memset(sim->prev_heat, 0, sim->width * sim->height);", "        (void)0;")
m("c40_step_cap_eight", C, "#define FIRE_SIM_MAX_STEPS_PER_FRAME 4U", "#define FIRE_SIM_MAX_STEPS_PER_FRAME 8U")
m("t01_window_too_long", "telemetry.c", "    if (elapsed >= RENDER_STATS_WINDOW_SECONDS && elapsed > 0.0) {", "    if (elapsed >= 10.0 && elapsed > 0.0) {")
m("t02_render_from_update", "telemetry.c", "        telemetry->render_ms = telemetry->render_sum_ms / frames;", "        telemetry->render_ms = telemetry->update_sum_ms / frames;")
m("t03_negative_not_clamped", "telemetry.c", "    return (seconds > 0.0) ? seconds * 1000.0 : 0.0;", "    return seconds * 1000.0;")

def run(cmd, cwd, timeout=120):
    # The command is built from fixed tool names and paths of this repository: no untrusted input.
    return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=timeout)  # noqa: S603


def func_ranges(path):
    ranges = []
    for n, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        mo = re.match(r"static (?:void|bool|int) (test_\w+)\(", line)
        if mo:
            ranges.append((n, mo.group(1)))
    return ranges


RANGES = {t: func_ranges(ROOT / "tests" / f"{t}.c") for t in [*TESTS, "test_audio"]}


def owner(test, line):
    name = "<helper>"
    for start, fn in RANGES[test]:
        if start <= line:
            name = fn
    return f"{test}:{name}"


AUDIO_FILES = ["audio.c", "embedded_assets.c"]
AUDIO_TEST = "test_audio"
AUDIO_LIBS = [str(ROOT / "build" / "little_fire_miniaudio.lib"), str(ROOT / "build" / "little_fire_assets.lib")]


def build_and_run_audio(mutant):
    """Audio mutants: audio.c with the real miniaudio and sound libraries of build/ (Debug runtime)."""
    mid, fname, old, new = mutant
    w = WORK / mid
    if w.exists():
        shutil.rmtree(w)
    (w / "src").mkdir(parents=True)
    shutil.copytree(ROOT / "src" / "include", w / "src" / "include")
    for c in [*AUDIO_FILES, "sound_event.c", "fire_sim.c", "platform.c"]:
        shutil.copy(ROOT / "src" / c, w / "src" / c)
    if fname:
        target = w / "src" / fname
        text = target.read_text(encoding="utf-8")
        if text.count(old) != 1:
            return mid, {"error": f"pattern count {text.count(old)}"}
        target.write_text(text.replace(old, new), encoding="utf-8")
    shutil.copytree(ROOT / "tests", w / "tests")
    srcs = [f"src\\{c}" for c in [*AUDIO_FILES, "sound_event.c", "fire_sim.c", "platform.c"]] + [f"tests\\{AUDIO_TEST}.c"]
    r = run(
        ["cl", "/nologo", "/std:c11", "/W3", "/MTd", "/Od", "/Isrc\\include", f"/I{ROOT / 'source_app' / 'miniaudio'}",
         "/Fo.\\", *srcs, f"/Fe{AUDIO_TEST}.exe", "/link", *AUDIO_LIBS],
        w,
        timeout=300,
    )
    if r.returncode != 0:
        return mid, {"error": "compile: " + (r.stdout + r.stderr)[-300:]}
    try:
        p = run([str(w / f"{AUDIO_TEST}.exe")], w, timeout=120)
    except subprocess.TimeoutExpired:
        return mid, {"killers": [f"{AUDIO_TEST}:<timeout>"]}
    killers = []
    for mo in re.finditer(r"FAIL (\S+?):(\d+):", p.stderr):
        if Path(mo.group(1).replace("\\", "/")).name == f"{AUDIO_TEST}.c":
            killers.append(owner(AUDIO_TEST, int(mo.group(2))))
    if p.returncode != 0 and not killers:
        killers.append(f"{AUDIO_TEST}:<crash>")
    return mid, {"killers": sorted(set(killers))}


def build_and_run(mutant):
    if mutant[1] == "audio.c":
        return build_and_run_audio(mutant)
    mid, fname, old, new = mutant
    w = WORK / mid
    if w.exists():
        shutil.rmtree(w)
    (w / "src").mkdir(parents=True)
    shutil.copytree(ROOT / "src" / "include", w / "src" / "include")
    for c in CORE:
        shutil.copy(ROOT / "src" / c, w / "src" / c)
    if fname:
        target = w / "src" / fname
        text = target.read_text(encoding="utf-8")
        if text.count(old) != 1:
            return mid, {"error": f"pattern count {text.count(old)}"}
        target.write_text(text.replace(old, new), encoding="utf-8")
    shutil.copytree(ROOT / "tests", w / "tests")
    srcs = [f"src\\{c}" for c in CORE] + [f"tests\\{t}.c" for t in TESTS]
    r = run(["cl", "/nologo", "/std:c11", "/W3", "/MT", "/O2", "/c", "/Isrc\\include", "/Fo.\\", *srcs], w)
    if r.returncode != 0:
        return mid, {"error": "compile: " + (r.stdout + r.stderr)[-300:]}
    core_objs = [c.replace(".c", ".obj") for c in CORE]
    killers = []
    for t in TESTS:
        r = run(["cl", "/nologo", "/MT", f"{t}.obj", *core_objs, f"/Fe{t}.exe"], w)
        if r.returncode != 0:
            return mid, {"error": "link " + t}
        try:
            p = run([str(w / f"{t}.exe")], w, timeout=60)
        except subprocess.TimeoutExpired:
            killers.append(f"{t}:<timeout>")
            continue
        found = False
        for mo in re.finditer(r"FAIL (\S+?):(\d+):", p.stderr):
            base = Path(mo.group(1).replace("\\", "/")).name
            if base == f"{t}.c":
                killers.append(owner(t, int(mo.group(2))))
                found = True
        if p.returncode != 0 and not found:
            killers.append(f"{t}:<crash>")
    return mid, {"killers": sorted(set(killers))}


# ---- sound_event.c (queue, loop volumes, pan, spark sounds)
SE = "sound_event.c"
m("se01_dropped_not_counted", SE, "        q->dropped++;\n", "")
m("se02_pan_not_clamped", SE, "clamp_float(pan, -1.0f, 1.0f)", "pan")
m("se03_gain_not_clamped", SE, "clamp_float(gain, 0.0f, 1.0f)", "gain")
m("se04_pan_sides_swapped", SE, "return (float)(position * FIRE_AUDIO_PAN_LIMIT);", "return (float)(-position * FIRE_AUDIO_PAN_LIMIT);")
m("se05_pan_width_guard", SE, "if (grid_width < 2U) {", "if (grid_width < 1U) {")
m("se06_blow_no_loop_boost", SE, "volume = burning_loop_volume(sim->log_count) + FIRE_AUDIO_LOOP_BLOW_BOOST * blow;", "volume = burning_loop_volume(sim->log_count);")
m("se07_dying_not_falling", SE, "volume = FIRE_AUDIO_LOOP_DYING * (float)fraction;", "volume = FIRE_AUDIO_LOOP_DYING;")
m("se08_loud_never", SE, "return (roll < percent) ? SOUND_EVENT_SPARK_LOUD : SOUND_EVENT_SPARK;", "return SOUND_EVENT_SPARK;")
m("se09_loud_always", SE, "return (roll < percent) ? SOUND_EVENT_SPARK_LOUD : SOUND_EVENT_SPARK;", "return SOUND_EVENT_SPARK_LOUD;")
m("se10_blow_not_in_loud", SE, "percent = loud_percent_for_logs(log_count) + (unsigned int)(blow * FIRE_AUDIO_LOUD_BLOW_PERCENT + 0.5);", "percent = loud_percent_for_logs(log_count);")
m("se11_rng_zero_stuck", SE, "x = (*state != 0U) ? *state : SOUND_RNG_FALLBACK;", "x = *state;")
m("se12_loud_chance_shifted", SE, "roll = (unsigned int)(sound_rng_next(rng_state) % 100U);", "roll = (unsigned int)(sound_rng_next(rng_state) % 100U) + 1U;")

# ---- app.c (sound events emitted at the success sites)
m("h01_blow_no_sound", A, "        emit_sound(app, SOUND_EVENT_BLOW, 0.0f);\n", "")
m("p52_green_ramp_duplicate", P, "    82, 82,         /* 15..16: lime */", "    46, 46,         /* 15..16: lime */")
m("p53_green_fallback_edge", P, "heat <= 26U) {\n        return ANSI_GREEN;", "heat <= 27U) {\n        return ANSI_GREEN;")
m("p54_green_uses_blue_ramp", P, "return use256 ? fire_ramp_green_256[heat] : fallback_green_color(heat);", "return use256 ? fire_ramp_blue_256[heat] : fallback_green_color(heat);")
m("p55_green_spark_life", P, "        return 157; /* pale green */", "        return 158; /* pale green */")
m("p56_green_spark_is_blue", P, "        return green_spark_color(stage, use256);", "        return blue_spark_color(stage, use256);")
m("l04_licks_always", L, "    return (uint32_t)heat >= lick_threshold(x, y, logs);", "    return true;")
m("l05_licks_never", L, "    return (uint32_t)heat >= lick_threshold(x, y, logs);", "    return false;")
m("l08_top_not_rising", L, "        rows += (x - first) * (high - low) / (width - 1U);", "        rows += 0U * (x - first);")
m("l09_top_not_jagged", L, "    jitter = (hash >> 8U) % 3U;", "    jitter = 1U;")
m("l10_left_is_taller", L, "        rows += (x - first) * (high - low) / (width - 1U);", "        rows += (end - 1U - x) * (high - low) / (width - 1U);")
m("l02_no_rounded_corners", L, "        return LOG_PART_NONE; /* rounded corner at the end of the log */", "        return LOG_PART_WOOD;")
m("l03_no_end_darkening", L, "        lit = lit * 6U / 10U;", "        lit = lit;")
m("l06_no_fire_light", L, "    value = (int32_t)lit + (int32_t)heat * 8;", "    value = (int32_t)lit;")
m("l11_light_flat_top", L, "    lit = 200U + share * 800U / full;", "    lit = 600U;")
m("f130_view_no_stretch", F, "    return base * VIEW_UNIT - distance * base * VIEW_UNIT / (base + fire_sim_view_rise(sim));", "    return base * VIEW_UNIT - distance * VIEW_UNIT;")
m("f133_view_no_blend", F, "    if (fraction == 0U || low >= base) {", "    if (1) {")
m("f134_view_rise_uncapped", F, "    return (rise > FIRE_FLAME_RISE_MAX_ROWS) ? FIRE_FLAME_RISE_MAX_ROWS : rise;", "    return rise;")
m("f135_view_no_rounding_in_blend", F, "                      VIEW_UNIT / 2U) / VIEW_UNIT);", "                      0U) / VIEW_UNIT);")
m("p58_light_levels_flat", P, "    return log_levels_256[level];", "    return log_levels_256[0];")
m("l12_no_charred_tongues", L, "    return (uint32_t)(rows - 1U - row) < height;", "    return false;")
m("l13_light_not_capped", L, "    if (value > (int32_t)full) {\n        value = (int32_t)full;\n    }\n", "")
m("l14_top_row_burns", L, "    if (height > rows - 1U) {\n        height = (uint32_t)(rows - 1U); /* the top row never burns */\n    }\n", "")
m("l15_second_column_not_dimmed", L, "        lit = lit * 8U / 10U;", "        lit = lit;")
m("l16_jitter_goes_below_min", L, "    if (jitter == 0U && rows > low) {", "    if (jitter == 0U) {")
m("f131_view_inverse_no_cut", F, "    if (shown > base) {\n        return false;\n    }\n", "")
m("f132_view_row_unchecked", F, "        display_row >= sim->height) {", "        display_row > sim->height) {")
m("p59_log_level_not_clamped", P, "    if (level > last) {\n        level = last;\n    }\n", "")
m("l17_wood_left_rounds_down", L, "    kept = (wood_permille >= 1000U) ? total : (total * wood_permille + 999U) / 1000U;", "    kept = (wood_permille >= 1000U) ? total : total * wood_permille / 1000U;")
m("l18_band_not_capped", L, "    size_t cap = terminal_rows * FIRE_WOOD_MAX_SHARE_PERCENT / 100U;", "    size_t cap = terminal_rows;")
m("l19_bark_per_cell", L, "    streak = ((uint32_t)x + (uint32_t)row * 2U) / FIRE_LOG_GRAIN_STREAK_CELLS;", "    streak = (uint32_t)x * 8U + (uint32_t)row;")
m("l20_band_bottom_open", L, "    return y < terminal_rows && y + total >= terminal_rows;", "    return y + total >= terminal_rows;")
m("l21_glow_never_bright", L, "    if (deficit <= 1U) {\n        return 2U;\n    }\n", "")
m("l22_glow_without_margin", L, "    return (deficit <= FIRE_LOG_GLOW_MARGIN) ? 1U : 0U;", "    return 1U;")
m("l23_glow_on_licked", L, "    if ((uint32_t)heat >= threshold) {\n        return 0U; /* the flame shows here */\n    }\n", "")
m("f136_permille_not_scaled", F, "    return (uint32_t)((share - threshold) / FIRE_WOOD_CHAR_BAND * 1000.0);", "    return 500U;")
m("f137_permille_full_late", F, "    if (share >= threshold + FIRE_WOOD_CHAR_BAND) {\n        return 1000U;\n    }\n    if (share <= threshold) {\n        return 0U;\n    }", "    if (share > threshold + FIRE_WOOD_CHAR_BAND) {\n        return 1000U;\n    }\n    if (share <= threshold) {\n        return 0U;\n    }")
m("p60_ember_both_dim", P, "    return ember_256[(glow >= 2U) ? 1 : 0];", "    return ember_256[0];")
m("l07_licks_ignore_log_count", L, "    const uint32_t low = FIRE_LOG_LICK_HEAT_MIN - (uint32_t)missing * FIRE_LOG_LICK_STEP;", "    const uint32_t low = FIRE_LOG_LICK_HEAT_MIN;")
m("a53_cycle_skips_green", A, "return (flame_color_t)(((int)color + 1) % (int)FLAME_COLOR_COUNT);", "return (flame_color_t)(((int)color + 1) % 2);")
m("a51_green_message", A, 'return "The flames turn green";', 'return "blue";')
m("a52_red_message", A, 'return "The flames turn red";', 'return "green";')
m("h02_copper_no_sound", A, "            emit_sound(app, SOUND_EVENT_COPPER, 0.0f);\n", "")
m("h03_spark_pan_centred", A, "const float pan = sound_pan_for_column(event.column, app->sim.width);", "const float pan = 0.0f;")
m("h04_sparks_not_drained", A, "    drain_spark_births(app);\n", "")
m("h05_add_log_sound_on_refusal", A, "    if (fire_sim_add_log(&app->sim)) {", "    if (fire_sim_add_log(&app->sim) || true) {")
m("h06_ignite_no_sound", A, "            emit_sound(app, SOUND_EVENT_IGNITE, 0.0f);\n", "")

# ---- mute (M) and the quit splash rule
m("h07_mute_does_not_gate_events", A, "    if (!app->sound_muted) {\n        sound_queue_push", "    if (1) {\n        sound_queue_push")
m("h08_mute_keeps_the_crackle", A, "    if (app == NULL || app->sound_muted) {\n        silence", "    if (app == NULL) {\n        silence")
m("h09_embers_no_splash", A, "    case FIRE_STATE_EMBERS:\n        return true;", "    case FIRE_STATE_EMBERS:\n        return false;")
m("h10_muted_splash", A, "    if (app == NULL || app->sound_muted) {\n        return false;", "    if (app == NULL) {\n        return false;")
m("h11_status_key_restarts", A, "    if (!app->status_visible) {\n        app->status_visible = true;", "    {\n        app->status_visible = true;")
m("h11b_status_never_hides", A, "        app->status_left -= real_delta;", "        app->status_left -= 0.0;")
m("h11c_status_key_never_shows", A, "        app->status_visible = true;\n        app->status_left = UI_STATUS_SECONDS;", "        app->status_left = UI_STATUS_SECONDS;")
m("h11e_message_no_bar", A, "    ui_message_show(&app->message, text, now);\n    app->status_visible = true;\n    app->status_left = UI_STATUS_SECONDS;", "    ui_message_show(&app->message, text, now);")
m("h11f_message_no_restart", A, "    ui_message_show(&app->message, text, now);\n    app->status_visible = true;\n    app->status_left = UI_STATUS_SECONDS;", "    ui_message_show(&app->message, text, now);\n    app->status_visible = true;")
m("h11g_pinned_hides", A, "app->status_visible && !app->status_pinned && real_delta > 0.0", "app->status_visible && real_delta > 0.0")
m("h11d_idle_while_bar_shown", A, "    return !app->status_visible && app->sim.state == FIRE_STATE_OFF", "    return app->sim.state == FIRE_STATE_OFF")
m("i42_no_lower_m", INP, "    case 'm':\n    case 'M':\n        return INPUT_MUTE;\n", "")
m("i43_no_upper_m", INP, "    case 'M':\n        return INPUT_MUTE;\n", "")
m("i44_no_upper_i", INP, "    case 'I':\n        return INPUT_TOGGLE_STATUS;\n", "")

# ---- pair_plan.c (color pair budget of the sparks)
PP = "pair_plan.c"
m("pp01_one_level_allowed", PP, "return (levels >= 2U) ? levels : 0U;", "return (levels >= 1U) ? levels : 0U;")
m("pp02_cap_off_by_one", PP, "if (levels > full_levels) {", "if (levels > full_levels + 1U) {")
m("pp03_budget_off_by_one", PP, "(pair_limit - base_colors) / pairs_per_level", "(pair_limit - base_colors - 1U) / pairs_per_level")
m("pp04_level_no_rounding", PP, "return (heat * (levels - 1U) + max_heat / 2U) / max_heat;", "return (heat * (levels - 1U)) / max_heat;")
m("pp05_level_uses_levels", PP, "return (heat * (levels - 1U) + max_heat / 2U) / max_heat;", "return (heat * levels + max_heat / 2U) / max_heat;")
m("pp06_heat_no_rounding", PP, "return (level * max_heat + (levels - 1U) / 2U) / (levels - 1U);", "return (level * max_heat) / (levels - 1U);")
m("pp07_heat_not_clamped", PP, "    if (heat > max_heat) {\n        heat = max_heat;\n    }\n", "")
m("pp08_level_not_clamped", PP, "    if (level > levels - 1U) {\n        level = levels - 1U;\n    }\n", "")

# ---- audio.c (needs the miniaudio and asset libraries of build/; run with the tests of test_audio)
AU = "audio.c"
m("au01_cooldown_ignored", AU, "if (!force && audio->clock < entry->next_allowed) {", "if (false) {")
m("au02_cooldown_not_set", AU, "entry->next_allowed = audio->clock + (double)cooldown_min / 1000.0;", "entry->next_allowed = 0.0;")
m("au03_wait_until_end_ignored", AU, "        if (spec->wait_until_end) {", "        if (false) {")
m("au04_clock_not_advanced", AU, "    audio->clock += delta;\n", "")
m("au05_delta_not_clamped", AU, "    if (delta > FIRE_MAX_FRAME_SECONDS) {\n        delta = FIRE_MAX_FRAME_SECONDS;\n    }\n", "")
m("au06_nan_delta_passes", AU, "    if (!(delta > 0.0)) { /* also catches NaN */", "    if (delta < 0.0) {")
m("au07_fade_twice_as_fast", AU, "step = (float)(FIRE_AUDIO_FADE_PER_SECOND * delta);", "step = (float)(FIRE_AUDIO_FADE_PER_SECOND * delta * 2.0);")
m("au08_no_trigger_count", AU, "    ++entry->triggered;\n", "")
m("au09_no_drop_count_cooldown", AU, "        ++entry->dropped;\n        return;\n    }\n    voice = free_voice(entry);", "        return;\n    }\n    voice = free_voice(entry);")
m("au10_busy_voice_taken", AU, "if (voice->sound_ok && !ma_sound_is_playing(&voice->sound)) {", "if (voice->sound_ok) {")
m("au11_quit_no_splash", AU, "        play_event(audio, &splash, true);\n    }", "    }")
m("au12_quit_no_wait", AU, "platform_monotonic_seconds() - start < limit &&", "platform_monotonic_seconds() - start < limit * 0.0 &&")
m("au13_quit_limit_doubled", AU, "const double limit = FIRE_AUDIO_QUIT_WAIT_MS / 1000.0;", "const double limit = FIRE_AUDIO_QUIT_WAIT_MS / 500.0;")
m("au14_quit_waits_for_nothing", AU, "audio_voices_playing(audio, SOUND_EVENT_EXTINGUISH) > 0U) {", "true) {")
m("au15_voices_not_clamped_low", AU, "    if (spec->voices < 1U) {\n        return 1U;\n    }", "")
m("au16_voice_count_one", AU, "    entry->voice_count = voices_for(spec);", "    entry->voice_count = 1U;")
m("au17_crackle_never_fades_down", AU, "        audio->crackle_gain = (audio->crackle_gain - step > target) ? audio->crackle_gain - step : target;", "        audio->crackle_gain = target;")
m("au18_empty_events_not_drained", AU, "    while (sound_queue_pop(events, &event)) {\n        play_event(audio, &event, false);", "    while (false) {\n        play_event(audio, &event, false);")
m("au19_no_discard_without_backend", AU, "            ; /* no backend: the events are discarded */", "            break;")

# ---- config.h (audio tuning used by the pure logic)
m("c50_loop_three_logs_low", C, "#define FIRE_AUDIO_LOOP_LOGS_3 1.00f", "#define FIRE_AUDIO_LOOP_LOGS_3 0.50f")


def main():
    only = sys.argv[1:]
    mutants = [x for x in M if not only or any(x[0].startswith(o) for o in only)]
    WORK.mkdir(parents=True, exist_ok=True)
    # baseline: no change
    mid, res = build_and_run(("_baseline", None, "", ""))
    print("baseline killers (must be empty):", res)
    results = {}
    with ThreadPoolExecutor(max_workers=6) as pool:
        for mid, res in pool.map(build_and_run, mutants):
            results[mid] = res
            tag = "ERROR " + res["error"] if "error" in res else ("killed" if res["killers"] else "SURVIVED")
            print(f"{mid:30s} {tag}", flush=True)
            shutil.rmtree(WORK / mid, ignore_errors=True)
    Path("tmp/mutation/results.json").write_text(json.dumps(results, indent=1), encoding="utf-8")


main()
