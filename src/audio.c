/**
 * @file audio.c
 * @brief Audio backend: miniaudio engine, sounds decoded from the embedded FLAC files, playback.
 *
 * The decisions (which event, which volume, which pan) come from sound_event.c. This file turns
 * them into miniaudio calls and adds the timing rules of the catalog: random pitch, random
 * cooldown after each trigger, voices (busy voices are never cut when wait_until_end is set).
 *
 * The crackle is a loop decoded on the fly from memory. The one-shots are decoded once at
 * start-up, so a spark never waits for the decoder.
 */

#include "audio.h"

#include <stdlib.h>

#include "miniaudio.h"

#include "config.h"
#include "embedded_assets.h"
#include "platform.h"

/** @brief Most voices of one sound (the catalog clamps the configured number to this). */
#define AUDIO_MAX_VOICES 4U

/** @brief Divisor that maps an xorshift32 value to [0.0, 1.0). */
#define AUDIO_RNG_SCALE 4294967296.0

/** @brief Format of the silent engine (no device): without a device the engine needs both values. */
#define AUDIO_SILENT_CHANNELS 2U
#define AUDIO_SILENT_SAMPLE_RATE 48000U

/** @brief Step of the quit-wait loop, in milliseconds. */
#define AUDIO_QUIT_POLL_MS 10U

/**
 * @brief Catalog entry of a one-shot sound: the asset and the behaviour flags.
 *
 * The numbers come from config.h (FIRE_AUDIO_<SOUND>_*); the flags are fixed here.
 */
typedef struct {
    const char *file;          /**< Asset name in assets/ (embedded). */
    bool enabled;              /**< false: the sound is never loaded. */
    float volume;              /**< Catalog volume, multiplied by the event gain and the master volume. */
    float pitch_min;           /**< Random pitch range (multiplier). */
    float pitch_max;
    unsigned int cooldown_min_ms; /**< Random cooldown after each accepted trigger. */
    unsigned int cooldown_max_ms;
    unsigned int voices;       /**< Simultaneous voices (clamped to 1..AUDIO_MAX_VOICES). */
    bool wait_until_end;       /**< true: a busy voice is never reused; the trigger is dropped. */
    bool allow_pan;            /**< true: the event pan is applied (sparks); false: centred. */
} sound_spec_t;

