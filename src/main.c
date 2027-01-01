/**
 * @file main.c
 * @brief Entry point: command-line parsing, terminal setup, main loop and signal handling.
 *
 * Each frame reads all pending keys, advances the simulation by the real frame time and
 * draws once. The loop is paced at 60 FPS; while the fire is out and nothing moves, frames are
 * skipped (see run_loop).
 */

#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "audio.h"
#include "config.h"
#include "curses_compat.h"
#include "display_awake.h"
#include "input.h"
#include "platform.h"
#include "render.h"
#include "telemetry.h"

/** @brief Set to 0 by the signal handler; the loop exits when it becomes 0. */
static volatile sig_atomic_t g_running = 1;

/**
 * @brief Parsed command-line options.
 */
typedef struct {
    bool fast;     /**< --fast: debug time acceleration (1 simulated minute = 2 real seconds). */
    bool help;     /**< --help: print usage and exit. */
    bool stats;    /**< --stats: show frame times in the status bar; disables idle skipping. */
    bool no_audio; /**< --no-audio: run silently, without opening the sound device. */
} cli_options_t;

static void on_signal(int signal_number)
{
    (void)signal_number;
    g_running = 0;
}

static void print_usage(FILE *stream)
{
    fputs("Usage: little_fire [options]\n"
          "\n"
          "Options:\n"
          "  -f, --fast    debug time acceleration (1 simulated minute = 2 real seconds)\n"
          "  -s, --stats   show frame rate and frame times in the status bar\n"
          "  --no-audio    run silently (do not open the sound device)\n"
          "  -h, --help    show this help and exit\n"
          "\n"
          "Keys: L add a log, A light the fire, B blow, C flame colour, S put it out,\n"
          "      M mute or unmute the sound, I status bar, H help, Q quit.\n",
          stream);
}

/**
 * @brief Parses the command line.
 * @return true if the arguments are valid, false on an unknown option.
 */
static bool parse_arguments(int argc, char *argv[], cli_options_t *options)
{
    int i;

    options->fast = false;
    options->help = false;
    options->stats = false;
    options->no_audio = false;
    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-f") == 0 || strcmp(argv[i], "--fast") == 0) {
            options->fast = true;
        } else if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--stats") == 0) {
            options->stats = true;
        } else if (strcmp(argv[i], "--no-audio") == 0) {
            options->no_audio = true;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            options->help = true;
        } else {
            return false;
        }
    }
    return true;
}

/**
 * @brief Reads and applies every pending key. A resize is applied here too.
 *
 * @param needs_redraw Set to true when at least one key arrived.
 * @return false if the terminal could not be resized to the new window size.
 */
static bool read_keys(app_t *app, double frame_start, bool *needs_redraw)
{
    int key;

    while ((key = getch()) != ERR) {
        *needs_redraw = true;
        if (key == KEY_RESIZE) {
            resize_term(0, 0);
            if (!app_resize(app, COLS, LINES)) {
                return false;
            }
            continue;
        }
        app_handle_input(app, input_from_key(key), frame_start);
        if (app->quit_requested) {
            break;
        }
    }
    return true;
}

/**
 * @brief Runs until the user quits or a signal arrives.
 *
 * Frames are paced on an accumulated deadline, so the average rate is RENDER_TARGET_FPS even
 * though platform_sleep_ms() works in whole milliseconds. While the fire is out, no spark flies,
 * no message is shown and the screen is still, the loop skips the update and the redraw and
 * sleeps RENDER_IDLE_SLEEP_MS (keys are still read at that rate). --stats turns the skipping off,
 * so the figures keep moving.
 *
 * @param show_stats true for --stats.
 * @return false if the terminal could not be resized to the new window size.
 */
