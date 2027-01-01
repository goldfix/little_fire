---
name: code-audit
description: Reviews the C code and tests of this project for bugs, optimization opportunities, dead or no-longer-useful code, and test quality (missing, weak or obsolete tests). Works on the whole project, on chosen files, or only on recent work (uncommitted changes, last commits). Use it when the user asks to review, audit, clean up, hunt for bugs, optimize, or check the tests, in any combination, before a milestone or after a group of iterations.
---

# Code Audit

Four independent passes over a **scope**. The user picks the passes and the scope; the skill gathers
mechanical facts with a script, then the agent reads the code and judges. Nothing is changed before
the findings are reported, except the safe fixes listed in step 5.

| Pass | Question | Output |
|---|---|---|
| **bugs** | Does the code do something wrong or fragile? | Confirmed / likely / suspect findings, each with evidence |
| **perf** | Is something slow where it matters? | Measurements, then changes that earn their cost |
| **dead** | Is there code, data or API that nothing needs? | Removal list with the reason each item is safe |
| **tests** | Do the tests protect the behaviour, and only that? | Tests to add, strengthen or delete |

Requirements: Python 3.11+, standard library only; git (for the recent-work scopes). The scan script
knows C projects with `src/`, `src/include/`, `tests/` (see `AGENTS.md`); the checklists below mention
this project's traps and are the part to adapt when the skill is reused elsewhere.

## 1. Understand the request

Pick passes and scope from the user's words. Say your reading in one line, then go on; ask only if a wrong
guess would cost real work.

| The user says | Passes | Scope |
|---|---|---|
| "review / audit the code" (nothing else) | all four | whole project |
| "look for bugs", "check for errors" | bugs | as stated |
| "optimize", "is it fast enough" | perf | as stated |
| "clean up", "remove what we don't use" | dead | as stated |
| "review the tests", "are the tests enough" | tests | as stated |
| "the last iterations / the new work / what I just did" | as stated, else all four | uncommitted changes plus the last commit (`--last 1`); if the user names a commit or tag, `--since REF` |
| a file, module or directory | as stated, else all four | `--paths` |

The scope limits what you **report on**. You still read the callers, the callees and the tests of every
file in scope, because a bug or a dead symbol is decided by its neighbours.

## 2. Collect facts

From the repository root:

```bash
python -B .agents/skills/code-audit/scripts/audit_scan.py [--all | --last N | --since REF | --paths P...]
```

No option means the uncommitted changes. Add `--json` to process the output. The script prints:

- **Unused symbols** (functions, macros, enum constants, struct fields with no reference anywhere).
- **Test-only symbols** (used by tests, never by the program).
- **Public functions without a direct test.**
- **Modules without a test file**, and per-file leads: forbidden calls (`strcpy`, `sprintf`, `rand`, ...),
  allocations without a visible `NULL` check, functions over 60 lines, `TODO`/`FIXME`, commented-out code,
  tests that are never called, tests without `CHECK`, test files missing from `CMakeLists.txt`.

These are **leads, not verdicts**. The heuristics ignore preprocessor conditions, field names shared by
different structs (a shared name hides an unused field), and indirect use. Always open the code.
`src/vendor/`, `source_app/`, `tests/manual/` and `tests/mutation/` are not scanned (third-party code and
tools; rule 18 of `AGENTS.md`). Then read the files in scope and, for recent work, `git diff`.

## 3. The passes

### bugs

Read every function in scope asking what input breaks it. Checklist for this project:

- **Sizes and arithmetic:** `size_t` against `int`/`uint32_t` mixes, subtraction that can wrap, `width * height`
  checked before use, `% 0`, division by zero, float-to-int casts of negative or huge values, NaN and
  infinities from `double` inputs.
- **Bounds:** off-by-one at the first and last row and column, ring buffers (start, count, wrap), loops that
  read `y - 1` or `x + 1` at the edge, grids as small as the minimum (12×9) and as large as 480×200.
- **Lifetime:** every `malloc`/`realloc` result checked, `realloc` keeping the old pointer on failure, no
  double free, structures zeroed after `destroy`, init functions that leave a usable object on failure.
- **State machines:** every state × every input (add log, ignite, extinguish, resize, time scale), timers that
  carry over, transitions that skip a cleanup, states that can never end.
- **Randomness:** xorshift32 state never 0, the same generator not shared by accident, anything that makes a
  test non-deterministic.
- **Platform layer:** `chtype` is 64 bit (storing it in an `int` loses the colour pair), curses calls that
  can return `ERR`, code that works only on one OS without `#ifdef`, a header included in the wrong order.
- **Layer rules (rule 10):** `fire_sim` and `spark` have no curses and no OS calls; the curses header comes
  only from `curses_compat.h`.
- **Rules of rule 11:** forbidden functions, `/W4 /WX` clean.
- **Unbounded input:** every public function that takes a number from outside (time step, size, count): what
  happens with 0, a huge value, infinity, NaN? Look especially for loops whose iteration count depends on the
  argument (a `while (timer <= 0)` that subtracts a fixed amount never ends for `inf`). Reproduce with a probe
  and `timeout`; a hang shows as exit code 124.
- **Documentation against code:** every claim in a header comment ("NULL is ignored", "removes every spark")
  is a small contract. Check each one against the code and against a test.

Run the compiler and the analyzers on the files in scope (commands in `AGENTS.md`: `/W4 /WX`, `/analyze`,
AddressSanitizer on the test programs). A tool report is evidence; a hunch is not.

