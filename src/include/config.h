/**
 * @file config.h
 * @brief Global constants and tuning parameters of the campfire simulation.
 */

#ifndef LITTLE_FIRE_CONFIG_H
#define LITTLE_FIRE_CONFIG_H

/** @brief Maximum number of logs the fireplace can hold. */
#define FIRE_MAX_LOGS 3U

/** @brief Hottest heat value (brightest color). */
#define FIRE_MAX_HEAT 36U

/** @brief Minimum burn time of one log, in simulated seconds. */
#define FIRE_LOG_MIN_SECONDS 240.0

/** @brief Maximum burn time of one log, in simulated seconds. */
#define FIRE_LOG_MAX_SECONDS 360.0

/** @brief Duration of the DYING state, in simulated seconds. */
#define FIRE_DYING_SECONDS 120.0

/** @brief Duration of the EMBERS state, in simulated seconds. */
#define FIRE_EMBERS_SECONDS 180.0

/**
 * @brief Duration of the EXTINGUISHING state (smoke and fading base), in simulated seconds.
 *
 * The bed fades linearly from the heat it had when the fire was put out to zero.
 */
#define FIRE_SMOKE_SECONDS 45.0

/**
 * @brief Cells hotter than this are drawn in fire colours during EXTINGUISHING; cooler cells
 *        are grey smoke.
 */
#define FIRE_SMOKE_HOT_HEAT 10U

/** @brief Time multiplier of the --fast debug mode (1 simulated minute = 2 real seconds). */
#define FIRE_FAST_TIME_SCALE 30.0

/** @brief Heat seeded on the bottom row for 1, 2 and 3 logs (inclusive ranges). */
#define FIRE_BED_1_MIN 24U
#define FIRE_BED_1_MAX 28U
#define FIRE_BED_2_MIN 29U
#define FIRE_BED_2_MAX 33U
#define FIRE_BED_3_MIN 34U
#define FIRE_BED_3_MAX 36U

/** @brief Bottom-row heat at the start and at the end of DYING (interpolated). */
#define FIRE_DYING_BED_START 26U
#define FIRE_DYING_BED_END 12U

/**
 * @brief Width of the log bed and of the flame base, as a fraction of the grid width.
 *
 * Only the central part of the bottom row is hot, so the flame rises like a fireplace
 * tongue instead of covering the whole window. Cells just outside this band fade out
 * over a short ramp.
 */
#define FIRE_BED_WIDTH_RATIO 0.65

/**
 * @brief Width of the charred band of the log wood, as a share of the wood left.
 *
 * A wood cell is full while the share of wood left is above its own threshold plus this band,
 * charred inside the band, and gone at or below the threshold. Must stay below 1.0.
 */
#define FIRE_WOOD_CHAR_BAND 0.15

/**
 * @brief Height of the log band in terminal rows: the shortest and the tallest point of the top edge.
 *
 * The top of the log rises from the left edge of the bed to the right edge, with one row of jitter
 * per column (log_bed_rows()). The bottom terminal row is the bed strip, always drawn under the status
 * bar: the grid holds one row less than the band. Must stay below UI_MIN_LINES (a static assert in
 * log_bed.c checks it).
 */
#define FIRE_WOOD_ROWS_MIN 6U
#define FIRE_WOOD_ROWS_MAX 8U

/**
 * @brief The log band takes at most this share of the terminal rows (never fewer than
 *        FIRE_WOOD_ROWS_FLOOR rows), so the logs do not fill a short terminal.
 */
#define FIRE_WOOD_MAX_SHARE_PERCENT 40U
#define FIRE_WOOD_ROWS_FLOOR 3U

/**
 * @brief Grain of the bark (log_bed_light()): streaks that run along the log, FIRE_LOG_GRAIN_STREAK_CELLS
 *        cells long and shifted from row to row, plus a little noise per cell. The amplitudes are in
 *        thousandths of the light scale (+- the value).
 */
#define FIRE_LOG_GRAIN_STREAK_CELLS 3U
#define FIRE_LOG_GRAIN_STREAK 70U
#define FIRE_LOG_GRAIN_NOISE 20U

