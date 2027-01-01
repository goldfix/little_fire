# AGENTS.md — Agent Guidelines

Rules the agent must follow at all times in this repository. Rules are numbered: do not renumber them, other documents cite them.

## 1. Project

Repository and project: **little_fire**. The C executable is also named `little_fire`. It is a terminal fire simulator written in pure C11, using PDCursesMod on Windows and ncurses on Linux/macOS.

Requirements live in `MEMORY.md` (section 1, *Description and requirements*, and the *Decisions* table) and in `src/include/config.h`. The first specification (`console_fire`, `include/`) is no longer kept: its names are superseded by `little_fire` and `src/include/` (see MEMORY.md, decisions). The specification of an iteration (for example the blow feature) may be placed in `tmp/` while it is implemented; the user deletes it when the iteration is done, so never cite it as a permanent source. If a requirement is missing or ambiguous, ask before implementing.

## Stack

- **C11**, pure (`-std=c11`, no GNU or MSVC extensions).
- **Compilers:** Windows: MSVC (`cl`), the only compiler on the development machine (gcc, clang and make are not installed there). macOS: AppleClang (`/usr/bin/clang`).
- **Build:** CMake and Ninja, both in `.venv`.
- **Curses:** PDCursesMod on Windows, built by our CMake from `source_app/PDCursesMod` (`vt` backend) with the patched copy `src/vendor/pdcursesmod/pdcscrn.c`. ncurses 6.6 from `source_app/ncurses` on Linux and macOS, built by our CMake inside `build/` (`ExternalProject`, narrow library `--disable-widec`, only `install.libs` into `build/ncurses-install`; no terminfo data is installed, the system terminfo directories are compiled in). Clone with `git submodule update --init`. Rule: every library used by the build comes from `source_app/` (the exception is the vendored copy in `src/vendor/`).
- **C tests:** plain C executables with a counting `CHECK` macro (it keeps running in Release builds, where `assert` is disabled), run by CTest.
- **Audio:** miniaudio 0.11.26 from `source_app/miniaudio` (FLAC files only). The eight sounds in `assets/` are embedded in the executable at build time by `tools/bin2c.c`.
- **Python** (support only: scripts and auxiliary tests): Python 3.12 in `.venv`, managed with uv. Dependencies in `pyproject.toml`: python-dotenv, ruff, pytest, pytest-asyncio, pytest-xdist, cmake, ninja. Ruff configured in `ruff.toml`.

## Structure

```text
little_fire/
├── .agents/          # agent skills (not product code)
├── .env              # local variables and secrets, never versioned
├── .gitattributes    # line-ending rules (LF everywhere)
├── .github/          # GitHub Actions: workflows/pages.yml publishes the site (docs/ + assets/ images)
├── .gitignore        # ignore rules
├── .gitmodules       # submodule list
├── .venv/            # Python environment (uv), not versioned
├── assets/           # sound files, compiled into the executable at build time
├── build/            # CMake build directory (CMakeCache), not versioned
├── docs/             # GitHub Pages site: one page (index.html), published by the Pages workflow
├── scripts/          # build and support scripts
├── source_app/       # third-party libraries (submodules): read-only
├── src/              # C source code of the project
├── tests/            # project tests (versioned); mutation/ (mutation harness), manual/ (console probes, not in CTest)
├── tools/            # build-time helpers (bin2c: turns the sound files into C arrays)
├── tmp/              # local temporary files, not versioned
├── AGENTS.md         # rules for the agent
├── CHANGELOG.md      # project changelog
├── CMakeLists.txt    # build definition (CMake)
├── MEMORY.md         # long-term project memory
├── README.md         # user documentation (last step)
├── py_env.sh         # helper to create and activate .venv
├── pyproject.toml    # Python dependencies
└── ruff.toml         # ruff configuration
```

Headers live in `src/include/`. Third-party code copied into the repository lives in `src/vendor/`, and its origin and local changes are documented in the file header.

## Skills

| Skill | When to use it |
| :--- | :--- |
| **docs-mcp** | Before writing code that uses library, C, compiler or CMake APIs: check the documentation through the MCP server. |
| **memory-updater** | After relevant changes and, MANDATORY, before compacting the session (pre-compaction checkpoint). |
| **code-audit** | When the user asks to review the code for bugs, optimizations, dead code or test quality, on the whole project or only on recent work. Starts with `scripts/audit_scan.py`. |
| **kroki-diagrams** | Diagrams for documentation. Not integrated into the application. |
| **release-package** | Release package for Windows or macOS: versioned zip, Release build, optional tests, copy to `tmp/release`. Only when the user asks for a release. |

## Commands

