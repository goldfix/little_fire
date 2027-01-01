/**
 * @file audio.h
 * @brief Audio backend: plays the sound events of the simulation with miniaudio.
 *
 * The rules (which event, which volume, which pan) are in sound_event.h. This module only
 * plays them. It has no curses dependency and never exposes miniaudio types, so the rest of the
 * program does not depend on the library.
 *
 * Failure policy: if the audio engine cannot start (no device, library error), audio_create()
 * returns NULL and the program runs silently. A sound that cannot be loaded is skipped.
 */
#ifndef LITTLE_FIRE_AUDIO_H
#define LITTLE_FIRE_AUDIO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sound_event.h"

/** @brief Opaque audio backend. */
typedef struct audio_t audio_t;

/**
 * @brief Starts the audio engine and loads every sound from the embedded files.
 *
 * @param use_device true to play through the sound card; false for a silent engine (tests).
 * @param seed       Seed of the random pitch and cooldown.
 * @return The backend, or NULL if the engine could not start. Release it with audio_destroy().
 */
audio_t *audio_create(bool use_device, uint32_t seed);

/** @brief Stops every sound and frees the backend. NULL is ignored. */
void audio_destroy(audio_t *audio);

/**
 * @brief Plays the queued one-shot sounds and moves the crackle towards its target volume.
 *
 * Drains @p events completely, so the queue never grows. With a NULL @p audio the events are
 * only discarded (program run with --no-audio). @p mix is the target of the crackle (see
 * app_sound_mix(), which is silent while muted).
 *
 * @param real_delta Real seconds since the last call; negative or NaN values count as zero.
 */
void audio_update(audio_t *audio, sound_queue_t *events, sound_mix_t mix, double real_delta);

/**
 * @brief Lets the water splash (EXTINGUISH) finish before the program closes.
 *
 * With @p play_splash the splash is started now (app_wants_quit_splash()). Whether or not it is
 * started here, the call waits until every voice of the splash has ended, at most
 * FIRE_AUDIO_QUIT_WAIT_MS: a splash begun by the S key a moment ago is not cut by quitting.
 * Does nothing with a NULL @p audio. Call it for Q and ESC, not for signals.
 */
void audio_quit(audio_t *audio, bool play_splash);

/** @brief true if the sound of @p id is loaded (its voices and PCM are ready). */
bool audio_sound_ready(const audio_t *audio, sound_event_id_t id);

/** @brief Duration of the decoded sound in seconds, or 0.0 if it is not loaded. */
double audio_sound_duration(const audio_t *audio, sound_event_id_t id);

/** @brief Triggers accepted for @p id since audio_create(). */
size_t audio_triggered(const audio_t *audio, sound_event_id_t id);

/** @brief Triggers of @p id dropped (cooldown, all voices busy, or nothing loaded). */
size_t audio_dropped(const audio_t *audio, sound_event_id_t id);

/** @brief Number of voices of @p id that are playing now. */
size_t audio_voices_playing(const audio_t *audio, sound_event_id_t id);

/** @brief true if the crackle loop is loaded. */
bool audio_crackle_ready(const audio_t *audio);

/** @brief Current (smoothed) gain of the crackle loop, in [0.0, 1.0]. */
float audio_crackle_gain(const audio_t *audio);

#endif /* LITTLE_FIRE_AUDIO_H */