/**
 * @brief Heat at which the fire licks a log cell (log_bed_licks()): each cell has its own threshold
 *        in the window [MIN, MAX] for three logs. With fewer logs the window drops by STEP per log
 *        missing, because a smaller fire is cooler. Heat is 0-36; the window must stay below it.
 */
#define FIRE_LOG_LICK_HEAT_MIN 34U
#define FIRE_LOG_LICK_HEAT_MAX 36U
#define FIRE_LOG_LICK_STEP 4U

/**
 * @brief Embers: a wood cell whose heat is at most this far below its lick threshold glows
 *        (log_bed_glow()); one heat unit below is the brightest glow. At least 2. Measured with the
 *        real fire: with 2, about 11 % of the wood cells glow dim and 11-16 % bright (with 4 it was
 *        about 30 % dim, too much of the log).
 */
#define FIRE_LOG_GLOW_MARGIN 2U

/**
 * @brief How much higher the flames are drawn than they are simulated (view only, see
 *        fire_sim_view_rise()): FIRE_FLAME_RISE_PERCENT of the grid height, at most
 *        FIRE_FLAME_RISE_MAX_ROWS rows.
 *
 * The grid is drawn stretched upwards with the base fixed on the bottom row, and the rows of the
 * simulation that no longer fit at the top are not drawn. A share of the height (not a fixed number
 * of rows) keeps the cut small on short terminals, where the flames already reach the top.
 */
#define FIRE_FLAME_RISE_PERCENT 12U
#define FIRE_FLAME_RISE_MAX_ROWS 4U

/**
 * @brief Extra heat lost per row at the outer edge of the grid (0 at the centre).
 *
 * Edge cells cool faster, so the flame narrows as it rises. Larger values make a
 * narrower, more pointed flame.
 */
#define FIRE_EDGE_EXTRA_DECAY 5U

/** @brief Heat range of the pulsing embers and number of rows they occupy. */
#define FIRE_EMBER_MIN 6U
#define FIRE_EMBER_MAX 18U
#define FIRE_EMBER_ROWS 2U

/**
 * @brief Sparks (spark.c): births per real second with one, two and three logs.
 *
 * Measured at 60 FPS over 60 s on an 80x60 grid (no blow): 3.9, 7.3 and 18.9 births per second
 * (mean 9, 17 and 43 live). With one log the flames are low, so its sparks launch from the low
 * band (see app.c).
 */
#define FIRE_SPARK_RATE_ONE_LOG 4.0
#define FIRE_SPARK_RATE_TWO_LOGS 10.0
#define FIRE_SPARK_RATE_THREE_LOGS 20.0

/**
 * @brief One log: chance in percent that a cell of the rising flame loses one heat unit less per
 *        row, so the single log gives a taller flame (about 25 % more reach than with no easing).
 */
#define FIRE_ONE_LOG_EASE_PERCENT 40U

/** @brief Minimum heat of a cell that can launch a spark. */
#define FIRE_SPARK_MIN_HEAT 20U

/**
 * @brief Spark pool: maximum live sparks, lifetime range (real seconds).
 *
 * Three logs and a blow every half second reach about 80 live sparks (60 on average).
 */
#define SPARK_MAX_ACTIVE 128U
#define SPARK_LIFE_MIN_SECONDS 1.8
#define SPARK_LIFE_MAX_SECONDS 2.8

/** @brief Spark motion: rise speed range (rows per second). */
#define SPARK_RISE_MIN_ROWS 6.0
#define SPARK_RISE_MAX_ROWS 10.0

/**
 * @brief Zig-zag: the sideways direction flips at random intervals (seconds), with a random
 *        sideways speed (columns per second) for each straight segment.
 */
#define SPARK_ZIG_INTERVAL_MIN_SECONDS 0.12
#define SPARK_ZIG_INTERVAL_MAX_SECONDS 0.35
#define SPARK_ZIG_SPEED_MIN_COLUMNS 2.0
#define SPARK_ZIG_SPEED_MAX_COLUMNS 4.0

