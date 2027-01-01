/**
 * @file fire_sim.c
 * @brief Implementation of the campfire simulation (no curses dependency).
 */

#include "fire_sim.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

#define FIRE_DEFAULT_SEED 0x9E3779B9U
#define FIRE_RNG_SCALE 4294967296.0 /* 2^32: maps a uint32 to [0, 1) */

/* Decay of the rising flames: BURNING uses [0, 4 - log_count], DYING and EXTINGUISHING use [1, 4]. */
#define FIRE_BURNING_DECAY_BASE 4U
#define FIRE_DYING_DECAY_MIN 1U
#define FIRE_DYING_DECAY_MAX 4U

/* During EXTINGUISHING, cells at or below FIRE_SMOKE_HOT_HEAT (the smoke) lose heat slowly,
   so the smoke rises high while the flames below fade. */
#define FIRE_SMOKE_DECAY_MIN 0U
#define FIRE_SMOKE_DECAY_MAX 1U

/* BURNING decay is FIRE_BURNING_DECAY_BASE - log_count: it must never go below zero. */
_Static_assert(FIRE_MAX_LOGS <= FIRE_BURNING_DECAY_BASE, "more logs than the BURNING decay base allows");

/* Probability that an ember cell is lit at the start of EMBERS; it fades linearly to zero. */
#define FIRE_EMBER_PROBABILITY_AT_START 0.35

/* Blow: above these strengths the flames grow taller, and tongues rise above the embers. */
#define FIRE_BLOW_TALL_THRESHOLD 0.25
#define FIRE_BLOW_TONGUE_THRESHOLD 0.2
/* Decay range of the tongues lifted by a blow (same units as the other flames). */
#define FIRE_BLOW_TONGUE_DECAY_MIN 2U
#define FIRE_BLOW_TONGUE_DECAY_MAX 5U

/* ---------------------------------------------------------------------------
 * Pseudo-random numbers (xorshift32)
 * ------------------------------------------------------------------------- */

static uint32_t rng_next(fire_sim_t *sim)
{
    uint32_t x = sim->rng_state;

    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;
    sim->rng_state = x;
    return x;
}

/** @brief Uniform integer in [low, high]. Requires low <= high. */
static uint32_t rng_range(fire_sim_t *sim, uint32_t low, uint32_t high)
{
    return low + rng_next(sim) % (high - low + 1U);
}

/** @brief Uniform real number in [0, 1). */
static double rng_unit(fire_sim_t *sim)
{
    return (double)rng_next(sim) / FIRE_RNG_SCALE;
}

/* ---------------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------------- */

/** @brief Clamps a real duration to be non-negative; NaN counts as zero. */
static double non_negative(double value)
{
    return (value > 0.0) ? value : 0.0;
}

/** @brief Removes the first log: the others shift left by one slot. */
static void remove_first_log(fire_sim_t *sim)
{
    size_t i;

    for (i = 1U; i < sim->log_count; ++i) {
        sim->logs[i - 1U] = sim->logs[i];
    }
    if (sim->log_count > 0U) {
        sim->logs[sim->log_count - 1U] = 0.0;
        sim->log_count--;
    }
}

/* ---------------------------------------------------------------------------
 * Heat propagation
 * ------------------------------------------------------------------------- */

/**
 * @brief Distance of column @p x from the centre of the grid, times 2 (integer arithmetic).
 *
 * The centre column is 0 when the width is odd; the outermost columns are width - 1.
 */
static size_t doubled_distance(size_t x, size_t width)
{
    const size_t centre2 = width - 1U;
    const size_t twice_x = 2U * x;

    return (twice_x > centre2) ? twice_x - centre2 : centre2 - twice_x;
}

/** @brief Doubled half-width of the bed band (see FIRE_BED_WIDTH_RATIO). */
static size_t bed_band_doubled(size_t width)
{
    return (size_t)((double)width * FIRE_BED_WIDTH_RATIO + 0.5);
}

