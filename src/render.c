/**
 * @file render.c
 * @brief Curses drawing: square-pixel grid, wood bed, status bar, help overlay.
 *
 * Each heat cell is two terminal columns of spaces with a background color, so it looks
 * square (specification section 6.1). The frame is built in curses' back buffer and
 * refresh() is called once per frame.
 */

#include "render.h"

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "curses_compat.h"
#include "log_bed.h"
#include "palette.h"
#include "pair_plan.h"
#include "telemetry.h"
#include "ui.h"

#define PIXEL_WIDTH 2
#define HELP_PADDING 2   /* blank columns right of the longest help line */
#define HELP_TEXT_MAX 64 /* one help line, with the log limit */
/** @brief Longest run of spaces drawn in one call; longer runs are split. */
#define SPACE_CHUNK 128

/** @brief Color pair of color number @p color (pair 0 is the terminal default). */
#define PAIR_OF(color) ((color) + 1)

/*
 * Spark pairs: one per (fire, stage, heat level) with 256 colors, so the glyph sits on the cell's own
 * flame color; one per (fire, stage) with 8 colors, on black. "Fire" is the flame colour: red, blue or green (copper salt).
 * With 256 colors the heat levels are fewer when the pair limit is short (see init_colors256()).
 */
#define SPARK_STAGE_COUNT 3
#define SPARK_FIRE_COUNT FLAME_COLOR_COUNT
#define SPARK_HEAT_LEVELS ((int)FIRE_MAX_HEAT + 1)
#define SPARK_PAIR_BASE_8 (PAIR_OF(7) + 1)

static bool g_colors = false;  /**< true if color pairs were defined. */
static bool g_use256 = false;  /**< true if the 256-color palette is in use. */
static bool g_sparks = false;  /**< true if the spark pairs were defined (enough pairs available). */
static short g_pair_of_color[256];   /**< 256-color pair of each palette color; 0 if the cells do not use it. */
static short g_spark_pair[SPARK_FIRE_COUNT][SPARK_STAGE_COUNT][SPARK_HEAT_LEVELS]; /**< See spark_pair(). */
static size_t g_spark_levels = 0U;   /**< Heat levels of the spark pairs: fewer than SPARK_HEAT_LEVELS if pairs run short. */
static char g_spaces[SPACE_CHUNK]; /**< Filled with spaces in render_init(); source of the run-length drawing. */
/* Layout seen by the last frame: erase() runs only when one of these changes. */
static int g_last_cols = -1;
static int g_last_lines = -1;
static bool g_last_too_small = false;

#define HELP_LINE_ADD_LOG 2 /* index of the line that shows the log limit */

static const char *const help_lines[] = {
    "  Keys",
    "",
    "  L or Space   add a log",
    "  A            light the fire",
    "  S            put the fire out",
    "  B            blow on the fire",
    "  C            change the flame colour",
    "  M            mute or unmute the sound",
    "  H or ?       show or hide this help",
    "  I            show the status bar for 5 seconds",
    "  Q or ESC     quit",
};

/** @brief Color pair of palette color @p color (0 if the 256-color table has no pair for it). */
static int pair_of_color(int color)
{
    if (g_use256) {
        return (color >= 0 && color < 256) ? g_pair_of_color[color] : 0;
    }
    return PAIR_OF(color);
}

/**
 * @brief Attribute for a palette color: a color pair when colors are available, otherwise
 *        reverse video for every non-black cell.
 *
 * Returns chtype, not int: in PDCursesMod the color-pair bits are above bit 31 (chtype is 64 bits),
 * and an int would silently drop them.
 */
static chtype attribute_of(int color)
{
    if (g_colors) {
        return COLOR_PAIR(pair_of_color(color));
    }
    return (color != 0) ? (chtype)A_REVERSE : (chtype)A_NORMAL;
}

/** @brief Color pair of a spark glyph: its fire, its stage, and the flame color of the cell under it. */
static int spark_pair(spark_stage_t stage, uint8_t heat, flame_color_t flame)
{
    const int fire = (int)flame;

    if (g_use256) {
        const size_t level = pair_plan_level_of_heat(heat, g_spark_levels, FIRE_MAX_HEAT);

        return g_spark_pair[fire][(int)stage][level];
    }
    return SPARK_PAIR_BASE_8 + fire * SPARK_STAGE_COUNT + (int)stage;
}

