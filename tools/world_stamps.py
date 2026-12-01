#!/usr/bin/env python3
"""Placed peaks, ridges and cliffs of a world recipe (docs/PROCEDURAL_WORLD.md, TW2).

Height only: cells may rise, nothing falls and no cell turns from water to land or back. A stamp's top is
an absolute height above the sea, reached in full only where three limits allow it: the stamp's own
profile, the wall rising from the shore (metres of rise per metre inland, steeper inside a cliff)
and the keep factor of the settlement shelves. Noise bends the profile, cuts gullies into the wall
and breaks the crest, so no shape is a smooth cone. Every figure comes from the arguments: the same
field, stamps and noise give the same heights.

A sea cliff lifts the wall's foot. The mesh joins the shoreline, at height 0, to the first land
vertices, so those decide how steep the waterline is; elsewhere TOE_M leaves them where they were.
They are interpolated between cells and the shoreline lies between a land and a water cell, so
the sea cliff raises the water cells that touch land as well: only land vertices read them."""
import math

SHORE_SLOPE = 0.85      # rise per metre inland where no cliff says otherwise
TOE_M = 10.0            # the shore strip that stays as it was
DIAGONAL = math.sqrt(2.0)


def smoothstep(t):
    t = min(1.0, max(0.0, t))
    return t * t * (3 - 2 * t)


def shore_cells(elev, size):
    """Distance of every cell from the nearest water cell, in cells (chamfer; 0 on water)."""
    far = float(2 * size)
    d = [far if e > 0 else 0.0 for e in elev]
    back = ((-1, 0, 1.0), (0, -1, 1.0), (-1, -1, DIAGONAL), (1, -1, DIAGONAL))
    for order, sign in ((range(size * size), 1), (range(size * size - 1, -1, -1), -1)):
        for i in order:
            if d[i] > 0.0:
                x, y, best = i % size, i // size, d[i]
                for dx, dy, cost in back:
                    xx, yy = x + sign * dx, y + sign * dy
                    if 0 <= xx < size and 0 <= yy < size and d[yy * size + xx] + cost < best:
                        best = d[yy * size + xx] + cost
                d[i] = best
    return d


def segment_distance(p, a, b):
    ux, uy = b[0] - a[0], b[1] - a[1]
    n = ux * ux + uy * uy
    t = 0.0 if n == 0 else min(1.0, max(0.0, ((p[0] - a[0]) * ux + (p[1] - a[1]) * uy) / n))
    return math.hypot(p[0] - a[0] - t * ux, p[1] - a[1] - t * uy)


def line_distance(p, points):
    if len(points) == 1:
        return math.hypot(p[0] - points[0][0], p[1] - points[0][1])
    return min(segment_distance(p, a, b) for a, b in zip(points, points[1:]))


def profile(stamp, x, z, noise):
    """The stamp's own height at simulation X/Z, before the shore and the shelves limit it."""
    # Bend the plan: arms, hollows and an off-centre summit instead of circles.
    w = 0.55 * stamp.rough * stamp.radius_m
    p = stamp.radius_m * 0.8
    bx = w * (noise(41, x / p, z / p) - 0.5) + 0.45 * w * (noise(42, x * 2.7 / p, z * 2.7 / p) - 0.5)
    bz = w * (noise(43, x / p, z / p) - 0.5) + 0.45 * w * (noise(44, x * 2.7 / p, z * 2.7 / p) - 0.5)
    t = line_distance((x + bx, z + bz), stamp.points) / stamp.radius_m
    if t >= 1.0:
        return 0.0
    # Ridged noise: sharp crests at two sizes, deep notches between them.
    coarse = 1 - abs(2 * noise(45, x / 190.0, z / 190.0) - 1)
    fine = 1 - abs(2 * noise(46, x / 70.0, z / 70.0) - 1)
    cut = stamp.rough * (0.65 * (1 - coarse) + 0.35 * (1 - fine))
    return stamp.height_m * (1.0 - t) ** stamp.sharp * (1.0 - cut)


def wall_slope(cliffs, x, z):
    slope = SHORE_SLOPE
    for c in cliffs:
        d = math.hypot(x - c.points[0][0], z - c.points[0][1])
        slope += (c.slope - slope) * smoothstep((c.radius_m - d) / (0.35 * c.radius_m))
    return slope