/**
 * @brief Where a spark may start, counted up from the bed (row 1 is the first row above it):
 *        SPARK_SPAWN_ROWS rows starting at SPARK_SPAWN_FIRST_ROW. Starting higher than the bright
 *        base keeps the sparks visible against the flame. Cells tried per birth: SPARK_SPAWN_TRIES.
 */
#define SPARK_SPAWN_FIRST_ROW 6U
#define SPARK_SPAWN_ROWS 8U
#define SPARK_SPAWN_TRIES 8U

/** @brief Life fractions where the glyph changes: "@" birth, "*" life, "." death. */
#define SPARK_BIRTH_FRACTION 0.25
#define SPARK_DEATH_FRACTION 0.70

/** @brief Capacity of the birth-event queue read by the future audio layer. */
#define SPARK_EVENT_CAPACITY 32U

/** @brief Longest real frame time fed to the simulation, in seconds; longer pauses are clamped. */
#define FIRE_MAX_FRAME_SECONDS 0.25

/**
 * @brief Heat propagation rate in Hz. The flames move one row per step, so this is also their rise
 *        speed in rows per second (about 30 before the 20 Hz step was introduced).
 */
#define FIRE_SIM_HZ 20.0

/** @brief Real time of one heat propagation step (1 / FIRE_SIM_HZ). */
#define FIRE_SIM_STEP_SECONDS (1.0 / FIRE_SIM_HZ)

/** @brief Most propagation steps run in one frame; a longer backlog is dropped (no catch-up burst). */
#define FIRE_SIM_MAX_STEPS_PER_FRAME 4U

/** @brief Target frame rate of the render loop. */
#define RENDER_TARGET_FPS 60.0

/** @brief Frame budget in seconds (about 16.67 ms at 60 FPS). */
#define RENDER_FRAME_SECONDS (1.0 / RENDER_TARGET_FPS)

/** @brief Sleep between checks while the fire is out and nothing moves on screen. */
#define RENDER_IDLE_SLEEP_MS 60U

/** @brief Window over which --stats averages the frame times, in seconds. */
#define RENDER_STATS_WINDOW_SECONDS 0.5

/*
 * Blow on the fire (bellows). A blow adds FIRE_BLOW_IMPULSE to blow_strength (0.0 to 1.0); the
 * strength fades over FIRE_BLOW_DECAY_SECONDS of REAL time, so it lasts in --fast mode too.
 */
/** @brief Strength added per blow. Three quick blows reach 1.0 (saturation). */
#define FIRE_BLOW_IMPULSE 0.34
/** @brief Real seconds for a full blow (1.0) to fade to zero. */
#define FIRE_BLOW_DECAY_SECONDS 2.5
/** @brief Extra log burn rate at full blow: 1.0 + 0.8 = 1.8 times faster. */
#define FIRE_BLOW_BURN_BOOST 0.8
/** @brief Extra bed heat at full blow. One puff (about 0.34) adds about one log level (+5). */
#define FIRE_BLOW_BED_HEAT_BOOST 15U
/** @brief Less flame decay (taller flames) at full blow, per FIRE_BLOW_DECAY_REDUCTION step. */
#define FIRE_BLOW_DECAY_REDUCTION 1U
/** @brief Chance in percent, at full blow, that a cell's wind follows the blow direction. */
#define FIRE_BLOW_WIND_BIAS_PERCENT 55U
/** @brief Share of the missing ember probability that a full blow revives. */
#define FIRE_BLOW_EMBER_BOOST 0.65
/** @brief Extra ember heat at full blow (embers turn orange and yellow). */
#define FIRE_BLOW_EMBER_HEAT_BOOST 12U
/** @brief Tongue passes at full blow: 1 to 3 passes lift tongues 2 to 4 rows above the embers. */
#define FIRE_BLOW_TONGUE_STEPS 3.0

/**
 * @brief Copper salt (key C): real seconds the flames take to change to the next colour.
 *
 * The flames cycle red, blue, green, red. Each change is gradual; a press during a change is
 * refused. FIRE_TINT_JITTER is the width, in heat units, of the ragged edge between the new colour's
 * core and the old colour's tips.
 */
#define FIRE_TINT_SECONDS 4.0
#define FIRE_TINT_JITTER 6U

