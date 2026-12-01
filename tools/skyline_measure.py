#!/usr/bin/env python3
"""Skyline measure of a bake (docs/THEMED_WORLDS_PLAN.md, TW1), standard library only.

From fixed open-water points the land horizon's elevation angle is found for evenly spaced
bearings, from the baked ground table in life.h (32 m cells, 0 on water, the maximum of nine
samples per cell) out to the far plane, for a helm at 6 m. A bearing with no land above eye level
counts 0 degrees. The points come from the water alone (at least 300 m from any land cell, spread
evenly in row-major order), so every bake of one seed with the same shoreline gets the same
points. It guides placement; it is not a judgement of the look.

    python -I tools/skyline_measure.py BAKE_DIR [BAKE_DIR ...]
"""
import argparse
import math
import re
import statistics
import sys
from pathlib import Path

HELM_M = 6.0
FAR_M = 4500.0
STEP_M = 16.0
BEARINGS = 360
CLEAR_M = 300.0
POINTS = 12
ABOVE_DEG = 3.0


class Ground:
    """Heights in metres on a regular grid; x0, z0 is cell (0, 0)."""

    def __init__(self, x0, z0, step, cols, rows, cm):
        if len(cm) != cols * rows:
            raise ValueError("ground table does not match its columns and rows")
        self.x0, self.z0, self.step, self.cols, self.rows, self.cm = x0, z0, step, cols, rows, cm

    def height(self, x, z):
        i, j = round((x - self.x0) / self.step), round((z - self.z0) / self.step)
        if 0 <= i < self.cols and 0 <= j < self.rows:
            return self.cm[j * self.cols + i] / 100.0
        return 0.0


def read_ground(life_text):
    """The ground table of a life.h."""
    def define(name):
        return int(re.search(rf"#define {name} (-?\d+)", life_text).group(1))
    cols, rows = (int(v) for v in re.search(
        r"archipelago_ground_columns = (\d+), archipelago_ground_rows = (\d+)", life_text).groups())
    body = life_text.split("archipelago_ground_cm[] = {", 1)[1].split("};", 1)[0]
    return Ground(define("ARCHIPELAGO_GROUND_X0"), define("ARCHIPELAGO_GROUND_Z0"),
                  define("ARCHIPELAGO_GROUND_STEP"), cols, rows,
                  [int(v) for v in re.findall(r"\d+", body)])


def water_points(ground, count=POINTS, clear_m=CLEAR_M):
    """Deterministic open-water points: water cells at least clear_m from any land cell (and from
    the table's edge), every k-th in row-major order so they spread over the map."""
    reach = math.ceil(clear_m / ground.step)
    land = [(i, j) for j in range(ground.rows) for i in range(ground.cols)
            if ground.cm[j * ground.cols + i] > 0]
    near = set()
    for i, j in land:
        for dj in range(-reach, reach + 1):
            for di in range(-reach, reach + 1):
                if math.hypot(di, dj) * ground.step < clear_m:
                    near.add((i + di, j + dj))
    found = [(i, j) for j in range(reach, ground.rows - reach) for i in range(reach, ground.cols - reach)
             if (i, j) not in near]
    stride = max(1, len(found) // count)
    return [(ground.x0 + i * ground.step, ground.z0 + j * ground.step) for i, j in found[::stride][:count]]


def horizon_deg(ground, point, bearing_deg, helm_m=HELM_M, far_m=FAR_M, step_m=STEP_M):
    """Elevation angle in degrees of the highest land seen along one bearing, 0 if none above."""
    dx, dz = math.sin(math.radians(bearing_deg)), math.cos(math.radians(bearing_deg))
    best = 0.0
    d = step_m
    while d <= far_m:
        h = ground.height(point[0] + dx * d, point[1] + dz * d)
        if h > 0.0:
            best = max(best, math.degrees(math.atan2(h - helm_m, d)))
        d += step_m
    return best


def measure(ground, points=None, bearings=BEARINGS):
    """Per-point and overall (median degrees, share of bearings above ABOVE_DEG)."""
    points = water_points(ground) if points is None else points
    per, every = [], []
    for p in points:
        angles = [horizon_deg(ground, p, 360.0 * k / bearings) for k in range(bearings)]
        every += angles
        per.append({"point": p, "median_deg": statistics.median(angles),
                    "share_above": sum(a > ABOVE_DEG for a in angles) / len(angles)})
    return {"points": per, "median_deg": statistics.median(every) if every else 0.0,
            "share_above": sum(a > ABOVE_DEG for a in every) / len(every) if every else 0.0}


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("bakes", nargs="+", type=Path)
    for bake in parser.parse_args().bakes:
        result = measure(read_ground((bake / "life.h").read_text()))
        print(f"{bake}: {len(result['points'])} points, median {result['median_deg']:.2f} deg, "
              f"{100 * result['share_above']:.1f}% of bearings above {ABOVE_DEG:g} deg")
        for p in result["points"]:
            print(f"  ({p['point'][0]:6d},{p['point'][1]:6d}) median {p['median_deg']:5.2f} deg  "
                  f"above {100 * p['share_above']:5.1f}%")


if __name__ == "__main__":
    sys.exit(main())