```bash
# Windows from Git Bash: activate the environment (.env provides the MSVC LIB, INCLUDE and MSVC_BIN_PATHS: the folders of cl, added to PATH)
source py_env.sh active

# Configure and build (CMake + Ninja)
cmake -S . -B build -G Ninja
cmake --build build

# Run the smoke version (Windows; use a real console)
build\little_fire.exe

# C tests
ctest --test-dir build --output-on-failure

# Release package (version must match CMakeLists.txt; add --skip-tests to skip CTest)
python -B .agents/skills/release-package/scripts/make_release.py <version>

# Mutation check (optional; after changing src/*.c; MSVC environment loaded; check the output for ERROR lines)
python -B tests/mutation/mutate.py [id-prefix ...]

# Static analysis with MSVC (from Git Bash, after py_env.sh active; also set MSYS_NO_PATHCONV=1)
cl /nologo /analyze /W4 /WX /c /Isrc/include /Fotmp/ src/fire_sim.c src/platform.c

# Memory and documentation consistency (run before a pre-compaction checkpoint)
python -B .agents/skills/memory-updater/scripts/check_consistency.py

# Python (without creating __pycache__)
python -B -m pytest tests
ruff check

# On macOS write python3 -B wherever this file says python -B.
```

## Rules

1. **Language:** talk with the user in Italian. All project files (AGENTS.md, MEMORY.md, README.md, code comments, Doxygen) are in English.
2. **Temporary files in `tmp/`:** build trials, Python scripts, trial tests and intermediate output go in `tmp/`. Never in the root, `src/` or `tests/`.
3. **One build directory:** the build directory is `build/`. Do not create other build directories in the repository.
4. **`source_app/` is read-only:** do not modify files in the submodules. Patches to external libraries must be proposed and approved first. Exception: the vendored copy in `src/vendor/` (approved by the user, see MEMORY.md).
5. **No commits by the agent:** do not run `git commit`, `git push`, `git tag` or rewrite history. The agent prepares changes; the user commits.
6. **Secrets:** do not read `.env`, `key.json` or similar into output, do not copy their values into documents.
7. **Docs before code:** for library, C standard, compiler and CMake APIs, check docs-mcp (via `codemode`). Do not invent APIs: if the documentation does not confirm, say so.
8. **Doubts:** if a requirement is ambiguous or a decision is missing, ask the user before implementing.
9. **Requirement fidelity:** deviations from the requirements recorded in MEMORY.md need user approval and are recorded in its Decisions table.
10. **Layer separation and portability:** simulation logic (`fire_sim`) has no curses and no OS dependency, and is unit-testable. Platform code stays in the platform, input and render modules, guarded by `#ifdef _WIN32` or the matching macOS/Linux macros. The curses header is selected only in `src/include/curses_compat.h`. Windows is the first target, but the code must also compile on Linux and macOS with ncurses.
11. **C code:**
    - Zero warnings. GCC/Clang: `-Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes`. MSVC: `/W4 /WX`.
    - Check the return value of `malloc`, `calloc` and `realloc`, and check overflow before computing `width * height`.
    - Use `size_t` for sizes and indices. `strcpy`, `sprintf` and `rand()` are forbidden: use the xorshift32 PRNG, injectable for tests.
    - Doxygen comments in English on public headers.
12. **Tests:** every new logic has tests in `tests/`, runnable with CTest. A task is not finished without passing tests. Trial tests go in `tmp/`.
13. **Python:** always use the `.venv` interpreter with `python -B`. For new Python libraries, ask the user, who adds them with uv.
14. **Targeted edits:** use `edit` for targeted changes; `write` only for new files or full rewrites. Do not touch files that were not requested.
15. **README:** `README.md` is written in English. It is created or updated only when the user asks (done for 1.0.0).
16. **Memory:** after every relevant task update `MEMORY.md` with the memory-updater skill. The checkpoint before session compaction is mandatory.
17. **Git ignore:** `tmp/`, `build/` and `.venv/` are not versioned. `MEMORY.md` is versioned. Do not change `.gitignore` without asking.
18. **Third-party code:** `src/vendor/` and `source_app/` are compiled with relaxed warnings (MSVC `/W3`, GCC/Clang `-Wall`), never with `/WX` or `-Werror`. Every local change is marked `LITTLE_FIRE PATCH` and documented in the file header.
19. **Console behaviour:** test curses programs in a real console (Windows Terminal, cmd). Never redirect or pipe their stdout when checking console behaviour: PDCursesMod chooses its color mode from the console handle, so a redirected run gives wrong results (for example 16 colors).
20. **Milestones:** the user validates each milestone in the real terminal. Ask for confirmation before starting the next roadmap step.