/** @brief Catalog of the one-shot sounds, indexed by sound_event_id_t. */
static const sound_spec_t g_specs[SOUND_EVENT_COUNT] = {
    {"sndWoodCrunch.flac", FIRE_AUDIO_ADD_LOG_ENABLED != 0, FIRE_AUDIO_ADD_LOG_VOLUME,
     FIRE_AUDIO_ADD_LOG_PITCH_MIN, FIRE_AUDIO_ADD_LOG_PITCH_MAX, FIRE_AUDIO_ADD_LOG_COOLDOWN_MIN_MS,
     FIRE_AUDIO_ADD_LOG_COOLDOWN_MAX_MS, FIRE_AUDIO_ADD_LOG_VOICES, false, false},
    {"sndMatchStrike.flac", FIRE_AUDIO_IGNITE_ENABLED != 0, FIRE_AUDIO_IGNITE_VOLUME,
     FIRE_AUDIO_IGNITE_PITCH_MIN, FIRE_AUDIO_IGNITE_PITCH_MAX, FIRE_AUDIO_IGNITE_COOLDOWN_MIN_MS,
     FIRE_AUDIO_IGNITE_COOLDOWN_MAX_MS, FIRE_AUDIO_IGNITE_VOICES, false, false},
    {"sndSplash.flac", FIRE_AUDIO_EXTINGUISH_ENABLED != 0, FIRE_AUDIO_EXTINGUISH_VOLUME,
     FIRE_AUDIO_EXTINGUISH_PITCH_MIN, FIRE_AUDIO_EXTINGUISH_PITCH_MAX, FIRE_AUDIO_EXTINGUISH_COOLDOWN_MIN_MS,
     FIRE_AUDIO_EXTINGUISH_COOLDOWN_MAX_MS, FIRE_AUDIO_EXTINGUISH_VOICES, false, false},
    {"sndPowerup2.flac", FIRE_AUDIO_COPPER_ENABLED != 0, FIRE_AUDIO_COPPER_VOLUME,
     FIRE_AUDIO_COPPER_PITCH_MIN, FIRE_AUDIO_COPPER_PITCH_MAX, FIRE_AUDIO_COPPER_COOLDOWN_MIN_MS,
     FIRE_AUDIO_COPPER_COOLDOWN_MAX_MS, FIRE_AUDIO_COPPER_VOICES, false, false},
    {"sndSteamBurst.flac", FIRE_AUDIO_BLOW_ENABLED != 0, FIRE_AUDIO_BLOW_VOLUME,
     FIRE_AUDIO_BLOW_PITCH_MIN, FIRE_AUDIO_BLOW_PITCH_MAX, FIRE_AUDIO_BLOW_COOLDOWN_MIN_MS,
     FIRE_AUDIO_BLOW_COOLDOWN_MAX_MS, FIRE_AUDIO_BLOW_VOICES, false, false},
    {"sndFirePop.flac", FIRE_AUDIO_SPARK_ENABLED != 0, FIRE_AUDIO_SPARK_VOLUME,
     FIRE_AUDIO_SPARK_PITCH_MIN, FIRE_AUDIO_SPARK_PITCH_MAX, FIRE_AUDIO_SPARK_COOLDOWN_MIN_MS,
     FIRE_AUDIO_SPARK_COOLDOWN_MAX_MS, FIRE_AUDIO_SPARK_VOICES, true, true},
    {"sndFireworks.flac", FIRE_AUDIO_SPARK_LOUD_ENABLED != 0, FIRE_AUDIO_SPARK_LOUD_VOLUME,
     FIRE_AUDIO_SPARK_LOUD_PITCH_MIN, FIRE_AUDIO_SPARK_LOUD_PITCH_MAX, FIRE_AUDIO_SPARK_LOUD_COOLDOWN_MIN_MS,
     FIRE_AUDIO_SPARK_LOUD_COOLDOWN_MAX_MS, FIRE_AUDIO_SPARK_LOUD_VOICES, true, true},
};

/** @brief One voice: a miniaudio sound that reads the shared PCM of its one-shot. */
typedef struct {
    ma_audio_buffer_ref source; /**< Read cursor over the PCM (one per voice). */
    ma_sound sound;             /**< The voice. */
    bool source_ok;             /**< source is initialized. */
    bool sound_ok;              /**< sound is initialized. */
} voice_t;

/** @brief Runtime state of one one-shot sound. */
typedef struct {
    void *pcm;                  /**< Decoded PCM, allocated by ma_decode_memory(); freed with ma_free(). */
    ma_uint64 frames;           /**< PCM length in frames. */
    double duration;            /**< Length in seconds. */
    unsigned int voice_count;   /**< Voices in use (1..AUDIO_MAX_VOICES). */
    voice_t voices[AUDIO_MAX_VOICES];
    double next_allowed;        /**< Real clock time before which a trigger is dropped (cooldown). */
    size_t triggered;           /**< Accepted triggers. */
    size_t dropped;             /**< Dropped triggers. */
} oneshot_t;

/** @brief The backend (opaque in audio.h). */
struct audio_t {
    ma_engine engine;           /**< The miniaudio engine (one playback device, or none). */
    ma_decoder crackle_decoder; /**< Streams the crackle from memory. */
    bool decoder_ok;            /**< crackle_decoder is initialized. */
    ma_sound crackle;           /**< The looping crackle. */
    bool crackle_ok;            /**< crackle is initialized and started. */
    float crackle_gain;         /**< Current crackle gain in [0.0, 1.0], moving to its target. */
    double clock;               /**< Real seconds since audio_create(), clamped steps. */
    uint32_t rng;               /**< xorshift32 state for pitch and cooldown. */
    oneshot_t oneshots[SOUND_EVENT_COUNT];
};

/** @brief Random value in [0.0, 1.0) from the backend's generator. */
static double random_fraction(audio_t *audio)
{
    return (double)sound_rng_next(&audio->rng) / AUDIO_RNG_SCALE;
}

