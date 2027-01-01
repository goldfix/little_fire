"""Estimates how many color runs a DOOM-style fire frame produces (manual analysis).

It supported the choice of the vt backend (see MEMORY.md, 2026-12-25). Run with: python -B tests/manual/fire_runs.py

A color run is a maximal span of adjacent cells with the same attribute. Each logical
pixel is 2 cells wide, so a run never splits a pixel. Heat 0..36 maps to 37 colors.
"""

import random

WIDTH_PX, HEIGHT_PX = 60, 29  # 120x30 terminal, sim_height = LINES - 1
HEAT_MAX = 36
FRAMES = 400


def step(heat, rng, logs):
    # bottom row seeded by log count (spec 5.2): 1 log -> 24..28, 2 -> 29..33, 3 -> 34..36
    lo, hi = {1: (24, 28), 2: (29, 33), 3: (34, 36)}[logs]
    for x in range(WIDTH_PX):
        heat[(HEIGHT_PX - 1) * WIDTH_PX + x] = rng.randint(lo, hi)
    for y in range(1, HEIGHT_PX):
        for x in range(WIDTH_PX):
            src = heat[y * WIDTH_PX + x]
            decay = rng.randint(0, 2) if logs >= 2 else rng.randint(0, 3)  # spec: higher decay for fewer logs
            dst_x = min(max(x + rng.choice((-1, 0, 1)), 0), WIDTH_PX - 1)
            heat[(y - 1) * WIDTH_PX + dst_x] = max(src - decay, 0)


def runs_in_frame(heat):
    """Color runs in cell space: each pixel = 2 identical cells; count changes between pixels."""
    total = 0
    for y in range(HEIGHT_PX):
        row = heat[y * WIDTH_PX : (y + 1) * WIDTH_PX]
        total += 1 + sum(1 for x in range(1, WIDTH_PX) if row[x] != row[x - 1])
    return total


for logs in (1, 2, 3):
    rng = random.Random(1234)  # noqa: S311 (a reproducible simulation, not security)
    heat = [0] * (WIDTH_PX * HEIGHT_PX)
    samples = []
    for f in range(FRAMES):
        step(heat, rng, logs)
        if f >= 50:
            samples.append(runs_in_frame(heat))
    avg = sum(samples) / len(samples)
    print(f"logs={logs}: average color runs per frame = {avg:.0f} (cells per frame = {2 * WIDTH_PX * HEIGHT_PX})")