/**
 * @brief Draws each live spark as one glyph over the grid.
 *
 * Sparks live in cell units and are drawn at half-column precision: the glyph occupies one
 * terminal column, and its background is the interpolated flame color of the cell under it.
 * @p mix is the change of flame colour in progress (see palette_flame_at()).
 */
static void draw_sparks(const fire_sim_t *sim, const spark_system_t *sparks, const flame_mix_t *mix)
{
    const uint32_t weight = fire_sim_interp_weight(sim);
    size_t i;

    if (!g_sparks) {
        return;
    }
    for (i = 0U; i < sparks->count; ++i) {
        const spark_t *spark = &sparks->particles[i];
        const spark_stage_t stage = spark_stage(spark);
        size_t term_col;
        size_t cell_col;
        size_t row;
        size_t shown;

        if (spark->x < 0.0 || spark->y < 0.0) {
            continue;
        }
        term_col = (size_t)(spark->x * (double)PIXEL_WIDTH);
        cell_col = term_col / PIXEL_WIDTH;
        row = (size_t)spark->y;
        if (cell_col >= sim->width || row >= sim->height || (int)term_col >= COLS) {
            continue;
        }
        if (!fire_sim_view_display_row(sim, row, &shown)) {
            continue;
        }
        /* The background is the heat of the cell the spark covers on screen, not of its simulation row. */
        const uint8_t heat = fire_sim_view_heat(sim, cell_col, shown, weight);
        const flame_color_t flame = palette_flame_at(mix, cell_col, shown, heat);

        attrset(COLOR_PAIR(spark_pair(stage, heat, flame)));
        mvaddch((int)shown, (int)term_col, (chtype)spark_glyph(stage));
    }
    attrset(A_NORMAL);
}

/**
 * @brief Draws @p count columns of spaces from (row, col) in one color, in chunks of SPACE_CHUNK.
 *
 * Runs of equal color are drawn with one attribute change instead of one per cell.
 */
static void draw_space_run(int row, int col, int count, int color)
{
    int offset = 0;

    attrset(attribute_of(color));
    while (offset < count) {
        int chunk = count - offset;

        if (chunk > (int)SPACE_CHUNK) {
            chunk = (int)SPACE_CHUNK;
        }
        mvaddnstr(row, col + offset, g_spaces, chunk);
        offset += chunk;
    }
}

/** @brief Bed columns of the simulation: first column and the column after the last one. */
typedef struct {
    size_t first;
    size_t end;
} bed_span_t;

/** @brief Bed columns of the simulation (an empty span when there is no bed). */
static bed_span_t bed_span(const fire_sim_t *sim)
{
    bed_span_t span = {0U, 0U};
    bool found = false;
    size_t x;

    for (x = 0U; x < sim->width; ++x) {
        if (fire_sim_bed_covers(sim, x)) {
            if (!found) {
                span.first = x;
                found = true;
            }
            span.end = x + 1U;
        }
    }
    return span;
}

/** @brief What one grid cell shows in the log band: the wood of the column and the cell itself. */
typedef struct {
    log_part_t part; /**< LOG_PART_NONE (no wood in this cell) or LOG_PART_WOOD. */
    uint8_t light;   /**< Light level of the wood. */
    bool burnt;      /**< The cell is in a charred tongue. */
    bool charred;    /**< The column is charred (its wood is going: it shows the tongues). */
} band_cell_t;

/**
 * @brief Band cell at column @p x and terminal row @p y, for the heat @p heat of the cell.
 *
 * The log stands on the last terminal row, which is the bed strip (row sim->height); it is as tall
 * as the wood left in the column allows (log_bed_cell()). Outside the log the part is LOG_PART_NONE.
 */
static band_cell_t band_cell(const fire_sim_t *sim, size_t x, size_t y, bed_span_t span, uint8_t heat)
{
    const size_t terminal_rows = sim->height + 1U;
    band_cell_t cell = {LOG_PART_NONE, 0U, false, false};
    uint32_t permille;
    log_cell_t inner;

    if (!log_bed_in_band(x, y, terminal_rows, span.first, span.end)) {
        return cell;
    }
    permille = fire_sim_wood_permille(sim, x);
    inner = log_bed_cell(x, y, terminal_rows, span.first, span.end, permille, heat);
    cell.part = inner.part;
    cell.light = inner.light;
    cell.burnt = inner.burnt;
    cell.charred = (permille < 1000U);
    return cell;
}

