#!/usr/bin/env python3
"""Skyline measure of a bake (docs/THEMED_WORLDS_PLAN.md), standard library only.

The land horizon's elevation angle is found for evenly spaced bearings, from the baked ground table
in life.h (32 m cells, 0 on water, the maximum of nine samples per cell) out to the far plane, for a
helm at 6 m. A bearing with no land above eye level counts 0 degrees. Two sets of points are
reported, both from the first bake given (the plain seed), so every bake of the seed is measured
from the same places: open water (at least 300 m from land, see water_points) and the spawn and
named starts of its world.pack, which are what the player sees first. A bake whose land cells differ from the
first one's is refused. It guides placement; it is not a judgement of the look.

    python -I tools/skyline_measure.py PLAIN_BAKE_DIR [BAKE_DIR ...]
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


def clear_cells(ground, clear_m=CLEAR_M):
    """Water cells at least clear_m from any land cell and from the table's edge, row by row."""
    reach = math.ceil(clear_m / ground.step)
    disc = [(di, dj) for dj in range(-reach, reach + 1) for di in range(-reach, reach + 1)
            if math.hypot(di, dj) * ground.step < clear_m]
    near = set()
    for k, cm in enumerate(ground.cm):
        if cm > 0:
            i, j = k % ground.cols, k // ground.cols
            near.update((i + di, j + dj) for di, dj in disc)
    return [(i, j) for j in range(reach, ground.rows - reach)
            for i in range(reach, ground.cols - reach) if (i, j) not in near]


def spread(cells, count):
    """Farthest-point sampling: first the cell nearest the cells' mean, then each time the cell
    farthest from those chosen (ties to the smallest cell), so every separate water is reached."""
    if not cells:
        return []
    cells = sorted(cells)
    mi, mj = sum(c[0] for c in cells) / len(cells), sum(c[1] for c in cells) / len(cells)
    chosen = [min(cells, key=lambda c: ((c[0] - mi) ** 2 + (c[1] - mj) ** 2, c))]
    away = [math.inf] * len(cells)
    while len(chosen) < min(count, len(cells)):
        i, j = chosen[-1]
        away = [min(d, (c[0] - i) ** 2 + (c[1] - j) ** 2) for d, c in zip(away, cells)]
        chosen.append(cells[away.index(max(away))])
    return chosen


def water_points(ground, count=POINTS, clear_m=CLEAR_M):
    """Deterministic open-water points spread over the water, in metres."""
    return [(ground.x0 + i * ground.step, ground.z0 + j * ground.step)
            for i, j in spread(clear_cells(ground, clear_m), count)]


def same_land(a, b):
    return ((a.x0, a.z0, a.step, a.cols, a.rows) == (b.x0, b.z0, b.step, b.cols, b.rows)
            and all((p > 0) == (q > 0) for p, q in zip(a.cm, b.cm)))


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
    parser.add_argument("bakes", nargs="+", type=Path, help="bake directories, the plain seed first")
    bakes = parser.parse_args().bakes
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import world_pack
    plain = read_ground((bakes[0] / "life.h").read_text())
    pack = world_pack.decode((bakes[0] / "world.pack").read_bytes())
    starts = [dict(pack["world"], name="(spawn)", position=pack["world"]["spawn"])] + pack["starts"]
    sets = [("open water", [""] * POINTS, water_points(plain)),
            ("starts", [s["name"] for s in starts], [s["position"] for s in starts])]
    for bake in bakes:
        ground = read_ground((bake / "life.h").read_text())
        if not same_land(plain, ground):
            raise SystemExit(f"{bake}: land cells differ from {bakes[0]}")
        for label, names, points in sets:
            result = measure(ground, points)
            print(f"{bake}: {label}, {len(points)} points: median {result['median_deg']:.2f} deg, "
                  f"{100 * result['share_above']:.1f}% of bearings above {ABOVE_DEG:g} deg")
            for name, p in zip(names, result["points"]):
                print(f"  ({p['point'][0]:6.0f},{p['point'][1]:6.0f}) median {p['median_deg']:5.2f} deg  "
                      f"above {100 * p['share_above']:5.1f}%  {name}")


if __name__ == "__main__":
    sys.exit(main())