/**
 * @brief Share of the bed heat at column @p x, in percent: 100 inside the band, falling to
 *        0 over a short ramp outside it.
 */
static uint32_t bed_scale_percent(size_t x, size_t width)
{
    const size_t full = bed_band_doubled(width);
    const size_t ramp = full / 4U + 2U;
    const size_t distance = doubled_distance(x, width);

    if (distance <= full) {
        return 100U;
    }
    if (distance >= full + ramp) {
        return 0U;
    }
    return (uint32_t)(((full + ramp - distance) * 100U) / ramp);
}

/** @brief Extra decay of column @p x: 0 at the centre, FIRE_EDGE_EXTRA_DECAY at the edges. */
static uint32_t edge_extra_decay(size_t x, size_t width)
{
    const size_t centre2 = width - 1U;
    const size_t span = (centre2 > 0U) ? centre2 : 1U;

    return (uint32_t)((doubled_distance(x, width) * FIRE_EDGE_EXTRA_DECAY) / span);
}

bool fire_sim_bed_covers(const fire_sim_t *sim, size_t x)
{
    if (sim == NULL || sim->heat == NULL || x >= sim->width) {
        return false;
    }
    return doubled_distance(x, sim->width) <= bed_band_doubled(sim->width);
}

/** @brief Sum of the remaining burn times of the loaded logs (simulated seconds). */
static double logs_remaining(const fire_sim_t *sim)
{
    double total = 0.0;
    size_t i;

    for (i = 0U; i < sim->log_count; ++i) {
        total += sim->logs[i];
    }
    return total;
}

double fire_sim_wood_fraction(const fire_sim_t *sim)
{
    const double remaining = (sim != NULL) ? logs_remaining(sim) : 0.0;

    if (sim == NULL || sim->log_count == 0U || !(sim->wood_total > 0.0) || remaining <= 0.0) {
        return 0.0;
    }
    if (remaining >= sim->wood_total) {
        return 1.0;
    }
    return remaining / sim->wood_total;
}

/** @brief Burn threshold of column @p x, in [0, 1 - FIRE_WOOD_CHAR_BAND): the wood there is gone below it. */
static double wood_threshold(size_t x)
{
    /* Knuth's multiplicative hash: neighbouring columns get spread-out thresholds, and there is no PRNG state. */
    const uint32_t hash = (uint32_t)x * 2654435761U;
    const double unit = (double)(hash >> 8) / 16777216.0; /* 24 bits: [0, 1) */

    return unit * (1.0 - FIRE_WOOD_CHAR_BAND);
}

uint32_t fire_sim_wood_permille(const fire_sim_t *sim, size_t x)
{
    double share;
    double threshold;

    if (!fire_sim_bed_covers(sim, x)) {
        return 0U;
    }
    share = fire_sim_wood_fraction(sim);
    threshold = wood_threshold(x);
    if (share >= threshold + FIRE_WOOD_CHAR_BAND) {
        return 1000U;
    }
    if (share <= threshold) {
        return 0U;
    }
    /* Inside the charred band: from 1000 (full) down to 0 (gone). Rounded down, so it stays below 1000. */
    return (uint32_t)((share - threshold) / FIRE_WOOD_CHAR_BAND * 1000.0);
}

fire_wood_t fire_sim_wood_at(const fire_sim_t *sim, size_t x)
{
    double share;
    double threshold;

    if (!fire_sim_bed_covers(sim, x)) {
        return FIRE_WOOD_NONE;
    }
    share = fire_sim_wood_fraction(sim);
    threshold = wood_threshold(x);
    if (share >= threshold + FIRE_WOOD_CHAR_BAND) {
        return FIRE_WOOD_FULL;
    }
    if (share > threshold) {
        return FIRE_WOOD_CHARRED;
    }
    return FIRE_WOOD_NONE;
}

