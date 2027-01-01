# MEMORY.md — Project Memory

Long-term memory. Stable rules live in `AGENTS.md`. This file keeps the description, the current state, the decisions, the roadmap, the known problems and the session log. The full text before the compression of 2026-12-27 is in git history (`git show a5f348a:MEMORY.md`).

## 1. Description and requirements

- **Project and executable:** little_fire, a terminal campfire simulator in pure C11. The executable is `little_fire`.
- **What it does:** draws a fire in the console with a 256-colour ramp (8-colour fallback), smoke and sparks, at up to 60 frames per second. Sound through miniaudio.
- **Requirements (summary; the numbers are in `src/include/config.h`):**
  - **Keys:** L or Space add a log (at most 3); A light the fire (needs a log); B blow on the fire; C change the flame colour (red, blue, green, red); S put the fire out (gradual); M mute; I show or hide the status bar; H or ? help overlay; Q or Esc quit. Keys are not case sensitive.
  - **Command line:** `-f`/`--fast` (time x30: one simulated minute in two real seconds), `-s`/`--stats`, `--no-audio`, `-h`/`--help`.
  - **Fire cycle:** OFF, BURNING (1 to 3 logs, 240 to 360 s each), DYING (120 s), EMBERS (180 s), OFF. A log added in DYING or EMBERS lights the fire again. S starts EXTINGUISHING (smoke, 45 s), then OFF. No log can be added while EXTINGUISHING.
  - **Screen:** flames on a grid of half the terminal columns and the lines minus one, plus the status bar. Minimum terminal 24x10; below it the grid is not drawn and the simulation keeps running on a 12x9 grid.
  - **Timing:** render up to 60 FPS; heat propagation at 20 Hz (`FIRE_SIM_HZ`); real frame time clamped to 0.25 s; status messages last 2.5 s.
- **Platforms:** Windows (MSVC, PDCursesMod `vt` backend) and macOS (ncurses 6.6 built from `source_app/ncurses`, Apple Silicon verified). Linux is not verified.
- **Development environment:** Windows with MSVC (`cl`); macOS with AppleClang. CMake and Ninja come from `.venv`; Python is for support scripts only.
- **Licence:** MIT (`LICENSE`).
- **Origin of the requirements:** the first specification and the blow, fluidity and audio specifications were removed by the user when each iteration was complete. Their decisions are in section 3.

## 2. Current State and Restart Notes

> Overwritten at every checkpoint (skill `memory-updater`). History lives in the session log.

