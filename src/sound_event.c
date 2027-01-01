/**
 * @file sound_event.c
 * @brief Pure sound logic: event queue, spark sound choice, loop volumes and stereo pan.
 */

#include "sound_event.h"

#include <stddef.h>

#include "config.h"

/** @brief Replacement for a zero xorshift32 state, which would repeat zero forever. */
#define SOUND_RNG_FALLBACK 0x9E3779B9U

/** @brief Clamps a value to [low, high]. */
static float clamp_float(float value, float low, float high)
{
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

uint32_t sound_rng_next(uint32_t *state)
{
    uint32_t x;

    if (state == NULL) {
        return SOUND_RNG_FALLBACK;
    }
    x = (*state != 0U) ? *state : SOUND_RNG_FALLBACK;
    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;
    *state = x;
    return x;
}

void sound_queue_init(sound_queue_t *q)
{
    size_t i;

    if (q == NULL) {
        return;
    }
    for (i = 0U; i < SOUND_EVENT_QUEUE_CAP; ++i) {
        q->items[i].id = SOUND_EVENT_ADD_LOG;
        q->items[i].gain = 0.0f;
        q->items[i].pan = 0.0f;
    }
    q->start = 0U;
    q->count = 0U;
    q->dropped = 0U;
}

void sound_queue_push(sound_queue_t *q, sound_event_id_t id, float gain, float pan)
{
    size_t index;

    if (q == NULL) {
        return;
    }
    if (q->count == SOUND_EVENT_QUEUE_CAP) {
        q->start = (q->start + 1U) % SOUND_EVENT_QUEUE_CAP;
        q->count--;
        q->dropped++;
    }
    index = (q->start + q->count) % SOUND_EVENT_QUEUE_CAP;
    q->items[index].id = id;
    q->items[index].gain = clamp_float(gain, 0.0f, 1.0f);
    q->items[index].pan = clamp_float(pan, -1.0f, 1.0f);
    q->count++;
}

bool sound_queue_pop(sound_queue_t *q, sound_event_t *out)
{
    if (q == NULL || out == NULL || q->count == 0U) {
        return false;
    }
    *out = q->items[q->start];
    q->start = (q->start + 1U) % SOUND_EVENT_QUEUE_CAP;
    q->count--;
    return true;
}

/** @brief Loop volume in BURNING for a log count (0 logs: silence). */
static float burning_loop_volume(size_t log_count)
{
    switch (log_count) {
    case 1U:
        return FIRE_AUDIO_LOOP_LOGS_1;
    case 2U:
        return FIRE_AUDIO_LOOP_LOGS_2;
    case 0U:
        return 0.0f;
    default:
        return FIRE_AUDIO_LOOP_LOGS_3;
    }
}

sound_mix_t sound_compute_mix(const fire_sim_t *sim)
{
    sound_mix_t mix;
    float volume = 0.0f;

    if (sim != NULL) {
        switch (sim->state) {
        case FIRE_STATE_BURNING: {
            const float blow = clamp_float((float)sim->blow_strength, 0.0f, 1.0f);

            volume = burning_loop_volume(sim->log_count) + FIRE_AUDIO_LOOP_BLOW_BOOST * blow;
            break;
        }
        case FIRE_STATE_DYING: {
            double fraction = sim->state_timer / FIRE_DYING_SECONDS;

            if (!(fraction > 0.0)) { /* also catches NaN */
                fraction = 0.0;
            }
            if (fraction > 1.0) {
                fraction = 1.0;
            }
            volume = FIRE_AUDIO_LOOP_DYING * (float)fraction;
            break;
        }
        case FIRE_STATE_OFF:
        case FIRE_STATE_EXTINGUISHING:
        case FIRE_STATE_EMBERS:
        default:
            volume = 0.0f;
            break;
        }
    }
    mix.volume[SOUND_LOOP_FIRE] = clamp_float(volume, 0.0f, 1.0f);
    return mix;
}

float sound_pan_for_column(size_t column, size_t grid_width)
{
    double position;

    if (grid_width < 2U) {
        return 0.0f;
    }
    if (column > grid_width - 1U) {
        column = grid_width - 1U;
    }
    position = ((double)column / (double)(grid_width - 1U)) * 2.0 - 1.0;
    return (float)(position * FIRE_AUDIO_PAN_LIMIT);
}

/** @brief Loud-sound chance in percent for a log count (0 logs: none). */
static unsigned int loud_percent_for_logs(size_t log_count)
{
    switch (log_count) {
    case 1U:
        return FIRE_AUDIO_LOUD_PERCENT_LOGS_1;
    case 2U:
        return FIRE_AUDIO_LOUD_PERCENT_LOGS_2;
    case 0U:
        return 0U;
    default:
        return FIRE_AUDIO_LOUD_PERCENT_LOGS_3;
    }
}

sound_event_id_t sound_spark_event(size_t log_count, double blow_strength, uint32_t *rng_state)
{
    double blow = blow_strength;
    unsigned int percent;
    unsigned int roll;

    if (rng_state == NULL) {
        return SOUND_EVENT_SPARK;
    }
    if (!(blow > 0.0)) { /* also catches NaN */
        blow = 0.0;
    }
    if (blow > 1.0) {
        blow = 1.0;
    }
    percent = loud_percent_for_logs(log_count) + (unsigned int)(blow * FIRE_AUDIO_LOUD_BLOW_PERCENT + 0.5);
    if (percent > 100U) {
        percent = 100U;
    }
    roll = (unsigned int)(sound_rng_next(rng_state) % 100U);
    return (roll < percent) ? SOUND_EVENT_SPARK_LOUD : SOUND_EVENT_SPARK;
}