/** @brief Seeds the bottom row with the bed heat of the current state. */
static void seed_bed(fire_sim_t *sim)
{
    const size_t row = (sim->height - 1U) * sim->width;
    uint32_t low;
    uint32_t high;
    size_t x;

    if (sim->state == FIRE_STATE_EXTINGUISHING) {
        /* Fade from the heat at the moment of extinguishing down to zero. */
        double fraction = sim->state_timer / FIRE_SMOKE_SECONDS;
        uint32_t center;

        fraction = (fraction < 0.0) ? 0.0 : ((fraction > 1.0) ? 1.0 : fraction);
        center = (uint32_t)((double)sim->smoke_bed_heat * fraction + 0.5);
        low = (center > 0U) ? center - 1U : 0U;
        high = (center + 1U < FIRE_MAX_HEAT) ? center + 1U : FIRE_MAX_HEAT;
    } else if (sim->state == FIRE_STATE_DYING) {
        /* Interpolate from the level-1 bed to the ember heat as the timer runs out. */
        double fraction = 1.0 - sim->state_timer / FIRE_DYING_SECONDS;
        uint32_t center;

        fraction = (fraction < 0.0) ? 0.0 : ((fraction > 1.0) ? 1.0 : fraction);
        center = (uint32_t)((double)FIRE_DYING_BED_START +
                            ((double)FIRE_DYING_BED_END - (double)FIRE_DYING_BED_START) * fraction + 0.5);
        low = (center > 0U) ? center - 1U : 0U;
        high = (center + 1U < FIRE_MAX_HEAT) ? center + 1U : FIRE_MAX_HEAT;
    } else {
        /* BURNING: the bed level follows the number of logs. */
        if (sim->log_count >= 3U) {
            low = FIRE_BED_3_MIN;
            high = FIRE_BED_3_MAX;
        } else if (sim->log_count == 2U) {
            low = FIRE_BED_2_MIN;
            high = FIRE_BED_2_MAX;
        } else {
            low = FIRE_BED_1_MIN;
            high = FIRE_BED_1_MAX;
        }
    }

    if (sim->state == FIRE_STATE_BURNING || sim->state == FIRE_STATE_DYING) {
        /* Blowing brightens the bed: both ends rise, and neither exceeds the maximum. */
        const uint32_t boost = (uint32_t)((double)FIRE_BLOW_BED_HEAT_BOOST * sim->blow_strength + 0.5);

        low = (low + boost < FIRE_MAX_HEAT) ? low + boost : FIRE_MAX_HEAT;
        high = (high + boost < FIRE_MAX_HEAT) ? high + boost : FIRE_MAX_HEAT;
    }

    for (x = 0U; x < sim->width; ++x) {
        const uint32_t heat = rng_range(sim, low, high);

        sim->heat[row + x] = (uint8_t)(heat * bed_scale_percent(x, sim->width) / 100U);
    }
}

/** @brief True while the blow is strong enough to make the flames taller. */
static bool blow_is_tall(const fire_sim_t *sim)
{
    return sim->blow_strength > FIRE_BLOW_TALL_THRESHOLD;
}

/** @brief Decay reduced by FIRE_BLOW_DECAY_REDUCTION, never below zero. */
static uint32_t less_decay(uint32_t decay)
{
    return (decay > FIRE_BLOW_DECAY_REDUCTION) ? decay - FIRE_BLOW_DECAY_REDUCTION : 0U;
}

/**
 * @brief Chance in percent that a cell of the flame loses one heat unit less per row: only while
 *        one log burns (FIRE_ONE_LOG_EASE_PERCENT); zero otherwise.
 */
static uint32_t flame_ease_percent(const fire_sim_t *sim)
{
    return (sim->state == FIRE_STATE_BURNING && sim->log_count == 1U) ? FIRE_ONE_LOG_EASE_PERCENT : 0U;
}

/**
 * @brief Horizontal drift of one cell: 0 = left, 1 = straight, 2 = right.
 *
 * While blowing, the drift follows blow_dir with a chance that grows with blow_strength
 * (FIRE_BLOW_WIND_BIAS_PERCENT at full blow); otherwise it is uniform.
 */
