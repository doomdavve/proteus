#!/usr/bin/env python3
"""Boulders at the waterline of a world recipe (docs/THEMED_WORLDS_PLAN.md, TW4a-2).

Clusters of low-poly rocks scattered along the shoreline, some on the shore and some half in the
water. They are render-only dressing: the water, its shoreline, collision, sites and navigation are
those of the same recipe without boulders. Every figure comes from the arguments: the same
shoreline, recipe and random generator give the same rocks.

A shoreline segment is a land edge at height 0 together with the third corner of its land
triangle, whose plane says which way is inland and how the ground rises there. Rocks stay clear of
the settlements' obstacles (buildings, docks, moored hulls, keep-outs) and footways. On a steep
shore (a sea cliff) they lie only at the foot, in the water. A density field makes some stretches
boulder beaches and leaves others almost bare, so the shore does not repeat one pattern."""
import math

CLEAR_M = 6.0            # gap between a rock and any obstacle or footway
STEEP = 1.2              # rise per metre above which rocks lie only at the foot, in the water
CLUSTER = ((1, 0.3), (2, 0.3), (3, 0.25), (5, 0.15))   # rocks per cluster, weight
WET_TOP_M = 0.5          # a rock whose ground is below this has a wet, dark lower band
SEA_FLOOR_M = -0.35      # a rock in the water stands on this, so it breaks the surface
SMALL_M = 0.9            # rocks under this radius have no waist ring
BUCKET = 32.0


class Rock:
    __slots__ = ('x', 'z', 'radius', 'height', 'ground', 'surface', 'sides', 'spin', 'stretch',
                 'shape', 'tone')

    def __init__(self, **values):
        for key, value in values.items():
            setattr(self, key, value)