/**
 * @brief Color of one cell. In the log band the cell shows its wood, unless the fire licks it
 *        (log_bed_licks()): then, and everywhere outside the logs, the flames show.
 *
 * @param y    Terminal row of the cell (sim->height for the bed strip).
 * @param cell Band cell of the cell (LOG_PART_NONE outside the band).
 * @param smoke true during EXTINGUISHING.
 * @param heat Interpolated heat of the cell in the current sub-frame.
 * @param mix  Change of flame colour in progress.
 */
static int cell_color(const fire_sim_t *sim, size_t x, size_t y, band_cell_t cell, bool smoke,
                      uint8_t heat, const flame_mix_t *mix)
{
    if (cell.part != LOG_PART_NONE && !log_bed_licks(x, y, heat, sim->log_count)) {
        /* Charred columns burn in curved tongues; the rest of the log keeps its light. */
        const bool burnt = cell.charred && cell.burnt;
        const uint8_t glow = burnt ? 0U : log_bed_glow(x, y, heat, sim->log_count);

        if (glow > 0U) {
            return palette_ember_color(glow, g_use256); /* the wood glows next to the flames */
        }
        return palette_log_color(cell.light, burnt, x, g_use256);
    }
    /* During EXTINGUISHING, cells that cooled below FIRE_SMOKE_HOT_HEAT turn into grey smoke. */
    if (smoke && heat <= FIRE_SMOKE_HOT_HEAT) {
        return palette_smoke_color(heat, g_use256);
    }
    return palette_flame_color(palette_flame_at(mix, x, y, heat), heat, g_use256);
}

/**
 * @brief Draws the simulation grid, two terminal columns per cell.
 *
 * The heat shown is interpolated between the last two propagation steps, so the flames move
 * smoothly at the frame rate. Each row is drawn as runs of cells that share one color.
 */
static void draw_grid(const fire_sim_t *sim, const flame_mix_t *mix)
{
    const bool smoke = (sim->state == FIRE_STATE_EXTINGUISHING);
    const uint32_t weight = fire_sim_interp_weight(sim);
    const bed_span_t span = bed_span(sim);
    size_t y;

    for (y = 0U; y < sim->height; ++y) {
        int run_color = -1;
        size_t run_start = 0U;
        size_t x;

        for (x = 0U; x <= sim->width; ++x) {
            int color = -1; /* -1 past the last column: flushes the final run */

            if (x < sim->width) {
                /* The flames are drawn stretched upwards: the view blends the simulation rows around this one. */
                const uint8_t heat = fire_sim_view_heat(sim, x, y, weight);
                const band_cell_t cell = band_cell(sim, x, y, span, heat);

                color = cell_color(sim, x, y, cell, smoke, heat, mix);
            }
            if (x == sim->width || color != run_color) {
                if (run_color >= 0) {
                    draw_space_run((int)y, (int)(run_start * PIXEL_WIDTH),
                                   (int)((x - run_start) * PIXEL_WIDTH), run_color);
                }
                run_color = color;
                run_start = x;
            }
        }
    }
    attrset(A_NORMAL);
}

/**
 * @brief Blanks the terminal columns to the right of the grid (odd widths leave one column).
 *
 * The grid never covers them, so without this the help box would leave a stripe behind.
 */
static void clear_spare_columns(const fire_sim_t *sim, int columns)
{
    const int grid_columns = (int)(sim->width * PIXEL_WIDTH);

    if (columns > grid_columns) {
        attrset(A_NORMAL);
        mvvline(0, grid_columns, ' ', (int)sim->height);
    }
}

/**
 * @brief Bed strip: the bottom row of the log band, on the last terminal row. The status bar covers
 *        it while the bar is shown (for five seconds after a message or on request).
 *
 * Columns outside the logs stay blank. The grid keeps its size, so the fire is unchanged.
 *
 * @param row Terminal row of the strip (the last one).
 */