- **Updated on:** 2027-01-01 (checkpoint 45; after the user's tag and uploads). HEAD `8ff22ad updated macos version`, tag `1.3.0` created by the user.
- **Goal:** keep the project restartable cold. Releases 1.0.0, 1.1.0 and 1.2.0 are out (old tags, not in this repository). Version 1.3.0 (graphics: logs and flames) is published: tag `1.3.0`, zips for Windows and macOS uploaded; tests on the Mac concluded by the user.
- **Version:** 1.3.0 in `CMakeLists.txt`, `CHANGELOG.md`, `README.md` and the site `docs/index.html`; committed in the recreated repository (`d8cef6c init repo` holds the 1.3.0 sources and the fixed `py_env.sh`; `6e14acb` adds the sub-module links). Tag `1.3.0` not created yet.
- **Done:**
  - 1.3.0 (graphics only; simulation logic as before, except the wider flame base `FIRE_BED_WIDTH_RATIO` 0.65): `src/log_bed.c` (pure) draws one log as a cylinder with six light levels, rounded ends, jagged top rising to the right (6-8 rows, at most 40% of the terminal rows), bark streaks, charred tongues, embers and fire licks; the log lowers as the wood burns (`fire_sim_wood_permille`); it stands on the last terminal row, under the grey status bar (kept as it was); the flames are drawn 12% of the height higher (max 4 rows) with a vertical blend (`fire_sim_view_heat`), base fixed. Audited (code-audit) and all findings applied. Mutation 310 killed, 27 survivors (26 accepted plus the equivalent `f137`).
  - 1.2.0: screen saver blocked while running (Windows `SetThreadExecutionState`, macOS `NoDisplaySleep`); status bar shown 5 s at start, after `I` and after each message (`--stats` pins it); verified by the user on Windows and Mac.
  - GitHub Pages site (console theme): one page in `docs/`, images from `assets/`, published by the Pages workflow (committed, first run not yet checked).
  - Core fire, keys, help box, status bar, gradual extinguish (45 s), embers, sparks, blow (`B`), flame colour (`C`: red, blue, green), wood that burns down, bed strip (`I`), 60 FPS loop with `--stats`.
  - Audio: miniaudio, FLAC embedded at build time, sound events, mute, quit splash, `--no-audio`. Sounds replaced by the user: all eight files in `assets/` are the user's now.
  - macOS port: build with ncurses 6.6 from the submodule (CMake `ExternalProject`), spark colour pair budget (32 levels on macOS, 37 on Windows), sanitizers clean.
  - Release package: `release-package` skill (`make_release.py`), zips for Windows and macOS. The user tested and published on GitHub.
- **In progress:** nothing. 1.3.0 is released and verified on Windows and on the Mac.
- **Next steps:** (1) on request only: the site screenshots in `assets/img_*.png` show the old logs; (2) recreate the old tags `1.0.0`, `1.1.0`, `1.2.0` only if wanted (not in this repository); (3) condensing `MEMORY.md` (about 96 KB; user decision: not now); (4) later, on request: Linux, DYING and EMBERS timing, `mutate_posix.py` docstring.
- **Uncommitted changes:** `MEMORY.md` (this checkpoint only). The user commits.
- **Release (current):**
  - 1.3.0 macOS (built 2027-01-01 from a clean `build/`, Release, log `tmp/release_130_mac.log`): `tmp/release/little_fire-1.3.0-macos-arm64.zip`, 3177033 bytes, SHA-256 `83d3c2251b6b5e74aa5bbc39846c73a2be80034044d7b610ed6701b7e691b0a3`; contents the binary (3692264 bytes) and `LICENSE`. Checks: 0 warnings, CTest 12/12, `--help` ok, system libraries only. The zip was run from a pty: the screen saver assertion is present while running and gone after `Q`.
  - 1.3.0 Windows (rebuilt 2027-01-01 after the repository was recreated): `tmp/release/little_fire-1.3.0-windows-x64.zip`, 3058 KiB, SHA-256 `6b51f0b2179e02924a8673a4d0a12add783ed0fbeee764b8eeed749ebf79acb3`; contents `little_fire.exe` (3526656 bytes; equals `build/little_fire.exe`) and `LICENSE`. The previous zip (`1d78552f…7a07`) differs only in the PE timestamps (4 bytes at offset 264 and 3 bytes near the end): same code. 1.3.0 macOS: see above.
  - 1.2.0 Windows: `tmp/release/little_fire-1.2.0-windows-x64.zip`, SHA-256 `ff1e8128…113abd` (3056 KiB), built from `e1570ec`, committed in `3911b26`.
  - 1.2.0 macOS: `little_fire-1.2.0-macos-arm64.zip`, SHA-256 `543a8543…d7f4e` (3100 KiB), built on the Mac; the user verified it there.
  - Previous: 1.1.0 Windows `8c2bf822…7e63`, macOS `f7dc5ece…0e533`; 1.0.0 Windows `12b14ff5…e728e11`, macOS `0e4242ba…525dd`.
  - Zips must be rebuilt after any change to the code or the sounds; update the SHA here.
- **Decisions and open questions:** iteration 1.3: one log, jagged top rising to the right, six light levels, tongues of charred wood, embers (margin 2, colours 124 and 166 shared with the flames), logs lower with the wood left, band 6-8 rows but at most 40% of the terminal rows (floor 3), flames lifted by 12% of the height (max 4 rows) with a vertical blend, fire licks scaled by the log count; no entry animation (user). Open: macOS spark levels 19 (accepted by the agent as invisible, the user checks on the Mac); `FIRE_LOG_GLOW_MARGIN` 2 measured at about 22-29% of the wood cells glowing.
- **Audio tuning** (`src/include/config.h`, `FIRE_AUDIO_*`): crackle 0.65; spark 0.75; loud spark 0.70; add log, ignite, put out 1.00; copper 0.85; blow 0.80; master 1.0 (above 1.0 risks clipping). The user chose these levels on the Mac.
- **Verified by the user:** Windows console (all checks). macOS Terminal (Apple Silicon): sparks, fire, colours, ignition, extinguish, help box, bed strip, wood burn-down, sound. Release tests: CTest 10/10 on both platforms.
- **Decisions and open questions (closed by the user on 2026-12-27, "per me è tutto ok"):** nothing is open for 1.0.0. Kept as they are: steam burst clipping (accepted); spark density at the spec limits (2 pops, 1 fireworks, cap 4); 8-colour fallback without an extra shade (charred wood is invisible there); origin of the sound files (the user's responsibility); frame-rate check in the console (accepted). Not verified and not claimed: Linux.
- **Restart notes:**
  - Windows build: `source py_env.sh active`, then `cmake --build build`. Close `little_fire.exe` first (LNK1168). `cl` is found through `MSVC_BIN_PATHS` in `.env` (the folders are put in `PATH` by `py_env.sh`, Windows only); if `cl` is missing, check that variable first. `export MSYS_NO_PATHCONV=1` before `cl` commands.
  - macOS build: `cmake -S . -B build -G Ninja`, then `cmake --build build`. The first build takes about 70 s (ncurses from `source_app/ncurses`). On a clean clone run `git submodule update --init source_app/ncurses` first.
  - Tests: `ctest --test-dir build --output-on-failure` (macOS: `timeout 300 ctest --test-dir build -j8`).
  - Terminal runs: always with `timeout`. A smoke test without it blocked for 20 minutes. Recipe: `(sleep 3; printf 'q') | timeout 15 script -q /dev/null sh -c 'stty cols 100 rows 30; exec env -u TERMINFO -u TERMINFO_DIRS TERM=xterm-256color ./build/little_fire --no-audio'`.
  - Release: `python -B .agents/skills/release-package/scripts/make_release.py <version> [--skip-tests]` (macOS: `python3 -B`). The version must equal `project(little_fire VERSION)` in `CMakeLists.txt`. A Release run leaves `build/` in Release; to return to Debug: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug`.
  - Mutation: Windows `python -B tests/mutation/mutate.py [id-prefix ...]` (needs `cl`); macOS `python3 -B tests/mutation/mutate_posix.py` (core mutants only). After a run check that there are no `ERROR` lines (stale patterns show up only there).
  - Audit: `python -B .agents/skills/code-audit/scripts/audit_scan.py --all` (or `--since <commit>`).
  - Consistency: `python -B .agents/skills/memory-updater/scripts/check_consistency.py`.
  - Tuning: `src/include/config.h` (all constants); flame shape in `src/fire_sim.c`; colours in `src/palette.c`; sound catalogue `g_specs` in `src/audio.c`. After a sound change, rebuild (CMake rebuilds the embedded data).
  - Traps:
    - `ncurses.h` needs both `include` and `include/ncurses`. The SDK headers on macOS are ncurses 6.0 and are not used.
    - On macOS `chtype` is 32 bits and the colour pair field is 8 bits: pairs above 255 wrap. On PDCursesMod `chtype` is 64 bits: a colour pair stored in an `int` is lost (every cell then uses pair 0).
    - The main loop must call `audio_update()` also in the idle branch, after the sleep: the audio clock sets the cooldowns.
    - miniaudio with `noDevice` needs `channels` and `sampleRate` set; one-shots are decoded at the engine sample rate.
    - MSVC C4223: do not index a returned struct directly; use a helper.
    - Line endings are LF everywhere (repository and working tree, `.gitattributes` `* text=auto eol=lf`, set by the user on 2027-01-01). New files and patches must be LF; a CRLF file is a mistake.
    - Render and sound: only in a real console (rule 19). Tests cannot see or hear. Never redirect the stdout of a curses program.
    - Never run `make install` of ncurses into a user folder: `tic` writes terminfo files there (this happened on the Mac and was cleaned up). The build uses `install.libs` only.
  - Scratch: `tmp/` is git-ignored. `tmp/audio_probe/` holds real-device probes (`device.c`, `density.c`, `check_tracks.c`) and build leftovers; `tmp/doc_backup_2026-12-27/` holds the copies of the documents before this compression.

## 3. Decisions

| Date | Decision | Reason |
| :--- | :--- | :--- |
| 2026-12-27 | Version 1.1.0 for the green flames (new feature, minor bump) | Semantic versioning; the user asked for 1.1.0 |
| 2026-12-27 | Screen saver blocked while the program runs (Windows and macOS); the display stays on, also on standby (the monitor does not sleep). Linux: no block for now. Not in the mutation harness | Asked and approved by the user. Windows: `SetThreadExecutionState(ES_CONTINUOUS \| ES_DISPLAY_REQUIRED)`; macOS: IOPM assertion `NoDisplaySleep` (IOKit framework); Linux would need D-Bus, which is not in `source_app/` |
| 2026-12-31 | Status bar: shown at start and for 5 s after `I`; hides itself after 5 s (real time); `I` while shown does nothing | Asked by the user (clarified twice). Count in real time, not the fire time; NaN steps do not count |
| 2026-12-31 | Every status message brings the status bar back for 5 s (count restarts); with `--stats` the bar is pinned and never hides | Audit finding, approved by the user (option A). Messages are drawn only in the bar. `display_awake_supported()` kept (user) |
| 2026-12-31 | Version 1.2.0 for the screen saver block and the status bar changes (minor bump) | Semantic versioning; the user asked for 1.2.0 |
| 2026-12-31 | GitHub Pages site: one page in `docs/` on `main` (published from the branch, folder `/docs`); console theme; screenshots from the user | Asked; the user chose `docs/` (simplest, no workflow) and the console theme. Links are relative (project site) |
| 2026-12-31 | Pages published by a GitHub Actions workflow (`.github/workflows/pages.yml`); the images stay in `assets/` (one copy, no `docs/img/`) | Asked; the user chose the workflow to avoid duplicates. `/docs` branch publishing cannot read files outside `docs/` (GitHub docs) |
| 2026-12-31 | Iteration 1.3: logs 4 terminal rows (3 when the bed strip is drawn), uneven top edge (3 or 4 rows per column, fixed pattern), logs cover the bottom of the grid; no entry animation | Asked and approved by the user. Graphics only: simulation and layout unchanged. `palette_wood_rows()`, `FIRE_WOOD_ROWS_MIN/MAX` |
| 2026-12-31 | Iteration 1.3, round 2: logs as two cylinders (rim, body, shade, crack), rounded top corners, fire licks on the wood; shape independent of the log count, licks scale with it (window 34-36 minus 4 per missing log) | Asked: voluminous logs like the photo, 5 or 6 rows, licks coming out of the logs. Chosen: two logs (user: two or three), 5-6 rows, shade colour 233 (not a body shade). Measured with the real simulation (`tmp/licks_probe.c`) |
| 2026-12-31 | Iteration 1.3, round 3: one log, no crack; top edge jagged and rising to the right (4-6 rows, one row of jitter per column) | Asked by the user: "unire i due tronchetti", profile jagged, right side higher than left. Chosen: rise 4 to 6 rows, jitter -1/0/+1 per column, fixed hash. Replaces the two-log crack of round 2 |
| 2026-12-31 | Iteration 1.3, round 6: logs always on the last terminal row, under the full grey status bar (the bar covers the row for five seconds after a message); status bar unchanged | User: keep the grey bar, it is not a problem, it disappears after 5 s. The labels of round 5 are withdrawn |
| 2026-12-31 | Iteration 1.3, round 8: round 7 (fire raised 4 rows) withdrawn; logs drawn as a cylinder with six light levels per cell | User: the fire must start from the base (raised it looked suspended); the log looked fake, asked for a more natural, almost 3D shape. Chosen: lit top, dark bottom, darker ends, light from the fire, fixed bark grain |
| 2026-12-31 | Iteration 1.3, round 9: charred wood in curved, uneven tongues rising from the bottom; flames stretched 2 rows upwards, base fixed | User: the black lines of the burning wood must rise curved, not straight; flames 2 pixel rows higher, still from the base. Charring per cell (`log_bed_burnt`), stretch as a view mapping (`fire_sim_view_source_row`, simulation unchanged) |
| 2026-12-31 | Iteration 1.3, round 10: fire enlarged: base width 0.5 to 0.65 of the grid, flames 2 to 4 rows higher; single-pixel cells kept | User: "ingrandiamo il fuoco", no blocky pixels; agreed with the proposal options 1 and 2 |
| 2026-12-31 | Audit of iteration 1.3: static asserts for the log band and the lick window; four tests added for gaps found by new mutants (`l13`-`l16`, `f131`, `f132`, `p59`) | Code audit on the uncommitted work: no wrong behaviour found; visible or API changes (B1-B3, D1, T1, proposals) left to the user |
| 2026-12-31 | Audit follow-up (user: apply all): proportional flame rise (12%, max 4) with a vertical blend (`fire_sim_view_heat`); logs lower with the wood left (`fire_sim_wood_permille`, `log_bed_cell`); bark streaks; embers on the wood; band at most 40% of the rows; `palette_wood_color` removed | Findings B2-B4, D1, T1 and the proposals of the audit. Measured: per-cell colour work 0.6 ms at 480x200 (3.6% of a frame); embers 22-29% of the wood cells at margin 2; 76 colour pairs (macOS spark levels 19) |
| 2026-12-31 | Version 1.3.0 for the graphics iteration (logs and flames); README status and architecture, site text and zip names updated | User: "prepariamo la ver. 1.3.0". Minor bump: new look, no change to keys, sounds or the fire cycle. The base width 0.5 to 0.65 changes the flame base (documented in the CHANGELOG) |
| 2027-01-01 | `py_env.sh` puts the folders of `MSVC_BIN_PATHS` (in `.env`, Windows only, `d:/...` list separated by `;`) in front of `PATH`, so `cl` is found without a `PATH` line | User: "avevamo preparato la direttiva: MSVC_BIN_PATHS". The variable already existed in `.env` but nothing used it. Checked in a copy (bash and zsh, no growth on a second `source`, no effect on a non-Windows `uname`) and with the real `.env` (`cl` found, `cl` prints its banner) |
| 2027-01-01 | Line endings are LF in the repository and in the working tree (`.gitattributes`: `* text=auto eol=lf`; binary assets excluded) | User switched the files to Unix EOL. Before, the working tree was CRLF (`core.autocrlf`); the CRLF rules of the patch scripts are obsolete |
| 2026-12-31 | Iteration 1.3, round 7: the fire drawn 4 rows higher (`FIRE_VIEW_SHIFT_ROWS`), logs unchanged | User: raise the whole fire by 4 pixel rows, to show more of the hot part and more gradation toward the cold part. Renderer only; the simulation is not changed |
| 2026-12-27 | Spark levels with three fires on macOS stay at 20 (Windows 37) | The compact pair budget of ncurses (cap 255) gives 20 levels; the user accepted them after the visual check in the Mac Terminal |
| 2026-12-27 | Key C cycles the flames red, blue, green, red. Red is the start (the orange fire) | User request (iteration 2) |
| 2026-12-27 | Each change is gradual (4 s, same threshold method as the blue change); the flames return to red when the fire goes out | User answers: keep the logic; return to red as the blue one did |
| 2026-12-27 | A press during a change (4 s) is refused: "Wait for the flames to change colour" | Agent's choice, to confirm: the cycle needs one change to finish before the next |
| 2026-12-27 | Sound `sndPowerup2` on every accepted press, including the return to red. Messages "The flames turn blue/green/red" replace the copper messages | User answers |
| 2026-12-27 | Green flames: 17-shade 256-colour ramp (dark green to white), sparks white, pale green, green; 8-colour fallback black, green, white | Agent's design, approved with the questions |
| 2026-12-27 | Spark pairs for three fires: 37 levels on Windows; 20 on macOS (limit 255 pairs, was 32) | User: try not to reduce colours on the Mac, correct there if needed (measured, open) |
| 2026-12-27 | Version 1.0.0; tag `1.0.0` on `a5f348a` | First public release. The user chose the tag name |
| 2026-12-27 | Audio clock advances over the idle sleep (`main.c` calls `audio_update()` again after the sleep) | Cooldowns use the audio clock. Without the sleep time a log added later with the fire off was dropped. Found by the user, fixed and checked on the device |
| 2026-12-27 | One-shot sounds raised by about 2.5 dB (spark 0.75, loud spark 0.70, add log, ignite, put out 1.00, copper 0.85, blow 0.80); crackle 0.65 unchanged; no gain above 1.0 | User request on the Mac ("ok così"). Supersedes the earlier "levels kept" decision |
| 2026-12-27 | Sound files are the user's (all eight replaced); origin and licence are the user's responsibility | The user replaced the files from the other application. The agent checked decoding, loop edges and clipping only |
| 2026-12-27 | Release zip = executable + `LICENSE`; the zip name carries the version and platform; each platform builds its own zip; Linux is not supported in the release script | User request (`release-package` skill) |
| 2026-12-26 | `make_release.py`: version must match CMake; Release build; CTest unless `--skip-tests`; `--help` smoke test; macOS checks `otool -L` (system libraries only); copy to `tmp/release/`; no commit, tag or push | Repeatable packages. The user publishes |
| 2026-12-26 | CHANGELOG in Keep a Changelog format, SemVer; one section for 1.0.0 | User request |
| 2026-12-26 | README in English, sections: about, usage (CLI, keys, fire cycle), architecture, libraries, credits. The credits thank the author of Pixel Fireplace and make no reference to the sound files | User request. Sound references removed because the sounds were replaced |
| 2026-12-26 | Put-out (S) is faster: `FIRE_SMOKE_SECONDS` 180 → 90 → 45 s (EXTINGUISHING; the bed fade is linear over the same constant). DYING (120 s) and EMBERS (180 s) unchanged: natural burn-out, not water | User request, in two steps. The user accepted 45 s |
| 2026-12-26 | ncurses 6.6 on macOS and Linux is built by CMake from `source_app/ncurses` (`ExternalProject`, `--disable-widec`, `install.libs` only into `build/ncurses-install`) | User decision. Libraries in `source_app/` are always the ones linked. The fork `goldfix/ncurses` at tag `v6.6` |
| 2026-12-26 | macOS spark colours: compact pair budget (`pair_plan`): one pair per used colour, then one pair per (fire, stage, heat level); 255 pairs on ncurses give 32 spark levels (37 on Windows) | Sparks drawn as coloured blocks on macOS: the classic `chtype` API allows pairs up to 255 only. The wide API (extended pairs) needs ncursesw, which Apple's system library lacks. The user accepted the result |
| 2026-12-26 | Blue fire (`C`): two fixed ramps (orange, blue) with a heat threshold that falls with the tint, plus a fixed jitter per cell. No RGB blend | A blend of orange and blue gave grey and purple (measured). The user accepted the look |
| 2026-12-26 | Blue fire lasts until the fire is OFF (also through the smoke); refused in OFF ("Light the fire first") and EXTINGUISHING ("Wait for the smoke to clear") | User choice: the flames stay blue until the end; no jump back to orange |
| 2026-12-26 | Sparks: 4, 10 and 20 births per second for 1, 2 and 3 logs (`FIRE_SPARK_RATE_*`); pool 128; one log launches from the low band | Measured: one log had no sparks at all (its flame reaches 3 to 4 rows only in the bright body). The user asked for more sparks |
| 2026-12-26 | One-log flame taller: each cell loses one heat unit less with a chance of `FIRE_ONE_LOG_EASE_PERCENT` 40 %; only with one log burning | User request. Measured reach 13 rows (before) to about 16.5. Two and three logs unchanged |
| 2026-12-26 | Wood: each log refills the bed; the bottom row burns with the log timers (`wood_total` = sum of burn times at the last addition); charred band 0.15; charred colours 234 to 236 (8-colour fallback: black, so charred wood looks gone) | User choice (option 3). The 8-colour charred wood is invisible: open, accepted |
| 2026-12-26 | `I` (agent's choice, easy to change in `input.c`) shows or hides the status bar. The grid is not resized (a resize would reset the fire); the last row shows a second strip of the bed | User request (the bar hidden, the help box too narrow for the mute line) |
| 2026-12-26 | Help box width = longest help line + 2 columns; the help drops its blank rows when the terminal is too short; it may cover the status row | Every key stays visible at the minimum size. Latent: the add-log line has a " (max 3)" suffix not counted in the width (fits today) |
| 2026-12-26 | Audio: miniaudio 0.11.26 from `source_app/miniaudio`; FLAC only (OGG needs `stb_vorbis` as a second unit, kept as an option) | User choice (the library and FLAC). OGG fails with the default build |
| 2026-12-26 | Eight FLAC sounds compiled into the executable at build time (`tools/bin2c.c`); a missing file stops the configuration | No dependency on the working directory; a rebuild after a sound change |
| 2026-12-26 | Crackle is a loop streamed from memory; one-shots are decoded once at start-up; per-sound volume, pitch range, cooldown and voices in `config.h` | User choice. Short sounds never wait for a decoder |
| 2026-12-26 | Spark sound: pop or louder crackle by PRNG, loud chance 20/35/50 % for 1/2/3 logs, plus 30 points at full blow. Spark voices: 2 pops, 1 loud, cap 4 | Spec alternation with the user's choice of random picks and more loud sounds with more logs |
| 2026-12-26 | Cooldown is random between min and max after each accepted trigger only (the voice rule covers the end of a sound) | Interpretation of the spec ("after trigger/end"). Not reopened |
| 2026-12-26 | Spark density kept at the spec limits | Measured about 1.6 pops per second against about 20 births. The user accepted |
| 2026-12-26 | Blow plays the steam burst on every accepted blow, not on refused ones | User choice |
| 2026-12-26 | Quit (Q, Esc): the splash plays to its end (cap 3 s) only while the fire is BURNING, DYING or EMBERS and the sound is not muted. Not in OFF or EXTINGUISHING. A splash already started is never cut. Signals do not wait | User request: the 400 ms cap cut the splash (1.64 s); the water is not needed on a fire already out |
| 2026-12-26 | Mute (`M`) stops new sounds and fades the crackle; sounds in progress end by themselves. The seed `time(NULL)` stays shared by the simulation, sparks, sound choice and audio | User decision after the audit. The shared seed is not critical (a derived seed would change the seeded test results) |
| 2026-12-26 | No audio device: the program runs silently, no message. `--no-audio` does not open the device | Graceful degradation (spec). A message would need a decision, not taken |
| 2026-12-26 | Pair budget on Windows and macOS: colour of pair `c` is pair `c + 1`; attributes are `chtype` | Simple and collision-free. Keeps the fire visible on PDCursesMod (64-bit `chtype`) |
| 2026-12-26 | Curses header selected only in `src/include/curses_compat.h` (`<curses.h>` on `_WIN32`, `<ncurses.h>` otherwise) | `windows.h` and PDCurses both define `MOUSE_MOVED`; the unit tests stay free of curses |
| 2026-12-25 | Fixed 20 Hz propagation (`FIRE_SIM_HZ`); the display interpolates between the last two steps; at most 4 steps per frame, the excess is dropped | User chose option A. Measured: rise 1.5 times slower than at 30 Hz; shape unchanged. The constant can go back to 30 |
| 2026-12-25 | 60 FPS render on an accumulated deadline; idle frames skipped (sleep 60 ms) when the fire is out and nothing moves; `--stats` disables the skipping | Fluidity spec. User choice (option 3) |
| 2026-12-25 | Grid drawn as runs of one colour; `erase()` only when the layout changes | Simpler and always correct |
| 2026-12-25 | Fire ramp: 18 shades ordered by luminance instead of the spec order (which dipped twice) | User chose option C: the agent proposes, the ramp is monotone in luminance |
| 2026-12-25 | `telemetry` is a pure module (averages for `--stats`) | Keeps the averaging testable without curses |
| 2026-12-25 | Blow (`B`): impulse 0.34 on a strength clamped to 1.0, fading over 2.5 s of real time; random direction per puff; bed boost 15 at full blow; burn boost 0.8; tongues in EMBERS; sparks bonus 8, 5 and 3 per second (BURNING, DYING, EMBERS) fading with the blow; refused in OFF and EXTINGUISHING | User answers to the blow specification, with measured values. Three quick puffs saturate, as the user described |
| 2026-12-25 | Flame shaped like a fireplace tongue: only the central band of the bottom row is hot (`FIRE_BED_WIDTH_RATIO` 0.5); edge columns decay faster; wood drawn only under the band | User request after the first view (the flame covered the whole window) |
| 2026-12-25 | Sparks are particles (`spark.c`): born in the flames, zig-zag sideways, bounce off the sides, lifetime 1.8 to 2.8 s, launched from rows 6 to 13. Low band for DYING and EMBERS | User choice (option B). Embers keep the fireplace size (the bug was the embers spreading across the width) |
| 2026-12-25 | Extinguish keeps smoke: cells above `FIRE_SMOKE_HOT_HEAT` (10) keep the fire colours, cooler cells are grey smoke; smoke rises with the cool decay | User request ("the smoke goes up"). Replaces spec 4.3 (2.8 s and an immediate kill) |
| 2026-12-25 | Status messages not in the spec: "The fireplace is full", "Wait for the smoke to clear", "Nothing to extinguish", "Nothing to blow on", "The fire is already lit" (ignite when not OFF). A successful add or ignite shows no message | The spec asks for a brief feedback without wording. Approved by the user |
| 2026-12-25 | Terminal smaller than 24x10: the grid is not drawn; the simulation keeps running on a 12x9 grid | Spec says pause the grid rendering, not the simulation. Approved by the user |
| 2026-12-25 | Real frame time clamped to 0.25 s; `time_scale` applies to all timers; a resize clears the heat (the flames rebuild in a few frames); the leftover time of a burnt log goes to the next log | A suspended window must not burn the logs at once; one time base |
| 2026-12-25 | Windows curses: PDCursesMod `vt` backend, built by our CMake from `source_app/PDCursesMod` (not the upstream root CMake); resize fix vendored in `src/vendor/pdcursesmod/pdcscrn.c` (marked `LITTLE_FIRE PATCH`) | `vt` redraw 2 to 7 ms against 50 to 185 ms for `wincon`. The `vt` resize bug is in the library; the fix was approved by the user. `source_app/` untouched |
| 2026-12-25 | Static C runtime (`/MT`, `/MTd`); default build type Debug; sanitizers only with GCC/Clang | The Debug DLLs made the executable fail outside the VS environment |
| 2026-12-25 | MSVC environment from the local `.env` (`LIB`, `INCLUDE`) loaded by `py_env.sh`; `scripts/msvc_env.sh` kept as fallback. The agent does not read `.env` | Plain Git Bash has no MSVC variables |
| 2026-12-25 | Mutation harness in `tests/mutation/` (versioned); manual probes in `tests/manual/` (not in CTest) | Tests that cannot be run by CTest are kept but not part of the suite |
| 2026-12-25 | Project, executable and headers renamed from the first spec (`console_fire`, root `include/`) to `little_fire` and `src/include/` | User request |
| 2026-12-25 | Code comments and project files in English; chat with the user in Italian | User request |
| 2026-12-25 | `MEMORY.md` is versioned; `README.md` is written last (done 2026-12-26, on request) | User request |

## 4. Roadmap

- [x] Agent rules (`AGENTS.md`) and project memory (`MEMORY.md`)
- [x] `CMakeLists.txt`: C11, strict warnings, sanitizer option, CTest
- [x] PDCursesMod `vt` backend built from source, with the vendored resize fix
- [x] Platform layer: monotonic clock and sleep, tested
- [x] Rendering of the fire: palette, wood bed, status bar, help overlay, resize
- [x] Simulation (`fire_sim`): state machine, logs, propagation, PRNG, unit tests
- [x] Input mapping, UI layout, application state (pure modules, tested)
- [x] Main loop: `--fast`, signals, 60 FPS deadline, `--stats`
- [x] Flame shape and smoke tuned (accepted)
- [x] Blow on the fire (`B`)
- [x] Blue fire (`C`) (accepted in the console)
- [ ] Green flames: key C cycles red, blue, green, red (implemented 2026-12-27; console and macOS check pending)
- [x] Audio: miniaudio, embedded FLAC, sound events, mute, quit splash, `--no-audio` (accepted)
- [x] macOS port: build, ncurses 6.6 from `source_app/`, spark pair budget (accepted)
- [x] Frame rate check in the real console (accepted by the user, 2026-12-27)
- [x] Release package skill (`release-package`, `make_release.py`)
- [x] Version 1.0.0, CHANGELOG, README (first version, English)
- [x] Release 1.0.0 published on GitHub (2026-12-27)
- [ ] Linux: build, warnings, sanitizers, `set_escdelay`, colour limits (not verified; no machine)
- [ ] README build and install sections (not requested yet)
- [ ] Optional: condense the old decisions further when they become stale

## 5. Problems

- **Spark levels on macOS (open, measured 2026-12-27):** with three flame colours the 255-pair limit leaves 20 spark levels (before: 32). Windows keeps 37. The user asked not to reduce colours on the Mac and to correct it there if needed. Options for the Mac session: share the spark pairs between fires, fewer heat bands for the sparks, or accept 20 after a look.
- **Green flames not yet seen in the console:** the colours, the sparks and the transition must be checked by eye on Windows and on the Mac. The 8-colour fallback (black, green, white) is not checked on a real 8-colour terminal.
- **README and CHANGELOG (not updated):** the README keys still say the old `C` (rule 15: only when asked). The CHANGELOG has no section for this change yet.
- **Linux not verified:** the non-Windows branch of `CMakeLists.txt` builds ncurses 6.6 like macOS, but it has not been compiled on Linux. Not checked: warnings, sanitizers, `set_escdelay`, colour limits.
- **Rendering has no unit test:** `render.c` is checked only in the real console and by the pty probes. Drawing changes need a console check.
- **8-colour terminals:** charred wood is invisible (black); the wood is red there. Open, accepted for 1.0.0.
- **Accepted mutation survivors (equivalent or tuning constants, as of 2026-12-26):** f06, f14, f15, f17, f24, f50, f55, c05, c06, c07, c12, c13, f99, f100, f101, f105, p08, p13, c19, c20, c21, c23, c24, p48, h05, w05, au15. The mutation harness reports stale patterns only as `ERROR` lines: check that a run has none.
- **Audio diagnostics:** `audio_sound_ready`, `audio_sound_duration`, `audio_triggered`, `audio_dropped`, `audio_voices_playing`, `audio_crackle_ready`, `audio_crackle_gain` exist for the tests. The code-audit scan reports them as test-only: intended. `spark_pop_event` is kept for the audio layer.
- **Not testable in the silent engine:** pitch, pan, volume and the voice cut of `play_event()`. Checked by ear and by the device probes.
- **`force` argument of `play_event()`:** currently neutral (a splash within the cooldown never happens). Kept as a guard.
- **Add-log help suffix:** " (max 3)" is added at draw time and is not counted in the help box width (it fits today).
- **Repository hygiene (not requested; the user decides):** `.env` is in the history of old commits (the current copy is not tracked); `git add --renormalize .` has not been run; `little_fire.jsonl` (untracked session log, about 9.6 MB) is in the repository root; `.pi/allowlist-gate.json` contains paths from another project; `tmp/` has probes and build leftovers (all ignored by git).
- **`tests/mutation/mutate_posix.py` docstring** says `python3`; rule 13 says `.venv` with `python -B`. Minor.
- **Audit scan limits:** it does not see struct fields that are written but never read, nor stale mutation patterns. Both were found by hand or by the run.

## 6. Session Log

Entries are in chronological order. Pre-compaction checkpoints are merged into the entries of the work they close; the full texts are in git history (`a5f348a` and earlier).

### 2026-12-25 — Project setup

- **Goal:** agent rules and memory before implementation.
- **Outcome:** `AGENTS.md` and `MEMORY.md` written in English; the consistency check accepts English titles. No C code yet.

### 2026-12-25 — Backend spike (PDCursesMod)

- **Goal:** choose the Windows curses backend by measurement.
- **Measured:** full 256-colour redraw `vt` 2 to 7 ms, `wincon` 50 to 185 ms (per-cell colours cost the most). A DOOM-style fire frame has about 1000 to 1500 colour changes, so `wincon` stays above target.
- **Outcome:** `vt` chosen. Resize: `vt` used the console buffer size instead of the window size; the patched copy (vendored) was confirmed in real consoles. Patch approved by the user.

### 2026-12-25 — Build skeleton, platform layer, simulation core

- **Changes:** CMake project with strict warnings; vendored `pdcscrn.c` with the resize fix; platform layer (clock, sleep; high-resolution waitable timer on Windows, `Sleep` gave about 21 FPS at best); `fire_sim` pure module with tests; AddressSanitizer clean.
- **Outcome:** the user checked the smoke app in a real console (resize in cmd, cmder, bash).

### 2026-12-25 — Rendering, keys, main loop; fire not visible

- **Goal:** the fire visible and playable (roadmap steps 1 to 3 in one milestone).
- **Bug:** the fire was invisible: colour pairs were stored in an `int`. In PDCursesMod `chtype` is 64 bits and the pair sits above bit 31, so every cell used pair 0. Fixed: attributes are `chtype`. Lesson: simulation tests passed while nothing was drawn; the real console is the only check for drawing.
- **Flame shape:** central band (fireplace tongue), wood only under the band. Extinguish made gradual: the bed fades over the constant, smoke rises high.

### 2026-12-25 — Code review, mutation harness, tmp cleanup

- **Method:** a mutation harness (deliberate bugs compiled and run against the test programs). First run: 88 killed, 30 survived; the survivors exposed missing tests (sparks, smoke rise, ember fade, spec values). Two tests rewritten because they could not fail.
- **Changes:** `spread_heat` takes one decay range; spark probability injectable; `ui_format_logs` always leaves a string. Later runs: 113 of 128 killed, the rest accepted (equivalent or tuning constants).
- **Cleanup:** the harness moved to `tests/mutation/`, the probes to `tests/manual/`; the user removed `.env` from git.

### 2026-12-25 — Sparks as particles

- **Goal:** visible, more frequent sparks. The old per-cell spark was almost invisible (about one visible spark every 35 s with 3 logs).
- **Changes:** `spark.c` (pool, lifetime, zig-zag, bounce at the sides); the simulation no longer spawns sparks; the births feed the future audio layer. Several tuning passes on the user's feedback (start higher, longer life, more births, zig-zag, embers kept under the fireplace).
- **Fix:** embers lit in every column (ignoring the band); regression test added.

### 2026-12-25 — Code audit skill and first audit

- **Skill:** `code-audit` (four passes, `audit_scan.py`, tests for the scan). Used for the whole project.
- **Confirmed bug (fixed):** a huge or infinite time step made the zig-zag loop hang. The step is clamped; regression test added. The game itself was not affected (the app already clamped the step).
- **Decisions applied after the user's answers:** removed unused constants and fields; the static assert `FIRE_MAX_LOGS <= FIRE_BURNING_DECAY_BASE`; stale comments fixed.

### 2026-12-25 — Blow on the fire

- **Goal:** blow feature from its specification, answered point by point by the user (sparks, puffs raise the flames like a log, faster burning, random wind, help line).
- **Measured before coding:** without blow the flames reach the spark band in DYING 1 frame in 3600 and never in EMBERS, so DYING and EMBERS need the low band.
- **Outcome:** accepted by the user with the values in section 3.

### 2026-12-25 — Fluidity and performance

- **Goal:** 60 FPS motion, `--stats`, fluidity specification (removed by the user when closed).
- **Decision:** 20 Hz propagation with interpolated display (user option A). Correction: the decay sets the shape, the step rate sets the speed; the earlier note that a decay change restores the speed was wrong.
- **Outcome:** the user confirmed the 60 FPS look in the console.

### 2026-12-26 — Sparks with 1, 2 and 3 logs; taller one-log flame

- **Finding:** one log had no sparks; its flames reach only 3 to 4 rows in the bright body, below the launch band. Fix: low band for one log and new rates. Then a measured taller one-log flame (easing 40 %).
- **Measured:** births per second 4, 10, 20 for 1, 2, 3 logs at 60 FPS over 60 s (before 2, 6, 12; with 0 for one log before).

### 2026-12-26 — Blue fire (copper salt, `C`)

- **Design change:** a first version mixed orange and blue in RGB; the probe gave grey and purple in between. Replaced by two fixed ramps and a heat threshold with a fixed jitter per cell.
- **Outcome:** the user checked the look, the transition and the extinguish in the real console: accepted.

### 2026-12-26 — Code audit of the whole project

- **Result:** no confirmed bug. Fuzz probe (random keys, resizes, NaN and infinite steps) with invariants: no violation. Documentation fixes; the static assert; `render_init` resets the sparks. The user closed the audit.

### 2026-12-26 — Audio (miniaudio, embedded FLAC, sound events)

- **Goal:** audio per the audio specification (removed by the user when closed).
- **Checked first:** OGG does not decode with the default miniaudio build; FLAC does. Real-device probes: all one-shots decode; the quit splash ends; the crackle fades out.
- **Pure part:** `sound_event.c` (queue, loop mix, pan, spark sound choice, xorshift32); `app.c` emits the events at the success sites.
- **Backend:** `audio.c`, embedded assets generated by `tools/bin2c.c`, CMake targets for miniaudio and the sound library.
- **Traps fixed:** miniaudio with `noDevice` needs channels and sample rate; the decoded one-shots use the engine rate; a test helper used a rvalue struct (C4223).
- **Density measured on the device:** with the spec voices a 3-log fire plays about 1.6 pops per second against about 20 births. Accepted later.

### 2026-12-26 — Audio fixes: splash, quit rule, mute

- **User feedback:** the quit splash was cut at 400 ms (the sound is 1.64 s); the water is not needed on a fire already out; a mute key was wanted.
- **Changes:** quit waits for the splash (cap 3 s); splash only while BURNING, DYING or EMBERS and not muted; `M` mutes new sounds and fades the crackle.
- **Interpretation confirmed by the user:** "fire already out" means OFF and EXTINGUISHING.

### 2026-12-26 — Code audit of audio, mute and quit

- **Bug (confirmed on the device, fixed):** S then Q within the splash left it playing (the destroy cut it). Fix: quit always waits for a splash already playing; regression test added. A small leak on a zero-frame decode was fixed.
- **Decided by the user:** mute leaves sounds in progress; the shared seed stays.

### 2026-12-26 — Help box width, `I` key, wood burns down, bed strip

- **Changes:** help box width from the longest line; `I` hides the status bar (grid not resized); the bottom row of wood burns with the log timers (option 3 chosen by the user); the hidden bar shows a second strip of logs.
- **Quick audit of these changes:** no bug. The latent " (max 3)" suffix noted in section 5.
- **Open at the time:** a minimal window. The user kept the terminal requirement (no change).

### 2026-12-26 — macOS: first build, two bugs, sparks drawn as blocks

- **First build on macOS (AppleClang):** two bugs fixed: a sign comparison in a test (only clang sees it); the quit wait counted the nominal poll time, while `nanosleep` overshoots (now wall-clock).
- **Sparks as coloured blocks:** on macOS `chtype` has an 8-bit pair field, so pairs above 255 wrap. Options were a compact pair budget, exact pairs on demand, or glyphs on black. The compact budget (`pair_plan`, 32 spark levels on ncurses) was chosen, implemented, and accepted by the user on the Mac.
- **Mutation tool for macOS:** `mutate_posix.py` runs the core mutants with clang.

### 2026-12-26 — ncurses 6.6 from `source_app/`

- **Question:** does 6.6 lift the 255-pair limit? No: the classic API has the same layout. The wide API would need ncursesw and a rewrite (not done).
- **Decision (user):** macOS and Linux build ncurses 6.6 from `source_app/ncurses` with CMake (`ExternalProject`, out of tree, `install.libs` only). Accepted on the Mac.
- **Side effect:** `make install` had run `tic` into a Ghostty folder (about 490 files). Removed after the user confirmed; only the original entries remain.
- **Fork:** `goldfix/ncurses` tag `v6.6`. The submodule pointer is `b5aed32d`.

### 2026-12-26 — Faster put-out (45 s)

- **Request (user):** lower the time of the water path. Steps 180 → 90 → 45 s.
- **Tests adapted to the constant:** the blue-survives-the-smoke test uses 20 frames; the smoke-rises test uses a 10 to 25 s window with a 60 % threshold (a 1/3 threshold let a mutant survive and was rejected).
- **Open then:** DYING and EMBERS shorter too? (Not asked; unchanged.)

### 2026-12-26 — Release package skill, version 1.0.0, CHANGELOG, README

- **Release skill:** `release-package` (SKILL.md and `make_release.py`, standard library only). Version check against CMake, Release build, CTest, `--help`, `otool -L` on macOS, zip in `tmp/release/`, SHA-256 printed. No commit, tag or push.
- **Version 1.0.0:** `CMakeLists.txt`; `CHANGELOG.md` written from scratch with facts checked against the code; Linux listed as not verified.
- **README (first version, English):** about, usage, architecture, libraries (versions and licences read from the submodules), credits. The credits were reduced to a thank-you to the author of Pixel Fireplace after the user's request.

### 2026-12-27 — Sound files, first check, release Windows

- **User:** replaced the files from the other application (`.ogg` and `sndEat`/`sndNewspaper` deleted; new effects). A test in `test_audio.c` that expected the old wood crunch length was changed to a plausibility check.
- **Track check (`tmp/audio_probe/check_tracks.c`):** all files decode at 44.1 kHz. The crackle loop starts and ends in silence (no click). The steam burst clips (1401 samples at full scale): accepted by the user.
- **Release:** Windows zip rebuilt several times with the final assets; the user listened and found the sounds OK, with the level a bit low (proposal of +3 dB, closed by the user).

### 2026-12-27 — README sound section (added, then removed)

- The user asked for a sound section in the README and then removed it. The other audio mentions stay (intro, `M`, `--no-audio`, architecture, libraries).

### 2026-12-27 — Mac fixes, volumes, release 1.0.0 for both platforms

- **Mac:** the user committed the sound files (`f9c2901`, `951d48c`) and the fix `15161af` ("fix audio"). The bug: with the fire off a second log was dropped, because the audio clock did not advance over the idle sleep (fixed in `main.c`, verified on the device).
- **Volumes:** the one-shot sounds raised by about 2.5 dB on the Mac, the crackle unchanged (see section 3).
- **Releases:** Windows zip (SHA-256 `12b14ff5…4a728e11`) and macOS zip (`0e4242ba…525dd`), both at HEAD `15161af` or later. Windows: CTest 10/10, 0 warnings, `--help` ok. Windows executable checked: it contains the eight current sound files and none of the old ones.

### 2026-12-27 — Release published on GitHub

- **User:** tests done on the real console and on the Mac; the open points are closed as they stand; release 1.0.0 published (tag `1.0.0` on `a5f348a`).
- **Next:** nothing scheduled. Possible later work on request: Linux verification, cleanup of `tmp/`, spark density, 8-colour fallback.

### 2026-12-27 — Memory compression

- **Request (user):** compress `MEMORY.md` and check `AGENTS.md` for cleanup after the first iteration.
- **Backup:** copies of `MEMORY.md` (154 KiB) and `AGENTS.md` in `tmp/doc_backup_2026-12-27/` (git-ignored); the full text is also in git history (`a5f348a`).
- **Result:** `MEMORY.md` reduced from about 158 KB to about 36 KB: section 3 kept as one row per decision (with its reason), section 5 kept for what is still open, the log has one entry per iteration. The 24 pre-compaction checkpoints are merged into the entries of the work they close.
- **AGENTS.md:** skill table (`release-package` in English); stack (compilers on each platform, audio); commands (release package, consistency check, `python3` note for macOS); rule 15 reworded (README written when asked). No rule renumbered.

### 2026-12-27 — Pre-compaction checkpoint (25)

- **Request (user):** prepare the session compression.
- **State:** no code change since the release (HEAD `a5f348a`, tag `1.0.0`). Uncommitted: `MEMORY.md` and `AGENTS.md` (the compression and the cleanup). Consistency check: 0 ERR, 0 WARN.
- **Next:** the user commits the two files. Nothing else is pending; the open items are listed in sections 2 and 5.

### 2026-12-27 — Flame colour cycle: red, blue, green (iteration 2)

- **Request (user):** green fire; key C cycles the flames red, blue, green, red. Red is the start (the orange fire). The change stays gradual, as the blue one was.
- **Answers used for the design:** the start is red; the change is gradual (same threshold method, 4 s); the return to red when the fire goes out; the sparks change colour too; the copper sound on each accepted press (including the return to red); the copper messages replaced; OFF and EXTINGUISHING refused as before; the 8-colour fallback uses the basic green; on the Mac try not to reduce colours, correct on the Mac if needed.
- **Agent's choice (to confirm):** a press during a change (4 s) is refused with "Wait for the flames to change colour", as the old "already blue" refusal.
- **Code:** `palette.h`/`palette.c`: `flame_color_t` (red, blue, green) and `flame_mix_t` (from, to, progress); `palette_flame_color`, `palette_flame_spark_color`, `palette_flame_at` (the threshold method of the blue change, unchanged); green ramp of 17 shades. `app.c`: `handle_flame_colour` (cycle, refusals, sound, messages), the update snaps `from = to` when the change completes (no visible step). `render.c`: three sets of spark pairs. Help line and usage text updated.
- **Tests:** `test_palette` (red = fire, green ramp, green fallback, green sparks, mix at the ends) and `test_app` (messages, cycle, refused press during a change, gradual change, OFF and smoke, resize). CTest 10/10, build 0 warnings.
- **Mutation:** patterns of the copper section updated to the new code; new mutants p51, a51, a52. Run on the copper and palette sections: all killed except p48, an accepted equivalent mutant.
- **Spark levels (measured with `pair_plan`):** Windows (large pair limit) 37 levels with three fires, no loss. macOS (limit 255) 20 levels, before 32. Open point for the Mac session (section 5).

### 2026-12-27 — Pre-compaction checkpoint (26)

- **Request (user):** prepare the session compression; the session moves to the Mac.
- **State:** the green flames and the C cycle are validated by the user (full test round on Windows). Uncommitted: the 11 source, test and mutation files of the iteration plus `MEMORY.md`. HEAD `b238157`. Consistency check: 0 ERR, 0 WARN.
- **Open for the Mac:** build and CTest on macOS; spark levels with three fires (20 on macOS, decision open); the Mac release zip must be rebuilt after the commit, with its new SHA-256 written here.
- **Not done:** README and CHANGELOG for the cycle (the user did not ask).

### 2026-12-27 — Green flames built and checked on the Mac

- **Request (user):** build and verify the new version on the Mac (commit `9da17ae added green fire`, made on Windows).
- **Build:** clean `build/` in Debug, `cmake -S . -B build -G Ninja`, then `cmake --build build`: 0 warnings from our code (the four lines that contain "warning" are ncurses configure messages). CTest 10/10, ruff clean, pytest 11 passed.
- **Colour probe (`tmp/green_probe.c`, not in the project):** drove the app through red, blue, green and red with three logs and sparks, rendered each state and scanned the screen cells. No fire-grid cell with pair 0; the highest pair in any state is 248 (limit 255, no wrap).
- **Game in a pty** (`timeout 60`): L, L, A, then C three times, then H and Q: exit 0, the three messages "flames turn blue", "flames turn green", "flames turn red" appear.
- **Not checked by the agent:** the look of the colours and the sparks in the Terminal (rule 19). Left to the user.
- **Open:** the spark level count on the Mac with three fires (20, against 37 on Windows); the user decides whether to accept it or share the spark pairs.

### 2026-12-27 — Spark levels on the Mac accepted

- **User:** visual check of the green flames and sparks on the Mac: "mi sembra ok". The 20 spark levels with three fires (Windows 37) are kept. Decision row added to section 3.
- **Code:** no change in this entry.

### 2026-12-27 — Release 1.1.0 prepared (macOS)

- **Request (user):** prepare version 1.1.0 (the green flames, `9da17ae`, are the new feature).
- **Changes:** `CMakeLists.txt` version 1.1.0; `CHANGELOG.md` section 1.1.0 (Changed: `C` cycle red, blue, green, red, gradual, refusal during a change, sparks take the colour, new messages; Added: green flames); `README.md` status line 1.1.0 and the `C` key row (it still said "blue and stay blue").
- **Build:** `make_release.py 1.1.0` from a clean `build/`: exit 0, CTest 10/10, 0 warnings from our code, `--help` ok, system libraries only. Zip `tmp/release/little_fire-1.1.0-macos-arm64.zip`, SHA-256 `f7dc5ece…0e533`.
- **Check:** the extracted binary runs in a pty; L, A, C shows "flames turn blue".
- **Left:** commit, tag `1.1.0`, GitHub upload (user); Windows zip (user, on Windows). `build/` is back in Debug.

### 2026-12-27 — Pre-compaction checkpoint (27)

- **Request (user):** prepare the compression; the user updates GitHub meanwhile.
- **State:** HEAD `9da17ae`, tag `1.0.0` on `a5f348a`. Uncommitted: `CHANGELOG.md`, `CMakeLists.txt`, `README.md`, `MEMORY.md` (release 1.1.0). `tmp/release/little_fire-1.1.0-macos-arm64.zip` SHA-256 `f7dc5ece…0e533` (checked again). Consistency check: 0 ERR, 0 WARN.
- **Next (user):** commit the four files, tag `1.1.0`, upload the macOS zip; build and upload the Windows zip 1.1.0.
- **Agent:** nothing pending in the code. Check the git state first in the next session, because the commit may already be done.

### 2026-12-27 — Code audit of the green flames (since tag 1.0.0)

- **Scope:** `app.c`, `palette.c`, `render.c`, `config.h`, `input.h`, `main.c`, `test_app.c`, `test_palette.c`, `mutate.py` (`git diff 1.0.0`). Passes: bugs, perf, dead, tests.
- **Bugs:** none found. Checked: the cycle and the refusal during a change, reset when the fire goes OFF, NaN and infinite time steps, `progress` clamps, `SPARK_FIRE_COUNT` tables in `render.c` (3 fires), 8-colour pair index, `mark_palette_colors` with the green ramp. `clang --analyze` on `app.c` and `palette.c`: 0 warnings. `test_palette` (204566 checks) and `test_app` (548) clean under ASan + UBSan. Hardening idea, not applied: `spark_pair()` does not check that `flame` is below `FLAME_COLOR_COUNT`; the app only produces valid values.
- **Perf (measured, `-O2`, 480×200 terminal = 47760 cells):** `palette_flame_at` + `palette_flame_color` cost 0.16 ms per frame at rest and 0.27 ms during a change, against a 16.7 ms frame. No change.
- **Dead:** nothing. No reference left to `copper_salt`, `tint`, `palette_flame_is_blue` or `palette_blue_*` in `src/`. The scan reports only the known leads (`render.c` without a test, `run_loop` 61 lines).
- **Tests:** green ramp, fallback, spark colours and the mix at the ends have direct tests. Gap: `render.c` has no test, so "every ramp colour is in the pair table" is checked only by the pty probe (no cell with pair 0, highest pair 248). **Harness fix:** `p08_last_ramp` had become ambiguous (2 matches, `ERROR pattern count 2`) because the green ramp has the same line; the pattern is now unique and the result is unchanged (survived, accepted). `p51` was used twice: the green one is now `p52_green_ramp_duplicate`. New mutants `p53`–`p56` (green fallback edge, green uses blue ramp, green spark life colour, green spark uses blue) and `a53_cycle_skips_green`: all killed. Run on the palette and app sections (`mutate_posix.py p a4 a5 h0`): survivors `p13`, `p48`, `h05` (all already accepted). 0 ERROR lines after the fix.
- **Not checked:** the full Windows mutation run with `cl`; the look of the colours (user's check, done).
- **Skill feedback:** the audit scan does not warn when a mutation pattern becomes ambiguous; the final "no ERROR lines" check found it.

### 2026-12-27 — Release 1.1.0 rebuilt after the audit

- **Request (user):** rebuild and prepare 1.1.0 after the audit.
- **Build:** clean `build/`, `make_release.py 1.1.0`: exit 0, CTest 10/10, 0 warnings from our code, `--help` ok, system libraries only. Zip `tmp/release/little_fire-1.1.0-macos-arm64.zip`, 3100 KiB, SHA-256 `f7dc5ece488825f543a97bc24cb9c57bb1f75b8e762875cd24352b0ee890e533`. This replaces the earlier 1.1.0 zip (`6729c18a…`): no `src/` file changed, only the zip timestamps (and so the hash) differ.
- **Check:** extracted binary runs in a pty; L, A, C, C shows the blue and green messages.
- **Left (user):** commit (`CHANGELOG.md`, `CMakeLists.txt`, `README.md`, `MEMORY.md`, `tests/mutation/mutate.py`), tag `1.1.0`, upload the macOS zip, build and upload the Windows zip. `build/` is back in Debug.

### 2026-12-27 — Pre-compaction checkpoint (28)

- **Request (user):** prepare the compression; the user finalises git and moves to Windows.
- **State:** HEAD `217b9b3 updated macos version` (the release files are committed), tag `1.0.0` only. Uncommitted: `MEMORY.md` only. macOS zip 1.1.0: `tmp/release/little_fire-1.1.0-macos-arm64.zip`, SHA-256 `f7dc5ece…0e533` (checked again). `build/` is in Debug. Consistency check: 0 ERR, 0 WARN.
- **Windows session:** rebuild the 1.1.0 zip from the committed tree; the Windows console check of the new messages and green flames was done by the user earlier; the full `cl` mutation run is optional.

### 2026-12-31 — Screen saver blocked while the program runs

- **Request (user):** block the screen saver while the app runs ("se l'applicazione è in esecuzione"); Windows keeps the monitor on; Linux not implemented.
- **Design:** new module `src/display_awake.c` + `src/include/display_awake.h` (lock `display_awake_t {handle, held}`, `display_awake_acquire/release/supported`). Backends by macro: Windows `SetThreadExecutionState`, macOS `IOPMAssertionCreateWithName(kIOPMAssertionTypeNoDisplaySleep)`, others no-op returning false. `main.c` acquires before `run_loop`, releases after it. A refusal is not fatal.
- **Build (macOS):** clean configure and Debug build, 0 warnings from our code; clang with the project's strict flags on `display_awake.c`: ok. CTest 11/11 (new `test_display_awake`, 16 checks).
- **Check (macOS, real run):** `pmset -g assertions` shows `NoDisplaySleepAssertion named: "little_fire: display kept on while the fire burns"` while the game runs in pty; none after `Q`.
- **Not done (Windows, next step for the user):** compile with `cl /W4 /WX` (the Windows backend has never been compiled); run `test_display_awake`; check in a real console that the screen saver does not start and that the monitor stays on (use a short idle timeout in the power plan); check that the release at exit works. Then the Windows 1.1.0 zip is a later step.
- **Open:** no CHANGELOG entry yet (no release planned); README not updated (only on request). Linux: no block, as decided.

### 2026-12-31 — Status bar auto-hide (5 s) and key I

- **Request (user):** the bar shows at start and hides after 5 s; `I` shows it for 5 s; `I` while shown does nothing.
- **Code:** `UI_STATUS_SECONDS 5.0` (config.h); `app_t.status_left` counts down in `app_update()` with the raw real delta (NaN ignored); `handle_status()` shows the bar only when hidden; `app_is_idle()` is false while the bar is shown, so frames keep running until it goes off. Help line: `I  show the status bar for 5 seconds`.
- **Tests:** `test_app` 565 checks (new: hides after 5 s, key ignored while shown, key shows for 5 s, fire kept). CTest 11/11, 0 warnings. Mutants `h11`, `h11b`, `h11c`, `h11d` (replace the old `h11`) and `i44`: all killed, 0 ERROR.
- **Open:** README row `I` still says "Show or hide the status bar" (README changes only on request). Visual check in the real console not done.

### 2026-12-31 — Code audit of the screen saver block and the status bar auto-hide

- **Scope:** uncommitted work (`display_awake.c/.h`, `main.c`, `app.c/.h`, `config.h`, `input.h`, `render.c`, `test_app.c`, `test_display_awake.c`, CMake). Four passes.
- **Bugs:** none in the code. Checked: infinite and NaN steps on `status_left`; the idle skip (`app_is_idle` false while the bar shows; the bar hides in the same frame it is redrawn); acquire/release order in `main.c` (the lock is released before the quit splash wait; a signal also reaches the release); Windows state is per thread and `main` is the thread that acquires and releases. Pty timing run (fire off): hide at 5.3 s, `I` at 8 s shows it, second `I` at 9 s ignored, hide at 13.0 s. `clang --analyze`: 0 warnings. The no-backend path (Linux) compiles with the strict flags and passes the test (`-U__APPLE__`).
- **Test gaps found and closed:** manual mutants of `display_awake.c` on the Mac showed that a second acquire (leaking one assertion) and a missing release were not detected. `test_display_awake` now checks the handle is unchanged on a second acquire and that the system really dropped the assertion (a second `IOPMAssertionRelease` fails; verified by a probe). 19 checks. Of 7 mutants 5 are killed; survivors accepted: `release_ignores_held` (releasing id 0 is harmless, equivalent) and `acquire_fail_held` (needs a failing system call). `display_awake.c` is not in the mutation harness (needs the frameworks).
- **Findings left to the user (design, not changed):** (1) messages ("Light the fire first", "The flames turn blue", "Sound muted"...) are drawn only in the status bar, so with the bar hidden (most of the time now) they are invisible; (2) with `--stats` the figures live in the bar, so they vanish after 5 s; (3) `display_awake_supported()` is used only by the tests (kept as documented API).
- **Not checked:** the Windows backend has not been compiled or run (user, on Windows).

### 2026-12-31 — Audit follow-up: messages show the bar, `--stats` pins it

- **User answers:** 1 A (a message brings the bar back for 5 s), 2 OK (`--stats` keeps the bar), 3 keep `display_awake_supported()`.
- **Code:** `show()` in `app.c` sets `status_visible` and restarts `status_left`; new field `app_t.status_pinned` (set by `main.c` from `--stats`; `app_update` does not count down while pinned).
- **Tests:** `test_app` 579 checks (new: message shows the bar and restarts the count; pinned bar; the idle test now waits for the bar to go off). CTest 11/11, 0 warnings, ruff clean. Mutants `h11e`, `h11f`, `h11g` added: all killed with `h11`–`h11d`; 0 ERROR.
- **Pty checks (not visual):** fire off, `A` at 7 s: message and bar come back, message ends at 9.5 s, bar at 12.0 s. With `--stats` the figures keep updating after 5 s; without it the output stops after the hide.
- **Still open:** Windows build and test of `display_awake` (user); README row `I` ("Show or hide the status bar") and CHANGELOG entry (no release planned); visual check of the bar in the real console.

### 2026-12-31 — Release 1.2.0 prepared (macOS)

- **Request (user):** prepare 1.2.0. Git had moved on: the user merged the Windows work (`81eb3a0 suspend screensaver and improve ui`, merge `8633e4d`), tag `1.1.0` exists, the code is committed.
- **Files:** `CMakeLists.txt` VERSION 1.2.0; `CHANGELOG.md` section `[1.2.0] - 2026-12-31` (Added: screen saver block; Changed: status bar 5 s, messages bring the bar back, `--stats` keeps it, help line); `README.md` (version, `I` row, screen saver note, `display_awake.c` in the tree, 11 CTest programs).
- **Build:** `make_release.py 1.2.0` from a clean `build/`: exit 0, CTest 11/11, 0 warnings from our code, `--help` ok, system libraries only. Zip SHA-256 `543a8543…d7f4e` (3100 KiB). Extracted binary: runs, assertion present while running and gone after `Q`. `build/` back in Debug.
- **Left (user):** commit, tag `1.2.0`, publish the macOS zip, build and publish the Windows zip.

### 2026-12-31 — Pre-compaction checkpoint (31)

- **Request (user):** update everything and prepare the compaction; the user updates git in the meantime. Windows work not started yet (answer to the question left open: the Windows build and test of `display_awake` are **not done**).
- **State:** version 1.2.0 prepared; macOS zip `tmp/release/little_fire-1.2.0-macos-arm64.zip`, SHA-256 `543a8543…d7f4e` (checked again); `build/` in Debug; consistency check 0 ERR, 0 WARN.
- **Open items:** Windows build, test and console checks of the screen saver block and the status bar (user); Windows zip 1.2.0; visual check of the status bar; README/CHANGELOG are up to date for 1.2.0; spark density undecided; Linux unverified.

### 2026-12-31 — 1.2.0 verified on the Mac by the user

- **Result (user):** the Mac tests are finished; everything works, the latest changes included (screen saver block, status bar 5 s, messages bring the bar back, `--stats`). This covers the visual check of the bar that was open.
- **Left:** Windows build, `test_display_awake`, console checks and the Windows zip (user); tag `1.2.0` and publication.

### 2026-12-31 — Windows check of 1.2.0 (screen saver block, status bar)

- **Request (user):** check the latest changes and run the tests; the user then tests locally.
- **Environment:** the shell is now MSYS2 (repository at `/d/_progetti/c/little_fire`). The `.venv` of little_fire was missing on this machine: created with `source py_env.sh init 3.12` (uv). The `cmake`/`ninja`/`python` on the PATH before `py_env.sh active` came from another project's `.venv`: after `active` they are the little_fire ones. `build/` had a CMake cache from the old path `c:/progetti/...`: removed and configured again (Debug).
- **Build:** `/W4 /WX` (27 compile units), 0 warnings. `display_awake.c` compiled by MSVC for the first time.
- **Tests:** CTest 11/11 (test_display_awake 16 checks, test_app, the rest). pytest 11 passed, ruff clean, `audit_scan.py --since 1.1.0`: only the known leads (`render.c` without a test, `run_loop` 61 lines).
- **Backend check:** `SetThreadExecutionState` return value (NULL = failure) confirmed in the Microsoft documentation. Release with `ES_CONTINUOUS` only.
- **Mutation (full run):** 281 killed, 26 survived, 0 `ERROR` lines. All 26 are in the accepted list. The status-bar and display mutants (h11 series) are killed.
- **Console check (not done, needs admin):** a window of `little_fire --no-audio` was left open (pid 13792, started in a new console, not redirected). `powercfg /requests` needs an elevated prompt; the user checks there that the DISPLAY request names little_fire, then presses `Q`.
- **Open for the user:** `powercfg /requests` check; status bar in the console (5 s at start, `I`, messages, `--stats`); Windows zip 1.2.0 (after the commit); tag `1.2.0`.

### 2026-12-31 — Windows zip 1.2.0 built

- **User:** the local tests are done: the screen saver stays off while the program runs and the status bar disappears after 5 s.
- **Source:** tag `1.2.0` on `e1570ec updated docs`; no code change since (checked with `git diff 1.2.0 HEAD`).
- **Build:** `make_release.py 1.2.0` (Release, tests on): exit 0, CTest 11/11, `--help` ok, 0 warnings in the log. Zip `tmp/release/little_fire-1.2.0-windows-x64.zip`, 3056 KiB, SHA-256 `ff1e8128…113abd`. The executable in the zip is identical to the one built.
- **Back to Debug:** `build/` configured as Debug; build 0 warnings.
- **Left (user):** publish the Windows zip 1.2.0 (and the macOS zip `1.2.0`, `543a8543…d7f4e`) on GitHub.

### 2026-12-31 — Pre-compaction checkpoint (33)

- **Request (user):** prepare the session compression.
- **State:** release 1.2.0 published on GitHub (user: "deploy effettuato su git"). HEAD `e1570ec updated docs`, tags `1.0.0`, `1.1.0`, `1.2.0`. Zips: Windows `tmp/release/little_fire-1.2.0-windows-x64.zip` (`ff1e8128…113abd`), macOS 1.2.0 `543a8543…d7f4e` (built on the Mac). User checked locally: screen saver suspended, status bar disappears.
- **Uncommitted:** `MEMORY.md` only (this checkpoint).
- **Consistency check:** 0 ERR, 0 WARN.
- **Agent:** nothing pending. In the next session check `git status`, `git log --oneline -3` and `git tag -l` first.

### 2026-12-31 — GitHub Pages: test pages

- **Request (user):** a small single-page site for GitHub Pages: what the project is, how to install it, the commands. Start with test pages, choose the direction later. Images from `assets/`.
- **Done:** two test pages in `tmp/site/` (git-ignored), same content, two themes. Screenshots `img_1..5.png` from `assets/` (red, blue, green, smoke, `--fast`); captions written from the images. Links and images checked (`src/check_links.py`, 0 missing). Rendered in Edge headless and looked at.
- **Pages docs (docs-mcp, github_pages):** publishing from a branch folder (`/docs` on the default branch) or a GitHub Actions workflow; relative paths work for a project site.
- **Facts used:** install steps from the release zips (Windows `.exe`; macOS `./little_fire`, `chmod +x` hint not yet checked on the Mac); build commands from AGENTS; keys and options from README.
- **Open (user):** choose the theme; choose the publishing method; confirm the macOS install steps on the Mac; add the screenshots to git if used.

### 2026-12-31 — GitHub Pages: console theme, images spread over the page

- **Request (user):** keep the console theme; spread the screenshots over the page; the user re-cropped the images in `assets/`.
- **Done:** one page `tmp/site/index.html` (the hearth theme removed). Images: hero = red (img_1); "What it is" = blue with status bar (img_2); command line = `--fast` (img_5); "Flame colours" = green (img_3); "Putting the fire out" = smoke (img_4). Screenshots checked in Edge headless (desktop and 600 px); links checked (0 missing).
- **Note:** a 420 px headless screenshot looked cut on the right; at 600 px the layout is correct (Edge's minimum window width).
- **Open (user):** publishing method (`docs/` on main, or a workflow); the captions and texts; add `assets/img_*.png` to git if the site uses them. Install steps for macOS still to check on the Mac.

### 2026-12-31 — GitHub Pages site in docs/

- **Request (user):** use `docs/` for the site (option A: publish from branch, folder `/docs`; no workflow).
- **Done:** `docs/index.html` (console theme), `docs/css/console.css`, `docs/img/img_1..5.png` (copies of the user's cropped `assets/img_*.png`). `AGENTS.md` structure lists `docs/`. The working copy in `tmp/site/` was removed (the source is now `docs/index.html` itself). Local links checked: 0 missing.
- **Not done (user):** commit; enable Pages in GitHub; check the published page. README and CHANGELOG not changed (rule 15: the README only on request).
- **Note:** the PNG files in `assets/` stay untracked; the site does not use them.

### 2026-12-31 — Pages workflow (GitHub Actions)

- **Request (user):** avoid the image copies; prepare an Actions workflow (the user is learning it).
- **Why a workflow:** publishing from a branch folder serves only that folder (`docs/`), so `assets/` could not be used. The workflow builds the site folder `_site/` from `docs/` and `assets/img_*.png`.
- **Files:** `.github/workflows/pages.yml` (two jobs: `build` = checkout, assemble, upload artifact; `deploy` = `actions/deploy-pages@v4`, needs `build`, permissions `pages: write` and `id-token: write`, environment `github-pages`). `docs/index.html` now uses `assets/img_N.png`; `docs/img/` removed. `AGENTS.md` structure lists `.github/`.
- **Checked locally:** the assemble commands run into `tmp/_site` (17 refs, 0 missing), screenshot in Edge ok. The YAML has not been parsed by a tool (no YAML library in `.venv`; adding one needs the user's OK). First real check: the first run on GitHub.
- **Caveats:** the workflow only sees committed files, so `assets/img_*.png` must be committed. Opening `docs/index.html` locally shows no images (`assets/` is outside `docs/`); preview with the copy in `tmp/_site`.

### 2026-12-31 — Pages workflow checked against the Actions docs (docs-mcp: github_actions, github_pages)

- **Request (user):** check the workflow against the Actions documentation loaded in docs-mcp; improve or change it.
- **Result:** aligned on: `concurrency` `pages` with `cancel-in-progress: false` (docs: group + cancel flag), `needs` between jobs, `pages: write` and `id-token: write` on `deploy`, `environment: github-pages` with `url` from the step id `deployment`, `actions/checkout@v6`, `actions/upload-pages-artifact@v4`, `actions/deploy-pages@v4`.
- **Changed:** added `actions/configure-pages@v5` in `build` before the upload (the Pages docs show it in the standard flow).
- **Not changed (choice for the user):** the docs recommend pinning actions to a commit SHA for stability; the workflow uses the major tags (`@v4`, `@v5`, `@v6`). Pinning needs the exact SHAs, which I have not verified.
- **Still open:** the first run on GitHub (not run yet); Settings > Pages > Source: GitHub Actions.

### 2026-12-31 — Pre-compaction checkpoint 38

- **Request (user):** prepare the compaction of the session.
- **State checked:** HEAD `8bdb1c0 deploy github website`, previous `3911b26` (Windows 1.2.0 package) and `e1570ec` (tag `1.2.0`). Working tree clean. The Pages files are committed (`.github/workflows/pages.yml`, `docs/`, `assets/img_1..5.png`).
- **Done in this session:** description and tags for the repository (in chat only); Pages checked against the docs-mcp Actions documentation: added `actions/configure-pages@v5`; `MEMORY.md` section 2 rewritten for the current state.
- **Open:** first run of the Pages workflow and Settings > Pages source; macOS install steps on the Mac; repository description and topics set by the user.

### 2026-12-31 — Condensing postponed

- **User:** everything is fine; `MEMORY.md` is not condensed for now, because a new iteration is planned. The agent asks for the iteration's description before designing or coding (rules 8 and 9).

### 2026-12-31 — Iteration 1.3 started: taller logs (graphics only)

- **Request (user):** logs taller, like the screenshot; the top edge uneven, not straight; no entry animation for now; the logs cover the bottom rows of the fire grid (option 1).
- **Done:** `palette_wood_rows()` (3 or 4 rows per column, Knuth hash, fixed); `draw_grid()` draws the band from the bottom, one row less when the bed strip is drawn; config `FIRE_WOOD_ROWS_MIN/MAX`; test `test_wood_rows_are_uneven`; mutant p57. Simulation and layout unchanged.
- **Checked:** build with 0 warnings (Debug, `/W4 /WX`), CTest 11/11, p57 killed, ruff clean.
- **Not checked:** the look in a real console (rule 19): the user checks it. The bed strip and the status bar toggle (`I`) need the same check.

### 2026-12-31 — Iteration 1.3 approved (taller logs)

- **User:** "ok procedi pure" after the request to check the look in a real console.
- **State:** code and tests as in the previous entry; the decision is in the table; section 2 updated. Nothing committed (the user commits). Version not changed (`CMakeLists.txt` stays 1.2.0).

### 2026-12-31 — Iteration 1.3, round 2: voluminous logs and licks

- **User:** logs as real logs, two or three side by side, 5 or 6 rows, the number of logs tied to consumption, and the flames of the base coming out between the logs.
- **Done:** `log_bed_part()` (two logs, crack, rounded corners, rim, body, shade; pure, in `src/log_bed.c`); `log_bed_licks()` (threshold window per cell, scaled by the log count); `palette_log_color()` (colours: rim 137, shade 233, body and crack as before); `draw_grid()` and `draw_bed_strip()` use them. Tests `test_log_bed` (new) and `test_log_colors`; mutants `l01`-`l07`, `p58`.
- **Measured** (real simulation, 40 s, 40 columns): log cells licked: 9% with one log, 18% with two, 22% with three; with three logs the top band row about 4%, the bottom row about 76%.
- **Mutation:** full run 290 killed, 26 survivors (all in the accepted list), no `ERROR`.
- **Not checked:** the look in a real console (rule 19); macOS spark levels with two more palette colours.

### 2026-12-31 — Iteration 1.3, round 3: one log with a jagged top

- **User:** the two logs are separated in the middle: make one log, jagged profile, right side higher than the left.
- **Done:** `log_bed_rows()` (height rises from 4 at the left edge to 6 at the right edge, jitter -1/0/+1 per column, fixed hash); `log_bed_part()` without crack (rim, body, shade, rounded corners kept); `LOG_PART_GAP` removed; `palette_wood_rows()` moved to `log_bed_rows()`; tests and mutants updated (`l08`-`l10` added; `l01` and `p57` removed as the code they targeted is gone).
- **Checked:** build 0 warnings (Debug), CTest 12/12, ruff clean, mutation 291 killed, 26 accepted survivors, 0 `ERROR`. Licks measured again (real simulation): about 10% of log cells with one log, 24% with three.
- **Not checked:** the look in a real console (rule 19).

### 2026-12-31 — Iteration 1.3, round 4: band 6-8 rows, base question

- **User:** raise the logs by a couple of pixel rows; and "la base facciamola partire dalla base" (ambiguous).
- **Done:** `FIRE_WOOD_ROWS_MIN` 4 to 6, `FIRE_WOOD_ROWS_MAX` 6 to 8. Build 0 warnings, CTest 12/12. Licks with the real simulation: about 18% of log cells with three logs, 7% with one.
- **Open:** the agent asked which reading is meant: A, the logs rest on the bottom edge of the terminal even with the status bar shown; B, the fire licks start from the bottom of the logs. Not changed yet.
- **Risk noted:** on the smallest terminal (24x10) the band of 8 rows takes most of the grid.
- **User (round 4):** reading A confirmed (logs reach the bottom edge with the status bar shown). Not implemented yet: the text style over the logs is a design choice (dark labels recommended vs. text on the wood).

### 2026-12-31 — Iteration 1.3, round 5: logs to the bottom edge, status as labels

- **User:** "A" (logs rest on the bottom edge even with the status bar shown), then "1" (labels only where the text is).
- **Done:** `draw_bed_strip()` on the last terminal row in both states, drawn before the status; `draw_status()` writes each text as a label (`draw_label()`, reverse video) on its own cells; `draw_grid()` and `band_part()` lost the `strip_drawn` parameter (the strip is always there, so the band has the same height in both states).
- **Deviation from the proposal:** the labels are reverse video, as today's bar: they look light on dark terminals. Dark labels with light text need a new colour pair; the pair budget on macOS is tight (8-bit pair field), so it is not done. Offer if wanted.
- **Checked:** build 0 warnings (Debug), CTest 12/12, ruff clean. Not checked: the look in a real console (rule 19).

### 2026-12-31 — Iteration 1.3, round 6: status bar kept

- **User:** keep the grey bar at the bottom, it is not a big problem: it disappears after five seconds.
- **Done:** status bar back to the full reverse row; the labels of round 5 withdrawn (`draw_label()` removed). The bed strip is still drawn on the last terminal row, under the bar, so the logs reach the bottom edge when the bar is hidden.
- **Checked:** build 0 warnings (Debug), CTest 12/12, ruff clean. Not checked: the look in a real console (rule 19).

### 2026-12-31 — Iteration 1.3, round 7: fire raised by four rows

- **User:** raise the whole fire by four rows, to show more of the hot part and more gradation toward the cold part.
- **Done:** `FIRE_VIEW_SHIFT_ROWS` 4 (config.h). `draw_grid()` samples simulation row y+4 for terminal row y; `draw_sparks()` draws each spark 4 rows higher; `draw_bed_strip()` has no heat (wood only). The logs stay where they were.
- **Consequence:** the top 4 simulation rows are not drawn; the licks start at the top of the logs (the bottom band rows have no heat now).
- **Checked:** build 0 warnings (Debug), CTest 12/12, ruff clean; licks with the real simulation (probe): 7% with one log, 16% with three. Not checked: the look in a real console (rule 19).

### 2026-12-31 — Iteration 1.3, round 8: fire back on the base, logs more 3D

- **User:** "il fuoco deve partire sempre dalla base" (the raised fire looked suspended); the log looks fake, make it more natural, almost 3D.
- **Done:** `FIRE_VIEW_SHIFT_ROWS` and its code removed (grid, sparks, strip). `log_bed_part()` is now wood or none (rounded ends, top and bottom); `log_bed_light()` gives 0-5 per cell: lit top (200 + 800 by height), ends darker, +8 per heat unit, fixed bark grain (+-60). `palette_log_color(level, ...)`: colours 233, 52, 88, 94, 130, 137 (charred unchanged). Renderer: `band_cell()` and `cell_color()` use the light level.
- **Checked:** build 0 warnings (Debug), CTest 12/12, ruff clean; a text preview of the light levels looks like a rounded log with a lit top; mutation 292 killed, 26 accepted survivors, 0 errors. Not checked: the look in a real console (rule 19).

### 2026-12-31 — Iteration 1.3, round 9: charred tongues, flames 2 rows higher

- **User:** "molto meglio"; the black lines of burning wood must rise curved, not straight; raise the flames a couple of pixel rows, still from the base.
- **Done:** `log_bed_burnt()` (charred tongues from the bottom, fixed curve of eight columns plus one row of hash jitter; bottom row always burnt, top never); charred colour only where the column is charred and the cell is in a tongue. `FIRE_FLAME_RISE_ROWS` 2 with `fire_sim_view_source_row()` and `fire_sim_view_display_row()` (view mapping only: the base row stays, the top rows of the simulation are cut off; sparks mapped too).
- **Checked:** build 0 warnings (Debug), CTest 12/12 (new checks in test_log_bed and test_fire_sim), ruff clean; text preview of the tongues looks like rising curved flames; mutation 294 killed, 26 accepted survivors, 0 errors. Not checked: the look in a real console (rule 19).
- **Note:** "linee nere" was read as the charred parts of the burning wood; if the user meant something else (for example the cracks between logs), ask.

### 2026-12-31 — Iteration 1.3, round 10: fire enlarged

- **User:** "ingrandiamo il fuoco"; keep single pixels (no blocks); options 1 (wider) and 2 (taller) as proposed.
- **Done:** `FIRE_BED_WIDTH_RATIO` 0.5 to 0.65; `FIRE_FLAME_RISE_ROWS` 2 to 4. The logs widen with the bed (same span). Tests: the band table in `test_bed_band_size_and_symmetry` now for 0.65; the view test accepts a cut of up to rise + 1 rows.
- **Test threshold changed (documented):** `test_flame_is_centred` ratio 10 (was 20). Measured with the same setup: centre average about 23 in both versions; edge average from 0.1 to 1.2 with the wider bed; the ratio is about 20 now (about 245 before). Ten keeps a margin and still shows a tongue.
- **Checked:** build 0 warnings (Debug), CTest 12/12, ruff clean; mutation 294 killed, 26 accepted survivors, 0 errors (mutant `c09_bed_ratio` updated to 0.65). Not checked: the look in a real console (rule 19).

### 2026-12-31 — Audit of iteration 1.3 (code-audit, bugs, perf, dead, tests)

- **Scope:** uncommitted changes (11 files): `fire_sim.c/.h`, `config.h`, `log_bed.c/.h`, `palette.c/.h`, `render.c`, `test_fire_sim.c`, `test_log_bed.c`, `test_palette.c`.
- **Tools:** `audit_scan.py` (0 unused, 0 test-only; only the known `render.c` lead), `/analyze /W4 /WX` on `log_bed.c`, `palette.c`, `fire_sim.c`, `render.c`: clean; ASan on `test_log_bed`, `test_palette`, `test_fire_sim`: clean.
- **Perf (measured, -O2):** the per-cell colour decision of `draw_grid` costs 0.31 ms per frame at 480x200 (47760 cells; 0.007 ms at 40x23), against a 16.7 ms frame and the 0.16 ms of the flame palette. Not a finding.
- **Findings, applied without asking:** stale comment in `config.h` (the strip is always drawn); `_Static_assert` on the band height (`FIRE_WOOD_ROWS_MAX < UI_MIN_LINES`) and the lick window; tests for four gaps found by new mutants: end-column dimming (`l15`), view rows above the cut and the clamp of `fire_sim_view_source_row` (`f131`, `f132`), level clamp of `palette_log_color` (`p59`).
- **Findings, open for the user:**
  - B1 (measured): the new log colours add 2 colour pairs (75 to 77); on macOS (255 pairs) the spark levels go from 20 to 19. Dropping the unused wood shade 58 gives 76 pairs: still 19. 20 needs 5 light levels (or shared colours). Probably invisible; user's call.
  - B2 (view, likely, low): with the 4-row stretch, about half of the spark rows are drawn on a display row whose own cell belongs to a neighbour simulation row; the spark background uses the heat of the spark row (1-2 heat units off). Fix: take the heat from `fire_sim_view_source_row(shown)`.
  - B3 (design): with 3 logs on a terminal of 24 lines or less the flame already touches the top of the simulation; the stretch cuts the top 4 rows, which are the cold tip (the part the user wanted to show more). With 1 log it works. Rows 3 of 9 are cut on the smallest grid. Option: rise proportional to the height (about 10-15%), or 2 rows.
  - B4 (layout): on 24x10 the log band is 6-8 of 10 rows (60-80%). Option: cap the band by the height.
  - D1: `palette_wood_color()` and `wood_256` are no longer used to draw; only to mark a colour pair (58 is unused) and by their test and mutants `p06`, `p11`, `p14`. Public API: removal needs the user's OK.
  - T1: `band_cell()`/`cell_color()` (the composition of the log functions in `render.c`) have no direct test; moving `band_cell` into `log_bed.c` would make it testable (refactor, to ask).
  - Dead branch (kept, defensive): `if (value < 0)` in `log_bed_light` cannot be reached with the present constants (minimum 60).
- **Proposals (not done):** wood: columns that shrink gradually while charring (today the column goes from tongue to gone in one frame, 6-8 cells), grain as streaks along the log, an ember glow next to the flames using already used colours (no new pairs); fire: vertical blend in the stretched view (4 display rows are duplicates), proportional rise.
- **Verified after the fixes:** build 0 warnings, CTest 12/12, ruff clean, mutation 301 killed, 26 accepted survivors, 0 errors. Probes removed from `tmp/`.
- **Skill feedback:** the scan does not see a static function used only to mark a resource (here `palette_wood_color`), nor a composition that lives in an untested file; a perf probe for the render decision is worth keeping as a snippet.

### 2026-12-31 — Audit follow-up: everything applied (user: "procedi con tutte le modifiche")

- **Done, in the order given:** (1) B2: the spark background uses the heat of the cell it covers (`fire_sim_view_heat`). (2) B3: `FIRE_FLAME_RISE_PERCENT` 12 and `FIRE_FLAME_RISE_MAX_ROWS` 4 replace the fixed 4 rows; the stretched view blends the two simulation rows around each display row, so no row is repeated (`fire_sim_view_rise`, `fire_sim_view_heat`; `fire_sim_view_source_row` removed). (3) The log lowers as the wood burns: `fire_sim_wood_permille` (1000 full, falling to 0 over the charred band) and `log_bed_cell`. (4) Bark streaks along the log (`FIRE_LOG_GRAIN_*`). (5) Embers: `log_bed_glow`, `palette_ember_color` (colours 124 and 166, both already used by the flames: no new pair). (6) B4: the band is at most `FIRE_WOOD_MAX_SHARE_PERCENT` 40 of the terminal rows (floor 3). (7) D1: `palette_wood_color` and its test and mutants removed. (8) T1: the band logic is in `log_bed_cell` and `log_bed_in_band` (pure, tested); `render.c` keeps a thin wrapper. (9) B1: nothing changed; the pair count is 76 (macOS spark levels 19; was 20 before 1.3).
- **Tuning from measurements:** embers with margin 4 covered about 30% of the wood cells dim plus 11-16% bright (too much of the log); margin 2 gives about 11% dim plus 11-16% bright. Licked cells 12% (one log) to 26% (three).
- **Checked:** build 0 warnings, CTest 12/12, ruff and pytest clean, `/analyze` on `log_bed.c`, `palette.c`, `fire_sim.c`, `render.c` clean, ASan on the three touched tests clean; mutation 310 killed, 27 survivors: the 26 accepted and `f137_permille_full_late` (equivalent: it changes `>=` to `>` on an exact double equality). Mutants added: `l17`-`l23`, `f133`-`f137`, `p60`; updated `l04`, `l05`, `w03`, `f130`, `f132`; removed `p06`, `p11`, `p14`.
- **Test-only API kept:** `fire_sim_display_heat` (time blend of one cell; the renderer now uses `fire_sim_view_heat`) and `fire_sim_wood_at` (the reference definition of the wood states, compared with `fire_sim_wood_permille` in the tests).
- **Not checked:** the look in a real console (rule 19); macOS (colour pairs 76, spark levels 19).

### 2026-12-31 — Version 1.3.0 prepared

- **Request (user):** "tutto bene. prepariamo la ver. 1.3.0".
- **Done:** `CMakeLists.txt` 1.3.0; `CHANGELOG.md` entry `[1.3.0] - 2026-12-31` (the log, the burning wood, fire and wood, flames, sparks, macOS note); `README.md` status line and the architecture list (`log_bed.c`, palette comment) because the architecture changed; `docs/index.html` version and zip names; Windows zip built with `make_release.py 1.3.0` (Release, tests 12/12, 0 warnings, same exe as the build); `build/` back to Debug (0 warnings, CTest 12/12).
- **Not done (user):** commit, tag, macOS zip, upload. The site screenshots (`assets/img_*.png`) still show the old logs.

### 2026-12-31 — Pre-compaction checkpoint 39

- **Request (user):** prepare the compaction; meanwhile the user updates and publishes git.
- **State checked:** HEAD `caa28c9 upgraded wood and fire` (17 files: iteration 1.3, the 1.3.0 preparation, MEMORY.md); tags `1.0.0`, `1.1.0`, `1.2.0`; tag `1.3.0` not yet created; working tree clean except the submodule line-ending differences.
- **Open:** tag `1.3.0`, macOS zip and its check, upload of the zips, optional new site screenshots (`assets/img_*.png` show the old logs), `MEMORY.md` condensing (85 KB, user said not now), console feedback on embers, bark and flame rise (tuning constants `FIRE_LOG_GLOW_MARGIN`, `FIRE_LOG_GRAIN_*`, `FIRE_FLAME_RISE_PERCENT`).

### 2026-12-31 — `py_env.sh` check and fixes

- **Request (user):** check `py_env.sh`, then fix it. The user had removed `.git` temporarily because of a configuration error (not restored when this was written).
- **Bugs found (tested in bash 5.3 and zsh on a copy with a fake `.env` in `tmp/`):** (1) when sourced, a failed activation or init printed the error but the script went on, loaded `.env` and ended with status 0, so `source py_env.sh active && cmd` did not stop; (2) `_py_return` decided "sourced or executed" with `(return 0)` inside a function, which always succeeds, so an executed script never exited with status 1; (3) `PATH` from `.env` was prepended again at every `source`; (4) an empty `SCRIPT_DIR` could lead `init` to `rm -rf /.venv`; (5) possible mismatch between `VIRTUAL_ENV` and `VENV_DIR` (different path forms), so `init` might not deactivate; theoretical here: the user works from `/home/goldfix/progetti/c/little_fire`, a link to `/d/_progetti/c/little_fire`, and all the variables start from that path (checked).
- **Fix:** `_SOURCED` is computed once at the top level; every failing branch uses `{ _stop; return $? 2>/dev/null || true; }`; `PATH` entries are added only if missing; `SCRIPT_DIR` is checked; `init` deactivates any active environment (cheap safeguard for point 5); executing the script instead of sourcing it prints a warning. Original copy kept in `tmp/py_env.sh.orig`. The path `/home/goldfix/progetti/c/little_fire/.venv/Scripts` seen in `PATH` is correct (link to the repo folder). The loader of `.env` was already correct (CRLF, quotes, `export`, invalid names, `INCLUDE`/`LIB` outside Windows) and is unchanged.
- **Checked:** sourced and executed, in bash and zsh: OK path, missing `.venv`, no argument, unknown action, `uv` missing, `&&` chain, double `source`; the real repo (`source py_env.sh active`, Python 3.12.10). `init` with a working `uv` was not run (it would delete `.venv`).

### 2026-12-31 — Pre-compaction checkpoint 40

- **State:** code and tests unchanged since `caa28c9` (build 0 warnings, CTest 12/12 at the 1.3.0 package). `py_env.sh` fixed and tested (bash and zsh). `.git` removed temporarily by the user (configuration error): do not run git commands that need it until it is back; first step of the next session: `git status`, `git log --oneline -3`, `git tag -l`.
- **Work folder:** the user works in `/home/goldfix/progetti/c/little_fire`, a link to `/d/_progetti/c/little_fire`; both paths are the same repository.
- **Open:** tag `1.3.0`, macOS zip, upload, new site screenshots, `MEMORY.md` condensing (about 90 KB, user decision: not now).
- **Also missing now:** `source_app/` is empty (the three submodules `PDCursesMod`, `miniaudio`, `ncurses` are not checked out), so the project does not build until the user restores `.git` and runs `git submodule update --init`. Not touched by the agent (rule 4).

### 2027-01-01 — Version 1.3.0 rebuilt after the repository was recreated

- **Request (user):** rebuild 1.3.0 to verify that everything is in order; then publish again.
- **State found:** the repository was recreated. `git status` clean; history `fba8ba5 Initial commit`, `d8cef6c init repo`, `6e14acb init sub modules` (the last one adds the three sub-modules as links); no tags; remote `origin` = `git@github.com:goldfix/little_fire.git`; branch `main`. Sub-modules at `6a51cb8e` (PDCursesMod), `877ea4a7` (miniaudio), `b5aed32d` (ncurses v6.6), all clean.
- **Build problem:** `make_release.py` stopped with "cl not found": the PATH of this session no longer had the MSVC `bin/Hostx64/x64` folder (the old session had it). `.env` has no PATH entry and was not changed; the release was run with that folder added to PATH for the session only. The user may want to fix the environment that launches the shell.
- **Result:** Release build 0 warnings; CTest 12/12; `--help` ok; zip SHA-256 `6b51f0b2…79ac` (see section 2). `build/` is now in Release (it was Debug before).
- **Not done (user):** commit, tag, upload, recreate old tags. The agent did not commit or tag.

### 2027-01-01 — `MSVC_BIN_PATHS` used by `py_env.sh`

- **Request (user):** "avevamo preparato la direttiva: MSVC_BIN_PATHS". The variable is in `.env` (folders of the MSVC tools, `d:/...`, separated by `;`), but no file of the project read it: `py_env.sh` only exported it.
- **Done:** `py_env.sh` adds the folders in front of `PATH` (Windows only, each once, `d:/` turned into `/d/`, spaces kept). The user's `.env` is not changed. Original in `tmp/py_env.sh.before_msvc`.
- **Checked:** a copy with a synthetic `.env` (same format, duplicate, trailing slash, backslash): bash and zsh OK, second `source` does not grow `PATH`, fake `uname` Linux: no change. Real `.env`: `source py_env.sh active` finds `cl` (banner printed). The full release was not run again with this change.

### 2027-01-01 — Pre-compaction checkpoint 43

- **Request (user):** prepare the compaction (after the 1.3.0 rebuild and the `MSVC_BIN_PATHS` change).
- **State:** `git status`: `py_env.sh`, `AGENTS.md` and `MEMORY.md` modified, nothing else. Tag `1.3.0` not created; zips: Windows 1.3.0 rebuilt (SHA in section 2), macOS 1.3.0 still to build on the Mac.
- **Checked by the agent in this session:** the release script needs `cl` in `PATH`; the tool shell of this session does not have it; `.env` `MSVC_BIN_PATHS` now feeds `PATH` through `py_env.sh` (tested in a copy and with the real `.env`).
- **Open (user):** commit `py_env.sh`, `AGENTS.md` and `MEMORY.md`; tag `1.3.0`; upload the zips; macOS zip; optional recreation of the old tags; `MEMORY.md` condensing (92 KiB, decided by the user later, not now).
- **Notes:** the consistency check warns that `py_env.sh` changed "after the checkpoint" because it compares dates by day: the change is listed under "Uncommitted changes", so the warning is expected.

### 2027-01-01 — 1.3.0 verified on the Mac again (the entry was lost in the pull)

- **Request (user):** repeat on the Mac the verification and build of 1.3.0 that was done on Windows, then publish.
- **Result:** `make_release.py 1.3.0` from a clean `build/` (Release): 0 warnings, CTest 12/12, `--help` ok, system libraries only. Zip `tmp/release/little_fire-1.3.0-macos-arm64.zip`, SHA-256 `83d3c225…91b0a3`. `build/` back to Debug: 0 warnings, CTest 12/12, ruff clean, pytest 11/11. `docs/index.html` names both 1.3.0 zips.
- **Checks:** the zip extracted and run in a pty (`TERM=xterm-256color`, `--no-audio`): screen saver assertion present while running, gone after `Q`; alternate screen entered and left. Spark levels measured with a probe (`render_init` on 256 colours, `COLOR_PAIRS` 256): 19, as the CHANGELOG says. The probe was deleted.
- **Trap found:** the first build of this session was blocked by the command allow-list (a pipe chain in one bash call). Plain commands went through.
- **Lost by the pull:** the checkpoint 42 text (the verification above, written in this session) was not in the repository after the pull of the Windows side (the Windows `MEMORY.md` replaced it). This entry and section 2 restore the facts. Rule for the next sessions: after a `git pull`, check that the last log entries are still there.

### 2027-01-01 — Pre-compaction checkpoint 44

- **Request (user):** prepare the compaction after the pull of the Windows version (`3addb7e`).
- **Checked:** the pull brought `AGENTS.md` (the `MSVC_BIN_PATHS` note for `cl`), `py_env.sh` (the folders of `MSVC_BIN_PATHS` go to `PATH`) and the Windows `MEMORY.md`. Tree clean at the start; now only `MEMORY.md` is modified by this checkpoint.
- **Consistency:** `check_consistency.py` run after the update (see the result reported in the session).

### 2027-01-01 — 1.3.0 published

- **State (user):** git updated (HEAD `8ff22ad updated macos version`), tag `1.3.0` created, deploy done for Windows and macOS, tests on the Mac concluded locally: all ok.
- **Agent check:** working tree clean at the start of this entry; tag `1.3.0` present.

### 2027-01-01 — Line endings switched to LF

- **User:** converted all files to Unix EOL. `git ls-files --eol` now shows `i/lf w/lf` for every text file; `git status` is clean; `.gitattributes` (`* text=auto eol=lf`) is unchanged since `d8cef6c`.
- **Agent:** checked only (read-only). Files patched earlier with CRLF checks are LF now; the trap about CRLF in section 2 is replaced.
