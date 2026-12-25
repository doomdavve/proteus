"""Bake a coast_atlas height field as an archipelago world (Skerry Reach).

`python3 tools/generate_archipelago.py --coast-atlas-seed N --output DIR` calls bake() here
(DIR defaults to build/archipelago-pilot). The accepted atlas candidate's elevation field replaces
the fixed island skeleton and is meshed with the existing marching-triangle machinery
(World.terrain), dressed with settlements, berths and wharves, and given generated voyages and gulls
(--geography-only stops after the dressing). Hooks: manifest["atlas"]["sites"] (role sites with
approach points and starts), places.h and life.h. A dressed bake also writes
world.pack, the whole world in one file (tools/world_pack.py, docs/PROCEDURAL_WORLD.md); the other
files do not depend on it. manifest["diagnostics"] (bake_diagnostics.py) holds
the seed, recipe, atlas attempts and their rejection reasons, stage timings, dressing attempts and
drops; it is not an input of any generated file. A bake that fails writes DIR.failure.json and
exits with one line, leaving no partial DIR; a success replaces DIR's bake files with
manifest.json last. All coordinates are simulation X/Z: x = -east, z = north, with
the spawn at (0, 0) and heading 0 looking down -z, as for the shipped bake.
"""
import gc
import hashlib
import json
import math
import time
import random
import shutil
import struct
from pathlib import Path
import sys

import coast_atlas as atlas
import map_pack
import generate_archipelago as gen
import archipelago_settlements as settle
import archipelago_voyages as voyages
import archipelago_fleet as fleet
import archipelago_pack
import world_pack
import world_recipe
import world_boulders
import world_stamps
import saltvik
import lofoten_homestead
import bake_diagnostics as diagnostics
from bake_diagnostics import BakeFailure

CELL = atlas.DERIVED['cell_m']        # the atlas lattice; shore refinement subdivides it
CLEAR = atlas.G0['hull_radius_player_m'] + atlas.G0['shore_clearance_m']   # 18 m
COARSE_CLEAR = 56                      # a 32 m open-water cell needs this much room all round
SPAWN_RUN_M = 160                      # clear run required along the spawn heading
NAMES = {
    'village': ['SALTVIK', 'HAMNHOLM', 'KYRKVIK', 'NORDVAG', 'GRYTHOLM', 'SKARVIK'],
    'marina': ['GASTHAMN', 'BATVIK', 'SEGELHAMN', 'LUGNVIK', 'ROSHAMN', 'KALVHAMN'],
    'fishing': ['FISKELAGE', 'SILLVIK', 'LANGHAMN'],
    # the first five are the pilot's; names past them are for the G3 groups
    'boathouse': ['BADHUS', 'NOTHUS', 'STRANDHUS', 'BOTVIK', 'KLINTHUS', 'SJOBOD', 'NAUST', 'VIKEN',
                  'HOLMEN', 'BRYGGAN', 'SKAGET', 'LILLEVIK', 'STORVIK', 'ROSVIK', 'ALHOLMEN',
                  'KALVSUND', 'SNACKVIK', 'HAMNVIK', 'BERGSHAMN', 'BATHUS'],
}
# Relief (G1b-2): granite domes and ridges above the atlas heights; the shoreline is untouched.
# Metres around a role site (and the 100 m fade beyond) that keep the atlas's gentle shelf.
RELIEF_KEEP = {'village': 75, 'marina': 70, 'fishing': 80, 'boathouse': 45}
# TW4a-3: shore roughness stays off the ground within these metres of a role site, 20 m past the
# square shore grid each layout reads (archipelago_settlements: 250, 170, 170, 120 m half sides),
# so houses, sheds, wharves and footways stand on the ground they were planned on.
ROUGH_KEEP = {'village': 270, 'marina': 190, 'fishing': 190, 'boathouse': 140}
ROUGH_RINGS = (1.0, 0.65, 0.3)          # share of the roughness by lattice ring from the shoreline
DOME_M, TOP_M, SHOULDER_M = 32.0, 64.0, 8.0
# (hull, trim) choices per berth recipe: white and coloured leisure hulls, dark work hulls.
HULLS = {
    'SKIFF': [((196, 62, 46), (232, 224, 200)), ((58, 104, 96), (226, 214, 180)), ((218, 210, 186), (60, 70, 82))],
    'RUNABOUT': [((181, 66, 49), (234, 222, 190)), ((232, 230, 222), (40, 80, 120)), ((52, 82, 118), (232, 224, 200))],
    'SAILBOAT': [((236, 234, 226), (45, 72, 109)), ((226, 222, 208), (150, 52, 44)), ((44, 70, 104), (232, 226, 206))],
    'SAILBOAT_7M': [((229, 223, 203), (75, 117, 108)), ((236, 234, 226), (160, 56, 46)), ((226, 218, 190), (48, 76, 110))],
    'CRUISER': [((238, 236, 228), (42, 82, 113)), ((232, 226, 208), (120, 40, 34)), ((214, 218, 220), (60, 70, 76))],
    'SPEEDBOAT': [((225, 228, 221), (203, 62, 40)), ((40, 62, 92), (230, 230, 222))],
    'WORKBOAT': [((43, 83, 90), (222, 158, 58)), ((120, 52, 44), (214, 206, 180)), ((70, 76, 80), (222, 158, 58))],
}
ARRIVAL_M = {'village': 75, 'marina': 70, 'fishing': 70, 'boathouse': 60}
# G4a: the scene holds BOAT_SCENE_BERTHS hulls, enough for every site, so seeds beyond the pilot no
# longer share a smaller cap by role; an empty dict still selects their turned docks.
FAIR_BERTHS = {}
PILOT_SEED = 5                          # the accepted G1b pilot: its settlement layout is kept as it was
WANTED = {'village': 3, 'marina': 2, 'fishing': 2, 'boathouse': 2}


_ACCEPTED = {}


# Diagnostics of the bake in progress (bake_diagnostics.py). They go to manifest.json and the
# failure record only, never into the generated headers, scenery.bin or any hash.
DIAG = diagnostics.Diagnostics(None, None)
_ATTEMPTS = {}


def accepted(seed):
    """First accepted candidate of the seed, exactly as the atlas run would pick it."""
    if seed in _ACCEPTED:
        if not DIAG.attempts:
            DIAG.attempts = list(_ATTEMPTS[seed])
        return _ACCEPTED[seed]
    with DIAG.stage('atlas'):
        for index in range(atlas.DERIVED['retry_limit'] + 1):
            attempt, res, grid = atlas.run_candidate(seed, index, CELL)
            DIAG.attempt(index, attempt['accepted'], attempt['reasons'])
            if attempt['accepted']:
                _ACCEPTED[seed] = (index, attempt, res, grid)
                _ATTEMPTS[seed] = list(DIAG.attempts)
                return _ACCEPTED[seed]
        why = '; '.join(f"candidate {a['candidate']}: {', '.join(a['reasons']) or 'rejected'}"
                        for a in DIAG.attempts)
        raise BakeFailure(f'coast atlas has no accepted candidate in {len(DIAG.attempts)} '
                          f'attempts ({why})')


def rotate(array, S):
    """Clockwise quarter turn of an S x S row-major array (the crop maps onto itself)."""
    return [array[(S - 1 - x) * S + y] for y in range(S) for x in range(S)]


def rotate_cell(x, y, S):
    return S - 1 - y, x


def water_components(elev, S, lo, hi):
    """Label the water lattice points of the crop (joined as the emitted triangulation joins
    them); returns (label per point, -1 on land, size per label)."""
    label, sizes = [-1] * (S * S), []
    offsets = (1, -1, S, -S, S + 1, -S - 1)
    for y in range(lo, hi + 1):
        for x in range(lo, hi + 1):
            start = y * S + x
            if label[start] >= 0 or elev[start] > 0:
                continue
            n = len(sizes)
            label[start] = n
            pending, size = [start], 0
            while pending:
                i = pending.pop()
                size += 1
                for o in offsets:
                    j = i + o
                    jx, jy = j % S, j // S
                    if lo <= jx <= hi and lo <= jy <= hi and label[j] < 0 and elev[j] <= 0:
                        label[j] = n
                        pending.append(j)
            sizes.append(size)
    return label, sizes


def run_length(dm, S, i, step, limit):
    n = 0
    while n < limit and dm[i + (n + 1) * step] >= CLEAR:
        n += 1
    return n


class MeshProblem(AssertionError):
    """The cut water is not a manifold; `at` is the simulation X/Z of the first evidence."""

    def __init__(self, message, at):
        AssertionError.__init__(self, message)
        self.at = at