def drop(stamp, x, z, noise):
    """Height of a sea cliff's face at simulation X/Z: full along its line, falling off to its radius."""
    w = smoothstep((1 - line_distance((x, z), stamp.points) / stamp.radius_m) / 0.55)
    if w <= 0.0:
        return 0.0
    # A broken top: shoulders, then towers and clefts of two or three cells.
    cleft = 1 - abs(2 * noise(50, x / 40.0, z / 40.0) - 1)
    cut = 0.5 * noise(49, x / 130.0, z / 130.0) + 0.5 * (1 - cleft)
    return stamp.height_m * w * (1 - stamp.rough * cut)


def face_color(stamps, points, noise):
    """Colour of a land triangle of a sea cliff's face, or None where the palette decides: rock in
    soft vertical streaks on what rises more than 1.3 m per metre."""
    (ax, ay, az), (bx, by, bz), (cx, cy, cz) = points
    ux, uy, uz, vx, vy, vz = bx - ax, by - ay, bz - az, cx - ax, cy - ay, cz - az
    nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
    if math.hypot(nx, nz) <= 1.3 * abs(ny):
        return None
    x, z = (ax + bx + cx) / 3, (az + bz + cz) / 3
    for s in stamps:
        if s.rgb is not None and line_distance((x, z), s.points) < s.radius_m:
            tone = round(26 * (noise(51, x / 30.0, z / 30.0) - 0.5))
            return tuple(min(255, max(0, c + tone)) for c in s.rgb)
    return None


def apply(heights, elev, keep, size, cell_m, origin, stamps, noise):
    """Raise HEIGHTS (metres, size x size, row-major) in place.

    `origin` is the cell of the simulation origin: cell (i, j) is at simulation X = (origin[0] - i) *
    cell_m, Z = (origin[1] - j) * cell_m. `noise(tag, x, y)` is smooth noise in 0..1."""
    raising = [s for s in stamps if s.kind in ('peak', 'ridge')]
    cliffs = [s for s in stamps if s.kind == 'cliff']
    sea = [s for s in stamps if s.kind == 'sea_cliff']
    if not raising and not sea:
        return
    inland = shore_cells(elev, size)
    tops = {}
    feet = {}                       # cell -> height of the sea cliff's face
    for s in raising + sea:
        reach = s.radius_m if s.kind == 'sea_cliff' else s.radius_m * (1 + 0.8 * s.rough)
        x0, x1 = min(p[0] for p in s.points) - reach, max(p[0] for p in s.points) + reach
        z0, z1 = min(p[1] for p in s.points) - reach, max(p[1] for p in s.points) + reach
        for j in range(max(0, math.floor(origin[1] - z1 / cell_m)),
                       min(size - 1, math.ceil(origin[1] - z0 / cell_m)) + 1):
            for i in range(max(0, math.floor(origin[0] - x1 / cell_m)),
                           min(size - 1, math.ceil(origin[0] - x0 / cell_m)) + 1):
                k = j * size + i
                if s.kind == 'sea_cliff':
                    if keep[k] > 0.0 and (elev[k] > 0 or any(
                            0 <= ii < size and 0 <= jj < size and elev[jj * size + ii] > 0
                            for jj in (j - 1, j, j + 1) for ii in (i - 1, i, i + 1))):
                        foot = drop(s, (origin[0] - i) * cell_m, (origin[1] - j) * cell_m, noise)
                        if foot > feet.get(k, 0.0):
                            feet[k] = foot
                elif elev[k] > 0 and keep[k] > 0.0:
                    top = profile(s, (origin[0] - i) * cell_m, (origin[1] - j) * cell_m, noise)
                    if top > tops.get(k, heights[k]):
                        tops[k] = top
    for k, top in tops.items():
        x, z = (origin[0] - k % size) * cell_m, (origin[1] - k // size) * cell_m
        # Buttresses and gullies of two sizes; one size alone reads as a pleated curtain.
        gully = 0.45 + 0.9 * noise(47, x / 170.0, z / 170.0) + 0.25 * noise(48, x / 60.0, z / 60.0)
        # The shoreline runs about half a cell outside the first land cell.
        rise = wall_slope(cliffs, x, z) * gully * max(0.0, (inland[k] - 0.5) * cell_m - TOE_M)
        # Behind a sea cliff the wall goes on from the top of the face.
        rise += feet.get(k, 0.0)
        heights[k] += keep[k] * max(0.0, min(top, rise) - heights[k])
    for k, foot in feet.items():
        heights[k] += keep[k] * max(0.0, foot - heights[k])