**Evidence rule.** A finding is *confirmed* only if you reproduced it (a tiny program or test in `tmp/`) or
can show the exact lines and an input that triggers it. Otherwise it is *likely* or *suspect* and says so.
Do not invent bugs to fill the report; "nothing found in X" is a valid result.

### perf

The user decides from **measurements**, not from documentation. Do not change code on a guess.

1. Decide what is hot: per-frame work (simulation update, spark update, the render loop, the curses calls
   per cell). Startup, input handling and message code are not hot.
2. Measure in a probe under `tmp/` (high-resolution clock, many iterations, `/O2`, the real grid sizes of
   `AGENTS.md` and `MEMORY.md`). Compare with the 33 ms frame budget and with the numbers already recorded
   in `MEMORY.md`. A cost that is a small fraction of the budget is not a finding.
3. For each candidate give: current cost, expected gain, risk, code complexity added. Propose only changes that
   pay for themselves. Rendering must be judged in a real console (rule 19), never with redirected output.
4. A behaviour-preserving optimization needs proof of equal output: run the old and the new code over the same
   seed and frames and compare a hash of the state (as done for `spread_heat`).

### dead

For each item from the script (and anything else you spot: parameters never read, branches that cannot be
taken, fields written and never read, config constants no code uses, helper functions superseded by a
refactor):

1. Confirm with `rg` over `src/`, `tests/`, `CMakeLists.txt`, the docs. Check conditional compilation.
   For every struct field in scope, grep `->field` and `.field` and ask who **reads** it: a field that is only
   written is dead. The script cannot see this when two structs share a field name (`heat`, `count`, `x`).
2. Ask **whether it is prepared on purpose**: `MEMORY.md` (roadmap, decisions) and `AGENTS.md` say which API
   waits for a future step (for example the spark event queue waiting for the audio layer). Keep it and write
   "kept: planned for X" in the report.
3. Spec constants and public API are not removed without the user (rules 8 and 9).
4. When removing, remove everything that goes with it: tests of the removed behaviour, constants, comments,
   mentions in `MEMORY.md`/`AGENTS.md`, test registration.
5. Also report code that is used but **no longer useful** (a feature the user dropped, a workaround for a bug
   already fixed). That is a judgement call: propose, do not do.

### tests

1. **Map behaviour to tests.** For each module in scope list what it promises and which test fails if it
   breaks. The script lists public functions without a direct test and modules without a test file.
2. **Weak tests:** assertions that cannot fail (`CHECK(x == x)`, a value compared with itself, a loop that
   never runs), tests that only exercise code without checking a result, tests that pin a tuning value that
   is meant to change, tests that depend on timing or on a seed by accident.
   - **Vacuous checks:** an assertion that already holds *before* the action it is meant to verify (for
     example `CHECK(count == 0)` after a call that had already emptied the pool). Ask: if the code under test
     did nothing, would this still pass?
   - **Fixture sizes:** every array passed with dimensions (`{heat, W, H}`) must really hold `W * H` elements.
     A mismatch is an out-of-bounds read that passes by luck. Build the touched test programs with
     AddressSanitizer (`/fsanitize=address`) whenever fixtures or buffers change.
3. **Regression tests** must fail on the old code. When a test was added for a bug, verify it fails when the
   fix is reverted: build the test against `git show HEAD:path` of the old source in `tmp/` and run it with
   `timeout` (a test that hangs on the old code still counts as failing, but say so). The same run often
   exposes unrelated test bugs.
4. **Measure with the mutation harness** (`python -B tests/mutation/mutate.py [id-prefix ...]`, about 90 s for
   all mutants, MSVC environment loaded). Survivors are bugs no test catches: each is either an *equivalent
   mutant*, a *tuning constant* (accepted, see `MEMORY.md`), or a **real gap** that needs a test. Add mutants
   for new code in `tests/mutation/mutate.py` when the scope contains logic the harness does not cover.
5. **Delete a test only if** it checks behaviour that no longer exists, or the mutation run shows that
   removing it kills no mutant that another test does not also kill. Never delete to make the count smaller.
   The number of tests is not a goal.
6. New tests follow the rules: plain executable, counting `CHECK`, deterministic seeds, registered in
   `CMakeLists.txt`, no curses.

## 4. Report (Italian, to the user)

One table per pass, ordered by severity. For every finding: id (`B1`, `P1`, `D1`, `T1`), `file:line`, what is
wrong, the evidence, the proposed action, the risk. State clearly what was **not** checked and any
leads you dismissed (with the reason). Then ask which items to apply. Include a short *skill feedback* line
when the scan missed something obvious or produced noise, so the skill can be improved.

## 5. Apply

Changes go through the rules of `AGENTS.md` (targeted edits, no commits, one build directory).

- **Apply without asking** (and list them in the report): a *confirmed* bug fix with a regression test;
  removal of an unreferenced private (`static`) function or private macro; comment and Doxygen corrections;
  a test added for an uncovered line.
- **Ask first:** anything that changes behaviour the user sees or tuned, anything that touches a spec
  requirement (rule 9), public API removal, deletion of tests, an optimization, any change to `AGENTS.md`
  rules or `.gitignore`.
- One logical change at a time; rebuild and run the tests between changes.

## 6. Verify and record

After any change: `/W4 /WX` build with zero warnings, `ctest` all green, `/analyze` on the touched files,
ASan on the touched test programs, the mutation run if logic or tests changed (no new survivors), `ruff check`
and `python -B -m pytest tests` if Python changed. Then run `memory-updater` (ordinary update: a log entry with
the findings that mattered, decisions, open items) and its consistency check. Delete your probes from `tmp/`.
Do not commit; the user does.
