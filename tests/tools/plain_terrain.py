"""Plain definitions of the native terrain (src/worldgen/terrain_atlas.h and terrain_surface.h): PlainWorld
makes in Python what the C must give, bit for bit. First the placed peaks, ridges and cliffs of a
world recipe (docs/PROCEDURAL_WORLD.md, TW2).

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
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import archipelago_atlas_bake as bake  # noqa: E402
import coast_atlas  # noqa: E402
import water_mesh  # noqa: E402
import world_recipe  # noqa: E402

CELL = bake.CELL
COARSE_CLEAR = 56       # a 32 m open-water cell needs this much room all round
SHORE_SLOPE = 0.85      # rise per metre inland where no cliff says otherwise
TOE_M = 10.0            # the shore strip that stays as it was
DIAGONAL = math.sqrt(2.0)


def smoothstep(t):
    t = max(0.0, min(1.0, t))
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


# TW4a-3: shore roughness stays off the ground within these metres of a role site, 20 m past the
# square shore grid each layout reads (archipelago_settlements: 250, 170, 170, 120 m half sides),
# so houses, sheds, wharves and footways stand on the ground they were planned on.
ROUGH_KEEP = {'village': 270, 'marina': 190, 'fishing': 190, 'boathouse': 140}
ROUGH_RINGS = (1.0, 0.65, 0.3)          # share of the roughness by lattice ring from the shoreline


def shore_top(recipe):
    """Ground at or above this height is never in a shore band."""
    return max((below for below, _, _, _ in recipe.shore), default=0.0)


def shore_color(recipe, y, inland_m, noise=None):
    """The first shore band whose height and distance from the shoreline both hold, or None.
    NOISE() in 0..1 shifts a band with a tone by up to half of it either way."""
    for below, within, rgb, tone in recipe.shore:
        if y < below and inland_m < within:
            if not tone or noise is None:
                return rgb
            shift = round(tone * (noise() - 0.5))
            return tuple(min(255, max(0, c + shift)) for c in rgb)
    return None


class PlainWorld(bake.AtlasWorld):
    """An atlas world whose heights, mesh, colours and ground table are worked out here."""

    def vnoise(self, tag, x, y):
        """Smooth value noise in 0..1 on an integer lattice (x, y in lattice units)."""
        ix, iy = math.floor(x), math.floor(y)
        tx, ty = x - ix, y - iy
        tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
        def h(i, j):
            return (coast_atlas.hash32(self.seed * 977 + tag, i & 0xFFFFF, j & 0xFFFFF) & 0xFFFF) / 65535.0
        return ((h(ix, iy) * (1 - tx) + h(ix + 1, iy) * tx) * (1 - ty)
                + (h(ix, iy + 1) * (1 - tx) + h(ix + 1, iy + 1) * tx) * ty)

    def __init__(self, *args, **options):
        super().__init__(*args, **options)
        self.geography_cache = dict(self.geography_cache)

    def shaped_heights(self):
        """Atlas heights with granite domes and ridges added above sea level (relief only).

        Domes follow the atlas ridge grain (anisotropic noise along `grain_deg`), rise to
        about 64 m on the highest ground and fall to the atlas height where the coast is, so
        the contour, the water and every navigation result stay as the atlas made them. Exposed
        shores gain a steeper rocky shoulder; ground within reach of a role site keeps the
        atlas shelf so settlements sit on gentle land with the hills behind them.
        """
        S = self.S
        ctl = self.attempt['controls']
        angle = math.radians(ctl['grain_deg'] + 90 * self.rot)
        ca, sa = math.cos(angle), math.sin(angle)
        wave = max(8.0, ctl['grain_wave_m'] / CELL * 1.4)
        ex, ey = (math.cos(math.radians(ctl['exposure_deg'])),
                  math.sin(math.radians(ctl['exposure_deg'])))
        keep = [1.0] * (S * S)
        for role, lst in self.atlas_sites.items():
            near = bake.RELIEF_KEEP[role]
            reach = int((near + 100) / CELL) + 1
            for site in lst:
                for dy in range(-reach, reach + 1):
                    for dx in range(-reach, reach + 1):
                        x, y = site['x'] + dx, site['y'] + dy
                        if 0 <= x < S and 0 <= y < S:
                            k = smoothstep((math.hypot(dx, dy) * CELL - near) / 100.0)
                            if k < keep[y * S + x]:
                                keep[y * S + x] = k
        heights = []
        for i, e in enumerate(self.elev):
            h = max(0.0, e / 1000.0)
            if h > 1.0:
                x, y = i % S, i // S
                u, v = (x * ca + y * sa) / (wave * 3.2), (-x * sa + y * ca) / wave
                n = 0.65 * self.vnoise(1, u, v) + 0.35 * self.vnoise(2, u * 2.3 + 7, v * 2.1 + 3)
                dome = bake.DOME_M * smoothstep((h - 5.0) / 24.0) * (0.25 + 1.15 * n)
                expo = ((x - S / 2) * ex + (y - S / 2) * ey) / (S / 2)
                shoulder = bake.SHOULDER_M * math.tanh(h / 5.0) * min(1.0, max(0.0, 0.35 + 0.9 * expo))
                h = max(h, min(bake.TOP_M, h + keep[i] * (dome + shoulder)))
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
        near = bake.RELIEF_KEEP['village'] + self.recipe.village_shelf_m
        reach = int((near + 100) / CELL) + 1
        for site in self.atlas_sites.get('village', ()):
            for y in range(max(0, site['y'] - reach), min(S - 1, site['y'] + reach) + 1):
                for x in range(max(0, site['x'] - reach), min(S - 1, site['x'] + reach) + 1):
                    d = math.hypot(x - site['x'], y - site['y']) * CELL
                    k = smoothstep((d - near) / 100.0)
                    keep[y * S + x] = min(keep[y * S + x], k)
        return keep

    def recipe_stamps(self, heights, keep):
        """Placed peaks, ridges and cliffs on top of everything else (apply). A peak off
        the land or any point off the map is a mistake in the recipe, not a smaller mountain."""
        world_recipe.check_stamps(self)
        apply(heights, self.elev, keep, self.S, CELL, (self.ox, self.oy),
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
                heights[i] += (keep[i] * r.gain_m * smoothstep((e - r.onset_m) / r.ramp_m)
                               * (r.base + r.noise * n + r.ridge * ridge * ridge))
        if max(heights) > world_recipe.GROUND_LIMIT_M:
            raise SystemExit(f'recipe {self.recipe.name}: ground exceeds the u16 centimetre limit')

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
        return face_color(self.sea_cliffs, points, self.vnoise) if self.sea_cliffs else None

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
        keep = self.once('rough_keep', lambda: self.site_keep(ROUGH_KEEP))
        seed = self.seed * 977 + 71
        moved = {}
        for p, n in ring.items():
            x, y, z = p
            k = self.sample(keep, x, z) * ROUGH_RINGS[n]
            if k <= 0:
                continue
            ix, iz = round(x * 8), round(z * 8)
            white = (coast_atlas.hash32(seed, ix & 0xFFFFF, iz & 0xFFFFF) & 0xFFFF) / 65535.0
            clump = self.vnoise(72, x / 20.0, z / 20.0)
            lift = rough.height_m * k * (0.55 * white + 0.45 * clump)
            dx = dz = 0.0
            if n > 0 and rough.jitter_m > 0:
                a = (coast_atlas.hash32(seed + 1, ix & 0xFFFFF, iz & 0xFFFFF) & 0xFFFF) / 65535.0
                r = rough.jitter_m * k * (coast_atlas.hash32(seed + 2, ix & 0xFFFFF, iz & 0xFFFFF) & 0xFFFF) / 65535.0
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
                            k = smoothstep((math.hypot(dx, dy) * CELL - near) / 100.0)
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
        if self.recipe is None or not self.recipe.shore:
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
        if self.recipe is not None and self.recipe.shore and y < shore_top(self.recipe):
            rgb = shore_color(self.recipe, y, self.inland_m(cx, cz), lambda: self.vnoise(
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

    def ground_table(self):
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

    def uncut_terrain(self):
        self.shoreline = {}
        plain = bake.gen.World.uncut_terrain(self)          # its colours are replaced below
        # Back to the integer 0 that water_mesh.flat passed as -0.
        points = [(0 if x == 0 and math.copysign(1, x) < 0 else x, y, z)
                  for x, y, z in water_mesh.tuples(plain.land, 3)]
        land = self.rough_land(water_mesh.tuples(points, 3))
        self.land_shoreline(land)
        colours = [self.face_color(points) or self.land_color(*(
            (points[0][k] + points[1][k] + points[2][k]) / 3 for k in (0, 2, 1))) for points in land]
        return water_mesh.Terrain(plain.water, water_mesh.flat(land), colours, plain.filled_pockets)