class AtlasWorld(gen.World):
    def vertex_xz(self, i):
        v = self.vertices[i]
        return (-v[0], v[2])

    def __init__(self, seed, shore_step=CELL, exclude=(), dropped=(), trim=0, ribbon=False,
                 recipe=None, base=None):
        # What never depends on the docks (heights, uncut terrain, coarse routes, shore grids), worked
        # out once and read by every rebuild of one bake: BASE is the world built before this one.
        self.geography_cache = {} if base is None else base.geography_cache
        assert base is None or (base.seed, base.shore_step, base.recipe) == (seed, shore_step, recipe)
        self.recipe = recipe                   # immutable world_recipe.Recipe or None
        self.ribbon = ribbon                   # cut consecutive wharf docks as a mitred ribbon
        self.trim = trim                       # extra boathouse groups left out for the budget
        self.exclude = set(exclude)            # (role, rank) sites that failed a mesh check
        self.earlier_drops = list(dropped)
        if shore_step not in (8, 16):
            raise ValueError('shore step is 8 or 16 m')
        gen.World.__init__(self, seed)
        # The fixed skeleton's nodes, islands and routes do not apply to atlas geography.
        self.nodes, self.routes, self.corridors, self.islands, self.places = {}, [], [], [], []
        self.structures, self.tree_count = [], 0
        self.frame = None          # (ox, oz, cos, sin): local frame of the recipe being drawn
        self.step = self.shore_step = shore_step
        self.water_step = 2 * CELL
        for name, value in self.once('place', self.place).items():
            setattr(self, name, value)

    def once(self, key, make):
        """MAKE() of the first world of the bake that asks: for geography that no dock can change."""
        if key not in self.geography_cache:
            self.geography_cache[key] = make()
        return self.geography_cache[key]

    def place(self):
        """Find the turn and the spawn of the accepted atlas candidate: the attributes they give."""
        before = set(vars(self))
        self.index, self.attempt, res, self.grid = accepted(self.seed)
        g, a = self.grid, res['arrays']
        self.arrays = a
        S = self.S = g.S
        launch = a['journey']['launch']
        sites = {role: [dict(s) for s in lst] for role, lst in a['sites'].items()}
        base = (res['elev'], a['dm'], sites)
        turns = [base]
        for _ in range(3):
            e, d, st = turns[-1]
            turns.append((rotate(e, S), rotate(d, S), {
                role: [self.turn_site(s) for s in lst] for role, lst in st.items()}))
        # Spawn candidates: the journey's launch village first, then other villages, marinas.
        order = [(role, n) for role in ('village', 'marina') for n in range(len(sites[role]))]
        order.sort(key=lambda t: sites[t[0]][t[1]]['approach'] != launch['y'] * S + launch['x'])
        want = SPAWN_RUN_M // CELL
        best = None
        components = {}
        for role, n in order:
            for rot in range(4):
                e, d, st = turns[rot]
                ap = st[role][n]['approach']
                if d[ap] < CLEAR:
                    continue
                if rot not in components:
                    components[rot] = water_components(e, S, g.c0, g.c0 + g.C - 1)
                label, sizes = components[rot]
                if label[ap] < 0 or sizes[label[ap]] < max(sizes):
                    continue        # the spawn belongs to the largest sea (G3a: seed 12 did not)
                # Heading 0 looks down -z, which is +y in the (north-up) grid.
                run = run_length(d, S, ap, S, 60)
                if run >= want and (best is None or run > best[0]):
                    best = (run, rot, role, ap)
            if best:
                break
        if best is None:
            raise BakeFailure('no village or marina approach has a clear spawn run')
        run, self.rot, self.spawn_role, ap = best
        self.elev, self.dm, self.atlas_sites = turns[self.rot]
        self.ox, self.oy = ap % S, ap // S
        self.spawn_run_m = run * CELL
        c0, C = g.c0, g.C
        # Crop vertices c0 .. c0+C-1 (5,984 m, a whole number of 32 m open-water cells).
        self.bounds = (-(c0 + C - 1 - self.ox) * CELL, (self.oy - c0 - C + 1) * CELL,
                       -(c0 - self.ox) * CELL, (self.oy - c0) * CELL)
        self.reachable = self.reachable_water()
        return {name: value for name, value in vars(self).items() if name not in before}

    def turn_site(self, s):
        S = self.S
        x, y = rotate_cell(s['x'], s['y'], S)
        ax, ay = rotate_cell(s['approach'] % S, s['approach'] // S, S)
        return dict(s, x=x, y=y, approach=ay * S + ax)

    def reachable_water(self):
        """Lattice points joined to the spawn by water, as the emitted triangulation sees them."""
        S, elev = self.S, self.elev
        g = self.grid
        lo, hi = g.c0, g.c0 + g.C - 1
        start = self.oy * S + self.ox
        seen = {start}
        pending = [start]
        offsets = (1, -1, S, -S, S + 1, -S - 1)
        while pending:
            i = pending.pop()
            for o in offsets:
                j = i + o
                x, y = j % S, j // S
                if lo <= x <= hi and lo <= y <= hi and elev[j] <= 0 and j not in seen:
                    seen.add(j)
                    pending.append(j)
        return seen

    # --- terrain interface used by World.terrain --------------------------------------------
    def grid_position(self, x, z):
        return self.ox - x / CELL, self.oy - z / CELL

    def sample(self, array, x, z):
        u, v, S = self.ox - x / CELL, self.oy - z / CELL, self.S
        iu, iv = math.floor(u), math.floor(v)
        iu, iv = 0 if iu < 0 else S - 2 if iu > S - 2 else iu, 0 if iv < 0 else S - 2 if iv > S - 2 else iv
        tu, tv, i = u - iu, v - iv, iv * S + iu
        return ((array[i] * (1 - tu) + array[i + 1] * tu) * (1 - tv)
                + (array[i + S] * (1 - tu) + array[i + S + 1] * tu) * tv)

    def field(self, x, z):
        # Half a millimetre below the integer field keeps a zero sample off the contour.
        return (self.sample(self.elev, x, z) - 0.5) / 1000.0, 0

    def vnoise(self, tag, x, y):
        """Smooth value noise in 0..1 on an integer lattice (x, y in lattice units)."""
        ix, iy = math.floor(x), math.floor(y)
        tx, ty = x - ix, y - iy
        tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
        def h(i, j):
            return (atlas.hash32(self.seed * 977 + tag, i & 0xFFFFF, j & 0xFFFFF) & 0xFFFF) / 65535.0
        return ((h(ix, iy) * (1 - tx) + h(ix + 1, iy) * tx) * (1 - ty)
                + (h(ix, iy + 1) * (1 - tx) + h(ix + 1, iy + 1) * tx) * ty)

    def shaped_heights(self):
        """Atlas heights with granite domes and ridges added above sea level (relief only).

        Domes follow the atlas ridge grain (anisotropic noise along `grain_deg`), rise to
        about 64 m on the highest ground and fall to the atlas height where the coast is, so
        the contour, the water and every navigation result stay as the atlas made them. Exposed
        shores gain a steeper rocky shoulder; ground within reach of a role site keeps the
        atlas shelf so settlements sit on gentle land with the hills behind them.
        """
        if self.recipe is not None and self.recipe.native_base:
            import native_terrain
            return native_terrain.atlas_fields(self)
        S = self.S
        ctl = self.attempt['controls']
        angle = math.radians(ctl['grain_deg'] + 90 * self.rot)
        ca, sa = math.cos(angle), math.sin(angle)
        wave = max(8.0, ctl['grain_wave_m'] / CELL * 1.4)
        ex, ey = (math.cos(math.radians(ctl['exposure_deg'])),
                  math.sin(math.radians(ctl['exposure_deg'])))
        keep = [1.0] * (S * S)
        for role, lst in self.atlas_sites.items():
            near = RELIEF_KEEP[role]
            reach = int((near + 100) / CELL) + 1
            for site in lst:
                for dy in range(-reach, reach + 1):
                    for dx in range(-reach, reach + 1):
                        x, y = site['x'] + dx, site['y'] + dy
                        if 0 <= x < S and 0 <= y < S:
                            k = settle.smoothstep((math.hypot(dx, dy) * CELL - near) / 100.0)
                            if k < keep[y * S + x]:
                                keep[y * S + x] = k
        heights = []
        for i, e in enumerate(self.elev):
            h = max(0.0, e / 1000.0)
            if h > 1.0:
                x, y = i % S, i // S
                u, v = (x * ca + y * sa) / (wave * 3.2), (-x * sa + y * ca) / wave
                n = 0.65 * self.vnoise(1, u, v) + 0.35 * self.vnoise(2, u * 2.3 + 7, v * 2.1 + 3)
                dome = DOME_M * settle.smoothstep((h - 5.0) / 24.0) * (0.25 + 1.15 * n)
                expo = ((x - S / 2) * ex + (y - S / 2) * ey) / (S / 2)
                shoulder = SHOULDER_M * math.tanh(h / 5.0) * min(1.0, max(0.0, 0.35 + 0.9 * expo))
                h = max(h, min(TOP_M, h + keep[i] * (dome + shoulder)))
            heights.append(max(0.5, h))
        if self.recipe is not None and self.recipe.village_shelf_m > 0:
            keep = self.village_shelf(keep)
        if self.recipe is not None and self.recipe.relief is not None:
            self.recipe_relief(heights, keep)
        if self.recipe is not None and self.recipe.stamps:
            self.recipe_stamps(heights, keep)
        return heights

    def village_shelf(self, keep):
        """KEEP with the villages' shelves widened by the recipe's village_shelf_m. Houses, wharves
        and footways read the ground well past the plain shelf, so steeper land there changes which
        of them fit and, through the wharves, the ferry's legs."""
        S, keep = self.S, list(keep)
        near = RELIEF_KEEP['village'] + self.recipe.village_shelf_m
        reach = int((near + 100) / CELL) + 1
        for site in self.atlas_sites.get('village', ()):
            for y in range(max(0, site['y'] - reach), min(S - 1, site['y'] + reach) + 1):
                for x in range(max(0, site['x'] - reach), min(S - 1, site['x'] + reach) + 1):
                    d = math.hypot(x - site['x'], y - site['y']) * CELL
                    k = settle.smoothstep((d - near) / 100.0)
                    keep[y * S + x] = min(keep[y * S + x], k)
        return keep

    def recipe_stamps(self, heights, keep):
        """Placed peaks, ridges and cliffs on top of everything else (world_stamps.py). A peak off
        the land or any point off the map is a mistake in the recipe, not a smaller mountain."""
        world_recipe.check_stamps(self)
        world_stamps.apply(heights, self.elev, keep, self.S, CELL, (self.ox, self.oy),
                           self.recipe.stamps, self.vnoise)

    def recipe_relief(self, heights, keep):
        """Recipe inland relief above the plain heights: only where the atlas is inland (the
        shoreline and elev stay), and fading out near role sites with the same keep rule."""
        S, r = self.S, self.recipe.relief
        for i, e in enumerate(self.elev):
            e = e / 1000.0
            if e > r.onset_m:
                x, y = i % S, i // S
                n = self.vnoise(31, x / r.noise_cells, y / r.noise_cells)
                ridge = 1 - abs(2 * self.vnoise(32, x / r.ridge_cells, y / r.ridge_cells) - 1)
                heights[i] += (keep[i] * r.gain_m * settle.smoothstep((e - r.onset_m) / r.ramp_m)
                               * (r.base + r.noise * n + r.ridge * ridge * ridge))
        if max(heights) > world_recipe.GROUND_LIMIT_M:
            raise SystemExit(f'recipe {self.recipe.name}: ground exceeds the u16 centimetre limit')

    def frame_xz(self, x, z):
        ox, oz, c, s = self.frame
        return ox + c * x - s * z, oz + s * x + c * z

    def ground(self, x, z):
        if self.frame:
            x, z = self.frame_xz(x, z)
        if not hasattr(self, 'heights'):
            self.heights = self.once('heights', self.shaped_heights)
        return self.sample(self.heights, x, z)

    def terrain_height(self, x, z):
        if self.frame:
            x, z = self.frame_xz(x, z)
        return gen.World.terrain_height(self, x, z)

    def tri(self, points, color):
        if self.frame:
            ox, oz, c, s = self.frame
            points = [(ox + c * x - s * z, y, oz + s * x + c * z) for x, y, z in points]
        gen.World.tri(self, points, color)

    def clearance(self, x, z):
        iu, iv = (round(t) for t in self.grid_position(x, z))
        return self.dm[iv * self.S + iu]

    def dock(self, start, end):
        """The base dock with its four skirts wound outward. The base world winds them inward, so
        the GPU culled them and the pale render-only sea under every deck showed through as white
        rectangles (the G3a seed-22 fishing pier); the shipped bake keeps its old geometry."""
        x, z = start
        ex, ez = end
        length = math.hypot(ex - x, ez - z)
        dx, dz = (ex - x) / length, (ez - z) / length
        half = 2.1
        a, b = (x - dz * half, 1.6, z + dx * half), (ex - dz * half, 1.6, ez + dx * half)
        c, d = (ex + dz * half, 1.6, ez - dx * half), (x + dz * half, 1.6, z - dx * half)
        low = lambda p: (p[0], -.7, p[2])
        self.quad(a, b, c, d, (142, 119, 86))
        for p, q in ((a, b), (b, c), (c, d), (d, a)):
            self.quad(low(q), q, p, low(p), (100, 83, 62))
        steps = max(1, math.ceil(length / 5))
        for i in range(steps + 1):
            t = i / steps
            for side in (-1, 1):
                self.box(x + (ex - x) * t + side * dz * half, z + (ez - z) * t - side * dx * half,
                         .6, .6, -.7, 3.2, (94, 78, 59))

    def dock_cutters(self):
        """Deck cutters of the base world. With `ribbon` set, consecutive docks of one wharf (each
        starts within 1.5 m of where the last ended, bending under 20 degrees) are cut as a mitred
        ribbon: neighbours share the joint edge exactly instead of leaving sub-decimetre slivers
        where two nearly parallel rectangle sides cross (G3b: the `water_not_manifold` drops)."""
        def unit(d):
            n = math.hypot(*d)
            return (d[0] / n, d[1] / n)

        def joined(a, b):
            ua = unit((a[1][0] - a[0][0], a[1][1] - a[0][1]))
            ub = unit((b[1][0] - b[0][0], b[1][1] - b[0][1]))
            return (math.hypot(b[0][0] - a[1][0], b[0][1] - a[1][1]) < 1.5
                    and ua[0] * ub[0] + ua[1] * ub[1] > math.cos(math.radians(20)))

        if not self.ribbon:
            return gen.World.dock_cutters(self)
        docks, half, cutters, i = self.docks, 2.1, [], 0
        while i < len(docks):
            j = i
            while j + 1 < len(docks) and joined(docks[j], docks[j + 1]):
                j += 1
            run = docks[i:j + 1]
            i = j + 1
            if len(run) == 1:
                cutters.extend(gen.World.dock_cutters(self, run))
                continue
            dirs = [unit((e[0] - s[0], e[1] - s[1])) for s, e in run]
            # Left/right edge points at each station: ends take the dock's own normal, joints the
            # bisector of the neighbours (the joint line is perpendicular to their mean direction).
            left, right = [], []
            for k in range(len(run) + 1):
                if k == 0:
                    centre, d = run[0][0], dirs[0]
                elif k == len(run):
                    centre, d = run[-1][1], dirs[-1]
                else:
                    a, b = run[k - 1][1], run[k][0]
                    centre = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
                    d = unit((dirs[k - 1][0] + dirs[k][0], dirs[k - 1][1] + dirs[k][1]))
                left.append((centre[0] - d[1] * half, centre[1] + d[0] * half))
                right.append((centre[0] + d[1] * half, centre[1] - d[0] * half))
            for k in range(len(run)):
                cutters.append([(left[k][0], left[k][1]), (left[k + 1][0], left[k + 1][1]),
                                (right[k + 1][0], right[k + 1][1]), (right[k][0], right[k][1])][::-1])
        return cutters

    def mesh_cells(self, field):
        x0, z0, x1, z1 = self.bounds
        cells = []
        fine = self.shore_step < CELL
        for z in range(z0, z1, 2 * CELL):
            for x in range(x0, x1, 2 * CELL):
                samples = [(xx, zz) for xx in range(x, x + 2 * CELL + 1, CELL)
                           for zz in range(z, z + 2 * CELL + 1, CELL)]
                if all(field[p] < 0 and self.clearance(*p) >= COARSE_CLEAR for p in samples):
                    cells.append((x, z, 2 * CELL))
                    continue
                for zz in range(z, z + 2 * CELL, CELL):
                    for xx in range(x, x + 2 * CELL, CELL):
                        corners = [(xx, zz), (xx + CELL, zz), (xx + CELL, zz + CELL),
                                   (xx, zz + CELL)]
                        wet = [field[p] <= 0 for p in corners]
                        if fine and any(wet) and not all(wet):
                            half = CELL // 2
                            cells.extend((xx + i * half, zz + j * half, half)
                                         for j in range(2) for i in range(2))
                        else:
                            cells.append((xx, zz, CELL))
        return cells

    def face_color(self, points):
        if not hasattr(self, 'sea_cliffs'):
            self.sea_cliffs = [s for s in (self.recipe.stamps if self.recipe is not None else ())
                               if s.kind == 'sea_cliff']
        return world_stamps.face_color(self.sea_cliffs, points, self.vnoise) if self.sea_cliffs else None

    def rough_land(self, land):
        """TW4a-3: with a recipe's `shore_rough`, the land vertices of the first three lattice rings
        from the shoreline rise by knobbly noise (the first ring most) and those of rings two and
        three move sideways a little. The shoreline's vertices (height 0) stay, so the water,
        collision and navigation are unchanged; settlement grounds (ROUGH_KEEP) stay flat."""
        if self.recipe is None or self.recipe.shore_rough is None:
            return land
        rough = self.recipe.shore_rough
        ring = {}
        for n in range(len(ROUGH_RINGS)):
            inner = (lambda p: p[1] == 0) if n == 0 else (lambda p, n=n: ring.get(p) == n - 1)
            for points in land:
                if any(inner(p) for p in points):
                    for p in points:
                        if p[1] > 0 and p not in ring:
                            ring[p] = n
        if not ring:
            return land
        # Where a 16 m cell meets 8 m cells, the fine side's midpoint lies on the coarse edge (a
        # T-junction): it follows the moved ends of that edge, so the edge stays straight and whole.
        at = {(p[0], p[2]): p for points in land for p in points}
        junctions = {}
        for points in land:
            for a, b in ((points[0], points[1]), (points[1], points[2]), (points[2], points[0])):
                mid = at.get(((a[0] + b[0]) / 2, (a[2] + b[2]) / 2))
                if mid is not None and mid != a and mid != b:
                    junctions[mid] = (a, b) if a < b else (b, a)
        keep =self.once('rough_keep', lambda: self.site_keep(ROUGH_KEEP))
        seed = self.seed * 977 + 71
        moved = {}
        for p, n in ring.items():
            x, y, z = p
            k = self.sample(keep, x, z) * ROUGH_RINGS[n]
            if k <= 0:
                continue
            ix, iz = round(x * 8), round(z * 8)
            white = (atlas.hash32(seed, ix & 0xFFFFF, iz & 0xFFFFF) & 0xFFFF) / 65535.0
            clump = self.vnoise(72, x / 20.0, z / 20.0)
            lift = rough.height_m * k * (0.55 * white + 0.45 * clump)
            dx = dz = 0.0
            if n > 0 and rough.jitter_m > 0:
                a = (atlas.hash32(seed + 1, ix & 0xFFFFF, iz & 0xFFFFF) & 0xFFFF) / 65535.0
                r = rough.jitter_m * k * (atlas.hash32(seed + 2, ix & 0xFFFFF, iz & 0xFFFFF) & 0xFFFF) / 65535.0
                dx, dz = r * math.cos(2 * math.pi * a), r * math.sin(2 * math.pi * a)
            moved[p] = (x + dx, y + lift, z + dz)
        for mid in sorted(junctions):
            a, b = (moved.get(q, q) for q in junctions[mid])
            moved[mid] = tuple((u + v) / 2 for u, v in zip(a, b))
        return [tuple(moved.get(p, p) for p in points) for points in land]

    def site_keep(self, nears):
        """Per atlas cell, 1 away from role sites, 0 within NEARS[role] metres of one, rising over
        the next 100 m."""
        S = self.S
        keep = [1.0] * (S * S)
        for role, lst in self.atlas_sites.items():
            near = nears[role]
            reach = int((near + 100) / CELL) + 1
            for site in lst:
                for dy in range(-reach, reach + 1):
                    for dx in range(-reach, reach + 1):
                        x, y = site['x'] + dx, site['y'] + dy
                        if 0 <= x < S and 0 <= y < S:
                            k = settle.smoothstep((math.hypot(dx, dy) * CELL - near) / 100.0)
                            if k < keep[y * S + x]:
                                keep[y * S + x] = k
        return keep

    def land_shoreline(self, land):
        """With recipe shore bands: the shoreline's segments (land edges at height 0, simulation
        X/Z) near every 16 m square, for inland_m. With boulders: each segment with the third
        corner of its land triangle, in mesh order, kept for every rebuild of the bake."""
        if self.recipe is not None and self.recipe.boulders is not None:
            segments = []
            for points in land:
                for i in range(3):
                    a, b, c = points[i], points[(i + 1) % 3], points[(i + 2) % 3]
                    if a[1] == 0 and b[1] == 0:
                        segments.append((a, b, c))
            self.geography_cache['shore_segments'] = segments
        if self.recipe is None or not self.recipe.shore or self.recipe.native_base:
            return
        reach = max(band[1] for band in self.recipe.shore)
        self.shoreline = near = {}
        for points in land:
            for a, b in ((points[0], points[1]), (points[1], points[2]), (points[2], points[0])):
                if a[1] == 0 and b[1] == 0:
                    item = (a[0], a[2], b[0] - a[0], b[2] - a[2])
                    for i in range(math.floor((min(a[0], b[0]) - reach) / 16),
                                   math.floor((max(a[0], b[0]) + reach) / 16) + 1):
                        for j in range(math.floor((min(a[2], b[2]) - reach) / 16),
                                       math.floor((max(a[2], b[2]) + reach) / 16) + 1):
                            near.setdefault((i, j), []).append(item)

    def inland_m(self, x, z):
        """Metres from simulation X/Z to the nearest shoreline segment that land_shoreline found
        within reach of its 16 m square, or infinity."""
        best = math.inf
        for px, pz, dx, dz in self.shoreline.get((math.floor(x / 16), math.floor(z / 16)), ()):
            n = dx * dx + dz * dz
            t = 0.0 if n == 0 else min(1.0, max(0.0, ((x - px) * dx + (z - pz) * dz) / n))
            d = math.hypot(x - px - t * dx, z - pz - t * dz)
            if d < best:
                best = d
        return best

    def land_color(self, cx, cz, y):
        """Grey shore rock, heath and moss on the slopes, pale granite on the domes. A recipe's
        shore bands, then its palette, replace it by height (and distance from the shoreline)."""
        if self.recipe is not None and self.recipe.shore and y < self.recipe.shore_top:
            rgb = self.recipe.shore_color(y, self.inland_m(cx, cz), lambda: self.vnoise(
                52, cx / 11.0, cz / 11.0))
            if rgb is not None:
                return rgb
        if self.recipe is not None and self.recipe.bands:
            return self.recipe.color(y)
        tone = int(5 * math.sin(cx / 180 + cz / 137))
        patch = math.sin(cx / 41 + 1.3) * math.sin(cz / 53 - .7) + .6 * math.sin((cx + cz) / 29)
        if y < 3:
            return (117 + tone, 118 + tone, 112 + tone)
        granite = (146 + tone, 137 + tone, 126 + tone)
        if y > 34 or (y > 16 and patch > .15):
            return granite if y > 26 or patch > .6 else (122 + tone, 122 + tone, 108 + tone)
        if y > 18:
            return (96 + tone, 112 + tone, 82 + tone)
        return (87 + tone, 108 + tone, 72 + tone)

    # --- dressing (G1b-2) ------------------------------------------------------------------
    def crop_to_sim(self, p):
        """Crop-relative metres (east, south) of the atlas grid to simulation X/Z of this bake."""
        x0, z0, x1, z1 = self.bounds
        size, (x, y) = x1 - x0, p
        for _ in range(self.rot):
            x, y = size - y, x
        return (x1 - x, z1 - y)

    def uncut_terrain(self):
        def make():
            if self.recipe is not None and self.recipe.native_base:
                import native_terrain
                return native_terrain.surface(self)
            return gen.World.uncut_terrain(self)
        return self.once('terrain', make)

    def coarse_routes(self):
        """The G2a coarse legs of the accepted candidate as (simulation polyline, hull radius):
        the corridors docks must not squeeze (G3a)."""
        routes, self.failing_sites = self.once('routes', self.find_coarse_routes)
        return routes

    def find_coarse_routes(self):
        import coast_navigation as navigation
        with DIAG.stage('navigation'):
            report, _ = navigation.navigate(self.grid, self.arrays, options={'routes': True})
        # G3b: the atlas sites whose own coarse leg failed (boundary shortcut, pinch, no turning
        # room, pond): the planner dresses the others first.
        failing = {leg['site']['cell'][1] * self.S + leg['site']['cell'][0]
                   for leg in report['legs'] if not leg['ok'] and leg.get('site')}
        return [([self.crop_to_sim(p) for p in leg['route_m']], leg['hull_m'])
                for leg in report['legs'] if leg.get('route_m')], failing

    def plan_dressing(self):
        """Plan the settlements from the continuous field; their docks are cut from the water."""
        self.planner = settle.plan(self, NAMES, routes=self.coarse_routes(), exclude=self.exclude,
                                    limits=None if self.seed == PILOT_SEED else FAIR_BERTHS,
                                    quota={'boathouse': max(5, settle.QUOTA['boathouse'] - self.trim)})
        for plan in self.planner.plans:
            if self.is_saltvik(plan):
                saltvik.hillside(self.planner, plan)
        if self.recipe is not None and self.recipe.homestead:
            lofoten_homestead.reserve(self)
        self.docks.extend(self.planner.docks)

    class framed:
        """Draw a recipe in a local frame: x along the inland normal, z along the shore."""

        def __init__(self, world, x, z, angle):
            self.world, self.frame = world, (x, z, math.cos(angle), math.sin(angle))

        def __enter__(self):
            self.world.frame = self.frame
            self.windows = len(self.world.windows)
            self.boathouses = len(self.world.boathouses)
            return self

        def __exit__(self, *exc):
            w = self.world
            ox, oz, c, s = self.frame
            w.frame = None
            for win in w.windows[self.windows:]:
                lx, lz = -win['position'][0], win['position'][2]
                nx, nz = -win['normal'][0], win['normal'][2]
                win['position'] = [-(ox + c * lx - s * lz), win['position'][1], oz + s * lx + c * lz]
                win['normal'] = [-(c * nx - s * nz), 0, s * nx + c * nz]
            for b in w.boathouses[self.boathouses:]:
                b['x'], b['z'] = ox + c * b['x'] - s * b['z'], oz + s * b['x'] + c * b['z']
                b['angle'] = math.atan2(s, c)

    def is_saltvik(self, plan):
        return self.recipe is not None and self.recipe.saltvik and plan.name == 'SALTVIK'

    def draw_house(self, plan, n, h):
        with self.framed(self, h['x'], h['z'], h['angle']):
            if self.is_saltvik(plan):
                return saltvik.home(self, h, n)
            self.house(0, 0, h['width'], h['depth'], h['colour'],
                       identity=f'archipelago/{plan.name.lower()}/house/{n}', roof=h.get('roof'))

    def draw_shed(self, plan, n, shed):
        with self.framed(self, shed['x'], shed['z'], shed['angle']):
            if self.is_saltvik(plan):
                return saltvik.cabin(self, shed, n)
            rect = (0, 0, shed['length'] / 2, shed['width'] / 2, 1, 0)
            low = min(self.ground(*p) for p in settle.rect_points(rect, 2.0))
            floor = shed['base'] - .18
            if floor - (low - .35) > .05:
                self.box(0, 0, shed['length'], shed['width'], low - .35, floor - (low - .35),
                         (112, 108, 100))
            self.boathouse(0, 0, 1, shed['base'], shed['colour'], shed['open_bay'], row=plan.name,
                           length=shed['length'], width=shed['width'], roof=shed.get('roof'),
                           identity=f'archipelago/{plan.name.lower()}/shed/{n}')

    def draw_platform(self, plat):
        with self.framed(self, plat['rect'][0], plat['rect'][1], plat['angle']):
            rect = (0, 0, plat['rect'][2], plat['rect'][3], 1, 0)
            low = min(self.ground(*p) for p in settle.rect_points(rect, 2.0))
            self.box(0, 0, plat['rect'][2] * 2, plat['rect'][3] * 2, low - .3, plat['top'] - (low - .3),
                     plat['colour'])

    def draw_prop(self, plan, prop):
        with self.framed(self, prop['pos'][0], prop['pos'][1], prop['angle']):
            if prop['kind'] == 'workshop':
                self.shore_workshop(0, 0)
            else:
                for level in range(prop['count']):
                    self.box(0, 0, 1.1, 1.1, prop['y'] + level * .62, .6,
                             tuple(min(255, k + level * 8) for k in prop['colour']))

    def open_docks(self):
        """The braced docks without skirts, under which the sea shows."""
        village = next((p for p in self.planner.plans if self.is_saltvik(p)), None)
        return [d for d in self.docks if d == lofoten_homestead.JETTY
                or village and d in village.docks]

    def deck_sea(self):
        """The water cut away for the open docks, as render-only triangles in mesh coordinates.
        Navigation and collision keep the cut."""
        rects = [self.planner.dock_rect(*d) for d in self.open_docks()]
        out = []
        for triangle in self.pier_water:
            x, z = (sum(p[axis] for p in triangle) / 3 for axis in (0, 2))
            if not any(settle.point_in_rect(rect, x, z, .01) for rect in rects):
                continue
            a, b, c = (tuple(map_pack.f32(f'{v:.4f}') for v in (-x, 0, z)) for x, _, z in triangle)
            # As drop_slivers: rounding can empty a sliver or turn it over.
            if (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]) > 1e-3:
                out.append((a, b, c))
        return out

    def dressing(self):
        self.structures = []
        village = next((p for p in self.planner.plans if self.is_saltvik(p)), None)
        for dock in self.docks:
            if dock == lofoten_homestead.JETTY:
                saltvik.dock(self, *dock, None, finger=False)
            elif village and dock in village.docks:
                row = next((r for r in village.rows if dock == r['wharf']), None)
                saltvik.dock(self, *dock, row)
            else:
                self.dock(*dock)
        for plan in self.planner.plans:
            for n, house in enumerate(plan.houses):
                self.draw_house(plan, n, house)
            for n, shed in enumerate(plan.sheds):
                self.draw_shed(plan, n, shed)
            for plat in plan.platforms:
                self.draw_platform(plat)
            for prop in plan.props:
                self.draw_prop(plan, prop)
            for a, b in plan.paths:
                self.footpath(a, b)
            self.structures.append(dict(place=plan.name, role=plan.role, shore=list(plan.centre)))
        if self.recipe is not None and self.recipe.homestead:
            lofoten_homestead.draw(self)
        if self.recipe is not None and self.recipe.boulders is not None:
            self.draw_boulders()

    def draw_boulders(self):
        """The recipe's rocks at the waterline (TW4a-2), after everything else and never past the
        triangle target: when they would not fit, every k-th is left out so the spread stays even."""
        settings = self.recipe.boulders
        P = self.planner
        blocked = world_boulders.Blocked([rect for rect, _ in P.obstacles],
                                         [ab for plan in P.plans for ab in plan.paths])
        rng = random.Random(f'{self.recipe.name}/{self.seed}/boulders')
        self.uncut_terrain()               # land_shoreline gathered the segments
        # Boulder beaches and bare stretches, about 150 m across: 0.1 to 3 clusters per every_m.
        density = lambda x, z: 0.1 + 2.9 * world_stamps.smoothstep(
            (self.vnoise(53, x / 150.0, z / 150.0) - 0.35) / 0.4)
        rocks = world_boulders.place(self.geography_cache['shore_segments'], settings, rng, blocked,
                                     density)
        meshes = [world_boulders.faces(rock, settings.rgb, settings.tone) for rock in rocks]
        need = sum(len(m) for m in meshes)
        room = max(0, TRIANGLE_TARGET - len(self.triangles))
        kept = meshes
        if need > room:
            ratio = room / need
            kept = [m for i, m in enumerate(meshes) if math.floor((i + 1) * ratio) > math.floor(i * ratio)]
        first = len(self.triangles)
        for mesh in kept:
            for points, colour in mesh:
                self.tri(points, colour)
        self.boulder_counts = {"placed": len(rocks), "drawn": len(kept),
                               "triangles": len(self.triangles) - first}

    def validate(self):
        owners = {}                    # edge (lower vertex first) -> its water triangles
        for n, ((a, b, c), _) in enumerate(self.triangles[:self.water_count]):
            for edge in ((a, b) if a < b else (b, a), (b, c) if b < c else (c, b),
                         (c, a) if c < a else (a, c)):
                if edge in owners:
                    owners[edge].append(n)
                else:
                    owners[edge] = [n]
        for edge, pair in owners.items():
            if len(pair) > 2:
                raise MeshProblem('water edge shared by %d triangles' % len(pair), self.vertex_xz(edge[0]))
        self.shore_edges = [edge for edge, pair in owners.items() if len(pair) == 1]
        degree = gen.Counter(i for edge in self.shore_edges for i in edge)
        # Two shore loops that touch at a pinch (G2b) share a vertex pair of degree 4; an odd
        # degree is an open shoreline.
        for i, d in degree.items():
            if d not in (2, 4):
                raise MeshProblem('Unstitched shoreline', self.vertex_xz(i))
        for ids, _ in self.triangles[:self.water_count]:
            a, b, c = [self.vertices[i] for i in ids]
            if not (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]) > 1e-7:
                raise MeshProblem('inverted or empty water triangle', self.vertex_xz(ids[0]))
        # Water bodies of the emitted mesh. The atlas may hold lakes the boat cannot reach;
        # they stay water, no place is put in them, and the spawn body must be the largest.
        adjacent = {}
        for pair in owners.values():
            if len(pair) == 2:
                adjacent.setdefault(pair[0], []).append(pair[1])
                adjacent.setdefault(pair[1], []).append(pair[0])
        self.body = [-1] * self.water_count
        self.body_sizes = []
        for first in range(self.water_count):
            if self.body[first] >= 0:
                continue
            label = len(self.body_sizes)
            self.body[first] = label
            pending, size = [first], 0
            while pending:
                n = pending.pop()
                size += 1
                for m in adjacent.get(n, ()):
                    if self.body[m] < 0:
                        self.body[m] = label
                        pending.append(m)
            self.body_sizes.append(size)

    def drop_slivers(self, area=1e-4, float32=False):
        """Remove water triangles of under 1 cm2 (no hole: they cover nothing) and renumber."""
        # float32: the area the game sees, vertices as 32-bit floats (water.h is written so)
        vertices = self.vertices
        if float32:
            layout = struct.Struct('3f')
            vertices = [layout.unpack(layout.pack(*v)) for v in vertices]

        def small(ids):
            a, b, c = [vertices[i] for i in ids]
            cross = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2])
            # a thin sliver far from the origin may turn inside out in 32 bits (error ~ edge * ulp)
            return abs(cross) < 2 * area or (float32 and cross <= 1e-7)
        keep = [n for n, (ids, _) in enumerate(self.triangles)
                if n >= self.water_count or not small(ids)]
        dropped = self.water_count - sum(1 for n in keep if n < self.water_count)
        self.sliver_triangles = getattr(self, 'sliver_triangles', 0) + dropped
        self.terrain_end -= dropped
        self.water_count -= dropped
        self.triangles = [self.triangles[n] for n in keep]

    def water_cells(self):
        """Water triangles per 16 m square, in mesh order: (number, its corners) for `body_at`. A
        square holds every triangle whose bounds reach its 64 m square and that the point test can
        accept in it: the test allows 1e-6 m2, which lets a sound triangle reach under 0.1 m beyond its
        bounds but a near-empty sliver match anywhere along its line."""
        if not hasattr(self, '_triangle_cells'):
            cells = self._triangle_cells = {}
            for n, (ids, _) in enumerate(self.triangles[:self.water_count]):
                (ax, _, az), (bx, _, bz), (cx, _, cz) = [self.vertices[i] for i in ids]
                ax, bx, cx = -ax, -bx, -cx
                x0, x1, z0, z1 = min(ax, bx, cx), max(ax, bx, cx), min(az, bz, cz), max(az, bz, cz)
                pad = 0.1 if abs((bx - ax) * (cz - az) - (bz - az) * (cx - ax)) > 1e-3 else 64.0
                item = (n, (ax, az, bx, bz, cx, cz))
                for i in range(max(math.floor(x0 / 64) * 4, math.floor((x0 - pad) / 16)),
                               min(math.floor(x1 / 64) * 4 + 3, math.floor((x1 + pad) / 16)) + 1):
                    for j in range(max(math.floor(z0 / 64) * 4, math.floor((z0 - pad) / 16)),
                                   min(math.floor(z1 / 64) * 4 + 3, math.floor((z1 + pad) / 16)) + 1):
                        cells.setdefault((i, j), []).append(item)
        return self._triangle_cells

    def body_at(self, x, z):
        """Water body label containing the point, or -1 (on land)."""
        for n, (ax, az, bx, bz, cx, cz) in self.water_cells().get(
                (math.floor(x / 16), math.floor(z / 16)), ()):
            p = (bx - ax) * (z - az) - (bz - az) * (x - ax)
            q = (cx - bx) * (z - bz) - (cz - bz) * (x - bx)
            if p >= -1e-6 and q >= -1e-6:
                if (ax - cx) * (z - cz) - (az - cz) * (x - cx) >= -1e-6:
                    return self.body[n]
            if p <= 1e-6 and q <= 1e-6 and (ax - cx) * (z - cz) - (az - cz) * (x - cx) <= 1e-6:
                return self.body[n]
        return -1

    def build(self, geography=False, planner=None):
        """Dress and mesh the world. PLANNER: the plan of a world that differs in `ribbon` only, which
        no plan depends on, and whose mesh failed before the plan was checked against it."""
        self.geography = geography
        if self.recipe is not None and self.recipe.native_base:
            # Dressing reads heights first. Generate the uncut surface in the same pass.
            import native_terrain
            native_terrain.atlas_fields(self, mesh=True)
        with DIAG.stage('dressing'):
            if planner is None:
                self.plan_dressing()
            else:
                self.planner = planner
                self.docks.extend(planner.docks)
        with DIAG.stage('meshing'):
            self.terrain()
            try:
                self.validate()
            except AssertionError:
                # Chained piers can leave collinear zero-area slivers in the cut water (G2b). Drop
                # them and check again; seeds that validate first time keep every triangle.
                self.drop_slivers()
                self.validate()
            if self.seed != PILOT_SEED:
                # A sliver of a few mm2 passes the checks above but is exactly zero once water.h
                # is written as 32-bit floats (seed 107): beyond the pilot, drop those too. The
                # pilot's bake stays byte-identical.
                before = self.water_count
                self.drop_slivers(float32=True)
                if self.water_count != before:
                    self.validate()
        with DIAG.stage('sites'):
            self.sites_report = self.place_sites()
            self.spawn_problem = None
            if geography:
                try:
                    self.check_spawn()
                except AssertionError as problem:
                    self.spawn_problem = str(problem)
            else:
                self.check_spawn()
        with DIAG.stage('dressing'):
            self.check_dressing()
        with DIAG.stage('sites'):
            self.check_sites()
        with DIAG.stage('dressing'):
            self.dressing()
        self.windows_total = len(self.windows)
        return self

    # --- dressing checks on the emitted mesh -----------------------------------------------
    def check_dressing(self):
        """Verify the dressed settlements against the emitted terrain and water, or drop berths.

        Buildings: dry, relief under their footprint within the G0 plinth of 4 m, no overlaps.
        Berths: every hull sample is water of the spawn body and at least 0.3 m from any shore
        edge (docks included); a berth that fails is dropped and counted.
        """
        P = self.planner
        spawn = self.body_at(0, 0)
        rects = []
        worst = 0.0
        self.pruned = []
        for plan in P.plans:
            for kind, items in (('house', plan.houses), ('shed', plan.sheds)):
                for it in list(items):
                    heights = [self.terrain_height(*p) for p in settle.rect_points(it['rect'], 2.0)]
                    plinth = None if None in heights else max(heights) - min(heights)
                    if plinth is None or plinth > settle.PLINTH_MAX:
                        # the continuous field promised a gentler parcel than the mesh holds
                        items.remove(it)
                        self.pruned.append(dict(site=plan.name, kind=kind,
                                                reason='water' if plinth is None else 'plinth',
                                                plinth_m=None if plinth is None else round(plinth, 2)))
                        continue
                    it['plinth'] = plinth
                    worst = max(worst, it['plinth'])
                    rects.append((it['rect'], plan.name, kind))
        for n, (a, pa, ka) in enumerate(rects):
            for b, pb, kb in rects[n + 1:]:
                assert not settle.rect_overlap(a, b, -1e-6), ('buildings overlap', pa, ka, pb, kb)
        dropped = []
        for plan in P.plans:
            kept = []
            for berth in plan.berths:
                length, beam = settle.BOATS[berth['recipe']]
                hull = settle.make_rect(berth['x'], berth['z'], length, beam,
                                        math.atan2(-math.cos(berth['heading']), math.sin(berth['heading'])))
                ok = all(self.body_at(*q) == spawn >= 0 and self.shore_distance(*q, 8) >= 0.3
                         for q in settle.rect_points(hull, 1.5))
                (kept if ok else dropped).append(berth)
            plan.berths = kept
        hulls = [(b['hull'], b['site']) for plan in P.plans for b in plan.berths]
        for n, (a, _) in enumerate(hulls):
            for b, _ in hulls[n + 1:]:
                assert not settle.rect_overlap(a, b, 0.0), 'moored hulls overlap'
        self.dropped_berths = len(dropped)
        self.max_plinth = worst

    def check_sites(self):
        """Entrances on the finished mesh (G3a): every planned village, marina and fishing front
        must be water of the spawn body at least CLEAR from shore and hold a 30 m hull-clear
        turning circle within 160 m (hull 10 m for villages and fishing, 6 m for marinas, as the
        exact navigation checks). Sites that fail go to `failed_sites`; bake() drops them and
        dresses again."""
        import archipelago_exact as exact
        self.front_checks, self.failed_sites = [], []
        ex = exact.Exact(self, (0.0, 0.0))
        for plan in self.planner.plans:
            entry = next((e for e in self.sites_report[plan.site['role']]
                          if e['rank'] == plan.site['rank']), None)
            rec = dict(site=plan.name, role=plan.role, rank=plan.site['rank'], ok=True)
            if entry is None or not entry['approach_in_spawn_water']:
                rec.update(ok=False, reason='approach_outside_spawn_water')
            elif plan is not self.planner.plans[0] and plan.role != 'boathouse':
                hull = 6 if plan.role == 'marina' else 10
                ok, best, where = ex.room(tuple(entry['approach']), exact.ROOM_REACH_M, hull)
                rec.update(clear_m=entry['shore_clearance_m'], turning_clear_m=round(best, 1),
                           need_clear_m=exact.need_turn(hull), hull_m=hull)
                if entry['shore_clearance_m'] < CLEAR:
                    rec.update(ok=False, reason='front_too_close')
                elif not ok:
                    rec.update(ok=False, reason='no_turning_room')
            self.front_checks.append(rec)
            if not rec['ok'] and plan is not self.planner.plans[0]:
                self.failed_sites.append(rec)

    def settlement_records(self, berths):
        out = []
        for plan in self.planner.plans:
            mine = [b for b in berths if b['site'] == plan.name]
            entry = next((e for e in self.sites_report[plan.site['role']]
                          if e['rank'] == plan.site['rank']), {})
            out.append({
                "name": plan.name, "role": plan.role, "shore": [round(v, 1) for v in plan.centre],
                "approach": entry.get('approach'), "start": entry.get('start'),
                "heading_degrees": entry.get('heading_degrees'),
                "houses": len(plan.houses), "boathouses": len(plan.sheds), "docks": len(plan.docks),
                "footways": len(plan.paths), "props": len(plan.props),
                "max_plinth_m": round(max([h.get('plinth', 0) for h in plan.houses + plan.sheds] or [0]), 2),
                "free_visitor_berths": [b['id'] for b in mine if b['free']],
                "buildings": [{"kind": kind, "x": round(it['x'], 2), "z": round(it['z'], 2),
                               "width_m": round(it['width'] if kind == 'house' else it['length'], 2),
                               "depth_m": round(it['depth'] if kind == 'house' else it['width'], 2),
                               "angle_radians": round(it['angle'], 4),
                               "plinth_m": round(it.get('plinth', 0), 2)}
                              for kind, items in (('house', plan.houses), ('boathouse', plan.sheds))
                              for it in items],
                "berths": [{"id": b['id'], "recipe": b['recipe'], "free": b['free'],
                            "x": round(b['x'], 2), "z": round(b['z'], 2),
                            "heading_radians": round(b['heading'], 4), "mooring": b['mooring'],
                            "ties": [[round(v, 2) for v in t] for t in b['ties']],
                            "deck_m": b['deck']} for b in mine]})
        return out

    def site_discovery(self, berths):
        """G3a: what the coast could hold against the G0 targets, what was dropped and why, and
        which engine caps are used (BOAT_SCENE_BERTHS, the 3,072-part scene, the G0 budgets)."""
        P = self.planner
        roles = {r: [p for p in P.plans if p.role == r] for r in ('village', 'marina', 'fishing', 'boathouse')}
        near = sum(1 for w in self.windows if math.hypot(-w['position'][0] - self.spawn[0],
                                                          w['position'][2] - self.spawn[1]) <= 430)
        targets = {'village': [2, 4], 'marina': [3, 6], 'fishing': [1, 2], 'boathouse': [15, None]}
        found = {r: len(v) for r, v in roles.items()}
        return {
            "found": found, "g0_targets": targets,
            "met": {r: found[r] >= targets[r][0] for r in found},
            "available": {r: len(l) for r, l in self.atlas_sites.items()},
            "dropped": self.earlier_drops + P.dropped, "pruned_buildings": self.pruned,
            "front_checks": self.front_checks,
            "spawn_place": {"role": P.spawn['role'], "rank": P.spawn['rank'],
                            "docks_squeeze_route": P.spawn['blocks']},
            "wharf_cut": "ribbon" if self.ribbon else "rectangles",
            "curved_wharves": sum(1 for p in P.plans if p.role in ('marina', 'fishing')
                                  and getattr(p, 'curved', False)),
            "frames": [dict(site=p.name, role=p.role, **p.notes['wharf']) for p in P.plans
                       if 'wharf' in p.notes],
            "houses_per_village": {p.name: len(p.houses) for p in roles['village']},
            "caps": {"berths": {"used": len(berths), "cap": settle.BERTH_CAP,
                                "sites_without_berths": [p.name for p in P.plans if not p.berths]},
                     "scene_parts_near_spawn": {"windows_within_430_m": near, "parts": 3 * near,
                                                "cap": SCENE_PARTS},
                     "triangles": {"used": len(self.triangles), "budget": 700000},
                     "note": "berths bind first: sites past the 32-hull scene definition keep "
                             "their quays and fingers but carry no moored boats"},
            "routes_checked": P.routes.count}

    def berth_records(self):
        """Stable berth table: id, recipe, pose, mooring, ties, colours; visitors first per site."""
        out = []
        for plan in self.planner.plans:
            rng = random.Random(self.seed * 101 + len(out))
            slug = plan.name.lower()
            visits = 0
            for n, b in enumerate(sorted(plan.berths, key=lambda b: (not b['visitor'], b['recipe'] != 'WORKBOAT'))):
                recipe = b['recipe']
                visits += bool(b['visitor'])
                if plan.role == 'fishing' and recipe == 'WORKBOAT':
                    hull, trim = (203, 151, 53), (70, 62, 45)
                else:
                    hull, trim = rng.choice(HULLS[recipe])
                out.append(dict(id=(f"{slug}_visit" if visits == 1 else f"{slug}_dock") if b['visitor']
                                else f"{slug}_{n:02d}",
                                site=plan.name, recipe=recipe, x=b['x'], z=b['z'], heading=b['heading'],
                                free=b['visitor'], ties=b['ties'], deck=b['deck'], hull=hull, trim=trim,
                                mooring='QUAY' if plan.role == 'fishing' and recipe == 'WORKBOAT'
                                else 'PONTOON'))
        return out

    # --- shore distance on the emitted mesh -----------------------------------------------
    def shore_segments(self):
        if not hasattr(self, '_segments'):
            self._segments = {}
            for a, b in self.shore_edges:
                p, q = self.vertices[a], self.vertices[b]
                p, q = (-p[0], p[2]), (-q[0], q[2])
                for cx in range(math.floor(min(p[0], q[0]) / 64) - 1,
                                math.floor(max(p[0], q[0]) / 64) + 2):
                    for cz in range(math.floor(min(p[1], q[1]) / 64) - 1,
                                    math.floor(max(p[1], q[1]) / 64) + 2):
                        self._segments.setdefault((cx, cz), []).append((p, q))
        return self._segments

    def near_shore(self, reach):
        """The shore segments of `shore_segments` within REACH metres of each 16 m square: their
        first end, direction and squared length."""
        if not hasattr(self, '_near_shore'):
            self._near_shore = {}
        cells = self._near_shore.get(reach)
        if cells is None:
            cells = self._near_shore[reach] = {}
            for a, b in self.shore_edges:
                (px, _, pz), (qx, _, qz) = self.vertices[a], self.vertices[b]
                px, qx = -px, -qx
                dx, dz = qx - px, qz - pz
                item = (px, pz, dx, dz, dx * dx + dz * dz)
                x0, x1, z0, z1 = min(px, qx), max(px, qx), min(pz, qz), max(pz, qz)
                for i in range(math.floor((x0 - reach - .01) / 16), math.floor((x1 + reach + .01) / 16) + 1):
                    for j in range(math.floor((z0 - reach - .01) / 16),
                                   math.floor((z1 + reach + .01) / 16) + 1):
                        cells.setdefault((i, j), []).append(item)
        return cells

    def shore_distance(self, x, z, limit=64):
        """Metres to the nearest shore segment, at most LIMIT (64 or less)."""
        best, square = limit, limit * limit * 1.0000001   # over best squared: only then is it compared exactly
        for px, pz, dx, dz, length in self.near_shore(8 if limit <= 8 else 64).get(
                (math.floor(x / 16), math.floor(z / 16)), ()):
            ox, oz = x - px, z - pz
            t = (ox * dx + oz * dz) / length
            if t > 0:
                if t > 1:
                    t = 1
                ox -= t * dx
                oz -= t * dz
            if ox * ox + oz * oz < square:
                d = math.hypot(ox, oz)
                if d < best:
                    best, square = d, d * d * 1.0000001 + 1e-30
        return best

    def to_sim(self, gx, gy):
        return -(gx - self.ox) * CELL, (self.oy - gy) * CELL

    def heading(self, frm, to):
        return round(math.degrees(math.atan2(to[0] - frm[0], -(to[1] - frm[1]))), 2)

    def place_sites(self):
        """Name the atlas role sites; approach points are water cells proven by the mesh."""
        out = {}
        for role, lst in self.atlas_sites.items():
            entries = []
            for n, site in enumerate(lst):
                ax, ay = site['approach'] % self.S, site['approach'] // self.S
                if not self.in_crop(ax, ay):
                    continue
                approach = self.to_sim(ax, ay)
                shore = self.to_sim(site['x'], site['y'])
                if shore == approach:
                    shore = self.nearest_land(approach)
                inside = self.body_at(*approach) == self.body_at(0, 0) >= 0
                clear = self.shore_distance(*approach)
                entries.append({'role': role, 'rank': n, 'score': site['score'],
                                'approach': [round(approach[0], 1), round(approach[1], 1)],
                                'shore': [round(shore[0], 1), round(shore[1], 1)],
                                'approach_in_spawn_water': inside, 'shore_clearance_m': round(clear, 1),
                                'start': [round(approach[0], 1), round(approach[1], 1)],
                                'heading_degrees': self.heading(approach, shore)})
            out[role] = entries
        return out

    def nearest_land(self, p, reach=200):
        """Closest land seen from P along 32 rays (a marina basin is a water cell)."""
        best = None
        for k in range(32):
            a = k * math.pi / 16
            for d in range(8, reach + 1, 8):
                q = (p[0] + d * math.sin(a), p[1] - d * math.cos(a))
                if self.field(*q)[0] > 0:
                    if best is None or d < best[0]:
                        best = (d, q)
                    break
        return best[1] if best else p

    def in_crop(self, x, y):
        g = self.grid
        return g.c0 <= x < g.c0 + g.C and g.c0 <= y < g.c0 + g.C

    def named_places(self):
        """(name, role, entry) for the planned places: the other villages, marinas and fishing
        harbours and the first two boathouse groups (G3a; they keep the names they are dressed as)."""
        chosen, groups = [], 0
        spawn = self.planner.plans[0]
        for plan in self.planner.plans:
            if plan is spawn:
                continue
            if plan.role == 'boathouse':
                groups += 1
                if groups > WANTED['boathouse']:
                    continue
            entry = next((e for e in self.sites_report[plan.site['role']]
                          if e['rank'] == plan.site['rank']), None)
            if entry and entry['approach_in_spawn_water'] and entry['shore_clearance_m'] >= CLEAR:
                chosen.append((plan.name, plan.role, entry))
        return chosen

    def spawn_pose(self):
        """Where the player starts: back out on the open water, facing the village (G1b-3).

        The place SALTVIK stays at the origin (the village approach); the boat starts D metres
        out along the line from the village shore through the origin, heading for the shore, with
        every point of the run at least CLEAR from the coast."""
        village = self.planner.plans[0]      # the spawn place is always planned first
        ux, uz = village.centre
        n = math.hypot(ux, uz)
        ux, uz = ux / n, uz / n
        body = self.body_at(0, 0)
        for back in (150, 130, 110, 90, 70, 50):
            x, z = -ux * back, -uz * back
            if self.body_at(x, z) == body and self.shore_distance(x, z) >= CLEAR and all(
                    self.shore_distance(-ux * t, -uz * t) >= 10 for t in range(0, back + 1, 4)):
                heading = math.atan2(ux, -uz)
                run = back
                while run < 600 and self.body_at(x + ux * run, z + uz * run) == body \
                        and self.shore_distance(x + ux * run, z + uz * run) >= 6:
                    run += 4
                return (x, z), heading, run
        raise AssertionError('no spawn facing the village')

    def check_spawn(self):
        assert self.body_at(0, 0) >= 0, 'spawn is not water'
        assert self.body_sizes[self.body_at(0, 0)] == max(self.body_sizes), 'spawn body is small'
        clear = self.shore_distance(0, 0)
        assert clear >= CLEAR, f'spawn is {clear:.1f} m from shore'
        run = 0
        while run < 600 and self.field(0, -(run + 8))[0] <= 0 \
                and self.shore_distance(0, -(run + 8)) >= CLEAR:
            run += 8
        assert run >= 60, f'spawn run is {run} m'
        self.spawn_clear_run_m = run

    # --- output ----------------------------------------------------------------------------
    def ground_table(self):
        if self.recipe is not None and self.recipe.native_base:
            import native_terrain
            native_terrain.atlas_fields(self)
            return self.geography_cache['ground_table']
        x0, z0, x1, z1 = self.bounds
        cols, rows = (x1 - x0) // 32 + 1, (z1 - z0) // 32 + 1
        values = []
        for j in range(rows):
            for i in range(cols):
                x, z = x0 + i * 32, z0 + j * 32
                top = max(self.ground(x + dx, z + dz) if self.field(x + dx, z + dz)[0] > 0 else 0.0
                          for dx in (-16, 0, 16) for dz in (-16, 0, 16))
                values.append(min(65535, int(round(top * 100))))
        return cols, rows, values

    def write(self, output):
        with DIAG.stage('pack'):
            return self._write(output)

    def plan_voyages(self, berths):
        """Set the spawn, the voyages and their timetable; returns the scene lines and the gull flocks."""
        if self.geography:
            # G2b geography-only bake: the final mesh, dressing and sites, but no spawn proof,
            # voyages or gulls (the pilot's seed-5 specifics); the game spawns at the origin.
            with DIAG.stage('sites'):
                try:
                    self.spawn, self.spawn_heading, self.spawn_run = self.spawn_pose()
                except AssertionError:
                    self.spawn, self.spawn_heading, self.spawn_run = (0.0, 0.0), 0.0, 0
            self.voyage, self.timetable = None, []
            return [], []
        # G4b: every dressed seed gets generated voyages from its discovered sites.
        with DIAG.stage('sites'):
            self.spawn, self.spawn_heading, self.spawn_run = self.spawn_pose()
        with DIAG.stage('voyages'):
            began = time.time()
            self.voyage = fleet.plan_world(self, berths)
            kept, services, period, runs, least = fleet.schedule_fleet(
                self.voyage['crafts'], self.voyage['drops'])
            self.voyage['crafts'] = kept
            for key in ('fishers', 'leisure'):
                self.voyage[key] = [c for c in self.voyage[key] if c in kept]
            for plan in self.planner.plans:
                if self.is_saltvik(plan):
                    nearest = saltvik.fishing_run(plan, self.planner.routes, berths, self.voyage,
                                                  services, period, runs)
                    if nearest[0] < least[0]:
                        least = nearest
            self.timetable = fleet.timetable(services)
            print(f'voyages planned in {time.time() - began:.0f} s', flush=True)
            self.services, self.period, self.runs, self.least = services, period, runs, least
            flocks = fleet.gull_flocks(self, self.voyage)
            scene = fleet.c_scene(services, fleet.vessels_of(self.voyage['crafts']), flocks)
            return scene, flocks

    def _write(self, output):
        output.mkdir(parents=True, exist_ok=True)
        # The mesh is final and the voyages wait for their workers, so the pack is written meanwhile.
        with fleet.beside(map_pack.write, output, "archipelago", "tools/generate_archipelago.py",
                          self.vertices, self.triangles, self.terrain_end,
                          f"enum {{ archipelago_navigation_triangles = {self.water_count} }};\n"):
            places = self.named_places()
            cols, rows, values = self.ground_table()
            berths = self.berth_records()
            scene, flocks = self.plan_voyages(berths)
        blob = (output / "scenery.bin").read_bytes()
        if self.recipe is not None and self.recipe.native_range_v2:
            import native_terrain
            blob, values = native_terrain.bake_range(self, blob, (cols, rows, values))
            (output / "scenery.bin").write_bytes(blob)
            if self.recipe.saltvik:
                import lofoten_ocean
                blob, cols, rows, values = lofoten_ocean.extend(self, output, values)
        header = (output / "water.h").read_text().replace(
            "// Map data (c) OpenStreetMap contributors, ODbL 1.0; see manifest.json.",
            "// Synthetic geometry (coast atlas); no external sources. See manifest.json.")
        (output / "water.h").write_text(header, newline='\n')
        lines = ['// Generated by tools/generate_archipelago.py --coast-atlas-seed. Do not edit.',
                 'static const BoatArchipelagoPlace archipelago_places[] = {',
                 f'    {{ "{NAMES[self.spawn_role][0]}", {{ 0.0f, 0.0f }}, 65.0f }},']
        for name, role, entry in places:
            x, z = entry['approach']
            lines.append(f'    {{ "{name}", {{ {map_pack.c_float(x)}, {map_pack.c_float(z)} }}, '
                         f'{map_pack.c_float(ARRIVAL_M[role])} }},')
        (output / "places.h").write_text('\n'.join(lines + ['};', '']), newline='\n')
        x0, z0 = self.bounds[:2]
        f = map_pack.c_float
        life = ['// Generated by tools/generate_archipelago.py --coast-atlas-seed. Do not edit.',
                '// G1b-2: dressed settlements. Berths, mooring ties and residential windows are real;',
                '// G1b-3: voyages (traffic, vessels, services) and gulls; no residents or lanterns. The counts override',
                '// the sizeof counts of the shipped bake.',
                '#define ARCHIPELAGO_RESIDENT_COUNT 0u',
                f'#define ARCHIPELAGO_MOORING_COUNT {len(berths)}u',
                '#define ARCHIPELAGO_LANTERN_COUNT 0u',
                f'#define ARCHIPELAGO_WINDOW_COUNT {len(self.windows)}u',
                f'#define ARCHIPELAGO_GROUND_X0 {x0}',
                f'#define ARCHIPELAGO_GROUND_Z0 {z0}',
                '#define ARCHIPELAGO_GROUND_STEP 32',
                f'#define ARCHIPELAGO_SPAWN_X {f(self.spawn[0])}',
                f'#define ARCHIPELAGO_SPAWN_Z {f(self.spawn[1])}',
                f'#define ARCHIPELAGO_SPAWN_HEADING {f(self.spawn_heading)}',
                'static const BoatSceneDefinition archipelago_life = {',
                f'    .version = BOAT_SCENE_VERSION, .berths_present = true, .berth_count = {len(berths)},',
                '    .berths = {']
        for b in berths:
            c = ', '.join
            life.append(f'        {{ .id = "{b["id"]}", .recipe = BOAT_SCENE_BERTH_{b["recipe"]},')
            life.append(f'          .x = {f(b["x"])}, .z = {f(b["z"])}, .heading = {f(b["heading"])}, '
                        f'.mooring = BOAT_SCENE_MOORING_{b["mooring"]},')
            life.append(f'          .appearance = {{ .hull = {{ {c(map(str, b["hull"]))}, 255 }}, '
                        f'.trim = {{ {c(map(str, b["trim"]))}, 255 }} }}'
                        + (', .empty = true' if b['free'] else '') + ' },')
        life += ['    },'] + scene + ['};',
                 'static const BoatArchipelagoResident archipelago_residents[1] = { { { 0 } } };']
        life.append('static const Vector3 archipelago_moorings[][2] = {')
        if berths:
            for b in berths:
                ties = ', '.join('{ ' + f(-x) + ', ' + f(b['deck']) + ', ' + f(z) + ' }' for x, z in b['ties'])
                life.append('    { ' + ties + ' },')
        else:
            life.append('    { { 0 }, { 0 } },')
        life += ['};', 'static const BoatArchipelagoLantern archipelago_lanterns[1] = { { { 0 }, 0 } };',
                 'static const BoatArchipelagoWindow archipelago_windows[] = {']
        for w in self.windows or [dict(position=[0, 0, 0], normal=[0, 0, 0], width=0, height=0, seed=0)]:
            position = ', '.join(f(v) for v in w['position'])
            normal = ', '.join(f(v) for v in w['normal'])
            life.append(f"    {{ {{ {position} }}, {{ {normal} }}, {f(w['width'])}, {f(w['height'])}, "
                        f"{w['seed']}u }},")
        life += ['};',
                f'enum {{ archipelago_ground_columns = {cols}, archipelago_ground_rows = {rows} }};',
                'static const unsigned short archipelago_ground_cm[] = {']
        for i in range(0, len(values), 16):
            life.append('    ' + ', '.join(str(v) for v in values[i:i + 16]) + ',')
        (output / "life.h").write_text('\n'.join(life + ['};', '']), newline='\n')
        if not self.geography:
            home = (NAMES[self.spawn_role][0], (0.0, 0.0), 65, None)
            pack = archipelago_pack.world_pack_of(
                self, blob, berths, [home] + [(name, entry['approach'], ARRIVAL_M[role], entry)
                                              for name, role, entry in places],
                (cols, rows, values), flocks)
            (output / world_pack.FILE).write_bytes(world_pack.write_bytes(pack))
        named = [{"name": NAMES[self.spawn_role][0], "role": self.spawn_role, "position": [0.0, 0.0],
                  "arrival_radius_m": 65, "heading_degrees": 0.0}]
        for name, role, entry in places:
            named.append({"name": name, "role": role, "position": entry['approach'],
                          "arrival_radius_m": ARRIVAL_M[role],
                          "capture": {"start": entry['start'],
                                      "heading_degrees": entry['heading_degrees'],
                                      "target": entry['shore']}})
        counts = {"vertices": len(self.vertices), "triangles": len(self.triangles),
                  "water_triangles": self.water_count,
                  "land_triangles": self.terrain_end - self.water_count,
                  "shore_edges": len(self.shore_edges),
                  "water_lattice_points": sum(1 for e in self.elev if e <= 0),
                  "lattice_points_joined_to_spawn": len(self.reachable),
                  "water_bodies": len(self.body_sizes),
                  "water_body_triangles": sorted(self.body_sizes, reverse=True)[:6],
                  "filled_enclosed_lattice_points": self.filled_pockets,
                  "scenery_bytes": len(blob), "water_header_bytes": len(header.encode()),
                  "houses": sum(len(p.houses) for p in self.planner.plans),
                  "boathouses": sum(len(p.sheds) for p in self.planner.plans),
                  "docks": len(self.planner.docks), "berths": len(berths),
                  "residential_windows": len(self.windows),
                  "footways": sum(len(p.paths) for p in self.planner.plans),
                  "dropped_berths": self.dropped_berths,
                  "max_plinth_m": round(self.max_plinth, 2)}
        if hasattr(self, 'boulder_counts'):
            counts["boulders"] = self.boulder_counts
        voyage_doc = None if self.geography or self.voyage is None else fleet.manifest_block(
            self.voyage, self.services, self.period, self.runs, self.least, self.timetable)
        manifest = {
            "name": "Skerry Reach (coast atlas pilot)", "location": "archipelago",
            "recipe": f"{gen.RECIPE}-atlas", "generator": "tools/generate_archipelago.py",
            "sources": "Synthetic; tools/coast_atlas.py height field, no external geographic source",
            "coordinates": "Metres; simulation X/Z (x = -east, z = north); mesh X = -simulation X. "
                           "Spawn is the origin; heading 0 looks down -z.",
            "bounds_simulation_xz": list(self.bounds),
            "lattice_step_m": self.shore_step, "land_step_m": CELL, "open_water_step_m": 2 * CELL,
            "spawn": {"position": [round(self.spawn[0], 1), round(self.spawn[1], 1)],
                      "heading_radians": round(self.spawn_heading, 4),
                      "clear_run_m": self.spawn_run, "role": self.spawn_role,
                      "note": "faces the village; the place SALTVIK is the origin"},
            "voyages": voyage_doc,
            "scenery_sha256": hashlib.sha256(blob).hexdigest(),
            "water_header_sha256": hashlib.sha256(header.encode()).hexdigest(),
            "counts": counts, "places": named,
            "atlas": {"seed": self.seed, "candidate": self.index,
                      "quarter_turns_clockwise": self.rot, "cell_m": CELL,
                      "recipe": atlas.RECIPE, "gates": self.attempt['analysis']['gates'],
                      "capacity": self.attempt['analysis']['capacity']['counts'],
                      "journey": {k: v for k, v in self.attempt['analysis']['journey'].items()
                                  if k != 'path_cells'},
                      "sites": self.sites_report,
                      "note": "Site approach, shore and start are simulation X/Z; the atlas grid "
                              "was turned by quarter_turns_clockwise before the origin was set."},
            "settlements": self.settlement_records(berths),
            "site_discovery": self.site_discovery(berths),
            **({"world_recipe": {"name": self.recipe.name, "sha256": self.recipe.sha256}}
               if self.recipe is not None else {}),
            "relief": {"dome_m": DOME_M, "top_m": TOP_M, "shoulder_m": SHOULDER_M,
                       "keep_radius_m": RELIEF_KEEP,
                       "max_ground_m": round(max(self.heights), 1) if hasattr(self, 'heights') else 0},
            "limits": ["Dressed: houses, boathouses, wharves, piers, berths and footways, with "
                       "generated voyages (traffic, vessels, services) and gulls unless "
                       "geography_only; no residents or lanterns",
                       "Outside the rectangle is collision shore",
                       "Some water bodies are not joined to the spawn (see counts); no site is placed in them"],
        }
        if self.recipe is not None:
            if any(self.is_saltvik(plan) for plan in self.planner.plans):
                manifest["world_recipe"]["saltvik"] = True
            if self.recipe.homestead:
                manifest["world_recipe"]["homestead"] = True
            manifest["world_recipe"]["native_range_v2"] = bool(self.recipe.native_range_v2)
            if self.recipe.native_range_v2:
                manifest["relief"]["max_ground_m"] = round(max(values) / 100, 1)
        if self.geography:
            manifest["geography_only"] = {
                "note": "G2b exact-navigation bake: mesh, dressing and sites; no voyages, gulls or "
                        "spawn proof. The spawn is the origin and may be too close to shore.",
                "spawn_problem": self.spawn_problem,
                "sliver_triangles_dropped": getattr(self, 'sliver_triangles', 0)}
        # Diagnostics are for people: nothing above reads them, and no header or pack does.
        manifest["diagnostics"] = DIAG.block(
            dropped_sites=manifest["site_discovery"]["dropped"],
            voyage_drops=voyage_doc["drops"] if voyage_doc else [],
            result={"status": "ok", "geography_only": bool(self.geography),
                    "triangles": len(self.triangles), "berths": len(berths),
                    "scenery_sha256": manifest["scenery_sha256"],
                    "water_header_sha256": manifest["water_header_sha256"]})
        (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + '\n', newline='\n')
        return manifest