static void draw_bed_strip(const fire_sim_t *sim, const flame_mix_t *mix, int columns, int row)
{
    const bed_span_t span = bed_span(sim);
    const uint32_t weight = fire_sim_interp_weight(sim);
    size_t x;

    if (row < 0 || columns <= 0) {
        return;
    }
    attrset(A_NORMAL);
    mvhline(row, 0, ' ', columns);
    if (sim->log_count == 0U) {
        return;
    }
    for (x = 0U; x < sim->width; ++x) {
        const int col = (int)(x * PIXEL_WIDTH);
        /* The heat of the grid's bottom row lights the strip and licks it. */
        const size_t last = (sim->height - 1U) * sim->width + x;
        const uint8_t heat = fire_sim_blend_heat(sim->prev_heat[last], sim->heat[last], weight);
        const band_cell_t cell = band_cell(sim, x, sim->height, span, heat);

        if (col < columns && cell.part != LOG_PART_NONE) {
            draw_space_run(row, col, PIXEL_WIDTH, cell_color(sim, x, sim->height, cell, false, heat, mix));
        }
    }
    attrset(A_NORMAL);
}

/** @brief Centered "Window too small" message; the grid is not drawn. */
static void draw_too_small(int columns, int lines)
{
    static const char text[] = "Window too small";
    const int length = (int)sizeof(text) - 1;
    int col = (columns - length) / 2;
    int row = lines / 2;

    if (col < 0) {
        col = 0;
    }
    if (row < 0 || row >= lines) {
        return;
    }
    mvaddnstr(row, col, text, columns - col);
}

/** @brief Fills @p count cells of a row with reverse-video spaces, clipped to the screen. */
static void fill_reverse(int row, int col, int count, int columns)
{
    if (count > columns - col) {
        count = columns - col;
    }
    if (count > 0 && col >= 0) {
        mvhline(row, col, ' ', count);
    }
}

/**
 * @brief Centered help box. It can cover the status row when the terminal is short.
 *
 * The box is as wide as its longest line plus HELP_PADDING. The text has one blank row above and
 * below it; when the area has too few rows for them (the smallest terminal has 10 lines) the blank
 * rows are dropped so that every line stays visible.
 *
 * @param rows Rows the box may use: the whole terminal, status row included.
 */
static void draw_help(int columns, int rows)
{
    const int count = (int)(sizeof(help_lines) / sizeof(help_lines[0]));
    const int width = (int)ui_box_width(help_lines, (size_t)count, HELP_PADDING);
    /* Too short for the whole box: the blank spacer lines are left out, the text is kept. */
    const bool compact = count > rows;
    int shown = 0;
    int height;
    int margin;
    int x = (columns - width) / 2;
    int y;
    int i;
    int row = 0;

    for (i = 0; i < count; ++i) {
        if (!(compact && help_lines[i][0] == '\0')) {
            ++shown;
        }
    }
    height = shown + 2;
    margin = (rows >= height) ? 1 : 0; /* blank row above the first line */
    y = (rows - height) / 2;
    if (x < 0) {
        x = 0;
    }
    if (y < 0) {
        y = 0;
    }
    attrset(A_REVERSE);
    for (i = 0; i < height && y + i < rows; ++i) {
        fill_reverse(y + i, x, width, columns);
    }
    for (i = 0; i < count && y + margin + row < rows; ++i) {
        char text[HELP_TEXT_MAX];

        if (compact && help_lines[i][0] == '\0') {
            continue;
        }
        if (i == HELP_LINE_ADD_LOG) { /* the limit comes from FIRE_MAX_LOGS, not from a copy of it */
            (void)snprintf(text, sizeof(text), "%s (max %u)", help_lines[i], (unsigned int)FIRE_MAX_LOGS);
            mvaddnstr(y + margin + row, x, text, columns - x);
        } else {
            mvaddnstr(y + margin + row, x, help_lines[i], columns - x);
        }
        ++row;
    }
    attrset(A_NORMAL);
}

/**
 * @brief Status bar: state, log indicator, optional --stats figures, transient message and the
 *        help hint. The figures are dropped when the bar is too narrow for them. Hidden
 *        (INPUT_TOGGLE_STATUS), nothing is drawn here.
 */