static bool run_loop(app_t *app, audio_t *audio, bool show_stats)
{
    telemetry_t telemetry;
    double last = platform_monotonic_seconds();
    double next_frame = last;
    bool needs_redraw = true;
    bool had_message = false;

    telemetry_init(&telemetry, show_stats, last);
    while (g_running && !app->quit_requested) {
        const double frame_start = platform_monotonic_seconds();
        bool has_message;
        double update_start;
        double update_end;
        double render_end;
        double now;

        if (!read_keys(app, frame_start, &needs_redraw)) {
            return false;
        }

        /* A status message that expired must be cleared from the status bar once. */
        has_message = ui_message_current(&app->message, frame_start) != NULL;
        if (had_message && !has_message) {
            needs_redraw = true;
        }
        had_message = has_message;

        if (!show_stats && !needs_redraw && app_is_idle(app, frame_start)) {
            audio_update(audio, &app->sounds, app_sound_mix(app), frame_start - last); /* events, crackle fade */
            platform_sleep_ms(RENDER_IDLE_SLEEP_MS);
            /* The queue is empty now: this second call only moves the audio clock over the sleep.
               The cooldowns use that clock, so without it a log added later was dropped. */
            now = platform_monotonic_seconds();
            audio_update(audio, &app->sounds, app_sound_mix(app), now - frame_start);
            last = now;
            next_frame = last;
            continue;
        }

        update_start = platform_monotonic_seconds();
        app_update(app, frame_start - last);
        audio_update(audio, &app->sounds, app_sound_mix(app), frame_start - last);
        last = frame_start;
        update_end = platform_monotonic_seconds();
        render_frame(app, frame_start, &telemetry);
        render_end = platform_monotonic_seconds();
        telemetry_add_frame(&telemetry, render_end, update_end - update_start, render_end - update_end);
        needs_redraw = false;

        /* Accumulated deadline: sleep until the next frame boundary, not for a fixed time. */
        next_frame += RENDER_FRAME_SECONDS;
        now = platform_monotonic_seconds();
        if (now < next_frame) {
            platform_sleep_ms((unsigned int)((next_frame - now) * 1000.0 + 0.5));
        } else if (now - next_frame > FIRE_MAX_FRAME_SECONDS) {
            next_frame = now; /* resync after a long stall or a system sleep */
        }
    }
    return true;
}

int main(int argc, char *argv[])
{
    cli_options_t options;
    app_t app;
    audio_t *audio = NULL;
    display_awake_t awake = {0U, false};
    bool ok;

    if (!parse_arguments(argc, argv, &options)) {
        print_usage(stderr);
        return 2;
    }
    if (options.help) {
        print_usage(stdout);
        return 0;
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    if (!options.no_audio) {
        audio = audio_create(true, (uint32_t)time(NULL)); /* NULL: no device, the program runs silently */
    }

    if (initscr() == NULL) {
        fputs("little_fire: cannot initialize the terminal\n", stderr);
        return 1;
    }
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);
    curs_set(0);
    render_init();

    if (!app_init(&app, COLS, LINES, options.fast ? FIRE_FAST_TIME_SCALE : 1.0,
                  (uint32_t)time(NULL))) {
        endwin();
        fputs("little_fire: cannot allocate the fire grid\n", stderr);
        return 1;
    }

    app.status_pinned = options.stats; /* the --stats figures are in the status bar: it stays on screen */
    /* The screen saver stays off while the fire runs. A refusal is not fatal: the program keeps going. */
    (void)display_awake_acquire(&awake);
    ok = run_loop(&app, audio, options.stats);
    display_awake_release(&awake);
    if (app.quit_requested) {
        /* Q and ESC: the splash plays while the fire is alive, and one already playing is finished.
         * A signal (quit not requested) exits at once. */
        audio_quit(audio, app_wants_quit_splash(&app));
    }
    audio_destroy(audio);
    app_destroy(&app);
    endwin();
    if (!ok) {
        fputs("little_fire: cannot resize the fire grid\n", stderr);
        return 1;
    }
    return 0;
}