/** @brief Spark births per real second added at full blow, by state. */
#define FIRE_SPARK_BLOW_BONUS_BURNING 8.0
#define FIRE_SPARK_BLOW_BONUS_DYING 5.0
#define FIRE_SPARK_BLOW_BONUS_EMBERS 3.0

/** @brief Launch band while DYING, in EMBERS and with one log: rows above the bed, count and minimum heat. */
#define SPARK_LOW_FIRST_ROW 1U
#define SPARK_LOW_ROWS 3U
#define SPARK_LOW_MIN_HEAT 12U

/** @brief Smallest terminal that shows the grid (specification section 6.1). */
#define UI_MIN_COLUMNS 24
#define UI_MIN_LINES 10

/** @brief Lifetime of a transient status message, in real seconds. */
#define UI_MESSAGE_SECONDS 2.5

/** @brief How long the status bar stays on screen after it appears (at start, or with I), in real seconds. */
#define UI_STATUS_SECONDS 5.0

/** @brief Capacity of a status message, including the terminating NUL. */
#define UI_MESSAGE_MAX 64U

/*
 * Audio (sound_event.c, audio.c). The values are first estimates: adjust them after listening in
 * the real console. Volumes are in [0.0, 1.0]; the final volume of a sound is its catalog volume
 * times the gain of the event times FIRE_AUDIO_MASTER_VOLUME.
 */
/** @brief Master volume applied to every sound. */
#define FIRE_AUDIO_MASTER_VOLUME 1.0f

/** @brief Crackle (loop) volume while BURNING, for one, two and three logs. */
#define FIRE_AUDIO_LOOP_LOGS_1 0.55f
#define FIRE_AUDIO_LOOP_LOGS_2 0.80f
#define FIRE_AUDIO_LOOP_LOGS_3 1.00f
/** @brief Extra crackle volume at full blow (scaled by the blow strength). */
#define FIRE_AUDIO_LOOP_BLOW_BOOST 0.15f
/** @brief Crackle volume at the start of DYING; it falls to 0.0 over FIRE_DYING_SECONDS. */
#define FIRE_AUDIO_LOOP_DYING 0.45f

/** @brief Largest stereo pan of a spark: 0.0 centre, 1.0 full side. */
#define FIRE_AUDIO_PAN_LIMIT 0.7f

/** @brief Chance in percent that a spark plays the loud sound, by log count (0 logs: none). */
#define FIRE_AUDIO_LOUD_PERCENT_LOGS_1 20U
#define FIRE_AUDIO_LOUD_PERCENT_LOGS_2 35U
#define FIRE_AUDIO_LOUD_PERCENT_LOGS_3 50U
/** @brief Percent points added to the loud chance at full blow. */
#define FIRE_AUDIO_LOUD_BLOW_PERCENT 30U


/** @brief Crackle (loop) catalog volume, multiplied by the mix above. */
#define FIRE_AUDIO_CRACKLE_ENABLED 1
#define FIRE_AUDIO_CRACKLE_VOLUME 0.65f
/** @brief Volume change per real second of the crackle towards its target (no clicks). */
#define FIRE_AUDIO_FADE_PER_SECOND 1.2f
/**
 * @brief Longest wait after Q/ESC: the splash (sndSplash, 1.64 s) plays to its end. The cap only
 *        guards against a device that never finishes.
 */
#define FIRE_AUDIO_QUIT_WAIT_MS 3000U

/*
 * One-shot sounds. Per sound: enabled (1 or 0), catalog volume, random pitch range, random
 * cooldown after each trigger (real milliseconds) and the number of simultaneous voices (1 to 4).
 * A trigger that finds every voice busy, or arrives during the cooldown, is dropped.
 */
