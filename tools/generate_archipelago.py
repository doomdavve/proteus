#!/usr/bin/env python3
"""Bake Skerry Reach, a synthetic, route-led archipelago, using only Python's stdlib.

Normal builds consume the checked-in default seed. Other seeds are offline experiments:
    python3 tools/generate_archipelago.py --seed 41718 --output build/skerry-41718
    python3 tools/generate_archipelago.py --self-test

All recipe coordinates are simulation X/Z; mesh X is reflected at emission. A shared
marching-triangle contour makes the terrain coast and compiled water exactly agree.
"""
import argparse
from collections import Counter, deque
from dataclasses import replace
import hashlib
import json
import math
from pathlib import Path
import random
import struct
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import map_pack  # noqa: E402
import archipelago_harbors as harbors  # noqa: E402

RECIPE = 7
DEFAULT_SEED = 41717
STEP = 16
WATER_STEP = 32
BOUNDS = (-1600, -3104, 1600, 608)
WATER = (45, 79, 104)


def segment_distance(p, a, b):
    dx, dz = b[0] - a[0], b[1] - a[1]
    t = max(0, min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dz)
                   / (dx * dx + dz * dz)))
    return math.hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dz)


def bucket(value):
    return math.floor(value / STEP)


def split_edges(triangle, points):
    """TRIANGLE as a list of triangles split at the vertices in its edges, which prevents false
    collision shores. POINTS(ix, iz) is the set of the mesh vertices in one STEP-metre bucket.

    A convex subtraction may split one triangle's edge beyond a pier corner while the
    adjacent triangle misses the pier. Indexed collision requires that split on both sides.
    """
    ring = []
    changed = False
    for a,b in zip(triangle, triangle[1:]+triangle[:1]):
        ring.append(a)
        dx,dz = b[0]-a[0],b[2]-a[2]
        square = dx*dx+dz*dz
        if square < 1e-8:
            continue
        candidates = set()
        for iz in range(bucket(min(a[2],b[2])-.001), bucket(max(a[2],b[2])+.001)+1):
            for ix in range(bucket(min(a[0],b[0])-.001), bucket(max(a[0],b[0])+.001)+1):
                candidates |= points(ix,iz)
        splits = []
        for p in candidates:
            t = ((p[0]-a[0])*dx+(p[2]-a[2])*dz)/square
            if not (1e-5 < t < 1-1e-5):
                continue
            distance = abs(dx*(p[2]-a[2])-dz*(p[0]-a[0]))/math.sqrt(square)
            if distance < .00015:
                splits.append((t,p))
        if splits:
            changed = True
            ring.extend(p for _,p in sorted(splits))
    if not changed:
        return [triangle]
    center = (sum(p[0] for p in triangle)/3, 0,
              sum(p[2] for p in triangle)/3)
    return [(center,a,b) for a,b in zip(ring,ring[1:]+ring[:1])]


def mesh_triangle(points):
    """A triangle as the mesh holds it: its three vertices and whether it has any area."""
    # Reflect simulation X to the renderer/map east axis. Round before deduplicating,
    # so each shared lattice/contour edge has exactly one collision vertex.
    a, b, c = [(round(-x, 4), round(y, 4), round(z, 4)) for x, y, z in points]
    # Clipping can leave collinear slivers on an exact contour/pier intersection.
    flat_area = (b[2]-a[2])*(c[0]-a[0])-(b[0]-a[0])*(c[2]-a[2])
    return (a, b, c, a != b and b != c and a != c
            and not (a[1] == b[1] == c[1] == 0 and abs(flat_area) < 1e-7))


class UncutTerrain:
    """The terrain before the docks are cut from its water. It depends on the heights and the cells
    only, so one can serve several worlds that differ in their docks; nothing changes it.

    WATER and LAND are triangles of simulation points; the bucket index keeps a cut local."""

    def __init__(self, water, land, filled_pockets):
        self.water, self.filled_pockets = water, filled_pockets
        self.land = land                # (mesh triangle, colour)
        self.near = {}                  # bucket -> water triangles whose bounds reach it
        for k, (p, q, r) in enumerate(water):
            for ix in range(bucket(min(p[0], q[0], r[0])-.001), bucket(max(p[0], q[0], r[0])+.001)+1):
                for iz in range(bucket(min(p[2], q[2], r[2])-.001), bucket(max(p[2], q[2], r[2])+.001)+1):
                    self.near.setdefault((ix, iz), []).append(k)
        points = self.points({})
        self.sea = [[mesh_triangle(t) for t in split_edges(triangle, points)] for triangle in water]

    def points(self, cut):
        """The vertex buckets for `split_edges` with the triangles in CUT replaced by their pieces."""
        found = {}

        def points(ix, iz):
            here = found.get((ix, iz))
            if here is None:
                here = found[ix, iz] = {
                    (round(p[0], 4), 0, round(p[2], 4)) for k in self.near.get((ix, iz), ())
                    for triangle in cut.get(k, (self.water[k],)) for p in triangle
                    if bucket(p[0]) == ix and bucket(p[2]) == iz}
            return here
        return points

    def sea_with(self, cut):
        """The mesh triangles of the water, per uncut triangle, with the pieces of CUT (triangle ->
        pieces) in place: only what shares a bucket with a changed vertex is split again."""
        points, again = self.points(cut), set(cut)
        for k, pieces in cut.items():
            for p in (p for triangle in (self.water[k], *pieces) for p in triangle):
                again.update(self.near.get((bucket(p[0]), bucket(p[2])), ()))
        sea = list(self.sea)
        for k in again:
            sea[k] = [mesh_triangle(t) for triangle in cut.get(k, (self.water[k],))
                      for t in split_edges(triangle, points)]
        return sea