/** @brief Number of voices configured for a sound, clamped to 1..AUDIO_MAX_VOICES. */
static unsigned int voices_for(const sound_spec_t *spec)
{
    if (spec->voices < 1U) {
        return 1U;
    }
    if (spec->voices > AUDIO_MAX_VOICES) {
        return AUDIO_MAX_VOICES;
    }
    return spec->voices;
}

/** @brief Loads one one-shot: decodes it into memory and creates its voices. */
static void load_oneshot(audio_t *audio, sound_event_id_t id)
{
    const sound_spec_t *spec = &g_specs[id];
    oneshot_t *entry = &audio->oneshots[id];
    const embedded_asset_t *asset;
    ma_decoder_config config;
    unsigned int i;

    if (!spec->enabled) {
        return;
    }
    asset = embedded_asset_find(spec->file);
    if (asset == NULL) {
        return; /* not embedded: the sound is silent, the program goes on */
    }
    config = ma_decoder_config_init(ma_format_f32, ma_engine_get_channels(&audio->engine),
                                    ma_engine_get_sample_rate(&audio->engine));
    if (ma_decode_memory(asset->data, asset->size, &config, &entry->frames, &entry->pcm) != MA_SUCCESS) {
        entry->pcm = NULL;
        return;
    }
    if (entry->pcm == NULL || entry->frames == 0U) {
        if (entry->pcm != NULL) {
            ma_free(entry->pcm, NULL); /* decoded but empty: nothing to play, nothing to leak */
            entry->pcm = NULL;
        }
        return;
    }
    entry->duration = (double)entry->frames / (double)ma_engine_get_sample_rate(&audio->engine);
    entry->voice_count = voices_for(spec);
    for (i = 0U; i < entry->voice_count; ++i) {
        voice_t *voice = &entry->voices[i];

        if (ma_audio_buffer_ref_init(ma_format_f32, ma_engine_get_channels(&audio->engine), entry->pcm,
                                     entry->frames, &voice->source) != MA_SUCCESS) {
            continue;
        }
        voice->source_ok = true;
        if (ma_sound_init_from_data_source(&audio->engine, &voice->source, MA_SOUND_FLAG_NO_SPATIALIZATION,
                                           NULL, &voice->sound) == MA_SUCCESS) {
            voice->sound_ok = true;
        }
    }
}

/** @brief Releases the voices and the PCM of one one-shot. */
static void unload_oneshot(oneshot_t *entry)
{
    unsigned int i;

    for (i = 0U; i < entry->voice_count; ++i) {
        voice_t *voice = &entry->voices[i];

        if (voice->sound_ok) {
            ma_sound_uninit(&voice->sound);
            voice->sound_ok = false;
        }
        if (voice->source_ok) {
            ma_audio_buffer_ref_uninit(&voice->source);
            voice->source_ok = false;
        }
    }
    if (entry->pcm != NULL) {
        ma_free(entry->pcm, NULL);
        entry->pcm = NULL;
    }
}

/** @brief Loads the crackle loop: streamed from the embedded FLAC, started silent. */
static void load_crackle(audio_t *audio)
{
#if FIRE_AUDIO_CRACKLE_ENABLED
    const embedded_asset_t *asset;
    ma_decoder_config config;

    asset = embedded_asset_find("sndFireCrackle.flac");
    if (asset == NULL) {
        return;
    }
    config = ma_decoder_config_init(ma_format_f32, ma_engine_get_channels(&audio->engine),
                                    ma_engine_get_sample_rate(&audio->engine));
    if (ma_decoder_init_memory(asset->data, asset->size, &config, &audio->crackle_decoder) != MA_SUCCESS) {
        return;
    }
    audio->decoder_ok = true;
    if (ma_sound_init_from_data_source(&audio->engine, &audio->crackle_decoder, MA_SOUND_FLAG_NO_SPATIALIZATION,
                                       NULL, &audio->crackle) != MA_SUCCESS) {
        return;
    }
    audio->crackle_ok = true;
    ma_sound_set_looping(&audio->crackle, MA_TRUE);
    ma_sound_set_volume(&audio->crackle, 0.0f);
    (void)ma_sound_start(&audio->crackle);
#else
    (void)audio; /* FIRE_AUDIO_CRACKLE_ENABLED is 0 in config.h: no loop */
#endif
}