def plane(a, b, c):
    """The height of the plane through the 3D points A, B and C at X/Z, or None when the triangle
    has no area in plan."""
    det = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2])
    if abs(det) < 1e-9:
        return None

    def height(x, z):
        u = ((x - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (z - a[2])) / det
        v = ((b[0] - a[0]) * (z - a[2]) - (x - a[0]) * (b[2] - a[2])) / det
        return a[1] + u * (b[1] - a[1]) + v * (c[1] - a[1])
    return height


class Blocked:
    """Points too near an obstacle rectangle (cx, cz, hx, hz, cos, sin) or a footway segment."""

    def __init__(self, rects, paths):
        self.cells = {}
        for r in rects:
            reach = math.hypot(r[2], r[3]) + CLEAR_M + 8
            self._add(r[0] - reach, r[1] - reach, r[0] + reach, r[1] + reach, ('rect', r))
        for a, b in paths:
            reach = CLEAR_M + 9
            self._add(min(a[0], b[0]) - reach, min(a[1], b[1]) - reach,
                      max(a[0], b[0]) + reach, max(a[1], b[1]) + reach, ('path', (a, b)))

    def _add(self, x0, z0, x1, z1, item):
        for i in range(math.floor(x0 / BUCKET), math.floor(x1 / BUCKET) + 1):
            for j in range(math.floor(z0 / BUCKET), math.floor(z1 / BUCKET) + 1):
                self.cells.setdefault((i, j), []).append(item)

    def __call__(self, x, z, radius):
        pad = radius + CLEAR_M
        for kind, item in self.cells.get((math.floor(x / BUCKET), math.floor(z / BUCKET)), ()):
            if kind == 'rect':
                cx, cz, hx, hz, c, s = item
                dx, dz = x - cx, z - cz
                if abs(c * dx + s * dz) <= hx + pad and abs(-s * dx + c * dz) <= hz + pad:
                    return True
            else:
                (ax, az), (bx, bz) = item
                ex, ez = bx - ax, bz - az
                n = ex * ex + ez * ez
                t = 0.0 if n == 0 else min(1.0, max(0.0, ((x - ax) * ex + (z - az) * ez) / n))
                if math.hypot(x - ax - t * ex, z - az - t * ez) <= pad + 1.0:
                    return True
        return False


def place(segments, boulders, rng, blocked, density=lambda x, z: 1.0):
    """Rocks along SEGMENTS ((a, b, c) 3D points, a and b on the shoreline), BOULDERS the recipe's
    settings, RNG a random.Random, BLOCKED(x, z, radius) True where no rock may lie, DENSITY(x, z)
    the clusters per `every_m` there (above 0). Every candidate draws the same random numbers
    whether it is kept or not."""
    rocks = []
    gap = boulders.every_m * rng.uniform(0.3, 1.7)
    counts, weights = zip(*CLUSTER)
    low, high = boulders.size_m
    for a, b, c in segments:
        ex, ez = b[0] - a[0], b[2] - a[2]
        length = math.hypot(ex, ez)
        height = plane(a, b, c)
        if length == 0 or height is None:
            continue
        ux, uz = ex / length, ez / length
        nx, nz = -uz, ux                         # inland: the side the third corner lies on
        if (c[0] - a[0]) * nx + (c[2] - a[2]) * nz < 0:
            nx, nz = -nx, -nz
        steep = height(a[0] + nx, a[2] + nz) - height(a[0], a[2]) > STEEP
        along = 0.0
        while along + gap <= length:         # GAP carries over from segment to segment
            along += gap
            px, pz = a[0] + ux * along, a[2] + uz * along
            gap = boulders.every_m * rng.uniform(0.3, 1.7) / max(0.05, density(px, pz))
            for n in range(rng.choices(counts, weights)[0]):
                t = rng.random()
                radius = (low + (high - low) * t * t) * (0.75 if n else 1.0)
                spread = 1.5 + 1.2 * n
                s = rng.uniform(-spread, spread)
                w = rng.uniform(-2.0, -0.4) if steep else rng.triangular(-1.8, 2.0, 0.2)
                x, z = px + ux * s + nx * w, pz + uz * s + nz * w
                rock = Rock(x=x, z=z, radius=radius, height=radius * rng.uniform(0.55, 1.0),
                            surface=height, sides=rng.choice((5, 5, 6)),
                            spin=rng.uniform(0, 2 * math.pi), stretch=rng.uniform(0.7, 1.0),
                            shape=[rng.uniform(0.85, 1.1) for _ in range(12)],
                            tone=rng.uniform(-1, 1))
                rock.ground = max(SEA_FLOOR_M, min(height(x, z), 3.0))
                if not blocked(x, z, radius):
                    rocks.append(rock)
        gap -= length - along
    return rocks


def shade(rgb, scale, shift):
    return tuple(min(255, max(0, round(k * scale + shift))) for k in rgb)


def faces(rock, rgb, tone):
    """The rock as ((p, q, r), colour) triangles in X/Z order: a base ring sunk into the ground, a
    waist (rocks of SMALL_M and more) and a smaller top, each ring a jittered polygon squashed along
    one axis. Triangles wind like the generator's solids (`World.quad`)."""
    n, r, g = rock.sides, rock.radius, rock.ground
    cs, sn = math.cos(rock.spin), math.sin(rock.spin)

    def ring(scale, k0):
        out = []
        for i in range(n):
            angle = 2 * math.pi * i / n + (rock.shape[(k0 + i) % 12] - 1) * 1.2
            u = math.cos(angle) * r * scale * rock.shape[(k0 + i + 5) % 12]
            v = math.sin(angle) * r * scale * rock.stretch
            out.append((rock.x + cs * u - sn * v, rock.z + sn * u + cs * v))
        return out

    waist_y = g + rock.height * 0.45
    top_y = g + rock.height
    base = [(x, min(rock.surface(x, z) - 0.35, waist_y - 0.25, g - 0.2), z)
            for x, z in ring(0.9, 0)]
    base = [(x, max(y, -1.4), z) for x, y, z in base]
    waist = [(x, waist_y + (rock.shape[(i + 3) % 12] - 1) * rock.height * 0.6, z)
             for i, (x, z) in enumerate(ring(1.0, 3))]
    small = r < SMALL_M
    if small:                                  # a flatter lump, not a frustum
        top_y = g + rock.height * 0.7
    top = [(x, top_y + (rock.shape[(i + 7) % 12] - 1) * rock.height * 0.8, z)
           for i, (x, z) in enumerate(ring(0.72 if small else 0.5, 7))]
    shift = tone * rock.tone * 0.5
    lower = shade(rgb, 0.62 if g < WET_TOP_M else 0.88, shift)
    upper, cap = shade(rgb, 1.0, shift), shade(rgb, 1.0, shift + 8)
    out = []
    bands = ((base, top, lower),) if small else ((base, waist, lower), (waist, top, upper))
    for low, high, colour in bands:
        for i in range(n):
            j = (i + 1) % n
            # World.quad(low_i, high_i, high_j, low_j)
            out.append(((low[i], high[j], high[i]), colour))
            out.append(((low[i], low[j], high[j]), colour))
    for i in range(1, n - 1):
        out.append(((top[0], top[i], top[i + 1]), cap))
    return out
