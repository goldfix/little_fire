/**
 * @file sound_event.h
 * @brief Pure sound logic: one-shot event queue, spark sound choice, loop volumes and stereo pan.
 *
 * No miniaudio and no curses here: the audio backend (audio.c) turns these events into sounds.
 * All tuning values live in config.h (FIRE_AUDIO_*).
 */
#ifndef LITTLE_FIRE_SOUND_EVENT_H
#define LITTLE_FIRE_SOUND_EVENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fire_sim.h"

/** @brief Capacity of the event queue. When full, the oldest event is dropped and counted. */
#define SOUND_EVENT_QUEUE_CAP 32U

/** @brief One-shot sounds. Each value has its own sound in the audio catalog (audio.c). */
typedef enum {
    SOUND_EVENT_ADD_LOG = 0, /**< A log was added. */
    SOUND_EVENT_IGNITE,      /**< The fire was lit. */
    SOUND_EVENT_EXTINGUISH,  /**< The fire was put out with water (also used on quit). */
    SOUND_EVENT_COPPER,      /**< Copper salt was accepted. */
    SOUND_EVENT_BLOW,        /**< A blow was applied to the fire. */
    SOUND_EVENT_SPARK,       /**< A spark was born: the soft pop. */
    SOUND_EVENT_SPARK_LOUD,  /**< A spark was born: the louder crackle. */
    SOUND_EVENT_COUNT
} sound_event_id_t;

/** @brief Looping sounds. Their volume follows sound_compute_mix(). */
typedef enum {
    SOUND_LOOP_FIRE = 0, /**< The crackle of the burning wood. */
    SOUND_LOOP_COUNT
} sound_loop_id_t;

/** @brief One queued one-shot sound. */
typedef struct {
    sound_event_id_t id; /**< Which sound to play. */
    float gain;          /**< Relative gain in [0.0, 1.0], multiplied by the catalog volume. */
    float pan;           /**< Stereo pan in [-1.0 (left), +1.0 (right)]. */
} sound_event_t;

/** @brief Fixed-size ring buffer of pending one-shot sounds (oldest first). */
typedef struct {
    sound_event_t items[SOUND_EVENT_QUEUE_CAP]; /**< Ring storage. */
    size_t start;                               /**< Index of the oldest queued event. */
    size_t count;                               /**< Number of queued events. */
    size_t dropped;                             /**< Events dropped because the queue was full. */
} sound_queue_t;

/** @brief Target volumes in [0.0, 1.0] of the looping sounds. */
typedef struct {
    float volume[SOUND_LOOP_COUNT]; /**< Indexed by sound_loop_id_t. */
} sound_mix_t;

/**
 * @brief Empties the queue and clears the dropped counter.
 * @param q Queue to initialize; NULL is ignored.
 */
void sound_queue_init(sound_queue_t *q);

/**
 * @brief Appends an event. When the queue is full the oldest event is dropped and counted.
 *
 * @p gain is clamped to [0.0, 1.0] and @p pan to [-1.0, 1.0]. A NULL queue is ignored.
 */
void sound_queue_push(sound_queue_t *q, sound_event_id_t id, float gain, float pan);

/**
 * @brief Removes the oldest event.
 * @return true if an event was returned in @p out; false if the queue is empty or an argument is NULL.
 */
bool sound_queue_pop(sound_queue_t *q, sound_event_t *out);

/**
 * @brief Target loop volumes for the current simulation state.
 *
 * BURNING: FIRE_AUDIO_LOOP_LOGS_1/2/3 for one, two and three logs, plus FIRE_AUDIO_LOOP_BLOW_BOOST
 * at full blow. DYING: FIRE_AUDIO_LOOP_DYING falling linearly to 0.0 over FIRE_DYING_SECONDS.
 * OFF, EXTINGUISHING and EMBERS: 0.0. A NULL simulation gives silence.
 */
sound_mix_t sound_compute_mix(const fire_sim_t *sim);

/**
 * @brief Stereo pan of a spark column, in [-FIRE_AUDIO_PAN_LIMIT, +FIRE_AUDIO_PAN_LIMIT].
 *
 * The left edge is negative, the centre 0.0, the right edge positive. A grid narrower than two
 * columns returns 0.0; a column beyond the grid is clamped to the right edge.
 */
float sound_pan_for_column(size_t column, size_t grid_width);

/**
 * @brief Advances an xorshift32 state and returns the new value.
 *
 * A zero state is replaced, so the sequence never sticks. Used for the sound choices; the audio
 * backend uses it for random pitch and cooldown too.
 */
uint32_t sound_rng_next(uint32_t *state);

/**
 * @brief Chooses the sound of a spark birth: SOUND_EVENT_SPARK or SOUND_EVENT_SPARK_LOUD.
 *
 * The chance of the loud sound (in percent) depends on the log count and grows with the blow
 * strength (FIRE_AUDIO_LOUD_PERCENT_* and FIRE_AUDIO_LOUD_BLOW_PERCENT). Each call advances
 * @p rng_state (xorshift32; a zero state is replaced, so the sequence never sticks).
 * A NULL @p rng_state returns SOUND_EVENT_SPARK.
 */
sound_event_id_t sound_spark_event(size_t log_count, double blow_strength, uint32_t *rng_state);

#endif /* LITTLE_FIRE_SOUND_EVENT_H */
