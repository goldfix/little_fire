# Changelog

All notable changes to little_fire are listed here, newest first.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the version numbers follow [Semantic Versioning](https://semver.org/).

## [1.3.0] - 2026-12-31

A graphics release: the log and the flames look different. The fire cycle, the keys and the sounds are the same.

### Changed

- **The log:** one log drawn as a cylinder. The top is lit and the bottom is in shadow, the ends are darker and rounded, and the bark has streaks that run along it. The top edge is jagged and rises to the right. The log is 6 to 8 rows tall (at most 40 % of the terminal rows) and stands on the bottom edge of the terminal; the status bar covers it only while the bar is shown.
- **Burning wood:** the log gets lower as the wood burns, and charred tongues rise from the bottom in curved, uneven shapes. A column of wood no longer disappears in one frame.
- **Fire and wood:** the flames lick the wood, and the wood glows with embers next to them. The fire licks more with more logs.
- **Flames:** the base of the fire is wider (65 % of the window width instead of 50 %). The flames are drawn higher (12 % of the height, at most 4 rows) with a smoother gradient from hot to cold, and the base stays on the logs.
- **Sparks:** the background of a spark matches the flame cell it covers.
- **macOS:** the sparks have 19 heat levels of colour instead of 20 (the new log colours use two more colour pairs).

## [1.2.0] - 2026-12-31

### Added

- **Screen saver block:** while the program runs, the screen saver does not start and the display does not go to sleep. On Windows it uses `SetThreadExecutionState`, on macOS an IOKit power assertion. The lock is released when the program ends. Linux has no block yet.

### Changed

- **Status bar:** it is shown for 5 seconds at start and then hides itself. `I` shows it again for 5 seconds; while it is shown, `I` does nothing.
- **Messages:** every message ("Light the fire first", "The flames turn blue", "Sound muted" and the others) brings the status bar back for 5 seconds, so the message is always visible.
- **`--stats`:** with this option the status bar stays on screen, because the frame figures are shown in it.
- **Help:** the `I` line reads "show the status bar for 5 seconds".

## [1.1.0] - 2026-12-27

### Changed

- **Flame colours:** `C` now cycles the flames through red, blue and green, then back to red. Each change is gradual (4 seconds), as the blue one was. A press during a change is refused with a message; the copper sound plays on each accepted press. The flames return to red when the fire goes out.
- **Sparks:** the sparks take the colour of the flames.
- **Messages:** "The flames turn blue", "The flames turn green" and "The flames turn red" replace the old copper messages.

### Added

- **Green flames:** a new flame colour, the third step of the `C` cycle.

## [1.0.0] - 2026-12-26

First release of little_fire, a terminal campfire simulator written in C11.

### Fire

- **Fire cycle:** the fire goes through off, burning, dying (120 s), embers (180 s) and off again. Adding a log during dying or embers lights the fire again.
- **Logs:** up to 3 logs. Each log burns for 240 to 360 seconds. With a single log the flame rises higher.
- **Wood bed:** the logs rest on a bed under the centre of the bottom row. The wood burns down over time, showing charred shades. Each new log refills the whole bed, and three logs last three times as long as one.
- **Embers:** glowing embers under the fireplace that fade as the fire dies down.
- **Sparks:** small particles that fly up from the flames. More logs give more sparks.
- **Blow (`B`):** a gust of air makes the flames taller and the fire burn faster, with extra sparks and embers. The effect fades over a few seconds.
- **Put out (`S`):** water is thrown on the fire. The flames fade out over 45 seconds while smoke rises from the bed. Logs cannot be added until the fire is out.
- **Copper salt (`C`):** the flames turn blue slowly and stay blue until the fire is out or the program ends.

### Keys and screen

- **Keys:** `L` or Space adds a log, `A` lights the fire, `B` blows, `C` adds copper salt, `S` puts the fire out, `M` mutes the sound, `I` shows or hides the status bar, `H` or `?` opens the help overlay, `Q` or Esc quits.
- **Status bar:** shows the fire state, the number of logs and the `[H] Help` hint. Short messages confirm each action. When it is hidden, the last row shows a strip of logs.
- **Help overlay:** lists all keys. Its width fits its longest line.
- **Resizing:** the flames adapt to the window size. Below 24 by 10 characters the window shows a message, and the fire keeps burning out of sight.

### Sound

- **Crackle:** a fire crackle loop that follows the fire state and gets quieter as the fire dies down.
- **Sparks:** pops and fireworks, with random pitch and pan.
- **Actions:** steam when you blow, a splash when you put the fire out, and a splash when you quit while the fire is burning, dying or in embers and the sound is on.
- **Mute (`M`):** stops new sounds and fades the crackle out. Sounds already playing end on their own.
- **Sound files:** embedded in the executable, so no extra files are needed.
- **`--no-audio`:** runs silently. The program also runs silently when no sound device is available.

### Display and performance

- **Frame rate:** the screen is redrawn 60 times per second. The fire itself is updated 20 times per second, and the display is smoothed between updates.
- **Idle:** the program skips redraws when nothing changes on screen.
- **Colours:** 256-colour palette for the fire, with a fallback to 8 colours on simpler terminals.

### Command line

- `-f`, `--fast`: debug mode, where one simulated minute takes two real seconds.
- `-s`, `--stats`: shows the frame rate and frame times in the status bar.
- `--no-audio`: runs without opening the sound device.
- `-h`, `--help`: shows the usage and exits.

### Platforms

- **Windows:** runs in the Windows console. The curses library (PDCursesMod) is built from source by CMake, so no external install is needed.
- **macOS:** runs in a Terminal on Apple Silicon (arm64). The curses library (ncurses 6.6) is built from source by CMake.
- **Linux:** not verified yet.
