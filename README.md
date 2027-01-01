# little_fire

little_fire is a terminal campfire simulator written in pure C11. It draws flames, embers, sparks and smoke in the console, and plays the crackle of the fire.

## About the project

little_fire is an **experiment**. Its goal is to find out how far the graphical features of a text console can be pushed with a plain C program: 256 colours, smooth animation at 60 frames per second, real-time redraws that follow the window size, and sound. The fire is only the subject; the interesting part is the console itself.

The program uses no graphics library. It draws with a curses library: PDCursesMod on Windows and ncurses on macOS, both built from source by CMake. The simulation, the palette and the input handling are plain C with no curses and no operating system calls, so they are unit tested on their own.

**Status:** version 1.3.0. Verified in the Windows console and in Terminal on macOS (Apple Silicon). Linux is not verified yet.

**Licence:** MIT. See [LICENSE](LICENSE).

## Usage

### Command line

```text
little_fire [options]

  -f, --fast     debug time acceleration (1 simulated minute = 2 real seconds)
  -s, --stats    show frame rate and frame times in the status bar
      --no-audio run silently (do not open the sound device)
  -h, --help     show the usage and exit
```

The window must be at least 24 columns by 10 lines. Smaller windows show a message, and the fire keeps burning out of sight.

### Keys

Keys are not case sensitive.

| Key | Action |
| :--- | :--- |
| `L` or Space | Add a log (at most 3) |
| `A` | Light the fire (needs a log) |
| `B` | Blow on the fire: taller flames, faster burning, more sparks |
| `C` | Change the flame colour: red, blue, green, red (each change takes 4 seconds) |
| `S` | Put the fire out (gradual: smoke rises for 45 seconds) |
| `M` | Mute or unmute the sound |
| `I` | Show the status bar for 5 seconds (it also hides itself 5 seconds after the start and after each message) |
| `H` or `?` | Show or hide the help overlay |
| `Q` or Esc | Quit |

The fire follows a cycle: off, burning, dying, embers, off. A log added during dying or embers lights the fire again. Logs cannot be added while the fire is being put out.

While the program runs, the screen saver does not start and the display stays on (Windows and macOS; not on Linux). The status bar shows for 5 seconds at the start, after `I` and after each message; with `--stats` it stays on screen.

## Architecture

The project is split into layers. Each layer only uses the ones below it.

```text
main.c                      command line, curses start-up, main loop
  |
  +-- app.c                 application state: keys, messages, sound events
  |     |
  |     +-- fire_sim.c      fire simulation: states, logs, heat, wood bed
  |     +-- spark.c         sparks, as particles born in the flames
  |     +-- palette.c       colour ramps (fire, blue fire, smoke, logs, embers)
  |     +-- log_bed.c       the log: shape, light, wood left, fire licks (pure)
  |     +-- ui.c, input.c   layout, help box, key mapping
  |     +-- sound_event.c   sound queue and mix (pure: no audio device)
  |
  +-- render.c              the only module that draws (curses)
  +-- audio.c              sound output (miniaudio)
  +-- platform.c            clock, sleep and terminal portability
  +-- display_awake.c       keeps the display on (Windows, macOS)
```

- **Core (no curses, no operating system):** `fire_sim`, `spark`, `palette`, `pair_plan`, `ui`, `input`, `app`, `telemetry`, `sound_event`. Unit tested.
- **Rendering:** `render.c` turns the state into characters and colours. Nothing else draws.
- **Audio:** `audio.c` drives miniaudio. The sound files are embedded in the executable at build time (`tools/bin2c.c` converts the FLAC files in `assets/` to C arrays).
- **Timing:** the simulation runs at a fixed 20 steps per second; the screen is redrawn up to 60 times per second, and the fire is drawn between two simulation steps so the motion looks smooth.
- **Third-party code:** `source_app/` contains the submodules (PDCursesMod, ncurses, miniaudio) and is not modified. `src/vendor/` holds the copied and patched PDCursesMod code and the miniaudio build file.
- **Tests:** 11 CTest programs in `tests/`, plus a mutation harness in `tests/mutation/`.

## Libraries

little_fire uses these third-party libraries. They are git submodules in `source_app/` and are not modified.

| Library | Used for | Version | Licence |
| :--- | :--- | :--- | :--- |
| [PDCursesMod](https://github.com/Bill-Gray/PDCursesMod) | Curses on Windows (`vt` console backend), built from source by CMake | commit `6a51cb8e` | Public domain (see its README) |
| [ncurses](https://invisible-island.net/ncurses/) (fork [goldfix/ncurses](https://github.com/goldfix/ncurses)) | Curses on macOS and Linux, built from source by CMake | 6.6 | MIT-style (see `COPYING`) |
| [miniaudio](https://miniaud.io/) | Sound output and FLAC decoding | 0.11.26 | Public domain or MIT-0 (your choice, see its `LICENSE`) |

The Windows build uses a copy of one PDCursesMod source file (`src/vendor/pdcursesmod/pdcscrn.c`) with a small resize fix. The miniaudio build file is `src/vendor/miniaudio_impl.c`. Both copies are marked in their headers.

## Inspiration and credits

little_fire was inspired by [Pixel Fireplace](https://hammertail.itch.io/pixel-fireplace) by Ted Martens (Hammertail), a relaxing fireplace simulation. Thank you to its author for the idea.