static uint32_t wind_direction(fire_sim_t *sim)
{
    if (sim->blow_strength > 0.0) {
        const uint32_t bias = (uint32_t)((double)FIRE_BLOW_WIND_BIAS_PERCENT * sim->blow_strength + 0.5);

        if (rng_range(sim, 0U, 99U) < bias) {
            return (sim->blow_dir < 0) ? 0U : 2U;
        }
    }
    return rng_range(sim, 0U, 2U);
}

/**
 * @brief Moves heat one row upward with random decay and wind drift.
 *
 * Rows are processed from top to bottom, so each source row still holds the previous
 * frame's values when it is read.
 */
static void spread_heat(fire_sim_t *sim, uint32_t decay_min, uint32_t decay_max, bool slow_smoke)
{
    const size_t width = sim->width;
    const uint32_t ease = flame_ease_percent(sim);
    size_t x;
    size_t y;

    for (y = 1U; y < sim->height; ++y) {
        for (x = 0U; x < width; ++x) {
            const uint32_t source = sim->heat[y * width + x];
            /* Smoke (cells at or below FIRE_SMOKE_HOT_HEAT) cools slowly while it rises. */
            const bool smoke = slow_smoke && source <= FIRE_SMOKE_HOT_HEAT;
            uint32_t decay = smoke ? rng_range(sim, FIRE_SMOKE_DECAY_MIN, FIRE_SMOKE_DECAY_MAX)
                                   : rng_range(sim, decay_min, decay_max);
            const uint32_t wind = wind_direction(sim); /* 0 = left, 1 = straight, 2 = right */
            size_t destination_x = x;
            uint32_t value;

            if (decay > 0U && ease > 0U && rng_range(sim, 0U, 99U) < ease) {
                decay--; /* one log: a taller flame */
            }
            decay += edge_extra_decay(x, width);

            if (wind == 0U && x > 0U) {
                destination_x = x - 1U;
            } else if (wind == 2U && x + 1U < width) {
                destination_x = x + 1U;
            }
            value = (source > decay) ? (source - decay) : 0U;
            sim->heat[(y - 1U) * width + destination_x] = (uint8_t)value;
        }
    }
}

/**
 * @brief Scattered pulsing embers in the bottom rows, only under the fireplace band (where the
 *        logs were); nothing rises above them.
 */
static void seed_embers(fire_sim_t *sim)
{
    const double base = FIRE_EMBER_PROBABILITY_AT_START * (sim->state_timer / FIRE_EMBERS_SECONDS);
    const double probability = base + (1.0 - base) * FIRE_BLOW_EMBER_BOOST * sim->blow_strength;
    uint32_t ember_max = FIRE_EMBER_MAX + (uint32_t)(FIRE_BLOW_EMBER_HEAT_BOOST * sim->blow_strength + 0.5);
    size_t row;

    if (ember_max > FIRE_MAX_HEAT) {
        ember_max = FIRE_MAX_HEAT;
    }
    size_t x;
    size_t rows_from_bottom;

    for (row = 0U; row < sim->height; ++row) {
        rows_from_bottom = sim->height - 1U - row;
        if (rows_from_bottom >= FIRE_EMBER_ROWS) {
            memset(&sim->heat[row * sim->width], 0, sim->width);
            continue;
        }
        for (x = 0U; x < sim->width; ++x) {
            /* Embers keep the size of the fireplace: outside the band the cell stays cold. */
            const bool lit = fire_sim_bed_covers(sim, x) && rng_unit(sim) < probability;

            sim->heat[row * sim->width + x] =
                lit ? (uint8_t)rng_range(sim, FIRE_EMBER_MIN, ember_max) : 0U;
        }
    }
}