class World:
    bounds, step, water_step = BOUNDS, STEP, WATER_STEP

    def __init__(self, seed, harbor_seeds=None):
        self.seed = seed
        self.harbor_seeds = dict(harbor_seeds or {})
        self.harbors = []
        self.rng = random.Random(seed)
        r = self.rng
        self.nodes = {
            "home": (0., 0.), "mouth": (0., -360.),
            "net_sheds": (-660 + r.uniform(-65, 65), -680 + r.uniform(-70, 70)),
            "narrows": (-150 + r.uniform(-45, 45), -1110 + r.uniform(-55, 55)),
            "beacon": (-490 + r.uniform(-65, 65), -1750 + r.uniform(-65, 65)),
            "lagoon": (840 + r.uniform(-55, 55), -1240 + r.uniform(-60, 60)),
            "east_sound": (690 + r.uniform(-60, 60), -1950 + r.uniform(-70, 70)),
            "outer_light": (90 + r.uniform(-60, 60), -2620 + r.uniform(-60, 60)),
        }
        # Protected routes are gently bent polylines, not straight canals cut through hills.
        # Their deliberately unequal lengths make short/narrow and long/open choices legible.
        self.routes = [
            ("home", "mouth", 38, []),
            ("mouth", "net_sheds", 54, [(-290, -455), (-520, -470)]),
            ("net_sheds", "narrows", 48, [(-700, -910), (-430, -1070)]),
            ("mouth", "narrows", 37, [(75, -650), (-40, -870)]),
            ("narrows", "beacon", 42, [(-190, -1390), (-430, -1510)]),
            ("narrows", "lagoon", 38, [(180, -1120), (455, -1390), (720, -1380)]),
            ("lagoon", "east_sound", 44, [(1030, -1440), (1000, -1730)]),
            ("beacon", "outer_light", 95, [(-620, -2110), (-360, -2440)]),
            ("beacon", "east_sound", 58, [(-60, -1890), (340, -1810)]),
            ("east_sound", "outer_light", 115, [(660, -2310), (410, -2520)]),
        ]
        self.corridors = []
        for a, b, width, bends in self.routes:
            points = [self.nodes[a], *bends, self.nodes[b]]
            self.corridors.extend((p, q, width) for p, q in zip(points, points[1:]))
        # Long ice-smoothed islands establish sheltered inner water and progressively
        # smaller, barer outer skerries. Each has its own contour phase and relief.
        recipe = [
            (0, 190, 530, 180, 30, 0),
            (-170, -120, 135, 265, 25, -.18), (175, -160, 140, 285, 29, .13),
            (-420, -740, 190, 205, 42, -.40), (365, -790, 205, 300, 64, -.22),
            (-1040, -730, 230, 390, 55, -.32), (-1040, -1550, 235, 335, 63, .21),
            (-510, -1270, 145, 165, 46, -.12), (120, -1460, 160, 180, 55, .30),
            (660, -1060, 175, 170, 37, .30), (1080, -1150, 155, 220, 44, -.1),
            (880, -1570, 125, 155, 27, .4), (520, -1550, 125, 155, 45, -.2),
            (-470, -1950, 140, 130, 31, .3), (-150, -2130, 130, 220, 32, -.4),
            (350, -2110, 155, 150, 31, .1), (1030, -2240, 175, 230, 39, -.3),
            (-990, -2390, 175, 205, 34, .3), (-350, -2810, 130, 110, 19, .1),
            (390, -2810, 135, 100, 22, -.2),
        ]
        self.islands = []
        for i, (x, z, rx, rz, height, angle) in enumerate(recipe):
            jitter = 0 if i < 3 else 42
            self.islands.append((x + r.uniform(-jitter, jitter), z + r.uniform(-jitter, jitter),
                                 rx * r.uniform(.90, 1.10), rz * r.uniform(.90, 1.10),
                                 height * r.uniform(.85, 1.15), angle + r.uniform(-.12, .12),
                                 r.uniform(0, 2 * math.pi)))
        # Small off-route skerries add near-water silhouettes without blocking the route graph.
        for _ in range(17):
            self.islands.append((r.uniform(-1300, 1300), r.uniform(-2820, -450),
                                 r.uniform(28, 65), r.uniform(35, 85), r.uniform(5, 17),
                                 r.uniform(-1, 1), r.uniform(0, 6.28)))
        # Give the trip distinct landforms, rather than a field of interchangeable domes.
        # The protected passages still determine the navigable openings through these lobes.
        nx, nz = self.nodes["narrows"]
        for side in (-1, 1):
            self.islands.append((nx + side * 94, nz - 28, 105, 175,
                                 102 if side < 0 else 76, side * .25, r.uniform(0, 6.28)))
        lx, lz = self.nodes["lagoon"]
        for i in range(8):
            angle = i * math.pi / 4
            self.islands.append((lx + math.cos(angle) * 175, lz + math.sin(angle) * 175,
                                 90, 100, r.uniform(24, 38), angle, r.uniform(0, 6.28)))
        ox, oz = self.nodes["outer_light"]
        self.islands.append((ox - 175, oz - 145, 125, 95, 58, -.45, 1.2))
        self.places = [
            ("HOME HARBOUR", "home", 65), ("NET SHEDS", "net_sheds", 70),
            ("NEEDLE PASS", "narrows", 60), ("BELL ROCK", "beacon", 70),
            ("HIDDEN LAGOON", "lagoon", 75), ("OUTER LIGHT", "outer_light", 90),
        ]
        self.vertices, self.triangles = [], []
        self.indices = {}
        self.shore = []
        self.docks = []
        self.sites = {}
        self.buildings = []
        self.lighthouses = []
        self.windows = []
        self.harbor_paths = []
        self.harbor_trips = []
        self.boathouses = []
        self.harbor_quays = []

    def field(self, x, z):
        result, peak = -10000., 0
        for cx, cz, rx, rz, height, angle, phase in self.islands:
            dx, dz = x - cx, z - cz
            ca, sa = math.cos(angle), math.sin(angle)
            u, v = (dx * ca + dz * sa) / rx, (-dx * sa + dz * ca) / rz
            theta = math.atan2(v, u)
            contour = 1 + .09 * math.sin(3 * theta + phase) + .045 * math.sin(7 * theta - phase)
            distance = (contour - math.hypot(u, v)) * min(rx, rz)
            if distance > result:
                result, peak = distance, height
        for a, b, width in self.corridors:
            result = min(result, segment_distance((x, z), a, b) - width)
        return result, peak

    def ground(self, x, z):
        d, peak = self.field(x, z)
        nx, nz = self.nodes["narrows"]
        gorge = math.hypot((x-nx) * .85, z-nz) < 240
        rise = 22 if gorge else 56 if z < -2050 else 75
        # Steep granite walls at Needle Pass, gentle fertile slopes inside the lagoon,
        # and low wind-scoured rock shelves at the exposed end of the archipelago.
        height = max(0, peak * (1 - math.exp(-max(0, d) / rise)))
        for node, (shore, _) in self.sites.items():
            if node not in ("net_sheds", "lagoon"):
                continue
            distance = math.hypot(x-shore[0], z-shore[1])
            blend = max(0, min(1, (distance-55)/55))
            terrace = min(3.2, max(0, d)*.28)
            height = terrace + (height-terrace)*blend
        # Home Harbour is an inhabited rock shelf, like the other shore settlements.
        # Keep the coast at zero and blend into the original hills outside the houses.
        distance = math.hypot(x, z+65)
        blend = max(0, min(1, (distance-115)/55))
        terrace = min(height, min(3.2, max(0,d)*.28) + max(0,d-40)*.06)
        height = terrace + (height-terrace)*blend
        return height

    def tri(self, points, color):
        self.add_mesh_triangles(((mesh_triangle(points), color),))

    def quad(self, a, b, c, d, color):
        # Solids are described with outward simulation-space winding. X reflection
        # reverses their orientation, unlike terrain's explicitly upward mesh winding.
        self.tri((a, c, b), color)
        self.tri((a, d, c), color)

    def uncut_terrain(self):
        """The contoured lattice as water and land triangles, before any dock is cut."""
        water, land = [], []
        x0, z0, x1, z1 = self.bounds
        STEP = self.step
        field = {(x, z): self.field(x, z)[0]
                 for z in range(z0, z1 + 1, STEP) for x in range(x0, x1 + 1, STEP)}
        # Overlapping island lobes can enclose tiny inland puddles. This is a sea voyage:
        # flood from the open boundary and turn unreachable lattice pockets into low rock.
        reachable = {p for p,value in field.items() if value <= 0 and
                     (p[0] in (x0,x1) or p[1] in (z0,z1))}
        pending = deque(reachable)
        while pending:
            x,z = pending.popleft()
            for dx,dz in ((STEP,0),(-STEP,0),(0,STEP),(0,-STEP),(STEP,STEP),(-STEP,-STEP)):
                p = x+dx,z+dz
                if p in field and field[p] <= 0 and p not in reachable:
                    reachable.add(p)
                    pending.append(p)
        filled_pockets = sum(value <= 0 and p not in reachable for p,value in field.items())
        for p,value in field.items():
            if value <= 0 and p not in reachable:
                field[p] = 2

        def clip(points, wet):
            out = []
            for a, b in zip(points, points[1:] + points[:1]):
                da, db = field[a], field[b]
                inside_a, inside_b = (da <= 0, db <= 0) if wet else (da > 0, db > 0)
                if inside_a:
                    out.append((a[0], 0 if wet else max(.5,self.ground(*a)), a[1]))
                if inside_a != inside_b:
                    # Canonical endpoint order prevents adjacent cells rounding differently.
                    first, second = sorted((a, b))
                    fa, fb = field[first], field[second]
                    t = fa / (fa - fb)
                    out.append((first[0] + t * (second[0] - first[0]), 0,
                                first[1] + t * (second[1] - first[1])))
            return out

        cells = self.mesh_cells(field)
        for x,z,step in cells:
            a, b, c, d = (x, z), (x + step, z), (x + step, z + step), (x, z + step)
            # Positive sim X/Z winding becomes upward after X reflection.
            for points in ([a, b, c], [a, c, d]):
                if all(field[p] <= 0 for p in points):
                    water.append(tuple((px, 0, pz) for px, pz in points))
                    continue
                for wet, target in ((True, water), (False, land)):
                    poly = clip(points, wet)
                    for i in range(1, len(poly) - 1):
                        target.append((poly[0], poly[i], poly[i + 1]))
        land = self.rough_land(land)
        self.land_shoreline(land)
        colored = []
        for points in land:
            cx = sum(p[0] for p in points) / 3
            cz = sum(p[2] for p in points) / 3
            y = sum(p[1] for p in points) / 3
            # Broad weathered granite shore, heath above it, wooded inner islands.
            colored.append((mesh_triangle(points),
                            self.face_color(points) or self.land_color(cx, cz, y)))
        return UncutTerrain(water, colored, filled_pockets)

    def terrain(self):
        uncut = self.uncut_terrain()
        self.filled_pockets = uncut.filled_pockets
        self.pier_water = []
        cutters = list(self.dock_cutters())
        boxes = [(min(p[0] for p in c), max(p[0] for p in c), min(p[1] for p in c), max(p[1] for p in c))
                 for c in cutters]
        hits = {}                       # water triangle -> cutters that may reach it, in order
        for n, (x0, x1, z0, z1) in enumerate(boxes):
            near = set()
            for ix in range(bucket(x0), bucket(x1)+1):
                for iz in range(bucket(z0), bucket(z1)+1):
                    near.update(uncut.near.get((ix, iz), ()))
            for k in near:
                hits.setdefault(k, []).append(n)
        removed = [[] for _ in cutters]
        cut = {}
        for k in sorted(hits):
            triangle = uncut.water[k]
            pieces = [triangle]
            for n in hits[k]:
                cutter, (bx0, bx1, bz0, bz1) = cutters[n], boxes[n]
                out = []
                for piece in pieces:
                    polygon = list(piece)
                    if (max(p[0] for p in polygon) < bx0 or min(p[0] for p in polygon) > bx1
                        or max(p[2] for p in polygon) < bz0 or min(p[2] for p in polygon) > bz1):
                        out.append(piece)
                        continue
                    for a,b in zip(cutter, cutter[1:]+cutter[:1]):
                        inside, outside = [], []
                        def side(p):
                            return (b[0]-a[0])*(p[2]-a[1])-(b[1]-a[1])*(p[0]-a[0])
                        for p,q in zip(polygon, polygon[1:]+polygon[:1]):
                            dp,dq = side(p), side(q)
                            (inside if dp >= 0 else outside).append(p)
                            if (dp >= 0) != (dq >= 0):
                                t = dp/(dp-dq)
                                cross = (p[0]+t*(q[0]-p[0]), 0, p[2]+t*(q[2]-p[2]))
                                inside.append(cross)
                                outside.append(cross)
                        for i in range(1, len(outside)-1):
                            out.append((outside[0], outside[i], outside[i+1]))
                        polygon = inside
                        if len(polygon) < 3:
                            break
                    for i in range(1, len(polygon)-1):
                        removed[n].append((polygon[0], polygon[i], polygon[i+1]))
                pieces = out
            if pieces != [triangle]:
                cut[k] = pieces
        for part in removed:
            self.pier_water.extend(part)
        self.add_mesh_triangles(((t, WATER) for part in uncut.sea_with(cut) for t in part))
        self.water_count = len(self.triangles)
        self.add_mesh_triangles(uncut.land)
        self.terrain_end = len(self.triangles)

    def add_mesh_triangles(self, triangles):
        indices, vertices, out = self.indices, self.vertices, self.triangles
        for (*corners, solid), color in triangles:
            ids = []
            for point in corners:
                i = indices.get(point)
                if i is None:
                    i = indices[point] = len(vertices)
                    vertices.append(point)
                ids.append(i)
            if solid:
                out.append((tuple(ids), color))

    def dock_cutters(self, docks=None):
        """The deck rectangles subtracted from the water, one convex polygon per dock."""
        cutters = []
        for start, end in (self.docks if docks is None else docks):
            dx, dz = end[0]-start[0], end[1]-start[1]
            length = math.hypot(dx, dz)
            nx, nz = -dz/length*2.1, dx/length*2.1
            cutter = [(start[0]+nx, start[1]+nz), (end[0]+nx, end[1]+nz),
                      (end[0]-nx, end[1]-nz), (start[0]-nx, start[1]-nz)]
            cutter.reverse()  # Counterclockwise in simulation X/Z.
            cutters.append(cutter)
        return cutters

    def mesh_cells(self, field):
        """Lattice cells (x, z, size): coarse where every sample is deep open water."""
        x0, z0, x1, z1 = self.bounds
        STEP, WATER_STEP = self.step, self.water_step
        cells = []
        for z in range(z0, z1, WATER_STEP):
            for x in range(x0, x1, WATER_STEP):
                samples = [(xx,zz) for xx in range(x,x+WATER_STEP+1,STEP)
                           for zz in range(z,z+WATER_STEP+1,STEP)]
                if all(field[p] < -24 for p in samples):
                    cells.append((x,z,WATER_STEP))
                else:
                    cells.extend((xx,zz,STEP) for xx in range(x,x+WATER_STEP,STEP)
                                 for zz in range(z,z+WATER_STEP,STEP))
        return cells

    def face_color(self, points):
        """The colour of a land triangle whose slope decides it; None leaves it to land_color."""
        return None

    def rough_land(self, land):
        """The land triangles, which a subclass may roughen near the shore; never the shoreline
        itself (its vertices are at height 0), so the water is unchanged."""
        return land

    def land_shoreline(self, land):
        """Called with the land triangles before they are coloured; the shoreline is their edges at
        height 0."""

    def land_color(self, cx, cz, y):
        # Broad weathered granite shore, heath above it, wooded inner islands.
        tone = int(5 * math.sin(cx / 180 + cz / 137))
        nx, nz = self.nodes["narrows"]
        if math.hypot((cx-nx) * .85, cz-nz) < 240:
            return (132 + tone, 127 + tone, 117 + tone)
        if y < 7 or cz < -1900:
            return (115 + tone, 116 + tone, 111 + tone)
        if y > 39:
            return (102 + tone, 114 + tone, 88 + tone)
        return (87 + tone, 108 + tone, 72 + tone)

    def box(self, x, z, width, depth, y, height, color):
        a, b, c, d = (x-width/2, y, z-depth/2), (x+width/2, y, z-depth/2), \
            (x+width/2, y, z+depth/2), (x-width/2, y, z+depth/2)
        aa, bb, cc, dd = [(p[0], p[1]+height, p[2]) for p in (a, b, c, d)]
        self.quad(a, aa, bb, b, color)
        self.quad(b, bb, cc, c, tuple(max(0, k-9) for k in color))
        self.quad(c, cc, dd, d, color)
        self.quad(d, dd, aa, a, tuple(min(255, k+6) for k in color))
        self.quad(aa, dd, cc, bb, tuple(min(255, k+9) for k in color))

    def house(self, x, z, width=13, depth=9, color=(143, 58, 46), identity=None, roof=None,
              *, wall=None, pitch=.42, trim=(225, 220, 197), entry=None):
        """Return the sill height. A single entry (-1 or +1) leaves its steps to the caller."""
        self.buildings.append((x,z,width,depth))
        identity = identity or f"archipelago/house/{len(self.buildings)-1}"
        window_start = len(self.windows)
        corners = [(xx, zz) for xx in (x-width/2, x+width/2)
                   for zz in (z-depth/2, z+depth/2)]
        base = max(self.ground(xx, zz) for xx, zz in corners) + .15
        if wall is None:
            wall = 3.8 if width < 11 else 4.4
        rise = depth * pitch
        x0, x1, z0, z1 = x-width/2, x+width/2, z-depth/2, z+depth/2
        # A stone skirt follows the local ground instead of a single oversized plinth.
        for side in (-1, 1):
            for along_x, length in ((True, width), (False, depth)):
                pieces = math.ceil(length/2)
                for i in range(pieces):
                    offset = -length/2 + (i+.5)*length/pieces
                    xx, zz = (x+offset, z+side*depth/2) if along_x else (x+side*width/2, z+offset)
                    bottom = max(0, self.ground(xx, zz)-.7)
                    tone = (i+int(side == 1)) % 3 * 7
                    self.box(xx, zz, length/pieces+.03 if along_x else .35,
                             .35 if along_x else length/pieces+.03, bottom,
                             max(.15, base-bottom), (119+tone, 116+tone, 106+tone))
        self.box(x, z, width, depth, base, wall, color)
        # Gables meet the wall footprint, not the outer edge of the roof overhang.
        a,b,c,d = (x0,base+wall,z0), (x1,base+wall,z0), (x1,base+wall,z1), (x0,base+wall,z1)
        p,q = (x0,base+wall+rise,z), (x1,base+wall+rise,z)
        self.tri((a,p,d), color)
        self.tri((b,c,q), color)

        def roof_strip(left, right, near, far, tint, lift=0):
            # A closed sloping slab; shared coordinates keep its edges watertight.
            def point(xx, zz, top):
                return (xx, base+wall+rise*(1-abs(zz-z)/(depth/2)) + top + lift, zz)
            lo = [point(left,near,0), point(right,near,0),
                  point(right,far,0), point(left,far,0)]
            hi = [point(left,near,.24), point(right,near,.24),
                  point(right,far,.24), point(left,far,.24)]
            # Order the perimeter clockwise when viewed from above.
            if near > far:
                lo.reverse()
                hi.reverse()
            self.quad(*lo, tuple(max(0,k-25) for k in tint))
            self.quad(hi[3],hi[2],hi[1],hi[0],tint)
            for j in range(4):
                k = (j+1)%4
                self.quad(lo[j],hi[j],hi[k],lo[k],tint)

        gable_overhang, eave_overhang = .7, .75
        roof = roof or ((177, 91, 53) if width < 12 else (187, 98, 58))
        for side in (-1, 1):
            edge = z+side*(depth/2+eave_overhang)
            roof_strip(x0-gable_overhang, x1+gable_overhang, z, edge, roof)
            # Broad, low-contrast tile courses, rather than subpixel individual tiles.
            courses = math.ceil((depth/2+eave_overhang)/.8)
            for row in range(1,courses):
                zz = z+side*(depth/2+eave_overhang)*row/courses
                far = zz+side*.045
                points = [(xx, base+wall+rise*(1-abs(zt-z)/(depth/2))+.255, zt)
                          for xx,zt in ((x0-gable_overhang+.26,zz),(x1+gable_overhang-.26,zz),
                                        (x1+gable_overhang-.26,far),(x0-gable_overhang+.26,far))]
                if side > 0:
                    points.reverse()
                self.quad(*points, tuple(k-12 for k in roof))
            # Broad painted verge boards describe the pitched silhouette at game scale.
            for xx in (x0-gable_overhang-.03, x1+gable_overhang-.21):
                roof_strip(xx, xx+.24, z, edge, trim, lift=.035)
            eave = base+wall-rise*eave_overhang/(depth/2)
            self.box(x, edge, width+2*gable_overhang+.06, .18, eave-.16, .34, trim)
        ridge = roof if entry is not None else (151, 76, 45)
        self.box(x, z, width+2*gable_overhang+.05, .28, base+wall+rise+.20, .16, ridge)
        # Sparse battens suggest vertical timber without a noisy stripe on every board.
        batten = tuple(min(255,k+8) for k in color)
        for i in range(1, math.ceil(width/.85)):
            xx = x0+i*width/math.ceil(width/.85)
            for zz in (z0-.025,z1+.025):
                self.box(xx, zz, .045, .07, base, wall-.05, batten)
        for xx in (x0+.1,x1-.1):
            for zz in (z0+.1,z1-.1):
                self.box(xx, zz, .34, .34, base, wall+.08, trim)

        def opening(xx, zz, across_x, door=False, small=False, lift=0):
            w,h = (1.45,2.8) if door else ((1.1,1.25) if small else (1.65,1.95))
            y = base+.08 if door else base+(wall+.45 if small else 1.35+lift)
            outward = -1 if (zz < z if across_x else xx < x) else 1
            def panel(offset, ww, hh, yy, tint):
                self.box(xx if across_x else xx+outward*offset,
                         zz+outward*offset if across_x else zz,
                         ww if across_x else .09, .09 if across_x else ww, yy, hh, tint)
            panel(.07,w+.3,h+.28,y-.1,trim)
            if door:
                panel(.14,w,h,y,(103,59,42))
                panel(.21,w-.25,.07,y+.65,trim)
                panel(.21,w-.25,.07,y+1.45,trim)
            else:
                # Runtime glass uses the same residential schedule and light blend as Outer.
                window_identity = f"{identity}/window/{len(self.windows)-window_start}"
                self.windows.append(dict(
                    position=[-(xx if across_x else xx+outward*.14), y+h/2,
                              zz+outward*.14 if across_x else zz],
                    normal=[0 if across_x else -outward, 0, outward if across_x else 0],
                    width=w, height=h, seed=map_pack.stable_id_hash(window_identity)))
                panel(.21,.10,h,y,trim)
                panel(.21,w,.10,y+h*.52,trim)
                panel(.20,w+.42,.13,y-.14,trim)
        for xx in (x-width*.27,x+width*.27):
            for zz in (z0,z1):
                opening(xx,zz,True)
                if wall >= 7:
                    opening(xx,zz,True,lift=2.85)
        for side, xx in ((-1,x0),(1,x1)):
            opening(xx,z,False,door=entry is None or entry == side)
            if wall >= 7:
                opening(xx,z,False,lift=2.85)
            if depth >= 8:
                for zz in (z-depth*.29,z+depth*.29):
                    opening(xx,zz,False)
            opening(xx,z,False,small=True)
        # Low steps belong to the facade; the surrounding rock remains the main terrace.
        if entry is None:
            for side in (-1,1):
                self.box(x+side*(width/2+.35), z, .7, 1.9, base-.35, .35, (128,124,112))
        if width >= 12:
            self.box(x+width*.23,z+.7, .7,.85,base+wall+rise-.9,2.0,(116,99,81))
        return base

    def slab(self, top, thickness, color):
        """Closed panel, including its underside; top winds clockwise in simulation X/Z."""
        a,b,c = top[:3]
        if (b[0]-a[0])*(c[2]-a[2])-(b[2]-a[2])*(c[0]-a[0]) > 0:
            top = list(reversed(top))
        bottom = [(x,y-thickness,z) for x,y,z in top]
        self.quad(*top, color)
        self.quad(*reversed(bottom), tuple(max(0,k-24) for k in color))
        for i in range(4):
            j = (i+1)%4
            self.quad(top[i],bottom[i],bottom[j],top[j],color)

    def boathouse(self, x, z, side, base, color, open_bay=False, row=0,
                  length=10., width=8., identity=None, roof=None):
        """A windowless timber boat store, with a water-facing gable and wide doors."""
        wall, rise = 3.6, width*.2625
        x0,x1,z0,z1 = x-length/2,x+length/2,z-width/2,z+width/2
        front,back = x-side*length/2,x+side*length/2
        self.buildings.append((x,z,length,width))
        self.boathouses.append(dict(x=x,z=z,length=length,width=width,side=side,
                                    base=base,opening_width=min(5.4,width-2),opening_height=3.0,id=identity,
                                    open_bay=open_bay,row=row,windows=0))
        timber = (222,211,179)
        dark = tuple(int(k*.58) for k in color)
        # Real shell: no wall or fake dark panel behind an open doorway. The darker back
        # and party walls remain visible inside, with a timber floor on the shared quay.
        self.box(x,z,length,width,base-.18,.18,(132,109,78))
        self.box(back,z,.22,width,base,wall,dark)
        for zz in (z0+.11,z1-.11):
            self.box(x,zz,length,.22,base,wall,color)
        opening = min(5.4,width-2)
        post = (width-opening)/2
        for end in (-1,1):
            self.box(front,z+end*(opening/2+post/2),.22,post,base,wall,color)
        self.box(front,z,.22,opening,base+3.0,wall-3.0,color)
        # Gables and a plain closed pitched roof, with no house chimney/attic windows.
        for xx in (x0,x1):
            a,b,c = (xx,base+wall,z0),(xx,base+wall+rise,z),(xx,base+wall,z1)
            self.tri((a,b,c) if xx == x0 else (c,b,a),color)
        for end in (-1,1):
            # Party-wall eaves meet exactly: there is no overhang into the neighbour roof.
            edge = z+end*width/2
            self.slab([(x0-.35,base+wall+rise+.18,z),
                       (x1+.35,base+wall+rise+.18,z),
                       (x1+.35,base+wall+.18,edge),
                       (x0-.35,base+wall+.18,edge)],.18,roof or (169,83,49))
            # Sloping verge only on the exposed front/back; small simple fascia.
            for xx in (x0-.38,x1+.24):
                self.slab([(xx,base+wall+rise+.22,z),(xx+.14,base+wall+rise+.22,z),
                           (xx+.14,base+wall+.22,edge),(xx,base+wall+.22,edge)],
                          .16,timber)
        self.box(x,z,length+.74,.18,base+wall+rise+.18,.12,(138,68,43))
        # A sparse timber rhythm, restricted to the front pillars and gable.
        for end in (-1,1):
            self.box(front-side*.16,z+end*(opening/2+.12),.14,.2,base,3.12,timber)
        self.box(front-side*.16,z,.14,opening+.44,base+3.0,.18,timber)
        if not open_bay:
            door = tuple(max(0,k-25) for k in color)
            for leaf in (-1,1):
                zz = z+leaf*opening/4
                self.box(front-side*.17,zz,.14,opening/2-.04,base+.06,2.87,door)
                # Broad horizontal braces read as working double doors at game scale.
                for height in (.6,2.3):
                    self.box(front-side*.26,zz,.1,opening/2-.22,base+height,.13,timber)
                for dz in (-.7,0,.7):
                    self.box(front-side*.25,zz+dz,.06,.055,base+.1,2.8,
                             tuple(min(255,k+12) for k in door))
            self.box(front-side*.32,z,.1,.1,base+.1,2.9,timber)
        else:
            # Open doors fold against the outer pillars, leaving the complete opening clear.
            for end in (-1,1):
                self.box(front-side*.26,z+end*(width/2-.65),.14,.7,base+.05,2.88,dark)
                self.box(front-side*.35,z+end*(width/2-.65),.08,.58,base+.65,.12,timber)
        # No residential panes, domestic door steps or lit attic window are emitted here.

    def shared_quay(self, quay, layout):
        """Render one planned common quay and its connections to the real solid piers."""
        side,x0,x1 = quay['side'],quay['x0'],quay['x1']
        z0,z1 = quay['z0'],quay['z1']
        probes = [(side*x,z) for x in (x0,(x0+x1)/2,x1)
                  for _,z in harbors.samples((0,z0),(0,z1),2)]
        for b in layout['buildings']:
            if b['quay'] == quay['id'] and b['kind'] == 'boathouse':
                probes += harbors.footprint(b)
        height = max(self.terrain_height(x,z) for x,z in probes)+.18
        quay['height'] = height
        self.harbor_quays.append(quay)
        count = math.ceil((z1-z0)/1.5)
        for i in range(count):
            z = z0+(i+.5)*(z1-z0)/count
            self.box(side*(x0+x1)/2,z,x1-x0,(z1-z0)/count-.025,
                     height-.18,.18,(139+(i%2)*6,116+(i%2)*6,85+(i%2)*6))
        # Water-facing fascia and regularly spaced piles make the shared dock legible.
        self.box(side*x0,(z0+z1)/2,.18,z1-z0,height-.45,.45,(108,87,62))
        for z in range(math.ceil(z0+2),math.floor(z1),6):
            for x in (x0+.2,x1-.2):
                ground = self.terrain_height(side*x,z)
                self.box(side*x,z,.38,.38,max(0,ground-.2),
                         height-max(0,ground-.2),(89,75,57))
        for pier in quay.get('piers',[quay['pier']]):
            start,end = self.docks[pier]
            dx,dz = end[0]-start[0],end[1]-start[1]
            length = math.hypot(dx,dz)
            dx,dz = dx/length,dz/length
            top_x = side*(x0+.15)
            t = (top_x-start[0])/(end[0]-start[0])
            top = (top_x,start[1]+t*(end[1]-start[1]))
            for i in range(8):
                a,b = i*.6,(i+1)*.6
                y = height-(height-1.6)*(i+1)/8
                points = [(top[0]-dx*along-dz*across,y,top[1]-dz*along+dx*across)
                          for along,across in ((a,-1.2),(b,-1.2),(b,1.2),(a,1.2))]
                self.slab(points,.22,(147,122,88))
        return height

    def walking_height(self, x, z):
        """Visible walking surface: raised common quay, connecting ramp, or baked rock."""
        ground = self.terrain_height(x,z)
        if ground is None:
            return None
        for quay in self.harbor_quays:
            across = x*quay['side']
            if quay['z0'] <= z <= quay['z1'] and quay['x0'] <= across <= quay['ramp_end']:
                if across <= quay['x1']:
                    return quay['height']
                land = self.terrain_height(quay['side']*(quay['ramp_end']),z)+.08
                t = (across-quay['x1'])/(quay['ramp_end']-quay['x1'])
                return max(ground+.08,quay['height']+(land-quay['height'])*t)
        return ground+.08

    def cone(self, x, z, base, radius, height, color, sides=6):
        tip = (x, base+height, z)
        for i in range(sides):
            a, b = 2*math.pi*i/sides, 2*math.pi*(i+1)/sides
            self.tri(((x+radius*math.cos(a), base, z+radius*math.sin(a)),
                      (x+radius*math.cos(b), base, z+radius*math.sin(b)), tip), color)

    def shore_at(self, node, bearing, distance=220):
        """First reliably dry point along a direction from a wet destination."""
        x, z = self.nodes[node]
        for d in range(20, distance + 1, 4):
            p = (x + math.cos(bearing)*d, z + math.sin(bearing)*d)
            if self.field(*p)[0] >= 16:
                return p
        return None

    def dock(self, start, end):
        x, z = start
        ex, ez = end
        length = math.hypot(ex-x, ez-z)
        steps = max(1, math.ceil(length/5))
        # Axis-free deck, shared by every pier segment, with timber piles to water level.
        dx, dz = (ex-x)/length, (ez-z)/length
        half = 2.1
        a, b = (x-dz*half, 1.6, z+dx*half), (ex-dz*half, 1.6, ez+dx*half)
        c, d = (ex+dz*half, 1.6, ez-dx*half), (x+dz*half, 1.6, z-dx*half)
        self.quad(a, b, c, d, (142, 119, 86))
        self.quad((a[0], -.7, a[2]), a, b, (b[0], -.7, b[2]), (100, 83, 62))
        self.quad((c[0], -.7, c[2]), c, d, (d[0], -.7, d[2]), (100, 83, 62))
        self.quad((d[0], -.7, d[2]), d, a, (a[0], -.7, a[2]), (100, 83, 62))
        self.quad((b[0], -.7, b[2]), b, c, (c[0], -.7, c[2]), (100, 83, 62))
        for i in range(steps+1):
            t = i/steps
            for side in (-1, 1):
                xx, zz = x+(ex-x)*t+side*dz*half, z+(ez-z)*t-side*dx*half
                self.box(xx, zz, .6, .6, -.7, 3.2, (94, 78, 59))

    def lighthouse(self, x, z, small=False):
        base = self.ground(x, z)
        h, w = (13, 3.5) if small else (29, 7)
        self.lighthouses.append((-x, base+h+2.05, z, w*.74))
        self.box(x, z, w+3, w+3, max(0, base-3), 3.7, (126, 122, 109))
        self.box(x, z, w, w, base+.5, h, (222, 220, 194))
        self.box(x, z, w+.5, w+.5, base+h*.65, h*.16, (158, 55, 43))
        self.box(x, z, w+1.8, w+1.8, base+h, .7, (56, 65, 68))
        self.box(x, z, w*.74, w*.74, base+h+.7, 2.7, (186, 183, 117))
        self.cone(x, z, base+h+3.4, w*.85, 2.8, (60, 67, 69), 8)

    def shore_workshop(self, x, z):
        """A visible working waterfront: lifting derrick, drying racks and timber stacks."""
        y = self.ground(x, z)
        self.box(x, z, 2.2, 2.2, y, 18, (155, 87, 47))
        self.box(x+5, z, 12, 1.1, y+17, 1.1, (166, 101, 54))
        self.box(x+10, z, .2, .2, y+7, 10, (61, 64, 60))
        for dz in (-15, 15):
            for dx in (-4, 4):
                yy = self.ground(x+dx, z+dz)
                self.box(x+dx, z+dz, .5, .5, yy, 5, (123, 100, 70))
            self.box(x, z+dz, 9, .6, y+4.6, .5, (134, 111, 78))
            self.box(x, z+dz, 7, .2, y+2, 2.5, (78, 92, 79))
        for dx, dz in ((-9, 8), (-12, 8), (-9, 12)):
            yy = self.ground(x+dx, z+dz)
            self.box(x+dx, z+dz, 2.5, 2.5, yy, 2, (150, 119, 75))

    def bell_house(self, x, z):
        base = self.ground(x, z)
        self.box(x, z, 9, 9, max(0, base-3), 3.5, (117, 111, 98))
        for dx in (-3, 3):
            for dz in (-3, 3):
                self.box(x+dx, z+dz, .8, .8, base, 14, (174, 167, 140))
        self.box(x, z, 8, 8, base+12, .8, (134, 66, 47))
        self.cone(x, z, base+12.8, 6.5, 5, (93, 110, 91), 4)
        self.cone(x, z, base+6, 2.5, 3, (154, 132, 67), 8)
        self.box(x, z, .5, .5, base+9, 3, (75, 78, 70))

    def plan_dressing(self):
        for x in (-110, 95):
            end = self.shore_at("home", math.atan2(-50, x), 220)
            if end:
                length = math.hypot(*end)
                start = (end[0]*(1-28/length), end[1]*(1-28/length))
                self.docks.append((start, end))
        for node, direction, count in (("net_sheds", math.pi, 4),
                                       ("lagoon", 0, 1), ("beacon", -math.pi/2, 1)):
            shore = self.shore_at(node, direction, 320)
            if not shore:
                # Prefer the nearest low shoreline rather than inventing a floating village.
                choices = [self.shore_at(node, j*math.pi/12, 320) for j in range(24)]
                shore = next((p for p in choices if p), None)
            if shore:
                nx, nz = self.nodes[node]
                sx, sz = shore
                d = math.hypot(sx-nx, sz-nz)
                start = (sx+(nx-sx)*min(28/d, .6), sz+(nz-sz)*min(28/d, .6))
                self.docks.append((start, shore))
                self.sites[node] = (shore, count)

        for identity in harbors.KINDS:
            if identity == 'home':
                anchors = [dict(side=side,shore=self.docks[i][1],pier=i)
                           for i,side in enumerate((-1,1))]
            else:
                index = 2 if identity == 'net_sheds' else 3
                anchors = [dict(side=-1 if identity == 'net_sheds' else 1,
                                shore=self.sites[identity][0],pier=index)]
            seed = self.harbor_seeds.get(identity,harbors.site_seed(self.seed,identity))
            layout = harbors.compose(identity,seed,anchors,self.nodes[identity],self.field,self.ground)
            if identity == 'net_sheds':
                quay = layout['quays'][0]
                local = random.Random(seed ^ 0x6d617269)
                for sign in (-1,1):
                    z = self.sites[identity][0][1]+sign*local.uniform(18,23)
                    side = quay['side']
                    end = (side*quay['x1'],z)
                    length = 34
                    while self.field(end[0]-side*length,z)[0] > -14:
                        length += 4
                        assert length < 100, ('marina approach',seed)
                    start = (end[0]-side*length,z)
                    layout['pier_indices'].append(len(self.docks))
                    self.docks.append((start,end))
                quay['piers'] = layout['pier_indices']
            harbors.add_berths(layout,self.docks,layout['pier_indices'],self.field)
            self.harbors.append(layout)

    def terrain_height(self, x, z):
        """Sample the baked terrain, also used by paths and resident feet."""
        if not hasattr(self, '_land_cells'):
            self._land_cells = {}
            for ids, _ in self.triangles[self.water_count:self.terrain_end]:
                points = [(-self.vertices[i][0], self.vertices[i][1], self.vertices[i][2])
                          for i in ids]
                for ix in range(math.floor(min(p[0] for p in points)/32),
                                math.floor(max(p[0] for p in points)/32)+1):
                    for iz in range(math.floor(min(p[2] for p in points)/32),
                                    math.floor(max(p[2] for p in points)/32)+1):
                        self._land_cells.setdefault((ix, iz), []).append(points)
        for a, b, c in self._land_cells.get((math.floor(x/32), math.floor(z/32)), ()):
            determinant = (b[2]-c[2])*(a[0]-c[0])+(c[0]-b[0])*(a[2]-c[2])
            if abs(determinant) < 1e-9:
                continue
            u = ((b[2]-c[2])*(x-c[0])+(c[0]-b[0])*(z-c[2]))/determinant
            v = ((c[2]-a[2])*(x-c[0])+(a[0]-c[0])*(z-c[2]))/determinant
            if min(u, v, 1-u-v) >= -1e-6:
                return u*a[1]+v*b[1]+(1-u-v)*c[1]
        return None

    def surveyed_walk(self, route):
        """Split on terrain edges so interpolation follows the exact baked facets."""
        points = []
        for a,b in zip(route, route[1:]):
            dx,dz = b[0]-a[0],b[1]-a[1]
            cuts = {0.,1.}
            for quay in self.harbor_quays:
                for across in (quay['x0'],quay['x1'],quay['ramp_end']):
                    if dx:
                        t = (across*quay['side']-a[0])/dx
                        if 0 < t < 1:
                            cuts.add(t)
            triangles = []
            for ix in range(math.floor(min(a[0],b[0])/32), math.floor(max(a[0],b[0])/32)+1):
                for iz in range(math.floor(min(a[1],b[1])/32), math.floor(max(a[1],b[1])/32)+1):
                    triangles.extend(self._land_cells.get((ix,iz), ()))
            for triangle in triangles:
                for p,q in zip(triangle,triangle[1:]+triangle[:1]):
                    ex,ez = q[0]-p[0],q[2]-p[2]
                    determinant = dx*ez-dz*ex
                    if abs(determinant) < 1e-9:
                        continue
                    px,pz = p[0]-a[0],p[2]-a[1]
                    t,u = (px*ez-pz*ex)/determinant,(px*dz-pz*dx)/determinant
                    if 0 < t < 1 and -1e-6 <= u <= 1+1e-6:
                        cuts.add(round(t, 9))
            for t in sorted(cuts)[:-1]:
                x,z = a[0]+dx*t,a[1]+dz*t
                points.append([x,self.walking_height(x,z)+.01,z])
        x,z = route[-1]
        points.append([x,self.walking_height(x,z)+.01,z])
        return points

    def footpath(self, start, end, width=1.8, timber=False):
        """Ground-following strips, wholly on land: no new pier collision footprint."""
        length = math.dist(start, end)
        count = math.ceil(length/1.5)
        dx, dz = (end[0]-start[0])/length, (end[1]-start[1])/length
        for i in range(count):
            corners = []
            for along, side in ((i,-1),(i+1,-1),(i+1,1),(i,1)):
                x = start[0]+dx*length*along/count-dz*side*width/2
                z = start[1]+dz*length*along/count+dx*side*width/2
                y = self.walking_height(x, z)
                assert y is not None, ('footpath over water', x, z)
                corners.append((x, y+.012, z))
            color = ((143, 121, 91) if i % 2 else (152, 130, 99)) if timber else (164, 157, 136)
            self.quad(corners[0], corners[3], corners[2], corners[1], color)
        self.harbor_paths.append(dict(start=start, end=end, width=width, timber=timber))

    def harbor_scenery(self, layout):
        """Render an already composed layout; neither building recipes nor life place sites."""
        for quay in layout['quays']:
            self.shared_quay(quay,layout)
        decks = {q['id']:q['height'] for q in layout['quays']}
        for b in layout['buildings']:
            identity = f'archipelago/harbor/{layout["id"]}/{b["id"]}'
            if b['kind'] == 'boathouse':
                self.boathouse(b['x'],b['z'],b['side'],decks[b['quay']],b['color'],
                               b['open_bay'],b['quay'],length=b['width'],width=b['depth'],identity=identity)
            else:
                self.house(b['x'],b['z'],b['width'],b['depth'],b['color'],identity=identity)
        for path in layout['paths']:
            self.footpath(path['start'],path['end'],path['width'],path['timber'])
            self.harbor_paths[-1].update(path)
        self.harbor_trips.extend(layout['trips'])
        for item in layout['furniture']:
            x,z = item['position']
            y = self.terrain_height(x,z)
            if item['kind'] == 'workshop':
                self.shore_workshop(x,z)
            elif item['kind'] == 'planter':
                self.box(x,z,1.2,1.6,y,.45,(115,91,62))
                self.cone(x,z,y+.45,.9,1.1,(94,119,68),6)
            else:
                self.box(x,z,.9,2.5,y+.5,.18,(134,107,72))
                for offset in (-.9,.9):
                    self.box(x,z+offset,.5,.22,y,.5,(93,85,70))
                self.box(x+item['side']*.4,z,.12,2.5,y+.6,.65,(134,107,72))
        self.structures.append(dict(place=layout['id'],shore=list(self.docks[layout['pier_indices'][0]][1]),
                                    harbor=layout['id'],kind=layout['kind']))

    def dressing(self):
        r = self.rng
        self.structures = []
        for layout in self.harbors:
            self.harbor_scenery(layout)
        mouth_beacon = self.shore_at("mouth", math.atan2(160,120), 300)
        if mouth_beacon:
            self.lighthouse(*mouth_beacon, small=True)
        for start, end in self.docks:
            self.dock(start, end)
        for node, small in (("beacon", True), ("outer_light", False)):
            choices = [self.shore_at(node, j*math.pi/12, 330) for j in range(24)]
            shore = next((p for p in choices if p), None)
            if shore:
                if small:
                    self.bell_house(*shore)
                    self.structures.append({"place": node, "bell_house": list(shore)})
                else:
                    self.lighthouse(*shore)
                    self.house(shore[0]-18, shore[1]+14, width=15, depth=10,
                               color=(186, 180, 149), identity=f"archipelago/{node}/keeper")
                    self.structures.append({"place": node, "lighthouse": list(shore)})
        # Trees cluster on fertile sheltered slopes; exposed outer rocks stay bare.
        self.tree_count = 0
        for _ in range(1800):
            x, z = r.uniform(-1350, 1350), r.uniform(-2100, 420)
            d, _ = self.field(x, z)
            y = self.ground(x, z)
            if d < 30 or y < 9 or y > 52:
                continue
            nx, nz = self.nodes["narrows"]
            if math.hypot((x-nx) * .85, z-nz) < 240:
                continue
            if any(math.hypot(x-s[0], z-s[1]) < 35 for s in
                   [tuple(v["shore"]) for v in self.structures if "shore" in v]):
                continue
            height = r.uniform(9, 18)
            self.box(x, z, .75, .75, y-.4, height*.6, (93, 79, 57))
            lx, lz = self.nodes["lagoon"]
            if math.hypot(x-lx, z-lz) < 370:
                self.cone(x, z, y+height*.25, height*.48, height*.55, (68, 96, 59), 8)
                self.cone(x, z, y+height*.55, height*.32, height*.45, (82, 110, 66), 8)
            else:
                self.cone(x, z, y+height*.25, height*.30, height*.70, (46, 74, 54))
                self.cone(x, z, y+height*.55, height*.20, height*.55, (55, 85, 59))
            self.tree_count += 1

    def preview(self, output):
        width, height = 800, 928
        def pos(p):
            # The in-game nautical chart has east to the right; simulation X increases west.
            return ((BOUNDS[2]-p[0])/4, (BOUNDS[3]-p[1])/4)
        lines = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
                 f'viewBox="0 0 {width} {height}">',
                 '<rect width="100%" height="100%" fill="#284f67"/>',
                 '<g stroke="none">']
        for ids, color in self.triangles[self.water_count:self.terrain_end]:
            points = [pos((-self.vertices[i][0], self.vertices[i][2])) for i in ids]
            coords = ' '.join(f'{x:.2f},{z:.2f}' for x, z in points)
            lines.append(f'<polygon points="{coords}" fill="rgb{color}"/>')
        lines.append('</g><g fill="none" stroke="#c8c28c" stroke-width="1.2" '
                     'stroke-dasharray="4 4" opacity=".7">')
        for a, b, _, bends in self.routes:
            points = [pos(p) for p in [self.nodes[a], *bends, self.nodes[b]]]
            lines.append('<polyline points="'+' '.join(f'{x:.1f},{z:.1f}' for x,z in points)+'"/>')
        lines.append('</g><g fill="#fff4cd" font-family="monospace" font-size="12">')
        for name, node, _ in self.places:
            x, z = pos(self.nodes[node])
            lines.append(f'<circle cx="{x}" cy="{z}" r="3"/><text x="{x+7}" '
                         f'y="{z-6}">{name}</text>')
        lines += [f'<text x="15" y="26">SKERRY REACH / SEED {self.seed}</text>',
                  '<text x="15" y="46">Synthetic coast; dashed lines are verified route samples</text>',
                  '</g></svg>']
        (output / "preview.svg").write_text('\n'.join(lines)+'\n', newline='\n')
        # A dependency-free raster companion lets review tools inspect the coastline too.
        pixels = [bytearray((40,79,103)*width) for _ in range(height)]
        for ids,color in self.triangles[self.water_count:self.terrain_end]:
            points = [pos((-self.vertices[i][0], self.vertices[i][2])) for i in ids]
            for iy in range(max(0, math.ceil(min(p[1] for p in points))),
                            min(height, math.ceil(max(p[1] for p in points)))):
                intersections = []
                for a,b in zip(points,points[1:]+points[:1]):
                    if min(a[1],b[1]) <= iy+.5 < max(a[1],b[1]):
                        t = (iy+.5-a[1])/(b[1]-a[1])
                        intersections.append(a[0]+t*(b[0]-a[0]))
                if len(intersections) == 2:
                    lo,hi = sorted(intersections)
                    lo,hi = max(0,math.ceil(lo-.5)),min(width,math.ceil(hi-.5))
                    pixels[iy][lo*3:hi*3] = bytes(color)*(hi-lo)
        for a,b,_,bends in self.routes:
            points = [pos(p) for p in [self.nodes[a],*bends,self.nodes[b]]]
            for p,q in zip(points,points[1:]):
                count = math.ceil(math.dist(p,q)*2)
                for i in range(count+1):
                    if i%16 < 8:
                        x,y = round(p[0]+(q[0]-p[0])*i/count),round(p[1]+(q[1]-p[1])*i/count)
                        if 0 <= x < width and 0 <= y < height:
                            pixels[y][x*3:x*3+3] = bytes((222,210,151))
        for _,node,_ in self.places:
            x,y = [round(v) for v in pos(self.nodes[node])]
            for dy in range(-3,4):
                for dx in range(-3,4):
                    if 0 <= x+dx < width and 0 <= y+dy < height:
                        pixels[y+dy][(x+dx)*3:(x+dx)*3+3] = bytes((255,245,205))
        def chunk(kind, data):
            return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data))
        png = b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>2I5B',width,height,8,2,0,0,0))
        png += chunk(b'IDAT',zlib.compress(b''.join(b'\0'+row for row in pixels),9))
        (output/"preview.png").write_bytes(png+chunk(b'IEND',b''))

    def validate(self):
        # Independent sampled routes are checked against the actual emitted water triangles
        # below by test_generate_archipelago.py; this also validates the continuous recipe.
        for a, b, width, bends in self.routes:
            points = [self.nodes[a], *bends, self.nodes[b]]
            for p, q in zip(points, points[1:]):
                for i in range(math.ceil(math.dist(p, q)/8)+1):
                    t = i/max(1, math.ceil(math.dist(p, q)/8))
                    x, z = p[0]+t*(q[0]-p[0]), p[1]+t*(q[1]-p[1])
                    assert self.field(x, z)[0] <= -width+1e-6, (a, b, x, z)
        assert all(self.field(0, -z)[0] < -30 for z in range(0, 65, 4))
        # Shared edges occur twice inside water; once at actual coast/playable rectangle.
        edges = Counter(tuple(sorted((a,b))) for (ids, _) in self.triangles[:self.water_count]
                        for a,b in zip(ids, ids[1:]+ids[:1]))
        assert max(edges.values()) == 2
        self.shore_edges = [edge for edge, count in edges.items() if count == 1]
        assert len(self.shore_edges) > 100
        # Every water triangle has upward winding and nontrivial area after float32 bake.
        for ids, _ in self.triangles[:self.water_count]:
            a,b,c = [self.vertices[i] for i in ids]
            area = (b[2]-a[2])*(c[0]-a[0])-(b[0]-a[0])*(c[2]-a[2])
            assert area > 1e-7, (ids, area)

    def build(self):
        self.plan_dressing()
        self.terrain()
        self.dressing()
        self.validate()
        return self

    def life(self):
        """Independent local circuits: home, fishing islands, outer coast and lagoon."""
        def graph_path(indices, reverse=None):
            path = []
            for k,index in enumerate(indices):
                a,b,_,bends = self.routes[index]
                points = [self.nodes[a], *bends, self.nodes[b]]
                if reverse and reverse[k]:
                    points.reverse()
                path.extend(points if not path else points[1:])
            if math.dist(path[0],path[-1]) < .001:
                path.pop()
            return path
        lx,lz = self.nodes['lagoon']
        actors = [
            dict(id='harbour_launch', recipe='CRUISER', speed=2.8, period=280, phase=188,
                 points=[(-12,-40),(-12,-260),(12,-260),(12,-40)], radius=10, stops=[1,3]),
            dict(id='fishing_round', recipe='WORKBOAT', speed=3.5, period=1000, phase=230,
                 points=graph_path([1,2,3],[False,False,True]), radius=16, stops=[2]),
            dict(id='outer_sail', recipe='SAILBOAT', speed=0, period=1400, phase=450,
                 points=graph_path([7,9,8],[False,True,True]), radius=20, stops=[]),
            dict(id='lagoon_dinghy', recipe='RUNABOUT', speed=1.2, period=180, phase=0,
                 points=[(lx-14,lz-18),(lx+14,lz-18),(lx+14,lz+18),(lx-14,lz+18)],
                 radius=10, stops=[1]),
        ]
        flocks = [('home_gulls','home',8,-1,20,7),
                  ('net_shed_gulls','net_sheds',7,-1,38,7),
                  ('fishing_followers','net_sheds',6,1,27,6),
                  ('outer_gulls','outer_light',5,-1,70,13)]
        # Resident paths stay on surveyed, low shore terraces; their feet use the actual
        # emitted terrain triangles rather than the continuous pre-triangulation height.
        land_cells = {}
        for ids,_ in self.triangles[self.water_count:self.terrain_end]:
            points = [(-self.vertices[i][0],self.vertices[i][1],self.vertices[i][2]) for i in ids]
            for ix in range(math.floor(min(p[0] for p in points)/32),
                            math.floor(max(p[0] for p in points)/32)+1):
                for iz in range(math.floor(min(p[2] for p in points)/32),
                                math.floor(max(p[2] for p in points)/32)+1):
                    land_cells.setdefault((ix,iz),[]).append(points)
        residents = []
        colors = [(181,111,55),(65,99,129),(179,164,109),(136,66,53)]
        for trip in self.harbor_trips:
            route = []
            for p in trip['points']:
                while len(route) >= 2:
                    a,b = route[-2:]
                    if abs((b[0]-a[0])*(p[1]-b[1])-(b[1]-a[1])*(p[0]-b[0])) > 1e-5:
                        break
                    route.pop()
                route.append(p)
            points = self.surveyed_walk(route)
            assert len(points) <= 24 and all(p[1] is not None for p in points)
            i = len(residents)
            length = sum(math.dist(a,b) for a,b in zip(points,points[1:]))
            residents.append(dict(id=trip['id'], start=points[0], end=points[-1],
                                  points=points, period=length*2/.85+trip['pause']*2,
                                  phase=i*13, coat=colors[i%len(colors)],
                                  carry=trip['carry'], pause=trip['pause']))
        # Each grid node bounds all triangles in its four adjacent cells. Bilinear
        # interpolation therefore stays above actual land, with smooth shared transitions.
        cell_heights = {cell:max(p[1] for triangle in triangles for p in triangle)
                        for cell,triangles in land_cells.items()}
        ground = [math.ceil(100*max(cell_heights.get((math.floor(x/32)+dx,
                                                     math.floor(z/32)+dz),0)
                                    for dx in (-1,0) for dz in (-1,0)))
                  for z in range(BOUNDS[1],BOUNDS[3]+1,32)
                  for x in range(BOUNDS[0],BOUNDS[2]+1,32)]
        return actors,flocks,residents,ground

    def marina(self):
        return [berth for layout in self.harbors for berth in layout['berths']]

    def write_life(self, output):
        actors,flocks,residents,ground = self.life()
        f = map_pack.c_float
        lines = ['// Generated native life. POINTS routes use renderer east/Z; residents use simulation X/Z.',
                 'static const BoatSceneDefinition archipelago_life = {',
                 '    .version = BOAT_SCENE_VERSION, .berths_present = true,',
                 f'    .berth_count = {len(self.marina())}, .berths = {{']
        for berth in self.marina():
            lines += [f'        {{ .id = "{berth["id"]}", .recipe = BOAT_SCENE_BERTH_{berth["recipe"]},',
                      f'          .x = {f(berth["x"])}, .z = {f(berth["z"])}, '
                      f'.heading = {f(berth["heading"])}, .mooring = BOAT_SCENE_MOORING_PONTOON }},']
        lines += ['    }, .traffic_present = true,',
                  '    .traffic = { .actor_count = 4, .actors = {']
        for a in actors:
            lines += [f'        {{ .id = "{a["id"]}", .shape = WATERFRONT_ROUTE_POINTS,',
                      f'          .recipe = WATERFRONT_CRAFT_{a["recipe"]}, .retain = 0xff,',
                      f'          .speed = {f(a["speed"])}, .accel = 4, '
                      f'.period = {a["period"]}, .phase = {f(a["phase"])},',
                      f'          .point_count = {len(a["points"])}, .points = {{']
            lines += [f'              {{ {f(-x)}, {f(z)}, {f(a["radius"])} }},'
                      for x,z in a['points']]
            lines += ['          },', f'          .stop_count = {len(a["stops"])}, .stops = {{']
            lines += [f'              {{ .id = "landing_{i}", .segment = {s}, .dwell = -1 }},'
                      for i,s in enumerate(a['stops'])]
            if not a['stops']:
                lines += ['              { 0 },']
            lines += ['          } },']
        lines += ['    } }, .gulls_present = true, .gulls = { .flock_count = 4, .flocks = {']
        for i,(name,node,count,follow,radius,height) in enumerate(flocks):
            x,z = self.nodes[node]
            if node == 'home':
                z -= 145
            lines += [f'        {{ .id = "{name}", .x = {f(x)}, .z = {f(z)}, .count = {count},',
                      f'          .seed = {self.seed+i*19}, .radius = {radius}, .height = {height},',
                      f'          .rate = .15f, .follow_actor = {follow}, .implicit_cues = true }},']
        lines += ['    } }', '};',
                  'static const BoatArchipelagoResident archipelago_residents[] = {']
        assert residents, 'Expected inhabited shore paths'
        for r in residents:
            start,end = ', '.join(f(v) for v in r['start']), ', '.join(f(v) for v in r['end'])
            coat = ', '.join(str(v) for v in r['coat'])
            lines += [f'    {{ {{ {start} }}, {{ {end} }}, {f(r["period"])}, '
                      f'{f(r["phase"])}, {{ {coat}, 255 }}, {f(r["pause"])}, '
                      f'{str(r["carry"]).lower()}, {len(r["points"])}, {{']
            lines += (['        { '+', '.join(f(v) for v in p)+' },' for p in r['points']]
                      if r['points'] else ['        { 0, 0, 0 },'])
            lines += ['    } },']
        lines += ['};', 'static const Vector3 archipelago_moorings[][2] = {']
        for berth in self.marina():
            ties = ', '.join('{ '+f(-x)+', 1.6f, '+f(z)+' }' for x,z in berth['ties'])
            lines += ['    { '+ties+' },']
        lines += ['};', 'static const BoatArchipelagoLantern archipelago_lanterns[] = {']
        for x,y,z,width in self.lighthouses:
            lines += [f'    {{ {{ {f(x)}, {f(y)}, {f(z)} }}, {f(width)} }},']
        lines += ['};', 'static const BoatArchipelagoWindow archipelago_windows[] = {']
        for window in self.windows:
            position = ', '.join(f(v) for v in window['position'])
            normal = ', '.join(f(v) for v in window['normal'])
            lines += [f"    {{ {{ {position} }}, {{ {normal} }}, "
                      f"{f(window['width'])}, {f(window['height'])}, {window['seed']}u }},"]
        # The common final terminator below closes the window table first.
        columns = (BOUNDS[2]-BOUNDS[0])//32+1
        rows = (BOUNDS[3]-BOUNDS[1])//32+1
        lines += ['};', f'enum {{ archipelago_ground_columns = {columns}, '
                  f'archipelago_ground_rows = {rows} }};',
                  'static const unsigned short archipelago_ground_cm[] = {']
        lines += ['    '+', '.join(str(v) for v in ground[i:i+16])+','
                  for i in range(0,len(ground),16)]
        lines += ['};', '']
        (output/'life.h').write_text('\n'.join(lines), newline='\n')
        return dict(actors=actors, residents=residents,
                    gulls=sum(flock[2] for flock in flocks), windows=len(self.windows),
                    physical_traffic_wakes=False)

    def write(self, output):
        output.mkdir(parents=True, exist_ok=True)
        blob = map_pack.write(output, "archipelago", "tools/generate_archipelago.py",
                              self.vertices, self.triangles, self.terrain_end)
        # map_pack's legacy default attribution names OSM; this recipe uses no real map data.
        surface_vertices = [tuple(map_pack.f32(f"{v:.4f}") for v in p) for p in self.vertices]
        surface_triangles = list(self.triangles[:self.water_count])
        for triangle in self.pier_water:
            start = len(surface_vertices)
            surface_vertices.extend(tuple(map_pack.f32(f"{v:.4f}") for v in (-x,y,z))
                                    for x,y,z in triangle)
            surface_triangles.append(((start,start+1,start+2), WATER))
        header = map_pack.water_header("archipelago", "tools/generate_archipelago.py",
            surface_vertices, surface_triangles,
            f"enum {{ archipelago_navigation_triangles = {self.water_count} }};\n").replace(
            "// Map data (c) OpenStreetMap contributors, ODbL 1.0; see manifest.json.",
            "// Synthetic geometry; no external geographic sources. See manifest.json.").replace(
            "// The leading water triangles of scenery.bin, which the loader checks against these.",
            "// Navigation prefix matches scenery.bin; appended sea beneath piers is render-only.")
        (output/"water.h").write_text(header, newline='\n')
        places = ['// Generated by tools/generate_archipelago.py. Do not edit.',
                  'static const BoatArchipelagoPlace archipelago_places[] = {']
        for name, node, radius in self.places:
            x,z = self.nodes[node]
            places.append(f'    {{ "{name}", {{ {map_pack.c_float(x)}, '
                          f'{map_pack.c_float(z)} }}, {map_pack.c_float(radius)} }},')
        (output/"places.h").write_text('\n'.join(places+['};', '']), newline='\n')
        routes = []
        route_points = []
        route_offsets = [0]
        for a,b,width,bends in self.routes:
            points = [self.nodes[a], *bends, self.nodes[b]]
            route_points.extend(points)
            route_offsets.append(len(route_points))
            routes.append({"from": a, "to": b, "minimum_recipe_half_width_m": width,
                           "length_m": round(sum(math.dist(p,q) for p,q in zip(points,points[1:])),1),
                           "points": points})
        route_lines = ['// Generated by tools/generate_archipelago.py. Simulation X/Z.',
                       'static const Vector2 archipelago_route_points[] = {']
        route_lines += [f'    {{ {map_pack.c_float(x)}, {map_pack.c_float(z)} }},'
                        for x,z in route_points]
        route_lines += ['};', 'static const unsigned archipelago_route_offsets[] = {',
                        '    '+', '.join(str(i) for i in route_offsets)+',', '};', '']
        (output/"routes.h").write_text('\n'.join(route_lines), newline='\n')
        life = self.write_life(output)
        manifest = {
            "name": "Skerry Reach", "location": "archipelago", "recipe": RECIPE,
            "seed": self.seed, "generator": "tools/generate_archipelago.py",
            "sources": "Entirely synthetic; no external geographic source data",
            "coordinates": "Metres; places/routes simulation X/Z; mesh X=-simulation X",
            "bounds_simulation_xz": BOUNDS, "lattice_step_m": STEP,
            "open_water_step_m": WATER_STEP,
            "spawn": {"position": [0,0], "heading_radians": 0},
            "scenery_sha256": hashlib.sha256(blob).hexdigest(),
            "water_header_sha256": hashlib.sha256(header.encode()).hexdigest(),
            "counts": {"island_recipes": len(self.islands), "trees": self.tree_count,
                       "filled_inland_lattice_pockets": self.filled_pockets,
                       "vertices": len(self.vertices), "triangles": len(self.triangles),
                       "water_triangles": self.water_count,
                       "pier_surface_triangles": len(self.pier_water), "shore_edges": len(self.shore_edges),
                       "scenery_bytes": len(blob)},
            "places": [{"name": name, "id": node, "position": self.nodes[node],
                        "arrival_radius_m": radius}
                       for name,node,radius in self.places],
            "routes": routes, "structures": self.structures,
            "life": life, "marina": self.marina(), "footpaths": self.harbor_paths, "harbors": self.harbors,
            "boathouses": self.boathouses, "quays": self.harbor_quays,
            "dock_footprints": [{"start": a, "end": b, "width_m": 4.2} for a,b in self.docks],
            "limits": ["Bounded offline bake; outside rectangle is collision shore",
                       "Seed variation preserves the same region/route grammar",
                       "Coast and solid pier footprints supply static collision; land buildings are scenery",
                       "No bathymetry, tides, reactive traffic AI or infinite streaming"],
        }
        for place in manifest["places"]:
            node = place["id"]
            target = next((item.get("lighthouse", item.get("bell_house", item.get("shore")))
                           for item in reversed(self.structures) if item["place"] == node), None)
            if node == "home":
                target = self.shore_at("home", math.atan2(-70,-100), 240)
            if target is None:
                target = self.shore_at(node, 0, 300) or self.shore_at(node, math.pi, 300)
            if target:
                x,z = self.nodes[node]
                # Review from a usable boating approach, not a distant graph waypoint.
                distance = math.hypot(target[0]-x,target[1]-z)
                stand_off = 250 if node == "outer_light" else 110
                t = max(0,1-stand_off/distance)
                while t > 0 and self.field(x+(target[0]-x)*t,z+(target[1]-z)*t)[0] > -20:
                    t = max(0,t-.05)
                cx,cz = x+(target[0]-x)*t,z+(target[1]-z)*t
                heading = math.atan2(target[0]-cx, -(target[1]-cz))
                place["capture"] = {"start": [cx,cz], "heading_degrees": round(math.degrees(heading),2),
                                    "target": target}
            if node == "narrows":
                # Look along the passage between its rock walls, rather than into a wall.
                x,z = self.nodes[node]
                target = self.routes[4][3][0]
                place["capture"] = {"start": [x,z],
                                    "heading_degrees": round(math.degrees(
                                        math.atan2(target[0]-x, -(target[1]-z))), 2),
                                    "target": target}
            elif node == "outer_light" and target:
                # The full headland and tower must fit above the default low helm camera.
                cx,cz = self.routes[9][3][-1]
                place["capture"] = {"start": [cx,cz],
                                    "heading_degrees": round(math.degrees(
                                        math.atan2(target[0]-cx, -(target[1]-cz))), 2),
                                    "target": target}
        (output/"manifest.json").write_text(json.dumps(manifest, indent=2)+'\n', newline='\n')
        self.preview(output)
        harbors.preview(self.harbors,output,self.field,self.docks)
        return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seed", type=int, default=DEFAULT_SEED)
    parser.add_argument("--output", type=Path, default=ROOT/"assets/geometry/archipelago")
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--coast-atlas-seed", type=int, metavar="N",
                        help="Offline pilot: mesh tools/coast_atlas.py seed N instead of the "
                             "fixed island skeleton (geography only; see docs/procedural/README.md)")
    parser.add_argument("--shore-step", type=int, choices=(8, 16), default=8,
                        help="Shore lattice in metres for --coast-atlas-seed (default 8)")
    parser.add_argument("--recipe", type=Path, metavar="PATH",
                        help="With --coast-atlas-seed: world recipe JSON (tools/recipes/); its seed "
                             "must match")
    parser.add_argument("--no-saltvik", action="store_true",
                        help="Keep the original Saltvik buildings, without the homestead, for "
                             "terrain replay comparisons")
    parser.add_argument("--no-homestead", action="store_true",
                        help="Leave out the cabin and jetty south of Saltvik, for comparisons")
    parser.add_argument("--legacy-terrain", action="store_true",
                        help="Omit the native Lofoten range to rebuild the original preview base")
    parser.add_argument("--geography-only", action="store_true",
                        help="With --coast-atlas-seed: mesh and dress without the seed-5 pilot "
                             "voyages, gulls or spawn proof (G2b exact navigation checks)")
    parser.add_argument("--harbor-seed", action="append", default=[], metavar="ID=SEED",
                        help="Change only home, net_sheds or lagoon; offline bake only")
    args = parser.parse_args()
    if args.recipe is not None and args.coast_atlas_seed is None:
        parser.error('--recipe requires --coast-atlas-seed')
    if args.no_saltvik and args.recipe is None:
        parser.error('--no-saltvik requires a recipe with saltvik enabled')
    if args.no_homestead and args.recipe is None:
        parser.error('--no-homestead requires a recipe with homestead enabled')
    if args.legacy_terrain and args.recipe is None:
        parser.error('--legacy-terrain requires a native_range_v2 recipe')
    overrides = {}
    for value in args.harbor_seed:
        try:
            identity,seed = value.split('=',1)
            if identity not in harbors.KINDS or identity in overrides:
                raise ValueError()
            overrides[identity] = int(seed)
        except ValueError:
            parser.error('--harbor-seed requires a unique home, net_sheds or lagoon ID and integer seed')
    if args.coast_atlas_seed is not None:
        if args.self_test or overrides:
            parser.error('--coast-atlas-seed cannot be combined with --self-test or --harbor-seed')
        import archipelago_atlas_bake as atlas_bake
        recipe = None
        if args.recipe is not None:
            import world_recipe
            try:
                recipe = world_recipe.load(args.recipe)
            except world_recipe.RecipeError as error:
                parser.error(str(error))
            if recipe.seed != args.coast_atlas_seed:
                parser.error(f'recipe {recipe.name} is for seed {recipe.seed}, '
                             f'not --coast-atlas-seed {args.coast_atlas_seed}')
            if recipe.native_range_v2 and args.shore_step != 8:
                parser.error('native_range_v2 requires --shore-step 8')
            if args.no_saltvik:
                if not recipe.saltvik:
                    parser.error('--no-saltvik requires a recipe with saltvik enabled')
                recipe = replace(recipe, saltvik=False, homestead=False)
            if args.no_homestead:
                if not recipe.homestead:
                    parser.error('--no-homestead requires a recipe with homestead enabled')
                recipe = replace(recipe, homestead=False)
            if args.legacy_terrain:
                if not recipe.native_range_v2:
                    parser.error('--legacy-terrain requires a native_range_v2 recipe')
                recipe = replace(recipe, native_range_v2=None, legacy_terrain=True, saltvik=False,
                                 homestead=False)
        output = args.output if args.output != ROOT/"assets/geometry/archipelago" else \
            ROOT/"build/archipelago-pilot"
        result = atlas_bake.bake(args.coast_atlas_seed, output, args.shore_step,
                                 args.geography_only, recipe=recipe)
        print(f'archipelago atlas seed={args.coast_atlas_seed}: {result["counts"]}')
        return
    if args.self_test and overrides:
        parser.error('--harbor-seed cannot be combined with --self-test')
    if args.self_test:
        signatures = []
        for seed in (DEFAULT_SEED, DEFAULT_SEED+1, DEFAULT_SEED+2):
            with tempfile.TemporaryDirectory() as directory:
                world = World(seed).build()
                result = world.write(Path(directory))
                signatures.append(result["scenery_sha256"])
                print(f'seed={seed}: {result["counts"]}')
        assert len(set(signatures)) == 3
        print("archipelago_generator=ok seeds=3")
    else:
        result = World(args.seed,overrides).build().write(args.output)
        print(f'archipelago seed={args.seed}: {result["counts"]}')


if __name__ == "__main__":
    main()