static void draw_status(const app_t *app, double now, const telemetry_t *stats, int columns, int row)
{
    static const char hint[] = "[H] Help ";
    const int hint_length = (int)sizeof(hint) - 1;
    char left[96];
    char logs[24];
    char figures[48];
    const char *message;
    int message_col;
    int message_room;
    int hint_col;
    int right_limit;

    if (row < 0) {
        return;
    }
    if (!app->status_visible) {
        return; /* hidden: only the bed strip is on this row */
    }
    (void)ui_format_logs(logs, sizeof(logs), app->sim.log_count);
    (void)snprintf(left, sizeof(left), " %s%s  %s", ui_state_label(app->sim.state),
                   (app->sim.time_scale != 1.0) ? " FAST" : "", logs);

    attrset(A_REVERSE);
    fill_reverse(row, 0, columns, columns);
    mvaddnstr(row, 0, left, columns);

    hint_col = columns - hint_length;
    if (hint_col >= 0) {
        mvaddnstr(row, hint_col, hint, hint_length);
    }
    right_limit = (hint_col >= 0) ? hint_col : columns;

    if (stats != NULL && stats->enabled) {
        const int figures_len = snprintf(figures, sizeof(figures), "%2.0f FPS | u:%.2f r:%.2f ms",
                                         stats->fps, stats->update_ms, stats->render_ms);
        const int figures_col = right_limit - figures_len - 2;

        if (figures_len > 0 && figures_col > (int)strlen(left) + 2) {
            mvaddnstr(row, figures_col, figures, figures_len);
            right_limit = figures_col - 1;
        }
    }

    message = ui_message_current(&app->message, now);
    if (message != NULL) {
        message_col = (int)strlen(left) + 2;
        message_room = right_limit - message_col - 1;
        if (message_room > 0) {
            mvaddnstr(row, message_col, message, message_room);
        }
    }
    attrset(A_NORMAL);
}

/** @brief Largest color pair the drawing can use; 0 when there is none. */
static size_t pair_limit(void)
{
    size_t limit;

    if (COLOR_PAIRS <= 1) {
        return 0U;
    }
    limit = (size_t)(COLOR_PAIRS - 1); /* pair 0 is the terminal default */
    /* The pair number lives in the A_COLOR bits of chtype (ncurses: 8 bits, so 255): higher numbers wrap. */
    if (limit > (size_t)PAIR_NUMBER(A_COLOR)) {
        limit = (size_t)PAIR_NUMBER(A_COLOR);
    }
    return limit;
}

/** @brief Marks the palette colors that the cells can show (256-color palette). */
static void mark_palette_colors(bool used[256])
{
    int heat;
    size_t level;
    size_t x;

    for (heat = 0; heat <= (int)FIRE_MAX_HEAT; ++heat) {
        used[palette_fire_color((uint8_t)heat, true)] = true;
        used[palette_flame_color(FLAME_BLUE, (uint8_t)heat, true)] = true;
        used[palette_flame_color(FLAME_GREEN, (uint8_t)heat, true)] = true;
        used[palette_smoke_color((uint8_t)heat, true)] = true;
    }
    /* Every log light level is one colour (the charred colours are marked below). */
    for (level = 0U; level < LOG_LIGHT_LEVELS; ++level) {
        used[palette_log_color((uint8_t)level, false, 0U, true)] = true;
    }
    /* The embers on the wood: colours the flames use too. */
    used[palette_ember_color(1U, true)] = true;
    used[palette_ember_color(2U, true)] = true;
    /* The charred shades depend on the column modulo 3: three columns show every shade. */
    for (x = 0U; x < 3U; ++x) {
        used[palette_charred_color(x, true)] = true;
    }
}

/**
 * @brief Defines the 256-color pairs: one per color the cells use, then one per (fire, stage, heat
 *        level) for the sparks, as many levels as the pair limit allows.
 *
 * @return false when the cell colors alone do not fit; nothing is defined and the caller falls back.
 */