/** @brief One frame of heat propagation, depending on the current state. */
static void propagate_heat(fire_sim_t *sim)
{
    switch (sim->state) {
    case FIRE_STATE_BURNING: {
        /* BURNING always holds 1..FIRE_MAX_LOGS logs: more logs, less decay, taller flames. */
        uint32_t decay_max = FIRE_BURNING_DECAY_BASE - (uint32_t)sim->log_count;

        if (blow_is_tall(sim)) {
            decay_max = less_decay(decay_max);
            if (decay_max < 1U) {
                decay_max = 1U; /* never a solid wall of white */
            }
        }
        seed_bed(sim);
        spread_heat(sim, 0U, decay_max, false);
        break;
    }
    case FIRE_STATE_DYING:
        seed_bed(sim);
        if (blow_is_tall(sim)) {
            spread_heat(sim, 0U, less_decay(FIRE_DYING_DECAY_MAX), false);
        } else {
            spread_heat(sim, FIRE_DYING_DECAY_MIN, FIRE_DYING_DECAY_MAX, false);
        }
        break;
    case FIRE_STATE_EMBERS:
        seed_embers(sim);
        if (sim->blow_strength > FIRE_BLOW_TONGUE_THRESHOLD) {
            /* A blow lifts tongues above the embers: 1 to 3 passes, 2 to 4 rows. */
            const uint32_t passes = (uint32_t)(FIRE_BLOW_TONGUE_STEPS * sim->blow_strength + 0.5);
            uint32_t pass;

            for (pass = 0U; pass < passes; ++pass) {
                spread_heat(sim, FIRE_BLOW_TONGUE_DECAY_MIN, FIRE_BLOW_TONGUE_DECAY_MAX, false);
            }
        }
        break;
    case FIRE_STATE_EXTINGUISHING:
        seed_bed(sim);
        spread_heat(sim, FIRE_DYING_DECAY_MIN, FIRE_DYING_DECAY_MAX, true);
        break;
    case FIRE_STATE_OFF:
    default:
        /* Both buffers are cleared so that no ghost heat can be interpolated. */
        memset(sim->heat, 0, sim->width * sim->height);
        memset(sim->prev_heat, 0, sim->width * sim->height);
        break;
    }
}

/**
 * @brief Runs the fixed-step heat propagation for @p real_dt seconds of real time.
 *
 * Each step first copies heat to prev_heat, so the renderer can interpolate between the two.
 * A backlog beyond FIRE_SIM_MAX_STEPS_PER_FRAME steps is dropped, not replayed.
 */
static void advance_propagation(fire_sim_t *sim, double real_dt)
{
    const size_t cells = sim->width * sim->height;
    unsigned int steps = 0U;

    sim->step_accum += real_dt;
    while (sim->step_accum >= FIRE_SIM_STEP_SECONDS && steps < FIRE_SIM_MAX_STEPS_PER_FRAME) {
        memcpy(sim->prev_heat, sim->heat, cells);
        propagate_heat(sim);
        sim->step_accum -= FIRE_SIM_STEP_SECONDS;
        steps++;
    }
    if (sim->step_accum >= FIRE_SIM_STEP_SECONDS) {
        sim->step_accum = 0.0;
    }
}

/* ---------------------------------------------------------------------------
 * Log consumption and state transitions
 * ------------------------------------------------------------------------- */

/**
 * @brief Burns the logs for sim_dt simulated seconds, slot 0 first.
 *
 * Time left over from a finished log is passed to the next one in the same frame.
 * When no log remains, the fire enters DYING with a fresh timer.
 */
static void burn_logs(fire_sim_t *sim, double sim_dt)
{
    double remaining = sim_dt;

    while (sim->log_count > 0U && remaining > 0.0) {
        if (remaining < sim->logs[0]) {
            sim->logs[0] -= remaining;
            remaining = 0.0;
        } else {
            remaining -= sim->logs[0];
            remove_first_log(sim);
        }
    }
    if (sim->log_count == 0U) {
        sim->state = FIRE_STATE_DYING;
        sim->state_timer = FIRE_DYING_SECONDS;
    }
}