/** @brief The first voice that is loaded and not playing, or NULL. */
static voice_t *free_voice(oneshot_t *entry)
{
    unsigned int i;

    for (i = 0U; i < entry->voice_count; ++i) {
        voice_t *voice = &entry->voices[i];

        if (voice->sound_ok && !ma_sound_is_playing(&voice->sound)) {
            return voice;
        }
    }
    return NULL;
}

/**
 * @brief Plays one event now, if the catalog and the cooldown allow it.
 *
 * With @p force the cooldown is ignored (used for the quit splash). A busy voice is reused only
 * when the sound does not wait until its end; otherwise the trigger is dropped.
 */
static void play_event(audio_t *audio, const sound_event_t *event, bool force)
{
    const sound_spec_t *spec;
    oneshot_t *entry;
    voice_t *voice;
    unsigned int cooldown_min;
    unsigned int cooldown_max;
    unsigned int i;
    float pitch;

    if ((unsigned int)event->id >= (unsigned int)SOUND_EVENT_COUNT) {
        return;
    }
    spec = &g_specs[event->id];
    entry = &audio->oneshots[event->id];
    if (entry->pcm == NULL) {
        return;
    }
    if (!force && audio->clock < entry->next_allowed) {
        ++entry->dropped;
        return;
    }
    voice = free_voice(entry);
    if (voice == NULL) {
        if (spec->wait_until_end) {
            ++entry->dropped;
            return;
        }
        /* Cut the first loaded voice: a short sound may restart on top of itself. */
        for (i = 0U; i < entry->voice_count && voice == NULL; ++i) {
            if (entry->voices[i].sound_ok) {
                voice = &entry->voices[i];
            }
        }
        if (voice == NULL) {
            ++entry->dropped;
            return;
        }
        (void)ma_sound_stop(&voice->sound);
    }

    pitch = spec->pitch_min + (float)((double)(spec->pitch_max - spec->pitch_min) * random_fraction(audio));
    ma_sound_set_volume(&voice->sound, FIRE_AUDIO_MASTER_VOLUME * spec->volume * event->gain);
    ma_sound_set_pan(&voice->sound, spec->allow_pan ? event->pan : 0.0f);
    ma_sound_set_pitch(&voice->sound, pitch);
    (void)ma_sound_seek_to_pcm_frame(&voice->sound, 0U);
    (void)ma_sound_start(&voice->sound);

    cooldown_min = spec->cooldown_min_ms;
    cooldown_max = (spec->cooldown_max_ms < cooldown_min) ? cooldown_min : spec->cooldown_max_ms;
    cooldown_min += (unsigned int)((double)(cooldown_max - cooldown_min) * random_fraction(audio) + 0.5);
    entry->next_allowed = audio->clock + (double)cooldown_min / 1000.0;
    ++entry->triggered;
}

audio_t *audio_create(bool use_device, uint32_t seed)
{
    audio_t *audio;
    ma_engine_config config;
    sound_event_id_t id;

    audio = (audio_t *)calloc(1U, sizeof(*audio));
    if (audio == NULL) {
        return NULL;
    }
    config = ma_engine_config_init();
    config.noDevice = use_device ? MA_FALSE : MA_TRUE;
    if (!use_device) {
        config.channels = AUDIO_SILENT_CHANNELS;
        config.sampleRate = AUDIO_SILENT_SAMPLE_RATE;
    }
    if (ma_engine_init(&config, &audio->engine) != MA_SUCCESS) {
        free(audio);
        return NULL;
    }
    audio->rng = seed;
    load_crackle(audio);
    for (id = 0; id < SOUND_EVENT_COUNT; ++id) {
        load_oneshot(audio, id);
    }
    return audio;
}

void audio_destroy(audio_t *audio)
{
    sound_event_id_t id;

    if (audio == NULL) {
        return;
    }
    for (id = 0; id < SOUND_EVENT_COUNT; ++id) {
        unload_oneshot(&audio->oneshots[id]);
    }
    if (audio->crackle_ok) {
        ma_sound_uninit(&audio->crackle);
    }
    if (audio->decoder_ok) {
        (void)ma_decoder_uninit(&audio->crackle_decoder);
    }
    ma_engine_uninit(&audio->engine);
    free(audio);
}