static bool init_colors256(void)
{
    bool used[256] = {false};
    size_t base = 0U;
    size_t next = 1U;
    size_t limit = pair_limit();
    size_t level;
    int color;
    int fire;
    int stage;

    mark_palette_colors(used);
    for (color = 0; color < 256; ++color) {
        if (used[color]) {
            ++base;
        }
    }
    if (base > limit) {
        return false;
    }
    memset(g_pair_of_color, 0, sizeof(g_pair_of_color));
    for (color = 0; color < 256; ++color) {
        if (used[color]) {
            g_pair_of_color[color] = (short)next;
            (void)init_pair((short)next, (short)color, (short)color);
            ++next;
        }
    }
    g_spark_levels = pair_plan_spark_levels(base, limit, SPARK_HEAT_LEVELS, SPARK_FIRE_COUNT * SPARK_STAGE_COUNT);
    for (fire = 0; fire < SPARK_FIRE_COUNT; ++fire) {
        const flame_color_t flame = (flame_color_t)fire;

        for (stage = 0; stage < SPARK_STAGE_COUNT; ++stage) {
            const spark_stage_t kind = (spark_stage_t)stage;
            const short foreground = (short)palette_flame_spark_color(flame, kind, true);

            for (level = 0U; level < g_spark_levels; ++level) {
                const int heat = (int)pair_plan_heat_of_level(level, g_spark_levels, FIRE_MAX_HEAT);
                const short background = (short)palette_flame_color(flame, (uint8_t)heat, true);

                g_spark_pair[fire][stage][level] = (short)next;
                (void)init_pair((short)next, foreground, background);
                ++next;
            }
        }
    }
    g_sparks = (g_spark_levels > 0U);
    return true;
}

/** @brief Defines the 8-color pairs: the cells, then the sparks on black. */
static void init_colors8(void)
{
    int color;
    int fire;
    int stage;

    for (color = 0; color < 8; ++color) {
        (void)init_pair((short)PAIR_OF(color), (short)color, (short)color);
    }
    g_sparks = COLOR_PAIRS >= SPARK_PAIR_BASE_8 + SPARK_FIRE_COUNT * SPARK_STAGE_COUNT;
    if (g_sparks) {
        for (fire = 0; fire < SPARK_FIRE_COUNT; ++fire) {
            const flame_color_t flame = (flame_color_t)fire;

            for (stage = 0; stage < SPARK_STAGE_COUNT; ++stage) {
                const spark_stage_t kind = (spark_stage_t)stage;
                const short foreground = (short)palette_flame_spark_color(flame, kind, false);

                (void)init_pair((short)spark_pair(kind, 0U, flame), foreground, (short)COLOR_BLACK);
            }
        }
    }
}

void render_init(void)
{
#ifdef NCURSES_VERSION
    /* Without this, ncurses waits one second after ESC before reporting it. */
    (void)set_escdelay(25);
#endif
    g_colors = false;
    g_use256 = false;
    g_sparks = false;
    g_spark_levels = 0U;
    memset(g_spaces, ' ', sizeof(g_spaces));
    g_last_cols = -1;
    g_last_lines = -1;
    g_last_too_small = false;
    if (has_colors() && start_color() == OK) {
        if (COLORS >= 256 && init_colors256()) {
            g_use256 = true;
            g_colors = true;
        } else if (COLORS >= 8 && COLOR_PAIRS > 8) {
            init_colors8();
            g_colors = true;
        }
    }
}

void render_frame(const app_t *app, double now, const telemetry_t *stats)
{
    const int columns = COLS;
    const int lines = LINES;
    const bool too_small = app->layout.too_small;

    /* The grid covers every cell, and the status bar (or the bed strip) its whole row, so erase()
       is needed only when the layout changes; calling it every frame makes the screen flicker. */
    if (columns != g_last_cols || lines != g_last_lines || too_small != g_last_too_small) {
        erase();
        g_last_cols = columns;
        g_last_lines = lines;
        g_last_too_small = too_small;
    }
    if (too_small) {
        draw_too_small(columns, lines);
    } else {
        draw_grid(&app->sim, &app->flame);
        clear_spare_columns(&app->sim, columns);
        draw_sparks(&app->sim, &app->sparks, &app->flame);
        /* The bottom log row is on the last terminal row; the status bar covers it while shown. */
        draw_bed_strip(&app->sim, &app->flame, columns, lines - 1);
    }
    draw_status(app, now, stats, columns, lines - 1);
    if (app->help_visible && !too_small) {
        /* Drawn last: on a short terminal the box may cover the status row. */
        draw_help(columns, lines);
    }
    refresh();
}