/** @brief Counts down a timed state and moves to the next state when it expires. */
static void tick_timer(fire_sim_t *sim, double sim_dt)
{
    sim->state_timer -= sim_dt;
    if (sim->state_timer > 0.0) {
        return;
    }
    switch (sim->state) {
    case FIRE_STATE_DYING:
        sim->state = FIRE_STATE_EMBERS;
        sim->state_timer = FIRE_EMBERS_SECONDS;
        break;
    case FIRE_STATE_EMBERS:
    case FIRE_STATE_EXTINGUISHING:
        sim->state = FIRE_STATE_OFF;
        sim->state_timer = 0.0;
        sim->blow_strength = 0.0;
        break;
    default:
        sim->state_timer = 0.0;
        break;
    }
}

/* ---------------------------------------------------------------------------
 * Public API
 * ------------------------------------------------------------------------- */

bool fire_sim_init(fire_sim_t *sim, size_t width, size_t height, double time_scale, uint32_t seed)
{
    if (sim == NULL) {
        return false;
    }
    /* Start from a zeroed context: after a failure, fire_sim_destroy() is still safe. */
    memset(sim, 0, sizeof(*sim));
    if (width == 0U || height == 0U || width > SIZE_MAX / height) {
        return false;
    }
    /* Rejects zero, negative, NaN and infinite scales (infinity * 0 would give NaN). */
    if (!(time_scale > 0.0 && time_scale <= DBL_MAX)) {
        return false;
    }

    sim->heat = calloc(width * height, sizeof(uint8_t));
    if (sim->heat == NULL) {
        return false;
    }
    sim->prev_heat = calloc(width * height, sizeof(uint8_t));
    if (sim->prev_heat == NULL) {
        free(sim->heat);
        memset(sim, 0, sizeof(*sim));
        return false;
    }
    sim->width = width;
    sim->height = height;
    sim->state = FIRE_STATE_OFF;
    sim->time_scale = time_scale;
    sim->blow_dir = 1;
    sim->rng_state = (seed != 0U) ? seed : FIRE_DEFAULT_SEED;
    return true;
}

void fire_sim_destroy(fire_sim_t *sim)
{
    if (sim == NULL) {
        return;
    }
    free(sim->heat);
    free(sim->prev_heat);
    memset(sim, 0, sizeof(*sim));
}

bool fire_sim_resize(fire_sim_t *sim, size_t new_width, size_t new_height)
{
    uint8_t *grown;
    uint8_t *grown_prev;

    if (sim == NULL || sim->heat == NULL || sim->prev_heat == NULL || new_width == 0U ||
        new_height == 0U || new_width > SIZE_MAX / new_height) {
        return false;
    }
    if (new_width == sim->width && new_height == sim->height) {
        return true; /* Nothing to do: keep the flames (KEY_RESIZE can arrive without a size change). */
    }
    grown = calloc(new_width * new_height, sizeof(uint8_t));
    if (grown == NULL) {
        return false;
    }
    grown_prev = calloc(new_width * new_height, sizeof(uint8_t));
    if (grown_prev == NULL) {
        free(grown);
        return false;
    }
    /* Both buffers change together: the old ones are released after the new ones exist. */
    free(sim->heat);
    free(sim->prev_heat);
    sim->heat = grown;
    sim->prev_heat = grown_prev;
    sim->width = new_width;
    sim->height = new_height;
    sim->step_accum = 0.0;
    return true;
}

bool fire_sim_add_log(fire_sim_t *sim)
{
    if (sim == NULL || sim->heat == NULL || sim->log_count >= FIRE_MAX_LOGS) {
        return false;
    }
    if (sim->state == FIRE_STATE_EXTINGUISHING) {
        return false;
    }

    sim->logs[sim->log_count] =
        FIRE_LOG_MIN_SECONDS + rng_unit(sim) * (FIRE_LOG_MAX_SECONDS - FIRE_LOG_MIN_SECONDS);
    sim->log_count++;
    sim->wood_total = logs_remaining(sim); /* every addition refills the whole bed */

    if (sim->state == FIRE_STATE_DYING || sim->state == FIRE_STATE_EMBERS) {
        sim->state = FIRE_STATE_BURNING;
        sim->state_timer = 0.0;
    }
    return true;
}