void audio_update(audio_t *audio, sound_queue_t *events, sound_mix_t mix, double real_delta)
{
    sound_event_t event;
    double delta;
    float target;
    float step;

    if (events == NULL) {
        return;
    }
    if (audio == NULL) {
        while (sound_queue_pop(events, &event)) {
            ; /* no backend: the events are discarded */
        }
        return;
    }
    delta = real_delta;
    if (!(delta > 0.0)) { /* also catches NaN */
        delta = 0.0;
    }
    if (delta > FIRE_MAX_FRAME_SECONDS) {
        delta = FIRE_MAX_FRAME_SECONDS;
    }
    audio->clock += delta;

    target = mix.volume[SOUND_LOOP_FIRE] * FIRE_AUDIO_CRACKLE_VOLUME;
    step = (float)(FIRE_AUDIO_FADE_PER_SECOND * delta);
    if (audio->crackle_gain < target) {
        audio->crackle_gain = (audio->crackle_gain + step < target) ? audio->crackle_gain + step : target;
    } else {
        audio->crackle_gain = (audio->crackle_gain - step > target) ? audio->crackle_gain - step : target;
    }
    if (audio->crackle_ok) {
        ma_sound_set_volume(&audio->crackle, FIRE_AUDIO_MASTER_VOLUME * audio->crackle_gain);
    }

    while (sound_queue_pop(events, &event)) {
        play_event(audio, &event, false);
    }
}

void audio_quit(audio_t *audio, bool play_splash)
{
    sound_event_t splash;
    /* Wall-clock limit: a sleep can last longer than asked (macOS: about 4 ms per 20 ms poll),
       so counting the polls would let the wait overrun the limit. */
    const double start = platform_monotonic_seconds();
    const double limit = FIRE_AUDIO_QUIT_WAIT_MS / 1000.0;

    if (audio == NULL) {
        return;
    }
    if (play_splash) {
        splash.id = SOUND_EVENT_EXTINGUISH;
        splash.gain = 1.0f;
        splash.pan = 0.0f;
        play_event(audio, &splash, true);
    }
    while (platform_monotonic_seconds() - start < limit &&
           audio_voices_playing(audio, SOUND_EVENT_EXTINGUISH) > 0U) {
        platform_sleep_ms(AUDIO_QUIT_POLL_MS);
    }
}

bool audio_sound_ready(const audio_t *audio, sound_event_id_t id)
{
    if (audio == NULL || (unsigned int)id >= (unsigned int)SOUND_EVENT_COUNT) {
        return false;
    }
    return audio->oneshots[id].pcm != NULL && audio->oneshots[id].voices[0].sound_ok;
}

double audio_sound_duration(const audio_t *audio, sound_event_id_t id)
{
    if (audio == NULL || (unsigned int)id >= (unsigned int)SOUND_EVENT_COUNT) {
        return 0.0;
    }
    return audio->oneshots[id].pcm != NULL ? audio->oneshots[id].duration : 0.0;
}

size_t audio_triggered(const audio_t *audio, sound_event_id_t id)
{
    if (audio == NULL || (unsigned int)id >= (unsigned int)SOUND_EVENT_COUNT) {
        return 0U;
    }
    return audio->oneshots[id].triggered;
}

size_t audio_dropped(const audio_t *audio, sound_event_id_t id)
{
    if (audio == NULL || (unsigned int)id >= (unsigned int)SOUND_EVENT_COUNT) {
        return 0U;
    }
    return audio->oneshots[id].dropped;
}

size_t audio_voices_playing(const audio_t *audio, sound_event_id_t id)
{
    size_t playing = 0U;
    unsigned int i;

    if (audio == NULL || (unsigned int)id >= (unsigned int)SOUND_EVENT_COUNT) {
        return 0U;
    }
    for (i = 0U; i < audio->oneshots[id].voice_count; ++i) {
        const voice_t *voice = &audio->oneshots[id].voices[i];

        if (voice->sound_ok && ma_sound_is_playing(&voice->sound)) {
            ++playing;
        }
    }
    return playing;
}

bool audio_crackle_ready(const audio_t *audio)
{
    return audio != NULL && audio->crackle_ok;
}

float audio_crackle_gain(const audio_t *audio)
{
    return audio != NULL ? audio->crackle_gain : 0.0f;
}
