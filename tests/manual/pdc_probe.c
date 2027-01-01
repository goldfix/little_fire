/*
 * pdc_probe.c - manual probe that compared the PDCursesMod backends (wincon, vt) on Windows.
 *
 * Manual tool, not part of CTest: it needs a real console. The decision it supported (the vt
 * backend) is recorded in MEMORY.md. The build script of the spike is not kept: build it against
 * the PDCursesMod sources in source_app/ with the same backend macro. Reports, in a log file:
 *   - COLORS / COLOR_PAIRS / can_change_color() and relevant env variables;
 *   - average time of a full-screen 256-color redraw (benchmark, automatic);
 *   - every key received (value, name, time since start), KEY_RESIZE events
 *     with the new LINES x COLS.
 * Usage: probe_<backend>.exe [--bench-only]  (run in a real console, not redirected)
 * Interactive: press Q to quit. Visual check: the 256-color palette grid.
 */

#define _CRT_SECURE_NO_WARNINGS  /* throwaway probe: fopen is fine here */
#include <curses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef PROBE_BACKEND
#define PROBE_BACKEND "unknown"
#endif

#define PALETTE_PAIRS 256
#define BENCH_FRAMES 100
#define HISTORY_LINES 8
#define HISTORY_TEXT 64

static FILE *g_log = NULL;
static clock_t g_start;
static char g_history[HISTORY_LINES][HISTORY_TEXT];
static int g_history_count = 0;
static int g_resize_count = 0;
static int g_bench_rows = 0; /* --bench-rows: one color per row instead of per cell */

static double elapsed_ms(void)
{
    return (double)(clock() - g_start) * 1000.0 / (double)CLOCKS_PER_SEC;
}

static void draw_palette(void)
{
    const int cells_per_row = COLS / 2;
    int i;

    if (cells_per_row <= 0) {
        return;
    }
    for (i = 0; i < PALETTE_PAIRS; ++i) {
        int y = 2 + i / cells_per_row;
        int x = (i % cells_per_row) * 2;

        if (y >= LINES - HISTORY_LINES - 2) {
            break;
        }
        attrset(COLOR_PAIR(i + 1));
        mvaddstr(y, x, "  ");
    }
    attrset(A_NORMAL);
}

static void draw_history(void)
{
    int i;
    int first = LINES - HISTORY_LINES - 1;

    if (first < 0) {
        return;
    }
    mvaddstr(first, 0, "Recent events (Q quits):");
    for (i = 0; i < HISTORY_LINES && i < g_history_count; ++i) {
        int row = first + 1 + i;
        if (row < LINES) {
            mvprintw(row, 0, "%-*s", COLS - 1, g_history[i % HISTORY_LINES]);
        }
    }
}

static void draw_header(void)
{
    mvprintw(0, 0, "backend=%s COLORS=%d PAIRS=%d size=%dx%d resizes=%d",
             PROBE_BACKEND, COLORS, COLOR_PAIRS, LINES, COLS, g_resize_count);
}

static void draw_screen(void)
{
    erase();
    draw_header();
    draw_palette();
    draw_history();
    refresh();
}

static void record_key(int ch, const char *name)
{
    char text[HISTORY_TEXT];

    snprintf(text, sizeof(text), "%8.1f ms  key=%-5d %s", elapsed_ms(), ch, name);
    snprintf(g_history[g_history_count % HISTORY_LINES], HISTORY_TEXT, "%s", text);
    g_history_count++;
    if (g_log) {
        fprintf(g_log, "%s\n", text);
        fflush(g_log);
    }
}

static const char *key_label(int ch)
{
    static char buffer[32];
    const char *name = NULL;

    if (ch >= 0 && ch < 256) {
        name = keyname(ch);
    }
    if (name == NULL) {
        snprintf(buffer, sizeof(buffer), "code %d", ch);
        return buffer;
    }
    return name;
}

static void init_palette(void)
{
    int i;
    int usable = COLORS < 256 ? COLORS : 256;

    if (!has_colors()) {
        return;
    }
    for (i = 0; i < PALETTE_PAIRS && i + 1 < COLOR_PAIRS; ++i) {
        init_pair((short)(i + 1), COLOR_WHITE, (short)(i % usable));
    }
}

static double run_benchmark(void)
{
    clock_t t0 = clock();
    int frame, y, x;

    for (frame = 0; frame < BENCH_FRAMES; ++frame) {
        for (y = 0; y < LINES; ++y) {
            for (x = 0; x < COLS / 2; ++x) {
                if (g_bench_rows) {
                    attrset(COLOR_PAIR(1 + (y + frame) % PALETTE_PAIRS));
                } else {
                    attrset(COLOR_PAIR(1 + (x + y + frame) % PALETTE_PAIRS));
                }
                mvaddstr(y, x * 2, "  ");
            }
        }
        refresh();
    }
    attrset(A_NORMAL);
    return (double)(clock() - t0) * 1000.0 / (double)CLOCKS_PER_SEC / BENCH_FRAMES;
}

static void log_environment(void)
{
    const char *env_names[] = {"TERM", "PDC_VT", "COLORTERM", "WT_SESSION", "ConEmuPID"};
    size_t i;

    fprintf(g_log, "backend=%s\n", PROBE_BACKEND);
    fprintf(g_log, "COLORS=%d COLOR_PAIRS=%d LINES=%d COLS=%d\n", COLORS, COLOR_PAIRS, LINES, COLS);
    fprintf(g_log, "has_colors=%d can_change_color=%d\n", has_colors(), can_change_color());
    for (i = 0; i < sizeof(env_names) / sizeof(env_names[0]); ++i) {
        const char *value = getenv(env_names[i]);
        fprintf(g_log, "env %s=%s\n", env_names[i], value ? value : "(unset)");
    }
}

int main(int argc, char **argv)
{
    int ch;
    double frame_ms;
    int bench_only = 0;
    int i;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--bench-only") == 0) {
            bench_only = 1;
        } else if (strcmp(argv[i], "--bench-rows") == 0) {
            g_bench_rows = 1;
        }
    }

    g_start = clock();
    g_log = fopen("probe_log_" PROBE_BACKEND ".txt", "w");
    if (g_log == NULL) {
        g_log = stderr;
    }

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    start_color();
    init_palette();

    log_environment();

    /* Automatic benchmark: full-screen redraw with 256 colors, no input. */
    frame_ms = run_benchmark();
    fprintf(g_log, "benchmark (%s colors): %d frames, average %.2f ms per full redraw\n",
            g_bench_rows ? "per-row" : "per-cell", BENCH_FRAMES, frame_ms);
    fflush(g_log);

    if (bench_only) {
        endwin();
        fclose(g_log);
        return 0;
    }

    draw_screen();
    while ((ch = getch()) != 'q' && ch != 'Q') {
        if (ch == KEY_RESIZE) {
            resize_term(0, 0);
            g_resize_count++;
            fprintf(g_log, "%8.1f ms  KEY_RESIZE -> %dx%d\n", elapsed_ms(), LINES, COLS);
            fflush(g_log);
        }
        record_key(ch, key_label(ch));
        draw_screen();
    }

    endwin();
    fprintf(g_log, "done: %d keys, %d resize events\n", g_history_count, g_resize_count);
    if (g_log != stderr) {
        fclose(g_log);
    }
    return 0;
}