SCENE_PARTS = 3072                     # WaterfrontSceneFrame.scenery (1,536 until G3b)
TRIANGLE_TARGET = 690000               # the G0 budget is 700k; keep a margin for the sky and boats
TRIANGLES_PER_SITE = 3000              # a rough cost of one extra site, for trimming only


def bake(seed, output, shore_step=CELL, geography=False, rebuilds=6, diag=None, recipe=None):
    """Bake one seed into OUTPUT and return its manifest; see _bake for the dressing rounds.

    The files are written to OUTPUT.partial and moved into OUTPUT with manifest.json last, so a
    directory with a manifest is a complete bake. A failure removes the partial directory, leaves
    OUTPUT as it was, writes OUTPUT.failure.json (stage, attempts, reasons) and raises SystemExit
    with a one-line reason. DIAG injects the clocks for a test."""
    global DIAG
    DIAG = diag or diagnostics.Diagnostics(seed, f"{gen.RECIPE}-atlas/{atlas.RECIPE}", geography)
    output = Path(output)
    staging = output.with_name(output.name + '.partial')
    failure = output.with_name(output.name + '.failure.json')
    shutil.rmtree(staging, ignore_errors=True)
    collecting = gc.isenabled()
    gc.disable()               # a bake keeps what it makes: looking for cycles only costs time
    try:
        manifest = _bake(seed, staging, shore_step, geography, rebuilds, recipe)
    except (Exception, SystemExit) as error:
        shutil.rmtree(staging, ignore_errors=True)
        reason = error.code if isinstance(error, SystemExit) and error.code else \
            f'{type(error).__name__}: {error}' if str(error) else type(error).__name__
        record = DIAG.failure_record(diagnostics.one_line(reason))
        diagnostics.write_failure(failure, record)
        raise SystemExit(diagnostics.failure_message(record) + f' [{failure}]') from None
    finally:
        if collecting:
            gc.enable()
    # A directory is complete when it has manifest.json: drop the old one first, add the new last.
    output.mkdir(parents=True, exist_ok=True)
    (output / "manifest.json").unlink(missing_ok=True)
    (output / world_pack.FILE).unlink(missing_ok=True)  # a geography-only bake writes none
    for name in sorted(staging.iterdir(), key=lambda f: f.name == "manifest.json"):
        shutil.move(str(name), str(output / name.name))
    staging.rmdir()
    failure.unlink(missing_ok=True)
    return manifest