bool fire_sim_ignite(fire_sim_t *sim)
{
    if (sim == NULL || sim->state != FIRE_STATE_OFF || sim->log_count == 0U) {
        return false;
    }
    sim->state = FIRE_STATE_BURNING;
    return true;
}

bool fire_sim_blow(fire_sim_t *sim)
{
    if (sim == NULL || sim->heat == NULL) {
        return false;
    }
    if (sim->state != FIRE_STATE_BURNING && sim->state != FIRE_STATE_DYING &&
        sim->state != FIRE_STATE_EMBERS) {
        return false;
    }
    sim->blow_strength += FIRE_BLOW_IMPULSE;
    if (sim->blow_strength > 1.0) {
        sim->blow_strength = 1.0;
    }
    sim->blow_dir = (rng_next(sim) & 1U) ? 1 : -1;
    return true;
}

bool fire_sim_extinguish(fire_sim_t *sim)
{
    if (sim == NULL) {
        return false;
    }
    if (sim->state != FIRE_STATE_BURNING && sim->state != FIRE_STATE_DYING &&
        sim->state != FIRE_STATE_EMBERS) {
        return false;
    }

    /* The fade starts from the heat the bed has now, so the change is gradual. */
    {
        const size_t row = (sim->height - 1U) * sim->width;
        uint32_t hottest = 0U;
        size_t x;

        for (x = 0U; x < sim->width; ++x) {
            if (fire_sim_bed_covers(sim, x) && sim->heat[row + x] > hottest) {
                hottest = sim->heat[row + x];
            }
        }
        sim->smoke_bed_heat = hottest;
    }
    memset(sim->logs, 0, sizeof(sim->logs));
    sim->log_count = 0U;
    sim->wood_total = 0.0;
    sim->blow_strength = 0.0;
    sim->state = FIRE_STATE_EXTINGUISHING;
    sim->state_timer = FIRE_SMOKE_SECONDS;
    return true;
}

void fire_sim_update(fire_sim_t *sim, double delta_time)
{
    double sim_dt;
    double real_dt;

    if (sim == NULL || sim->heat == NULL || sim->prev_heat == NULL) {
        return;
    }
    real_dt = non_negative(delta_time);
    sim_dt = real_dt * sim->time_scale;

    switch (sim->state) {
    case FIRE_STATE_BURNING:
        /* Oxygen speeds up the burning of the wood. */
        burn_logs(sim, sim_dt * (1.0 + sim->blow_strength * FIRE_BLOW_BURN_BOOST));
        break;
    case FIRE_STATE_DYING:
    case FIRE_STATE_EMBERS:
    case FIRE_STATE_EXTINGUISHING:
        tick_timer(sim, sim_dt);
        break;
    case FIRE_STATE_OFF:
    default:
        break;
    }
    /* The blow fades in real time, so it lasts the same in --fast mode. */
    if (sim->blow_strength > 0.0) {
        sim->blow_strength -= real_dt / FIRE_BLOW_DECAY_SECONDS;
        if (sim->blow_strength < 0.0) {
            sim->blow_strength = 0.0;
        }
    }
    /* Heat moves on the fixed step, in real time: --fast does not make the flames frantic. */
    advance_propagation(sim, real_dt);
}

uint32_t fire_sim_interp_weight(const fire_sim_t *sim)
{
    double alpha;

    if (sim == NULL || sim->heat == NULL || sim->prev_heat == NULL) {
        return 256U;
    }
    alpha = sim->step_accum / FIRE_SIM_STEP_SECONDS;
    if (alpha < 0.0) {
        alpha = 0.0;
    } else if (alpha > 1.0) {
        alpha = 1.0;
    }
    return (uint32_t)(alpha * 256.0 + 0.5);
}