/** @brief Soft spark pop (sndFirePop): one per spark birth, most of the time. */
#define FIRE_AUDIO_SPARK_ENABLED 1
#define FIRE_AUDIO_SPARK_VOLUME 0.75f
#define FIRE_AUDIO_SPARK_PITCH_MIN 0.90f
#define FIRE_AUDIO_SPARK_PITCH_MAX 1.15f
#define FIRE_AUDIO_SPARK_COOLDOWN_MIN_MS 120U
#define FIRE_AUDIO_SPARK_COOLDOWN_MAX_MS 380U
#define FIRE_AUDIO_SPARK_VOICES 2U
/** @brief Loud spark crackle (sndFireworks): the other spark births. */
#define FIRE_AUDIO_SPARK_LOUD_ENABLED 1
#define FIRE_AUDIO_SPARK_LOUD_VOLUME 0.70f
#define FIRE_AUDIO_SPARK_LOUD_PITCH_MIN 0.92f
#define FIRE_AUDIO_SPARK_LOUD_PITCH_MAX 1.10f
#define FIRE_AUDIO_SPARK_LOUD_COOLDOWN_MIN_MS 250U
#define FIRE_AUDIO_SPARK_LOUD_COOLDOWN_MAX_MS 600U
#define FIRE_AUDIO_SPARK_LOUD_VOICES 1U
/** @brief Log added (sndWoodCrunch). */
#define FIRE_AUDIO_ADD_LOG_ENABLED 1
#define FIRE_AUDIO_ADD_LOG_VOLUME 1.00f
#define FIRE_AUDIO_ADD_LOG_PITCH_MIN 0.93f
#define FIRE_AUDIO_ADD_LOG_PITCH_MAX 1.07f
#define FIRE_AUDIO_ADD_LOG_COOLDOWN_MIN_MS 80U
#define FIRE_AUDIO_ADD_LOG_COOLDOWN_MAX_MS 80U
#define FIRE_AUDIO_ADD_LOG_VOICES 2U
/** @brief Fire lit (sndMatchStrike). */
#define FIRE_AUDIO_IGNITE_ENABLED 1
#define FIRE_AUDIO_IGNITE_VOLUME 1.00f
#define FIRE_AUDIO_IGNITE_PITCH_MIN 0.97f
#define FIRE_AUDIO_IGNITE_PITCH_MAX 1.03f
#define FIRE_AUDIO_IGNITE_COOLDOWN_MIN_MS 100U
#define FIRE_AUDIO_IGNITE_COOLDOWN_MAX_MS 100U
#define FIRE_AUDIO_IGNITE_VOICES 1U
/** @brief Fire put out (sndSplash), also on quit. */
#define FIRE_AUDIO_EXTINGUISH_ENABLED 1
#define FIRE_AUDIO_EXTINGUISH_VOLUME 1.00f
#define FIRE_AUDIO_EXTINGUISH_PITCH_MIN 0.96f
#define FIRE_AUDIO_EXTINGUISH_PITCH_MAX 1.04f
#define FIRE_AUDIO_EXTINGUISH_COOLDOWN_MIN_MS 100U
#define FIRE_AUDIO_EXTINGUISH_COOLDOWN_MAX_MS 100U
#define FIRE_AUDIO_EXTINGUISH_VOICES 1U
/** @brief Copper salt accepted (sndPowerup2). */
#define FIRE_AUDIO_COPPER_ENABLED 1
#define FIRE_AUDIO_COPPER_VOLUME 0.85f
#define FIRE_AUDIO_COPPER_PITCH_MIN 1.00f
#define FIRE_AUDIO_COPPER_PITCH_MAX 1.00f
#define FIRE_AUDIO_COPPER_COOLDOWN_MIN_MS 200U
#define FIRE_AUDIO_COPPER_COOLDOWN_MAX_MS 200U
#define FIRE_AUDIO_COPPER_VOICES 1U
/** @brief Blow on the fire (sndSteamBurst): a first estimate, not in the original table. */
#define FIRE_AUDIO_BLOW_ENABLED 1
#define FIRE_AUDIO_BLOW_VOLUME 0.80f
#define FIRE_AUDIO_BLOW_PITCH_MIN 0.95f
#define FIRE_AUDIO_BLOW_PITCH_MAX 1.05f
#define FIRE_AUDIO_BLOW_COOLDOWN_MIN_MS 150U
#define FIRE_AUDIO_BLOW_COOLDOWN_MAX_MS 150U
#define FIRE_AUDIO_BLOW_VOICES 1U

#endif /* LITTLE_FIRE_CONFIG_H */