def _bake(seed, output, shore_step, geography, rebuilds, recipe=None):
    """Dress and write one seed. A site whose entrance fails the checks on the finished mesh is
    excluded and the world is dressed again (at most `rebuilds` times); the drop is recorded."""
    exclude, drops, trim, world = set(), [], 0, None
    for attempt in range(rebuilds + 1):
        try:
            try:
                world = AtlasWorld(seed, shore_step, exclude, drops, trim, recipe=recipe, base=world)
                world.build(geography)
            except MeshProblem:
                DIAG.rebuild(attempt, 'sliver_ribbon_retry')
                # G3b: the rectangle cut left sub-decimetre slivers between nearly parallel docks of
                # a wharf; cut them as a ribbon before giving the site up. Layouts that mesh
                # cleanly keep the rectangles, so seed 5's pilot geometry does not move.
                planner = world.planner
                world = AtlasWorld(seed, shore_step, exclude, drops, trim, ribbon=True, recipe=recipe,
                                   base=world)
                world.build(geography, planner)
        except MeshProblem as problem:
            # A dock cut left the water non-manifold: drop the site nearest the evidence.
            plans = world.planner.plans[1:]
            near = min(((min(settle.segment_distance(problem.at, a, b) for a, b in p.docks), p)
                        for p in plans if p.docks), default=(1e9, None), key=lambda t: t[0])
            if attempt == rebuilds or near[1] is None or near[0] > 60:
                raise
            site = near[1].site
            DIAG.rebuild(attempt, 'water_not_manifold', {'site': near[1].name})
            exclude.add((site['role'], site['rank']))
            drops.append(dict(role=site['role'], rank=site['rank'], site=near[1].name, stage='mesh',
                              reason='water_not_manifold', detail={'message': str(problem),
                                                                   'at': [round(v) for v in problem.at]}))
            continue
        new = [f for f in world.failed_sites if (f['role'], f['rank']) not in exclude]
        over = len(world.triangles) - TRIANGLE_TARGET
        if not new and over > 0 and attempt < rebuilds:
            # G0 budget (700k triangles): leave out boathouse groups until the world fits.
            DIAG.rebuild(attempt, 'triangle_budget', {'triangles_over_target': over})
            trim += max(1, math.ceil(over / TRIANGLES_PER_SITE))
            drops.append(dict(role='boathouse', stage='mesh', reason='triangle_budget',
                              detail={'triangles_over_target': over, 'groups_left_out': trim}))
            continue
        if not new or attempt == rebuilds:
            DIAG.rebuild(attempt, 'kept' if not new else 'kept_with_failed_sites',
                         {'failed_sites': [f['site'] for f in new]} if new else None)
            break
        DIAG.rebuild(attempt, 'sites_dropped', {'sites': [f['site'] for f in new]})
        for f in new:
            exclude.add((f['role'], f['rank']))
            drops.append(dict(role=f['role'], rank=f['rank'], site=f['site'], reason=f['reason'],
                              stage='mesh', detail={k: f[k] for k in ('turning_clear_m', 'need_clear_m',
                                                                      'clear_m') if k in f}))
    return world.write(output)