uint8_t fire_sim_blend_heat(uint8_t prev, uint8_t curr, uint32_t weight)
{
    uint32_t blended;

    if (weight > 256U) {
        weight = 256U;
    }
    blended = ((uint32_t)prev * (256U - weight) + (uint32_t)curr * weight + 128U) >> 8U;
    return (blended > FIRE_MAX_HEAT) ? (uint8_t)FIRE_MAX_HEAT : (uint8_t)blended;
}

bool fire_sim_is_cold(const fire_sim_t *sim)
{
    size_t i;

    if (sim == NULL || sim->heat == NULL || sim->prev_heat == NULL) {
        return false;
    }
    for (i = 0U; i < sim->width * sim->height; ++i) {
        if (sim->heat[i] != 0U || sim->prev_heat[i] != 0U) {
            return false;
        }
    }
    return true;
}

uint8_t fire_sim_display_heat(const fire_sim_t *sim, size_t x, size_t y)
{
    size_t idx;

    if (sim == NULL || sim->heat == NULL || sim->prev_heat == NULL ||
        x >= sim->width || y >= sim->height) {
        return 0U;
    }
    idx = y * sim->width + x;
    return fire_sim_blend_heat(sim->prev_heat[idx], sim->heat[idx], fire_sim_interp_weight(sim));
}

/** @brief Fixed-point unit of the view: 256 per row. */
#define VIEW_UNIT 256U

size_t fire_sim_view_rise(const fire_sim_t *sim)
{
    size_t rise;

    if (sim == NULL || sim->height == 0U) {
        return 0U;
    }
    rise = ((sim->height - 1U) * FIRE_FLAME_RISE_PERCENT + 50U) / 100U;
    return (rise > FIRE_FLAME_RISE_MAX_ROWS) ? FIRE_FLAME_RISE_MAX_ROWS : rise;
}

/** @brief Simulation row drawn on display row @p display_row, in 1/VIEW_UNIT rows (the base is height - 1). */
static size_t view_position(const fire_sim_t *sim, size_t display_row)
{
    const size_t base = sim->height - 1U;
    const size_t distance = base - display_row;

    /* The flames rise over the whole height: the base stays on the bottom row. */
    return base * VIEW_UNIT - distance * base * VIEW_UNIT / (base + fire_sim_view_rise(sim));
}

uint8_t fire_sim_view_heat(const fire_sim_t *sim, size_t x, size_t display_row, uint32_t weight)
{
    size_t base;
    size_t position;
    size_t low;
    size_t fraction;
    size_t index;
    uint32_t heat_low;
    uint32_t heat_high;

    if (sim == NULL || sim->heat == NULL || sim->prev_heat == NULL || x >= sim->width ||
        display_row >= sim->height) {
        return 0U;
    }
    base = sim->height - 1U;
    position = (base == 0U) ? 0U : view_position(sim, display_row);
    low = position / VIEW_UNIT;
    fraction = position % VIEW_UNIT;
    index = low * sim->width + x;
    heat_low = fire_sim_blend_heat(sim->prev_heat[index], sim->heat[index], weight);
    if (fraction == 0U || low >= base) {
        return (uint8_t)heat_low;
    }
    index += sim->width;
    heat_high = fire_sim_blend_heat(sim->prev_heat[index], sim->heat[index], weight);
    return (uint8_t)((heat_low * (VIEW_UNIT - (uint32_t)fraction) + heat_high * (uint32_t)fraction +
                      VIEW_UNIT / 2U) / VIEW_UNIT);
}

bool fire_sim_view_display_row(const fire_sim_t *sim, size_t sim_row, size_t *display_row)
{
    size_t base;
    size_t distance;
    size_t shown;

    if (sim == NULL || display_row == NULL || sim->height == 0U || sim_row >= sim->height) {
        return false;
    }
    base = sim->height - 1U;
    if (base == 0U) {
        *display_row = 0U;
        return true;
    }
    distance = base - sim_row;
    shown = (distance * (base + fire_sim_view_rise(sim)) + base / 2U) / base;
    if (shown > base) {
        return false;
    }
    *display_row = base - shown;
    return true;
}
