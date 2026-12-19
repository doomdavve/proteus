"""Shore-local settlement composition for the atlas pilot bake (G1b-2).

Planning runs before the water is meshed, from the continuous height field, and produces plain
data: houses, boathouse rows, wharves and finger piers, berths, footways and props, each with a
world position and a heading. Rendering (in `AtlasWorld.dressing`) reuses the shipped recipes
(`World.house`, `World.boathouse`, `World.dock`, `World.shore_workshop`) by turning them into a
local frame: x is the inland normal at the shore point, z the tangent. Nothing here reads files.

Simulation X/Z throughout (x = -east). A rectangle is (cx, cz, half_x, half_z, cos, sin) where the
local x axis is (cos, sin).
"""
import math
import random

BOATS = {'SKIFF': (4.5, 1.9), 'RUNABOUT': (5.8, 2.15), 'SAILBOAT': (8.4, 2.65),
         'CRUISER': (7.6, 2.8), 'SPEEDBOAT': (8.1, 2.25), 'SAILBOAT_7M': (7.0, 2.35),
         'WORKBOAT': (11.0, 3.7)}
DECK = 1.6                    # pier and wharf deck height above the sea (World.dock)
DECK_HALF = 2.1               # half width of every dock rectangle
PLINTH_MAX = 4.0              # G0: stepped plinths up to 4 m, steeper parcels rejected
HOUSE_RELIEF = 3.4            # ground range under a house; the skirt adds the roof of the plinth
SHED_GROUND_MAX = 2.4         # highest ground under a boathouse row; its floor stands on a plinth

BERTH_CAP = 128               # BOAT_SCENE_BERTHS: moored hulls the scene definition can hold
CLEARANCE_M = 12              # G0 shore clearance of a route
ROUTE_APRON_M = 130           # route ends: only the no-clip rule applies this close to an end
ROUTE_TOLERANCE_M = 6.0       # coarse routes are 16 m staircases: a dock only blocks one it nearly clips

WHITE, YELLOW, RED, PALE = (228, 224, 205), (222, 192, 108), (150, 56, 44), (196, 206, 208)
HOUSE_COLOURS = [WHITE] * 4 + [YELLOW] * 2 + [RED] * 3 + [PALE] + [(216, 214, 198)] * 2
SHED_RED = [(147, 56, 44), (160, 62, 46), (132, 50, 41), (150, 60, 45), (147, 56, 44)]
SHED_MIXED = SHED_RED + [(181, 150, 70), (104, 132, 119)]
GREY_BUILDINGS = [(176, 182, 184), (150, 158, 162), (190, 188, 178), (160, 150, 130)]
GREY_ROOF = (110, 118, 124)


def smoothstep(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def segment_distance(p, a, b):
    dx, dz = b[0] - a[0], b[1] - a[1]
    t = max(0.0, min(1.0, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dz) / max(dx * dx + dz * dz, 1e-9)))
    return math.hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dz)


class RouteIndex:
    """Coarse routes (simulation X/Z polylines with a hull radius) as 4 m samples bucketed by
    128 m cells, so a planned dock can ask whether it blocks a passage the routes need.

    The contract is the exact check's (tools/archipelago_exact.py): a route keeps the hull plus
    12 m from shore, to within a metre; inside the 130 m apron of either route end only the hull
    itself must clear.
    """

    def __init__(self, routes, step=4.0, cell=128.0):
        self.cell, self.cells, self.count = cell, {}, 0
        for points, hull in routes:
            if len(points) < 2:
                continue
            samples = [points[0]]
            for a, b in zip(points, points[1:]):
                n = max(1, int(math.dist(a, b) / step))
                samples += [(a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n)
                            for k in range(1, n + 1)]
            for p in samples:
                apron = math.dist(p, points[0]) < ROUTE_APRON_M or math.dist(p, points[-1]) < ROUTE_APRON_M
                self.cells.setdefault((math.floor(p[0] / cell), math.floor(p[1] / cell)), []).append(
                    (p[0], p[1], hull, apron))
                self.count += 1

    def blocked(self, docks):
        """The worst sample a dock (start, end) pair list squeezes below the contract, or None."""
        worst = None
        for a, b in docks:
            reach = 10 + CLEARANCE_M + DECK_HALF + 2
            x0, x1 = min(a[0], b[0]) - reach, max(a[0], b[0]) + reach
            z0, z1 = min(a[1], b[1]) - reach, max(a[1], b[1]) + reach
            for cx in range(math.floor(x0 / self.cell), math.floor(x1 / self.cell) + 1):
                for cz in range(math.floor(z0 / self.cell), math.floor(z1 / self.cell) + 1):
                    for x, z, hull, apron in self.cells.get((cx, cz), ()):
                        clear = segment_distance((x, z), a, b) - DECK_HALF
                        need = hull if apron else hull + CLEARANCE_M - ROUTE_TOLERANCE_M
                        if clear < need and (worst is None or clear - need < worst['clear_m'] - worst['need_m']):
                            worst = dict(at=[round(x), round(z)], clear_m=round(clear, 1),
                                         need_m=round(need, 1), hull_m=hull, apron=apron)
        return worst


class Frame:
    """Local frame: x along the inland normal (angle from sim +x), z along the tangent."""

    def __init__(self, ox, oz, angle):
        self.ox, self.oz, self.angle = ox, oz, angle
        self.c, self.s = math.cos(angle), math.sin(angle)

    def world(self, x, z):
        return (self.ox + self.c * x - self.s * z, self.oz + self.s * x + self.c * z)

    def local(self, x, z):
        dx, dz = x - self.ox, z - self.oz
        return (self.c * dx + self.s * dz, -self.s * dx + self.c * dz)

    def vector(self, x, z):
        return (self.c * x - self.s * z, self.s * x + self.c * z)


def make_rect(cx, cz, width, depth, angle):
    return (cx, cz, width / 2, depth / 2, math.cos(angle), math.sin(angle))


def rect_overlap(a, b, margin=0.0):
    """Separating-axis test of two oriented rectangles, inflated by MARGIN each."""
    acx, acz, ahx, ahz, ac, as_ = a
    bcx, bcz, bhx, bhz, bc, bs = b
    dx, dz, reach = bcx - acx, bcz - acz, ahx + ahz + bhx + bhz + margin
    if reach > 0 and dx * dx + dz * dz > 2.001 * reach * reach:
        return False              # an axis of A within 45 degrees of the line between the centres separates them
    for ax, az in ((ac, as_), (-as_, ac), (bc, bs), (-bs, bc)):
        centre_a, centre_b = acx * ax + acz * az, bcx * ax + bcz * az
        extent_a = abs(ac * ax + as_ * az) * ahx + abs(-as_ * ax + ac * az) * ahz
        extent_b = abs(bc * ax + bs * az) * bhx + abs(-bs * ax + bc * az) * bhz
        if (centre_a + extent_a + margin <= centre_b - extent_b
                or centre_b + extent_b + margin <= centre_a - extent_a):
            return False
    return True


def rect_points(r, step=2.0, pad=0.0):
    """Sample points over a rectangle, corners and edges included."""
    cx, cz, hx, hz, c, s = r
    hx, hz = hx + pad, hz + pad
    nx, nz = max(1, math.ceil(2 * hx / step)), max(1, math.ceil(2 * hz / step))
    out = []
    for i in range(nx + 1):
        for j in range(nz + 1):
            u, v = -hx + 2 * hx * i / nx, -hz + 2 * hz * j / nz
            out.append((cx + c * u - s * v, cz + s * u + c * v))
    return out


def point_in_rect(r, x, z, pad=0.0):
    cx, cz, hx, hz, c, s = r
    u, v = c * (x - cx) + s * (z - cz), -s * (x - cx) + c * (z - cz)
    return abs(u) <= hx + pad and abs(v) <= hz + pad


def forward_heading(fx, fz):
    """Heading whose simulation forward vector (sin, -cos) points along (fx, fz).

    The first G1b-2 version returned atan2(-fx, -fz), which mirrors the bow in x; the engine and
    the service paths use atan2(dx, -dz) (G1b-3).
    """
    return math.atan2(fx, -fz)


class Shore:
    """Signed distance to the coast on a local grid: positive on land, negative in water."""

    def __init__(self, world, cx, cz, radius, step=4.0):
        self.key = (cx, cz, radius, step)
        self.step, self.x0, self.z0 = step, cx - radius, cz - radius
        self.n = int(2 * radius / step) + 1
        n = self.n
        wet = [[world.field(self.x0 + i * step, self.z0 + j * step)[0] <= 0 for i in range(n)]
               for j in range(n)]
        land = self.chamfer(wet)                                       # distance to water
        sea = self.chamfer([[not w for w in row] for row in wet])      # distance to land
        self.d = [[(land[j][i] - step / 2 if not wet[j][i] else -(sea[j][i] - step / 2))
                   for i in range(n)] for j in range(n)]

    def chamfer(self, source):
        n, inf, step = self.n, 1e9, self.step
        dist = [[0.0 if source[j][i] else inf for i in range(n)] for j in range(n)]
        diag = step * 1.4142
        for j in range(n):
            for i in range(n):
                v = dist[j][i]
                if i:
                    v = min(v, dist[j][i - 1] + step)
                if j:
                    v = min(v, dist[j - 1][i] + step)
                    if i:
                        v = min(v, dist[j - 1][i - 1] + diag)
                    if i + 1 < n:
                        v = min(v, dist[j - 1][i + 1] + diag)
                dist[j][i] = v
        for j in range(n - 1, -1, -1):
            for i in range(n - 1, -1, -1):
                v = dist[j][i]
                if i + 1 < n:
                    v = min(v, dist[j][i + 1] + step)
                if j + 1 < n:
                    v = min(v, dist[j + 1][i] + step)
                    if i + 1 < n:
                        v = min(v, dist[j + 1][i + 1] + diag)
                    if i:
                        v = min(v, dist[j + 1][i - 1] + diag)
                dist[j][i] = v
        return dist

    def at(self, x, z):
        u, v = (x - self.x0) / self.step, (z - self.z0) / self.step
        i, j = min(max(int(math.floor(u)), 0), self.n - 2), min(max(int(math.floor(v)), 0), self.n - 2)
        tu, tv = min(max(u - i, 0), 1), min(max(v - j, 0), 1)
        d = self.d
        return ((d[j][i] * (1 - tu) + d[j][i + 1] * tu) * (1 - tv)
                + (d[j + 1][i] * (1 - tu) + d[j + 1][i + 1] * tu) * tv)

    def inside(self, x, z):
        return (self.x0 <= x <= self.x0 + (self.n - 1) * self.step
                and self.z0 <= z <= self.z0 + (self.n - 1) * self.step)

    def inland(self, x, z, h=12.0):
        """Unit vector toward higher ground (the coast normal), smoothed over H metres."""
        gx = self.at(x + h, z) - self.at(x - h, z)
        gz = self.at(x, z + h) - self.at(x, z - h)
        length = math.hypot(gx, gz)
        return (gx / length, gz / length) if length > 1e-6 else (1.0, 0.0)


class Wharf:
    """A wharf made of 12 m straight docks stepping with the coast: segments (za, zb, x_w)."""

    def __init__(self, fr, segments, smooth=False):
        self.fr, self.segments = fr, segments
        # G3b: where the coast bends, the docks join at knots (z, x) and turn with it instead of
        # stepping; knots[0] and knots[-1] are the ends, the others sit between two segments.
        self.knots = None
        xs = [x for _, _, x in segments]
        if smooth and len(segments) > 1 and max(xs) - min(xs) >= 0.8:
            self.knots = ([(segments[0][0], xs[0])]
                          + [(a[1], (a[2] + b[2]) / 2) for a, b in zip(segments, segments[1:])]
                          + [(segments[-1][1], xs[-1])])

    @classmethod
    def fit(cls, fr, z0, xs, zstep=4.0, chunk=3, spread=2.6, step=2.2, smooth=False):
        segments = []
        for k in range(0, len(xs) - 1, chunk):
            part = xs[k:k + chunk + 1]
            if max(part) - min(part) > spread:
                return None
            segments.append((z0 + k * zstep, z0 + (k + len(part) - 1) * zstep, (max(part) + min(part)) / 2))
        if any(abs(a[2] - b[2]) > step for a, b in zip(segments, segments[1:])):
            return None
        return cls(fr, segments, smooth)

    def x(self, z):
        if self.knots:
            for (za, xa), (zb, xb) in zip(self.knots, self.knots[1:]):
                if z <= zb:
                    return xa + (xb - xa) * min(1.0, max(0.0, (z - za) / (zb - za)))
            return self.knots[-1][1]
        for za, zb, x in self.segments:
            if z <= zb:
                return x
        return self.segments[-1][2]

    def seaward(self, za, zb):
        """Local x of the wharf face over a stretch: the most seaward segment edge."""
        if self.knots:
            xs = [self.x(za), self.x(zb)] + [x for z, x in self.knots if za <= z <= zb]
            return min(xs) - DECK_HALF
        return min(x for a, b, x in self.segments if b >= za and a <= zb) - DECK_HALF

    def docks(self):
        if self.knots:
            # Each dock runs 0.5 m past the knots it shares, so the outer corner of a bend stays
            # decked (the turn is under 10 degrees, a wedge of about 0.3 m).
            last = len(self.knots) - 2
            out = []
            for k, ((za, xa), (zb, xb)) in enumerate(zip(self.knots, self.knots[1:])):
                run = math.hypot(zb - za, xb - xa)
                dz, dx = (zb - za) / run, (xb - xa) / run
                lo, hi = (0.5 if k else 0.0), (0.5 if k < last else 0.0)
                out.append((self.fr.world(xa - dx * lo, za - dz * lo),
                            self.fr.world(xb + dx * hi, zb + dz * hi)))
            return out
        last = len(self.segments) - 1
        return [(self.fr.world(x, za - (0.3 if k else 0)), self.fr.world(x, zb + (0.3 if k < last else 0)))
                for k, (za, zb, x) in enumerate(self.segments)]

    def describe(self):
        """The wharf as the manifest reports it: frame direction (degrees), the bend of its run
        (largest step of the centre line across the coast), segment count and whether the frame
        was fitted to a curved front."""
        xs = [x for _, _, x in self.segments]
        return dict(normal_degrees=round(math.degrees(self.fr.angle), 1), bend_m=round(max(xs) - min(xs), 1),
                    docks=len(self.segments), length_m=round(self.length, 1),
                    curved_fit=bool(getattr(self, 'curved', False)), turned_docks=bool(self.knots))

    @property
    def z0(self):
        return self.segments[0][0]

    @property
    def length(self):
        return self.segments[-1][1] - self.segments[0][0]


class Plan:
    """Everything one settlement adds, in world coordinates."""

    def __init__(self, name, role, centre):
        self.name, self.role, self.centre = name, role, centre
        self.houses, self.sheds, self.docks, self.berths = [], [], [], []
        self.paths, self.props, self.platforms, self.rows = [], [], [], []
        self.notes = {}




class Planner:
    """Plans every settlement of one world; obstacles and docks are shared between them."""

    def __init__(self, world, seed=5):
        self.world = world
        self.seed = seed
        self.obstacles = []          # (rect, tag) in world coordinates
        self.docks = []              # every planned dock (start, end), shared by all plans
        self.plans = []
        self.reserved = []           # rectangles the plans must keep free (spawn run)
        self.routes = RouteIndex([])  # coarse routes that docks must not block (G3a)
        self.dropped = []            # sites tried and dropped, with the reason
        self.limits = {}             # berths each role may take (empty: first come, first served)
        self.smooth = False          # wharves turn with a bent coast (G3b)

    # --- shared queries ------------------------------------------------------------------
    def field(self, x, z):
        return self.world.field(x, z)[0]

    def ground(self, x, z):
        return self.world.ground(x, z)

    def uphill(self, x, z, h=10.0, surface=False):
        """Unit vector toward higher ground: the coast normal at the waterline, contour-normal inland."""
        f = self.ground if surface else self.field
        gx, gz = f(x + h, z) - f(x - h, z), f(x, z + h) - f(x, z - h)
        length = math.hypot(gx, gz)
        return (gx / length, gz / length) if length > 1e-6 else (1.0, 0.0)

    def once(self, key, make):
        """MAKE(), or what an earlier plan of the same world made: only for what no plan changes."""
        return self.world.once(key, make) if hasattr(self.world, 'once') else make()

    def shore(self, site, radius):
        x, z = site['shore']
        return self.once(('shore', x, z, radius), lambda: Shore(self.world, x, z, radius, 4.0))

    def mark(self):
        return (len(self.obstacles), len(self.docks), len(self.plans))

    def rollback(self, mark):
        del self.obstacles[mark[0]:], self.docks[mark[1]:], self.plans[mark[2]:]

    def free(self, rect, margin=0.0, own=None):
        """Clear of every obstacle; docks need only 0.05 m, and OWN's docks may be touched."""
        for other, tag in self.obstacles:
            if own and tag == 'dock:' + own:
                continue
            if rect_overlap(rect, other, 0.05 if tag.startswith('dock') else margin):
                return False
        return True

    def dry(self, rect, floor=0.6, step=2.5, pad=0.8):
        return all(self.field(*p) > floor for p in rect_points(rect, step, pad))

    def wet(self, rect, depth=0.03, step=1.5, pad=0.5):
        return all(self.field(*p) <= -depth for p in rect_points(rect, step, pad))

    def relief(self, rect, step=2.5):
        heights = [self.ground(*p) for p in rect_points(rect, step)]
        return max(heights) - min(heights), min(heights), max(heights)

    def dock_rect(self, start, end, margin=0.0):
        length = math.dist(start, end)
        angle = math.atan2(end[1] - start[1], end[0] - start[0])
        return make_rect((start[0] + end[0]) / 2, (start[1] + end[1]) / 2,
                         length + 2 * margin, 2 * DECK_HALF + 2 * margin, angle)

    def add_dock(self, plan, start, end):
        plan.docks.append((start, end))
        self.docks.append((start, end))
        self.obstacles.append((self.dock_rect(start, end), 'dock:' + plan.name))

    # --- frontages ----------------------------------------------------------------------
    def contour_x(self, fr, z):
        """Local x where the coast crosses the line at z, scanning from the water."""
        if self.field(*fr.world(-30.0, z)) > 0:
            return None
        previous_wet = True
        for k in range(-29, 31):
            wet = self.field(*fr.world(float(k), z)) <= 0
            if previous_wet and not wet:
                return k - 0.5
            previous_wet = wet
        return None

    def frontage(self, shore, anchor, length, radius=110, spread=3.0, zstep=4.0, toward=None, fit=False):
        """Straight runs of coast that a wharf of LENGTH fits, best first.

        Each entry is (score, frame, z0, x_w): the wharf centre line is x_w in the frame, running
        from z0 to z0 + length; the whole run changes less than SPREAD metres across the coast.
        """
        key = ('frontage', shore.key, anchor, length, radius, spread, zstep, toward, fit,
               tuple(self.reserved))
        return self.once(key, lambda: self.find_frontage(
            shore, anchor, length, radius, spread, zstep, toward, fit))

    def find_frontage(self, shore, anchor, length, radius, spread, zstep, toward, fit):
        found = []
        r = int(radius / 6)
        for i in range(-r, r + 1):
            for j in range(-r, r + 1):
                x, z = anchor[0] + i * 6.0, anchor[1] + j * 6.0
                if not shore.inside(x, z) or abs(shore.at(x, z)) > 3.0:
                    continue
                if any(point_in_rect(rect, x, z, 6) for rect in self.reserved):
                    continue
                nx, nz = self.uphill(x, z, 10.0)
                if toward and (toward[0] - x) * nx + (toward[1] - z) * nz <= 0:
                    continue          # the coast must face away from the village it serves
                fr = Frame(x, z, math.atan2(nz, nx))
                zs = [-length / 2 + k * zstep for k in range(int(length / zstep) + 1)]
                xs = [self.contour_x(fr, zz) for zz in zs]
                if fit and any(v is not None for v in xs) and (any(v is None for v in xs)
                                                               or max(xs) - min(xs) > spread):
                    # Curved coast: turn the frame to the least-squares line of the contour so the
                    # wharf and its fingers follow the arc's chord and stand on its normal.
                    pts = [(zz, v) for zz, v in zip(zs, xs) if v is not None]
                    if len(pts) >= 3:
                        mz = sum(p[0] for p in pts) / len(pts)
                        mx = sum(p[1] for p in pts) / len(pts)
                        var = sum((p[0] - mz) ** 2 for p in pts)
                        slope = sum((p[0] - mz) * (p[1] - mx) for p in pts) / var if var else 0.0
                        fr = Frame(x, z, fr.angle - math.atan(slope))
                        xs = [self.contour_x(fr, zz) for zz in zs]
                if any(v is None for v in xs) or max(xs) - min(xs) > spread:
                    continue
                found.append((math.dist((x, z), anchor) / 100.0 + 0.2 * (max(xs) - min(xs)),
                              fr, -length / 2, (max(xs) + min(xs)) / 2, xs))
        found.sort(key=lambda t: t[0])
        return found

    # --- berths -------------------------------------------------------------------------
    def hull(self, x, z, fx, fz, kind):
        length, beam = BOATS[kind]
        return make_rect(x, z, length + 0.6, beam + 0.5, math.atan2(fz, fx))

    def berths_left(self, plan):
        """Hulls the scene definition can still hold (BOAT_SCENE_BERTHS, shared by every site)."""
        left = BERTH_CAP - len(plan.berths) - sum(len(p.berths) for p in self.plans if p is not plan)
        limit = getattr(plan, 'berth_limit', None)
        return left if limit is None else min(left, limit - len(plan.berths))

    def new_plan(self, name, role, centre):
        """A plan with its share of the berth cap (G3a: seeds beyond the pilot share it fairly)."""
        plan = Plan(name, role, centre)
        plan.berth_limit = self.limits.get(role if self.plans else 'spawn')
        return plan

    def accept_hull(self, plan, x, z, fx, fz, kind, axis, deck, visitor):
        if self.berths_left(plan) <= 0:
            return None
        hull = self.hull(x, z, fx, fz, kind)
        if not self.wet(hull) or not self.free(hull, 0.15):
            return None
        length = BOATS[kind][0]
        # Tie 0 is the aft cleat (the view puts it at +0.3 length behind the bow), tie 1 the bow.
        ties = [(axis[0] - fx * length * .3, axis[1] - fz * length * .3),
                (axis[0] + fx * length * .3, axis[1] + fz * length * .3)]
        berth = dict(x=x, z=z, heading=forward_heading(fx, fz), recipe=kind, empty=visitor,
                     visitor=visitor, ties=ties, deck=deck, hull=hull, site=plan.name)
        self.obstacles.append((hull, 'hull'))
        plan.berths.append(berth)
        return berth

    def pier(self, plan, fr, z, x_root, kinds, deck=DECK, gap=0.0, clear=0.4):
        """A finger from X_ROOT (inland end) toward the water at local z, boats on both sides.

        KINDS maps side (-1, 1) to boat kinds from the root outward; an entry may be
        (kind, 'visit') for a free visitor slot. Returns the dock, or None when nothing fits.
        """
        cursor = {-1: x_root - DECK_HALF - 0.4 - gap, 1: x_root - DECK_HALF - 0.4 - gap}
        wanted = []
        for side in (-1, 1):
            for entry in kinds.get(side, []):
                kind, visitor = entry if isinstance(entry, tuple) else (entry, False)
                length, beam = BOATS[kind]
                bx = cursor[side] - length / 2 - 0.3
                bz = z + side * (DECK_HALF + clear + beam / 2)
                wanted.append((kind, bool(visitor), fr.world(bx, bz), fr.world(bx, z)))
                cursor[side] = bx - length / 2 - 0.5
        tip = min(cursor.values()) + 1.0
        start, end = fr.world(tip, z), fr.world(x_root, z)
        probes = [fr.world(x_root - 3 - 2.0 * k, z) for k in range(int((x_root - 3 - tip) / 2) + 1)]
        if any(self.field(*p) > -0.03 for p in probes) or self.field(*start) > -0.1:
            return None
        if not self.free(self.dock_rect(start, end, 0.3), 0.0, own=plan.name):
            return None
        fx, fz = fr.vector(-1, 0)
        made = []
        self.add_dock(plan, start, end)
        for kind, visitor, (px, pz), axis in wanted:
            berth = self.accept_hull(plan, px, pz, fx, fz, kind, axis, deck, visitor)
            if berth:
                made.append(berth)
        # A finger past the berth cap stays a bare finger: the cap, not the water, ends it.
        return (start, end) if made or self.berths_left(plan) <= 0 else None

    def landing(self, plan, fr, z0, length, x_at, kinds, gap=38.0):
        """A long finger for craft that dock bow first (G1b-3): its slots lie GAP metres out from
        the wharf, so the water behind them is open for an approach along an arc. Tries the wharf
        from its far end; all or nothing. Returns the dock or None."""
        want = sum(len(v) for v in kinds.values())
        if self.berths_left(plan) < want:
            return None
        for frac in (0.92, 0.08, 0.5, 0.72, 0.28):
            z = z0 + length * frac
            mark = self.mark()
            n, d = len(plan.berths), len(plan.docks)
            dock = self.pier(plan, fr, z, x_at(z), kinds, gap=gap, clear=1.25)
            if dock and len(plan.berths) - n == want:
                return dock
            self.rollback(mark)
            del plan.berths[n:], plan.docks[d:]
        return None

    def add_wharf(self, plan, wharf):
        docks = wharf.docks()
        if any(not self.free(self.dock_rect(a, b, 0.2), 0.0, own=plan.name) for a, b in docks):
            return False
        for a, b in docks:
            self.add_dock(plan, a, b)
        return True

    def wharf_berths(self, plan, wharf, z, kinds, deck=DECK):
        """Boats alongside a wharf's water face, in order from local z along the tangent."""
        made = []
        fr = wharf.fr
        fx, fz = fr.vector(0, 1)
        for entry in kinds:
            kind, visitor = entry if isinstance(entry, tuple) else (entry, False)
            length, beam = BOATS[kind]
            bz = z + length / 2 + 0.4
            face = wharf.seaward(bz - length / 2, bz + length / 2)
            bx = face - 0.4 - beam / 2
            z = bz + length / 2 + 0.6
            px, pz = fr.world(bx, bz)
            berth = self.accept_hull(plan, px, pz, fx, fz, kind, fr.world(face + 0.2, bz),
                                     deck, bool(visitor))
            if berth:
                made.append(berth)
        return made

    # --- boathouse row on a wharf -----------------------------------------------------
    def row(self, plan, shore, anchor, count, colours, rng, radius=120, extra=0.0, skip=0, toward=None,
            fit=False):
        """A wharf with adjoining boathouses behind it; returns the row or None.

        Fronts stand against the wharf's back edge, level with its deck (ground must stay under
        SHED_GROUND_MAX); adjoining party walls come from sheds exactly one width apart.
        """
        width = rng.uniform(7.0, 8.2)
        length = rng.uniform(9.0, 10.5)
        wharf_len = count * width + 4 + extra
        tried = 0
        for score, fr, z0, x_w, _ in self.frontage(shore, anchor, wharf_len, radius, 3.0, toward=toward, fit=fit):
            front = x_w + DECK_HALF
            rects, highs = [], []
            for k in range(count):
                rect = make_rect(*fr.world(front + length / 2, z0 + 2 + (k + 0.5) * width),
                                 length, width, fr.angle)
                high = self.relief(rect)[2]
                if not self.dry(rect, 0.12, 2.5, 0.1) or high > SHED_GROUND_MAX or not self.free(rect, 0.6):
                    break
                rects.append(rect)
                highs.append(high)
            else:
                wharf = (fr.world(x_w, z0), fr.world(x_w, z0 + wharf_len))
                if not self.free(self.dock_rect(*wharf, margin=0.2), 0.0):
                    continue
                if skip and tried < skip:
                    tried += 1
                    continue
                self.add_dock(plan, *wharf)
                base = max(DECK + 0.02, max(highs) + 0.05)
                row = dict(frame=fr, x_w=x_w, z0=z0, wharf_len=wharf_len, width=width,
                           length=length, wharf=wharf, sheds=[], base=base,
                           wharf_obj=Wharf(fr, [(z0, z0 + wharf_len, x_w)]))
                for k, rect in enumerate(rects):
                    shed = dict(x=rect[0], z=rect[1], length=length, width=width, angle=fr.angle,
                                colour=rng.choice(colours), open_bay=k % 3 == 1, rect=rect,
                                base=base)
                    plan.sheds.append(shed)
                    row['sheds'].append(shed)
                    self.obstacles.append((rect, 'shed'))
                plan.rows.append(row)
                return row
        return None

    # --- houses ---------------------------------------------------------------------------
    def houses(self, plan, shore, centre, count, rng, radius=190, min_d=9.0, colours=HOUSE_COLOURS,
               scale=1.0, size=((10.5, 14.5), (7.8, 10.0)), parallel=0.7, spacing=3.0):
        """Greedy placement climbing the slope: nearest the centre and the water first."""
        candidates = []
        step = 6.0
        r = int(radius / step)
        for i in range(-r, r + 1):
            for j in range(-r, r + 1):
                x, z = centre[0] + i * step + rng.uniform(-2, 2), centre[1] + j * step + rng.uniform(-2, 2)
                if not shore.inside(x, z):
                    continue
                d = shore.at(x, z)
                if d < min_d or d > 160 or any(point_in_rect(rc, x, z, 8) for rc in self.reserved):
                    continue
                key = math.dist((x, z), centre) * 0.8 + d * 0.25 + rng.uniform(0, 14)
                candidates.append((key, x, z))
        candidates.sort()
        placed = []
        for _, x, z in candidates:
            if len(placed) >= count:
                break
            nx, nz = self.uphill(x, z, 12.0, True)
            along = rng.random() < parallel
            angle = math.atan2(nx, -nz) if along else math.atan2(nz, nx)
            w = rng.uniform(*size[0]) * scale
            dp = rng.uniform(*size[1]) * scale
            rect = make_rect(x, z, w, dp, angle)
            if not self.free(rect, spacing) or not self.dry(rect, 0.9, 3.0, 1.0):
                continue
            if min(shore.at(*p) for p in rect_points(rect, 6.0, 1.0)) < min_d - 2:
                continue
            spread, _, _ = self.relief(rect, 3.0)
            if spread > HOUSE_RELIEF:
                continue
            house = dict(x=x, z=z, width=w, depth=dp, angle=angle, colour=rng.choice(colours),
                         rect=rect, plinth=spread)
            plan.houses.append(house)
            self.obstacles.append((rect, 'house'))
            placed.append(house)
        return placed

    # --- footways -------------------------------------------------------------------------
    def doors(self, house):
        """The two gable-end door points, 1.6 m outside the walls."""
        cx, cz, hx, _, c, s = house['rect']
        return [(cx + sign * (hx + 1.6) * c, cz + sign * (hx + 1.6) * s) for sign in (-1, 1)]

    def segment_clear(self, a, b, shore, width=None):
        length = math.dist(a, b)
        n = max(2, int(length / 2.5))
        near = []                  # the buildings whose surroundings the footway's bounds reach
        for rect, tag in self.obstacles:
            if tag in ('house', 'shed'):
                r = rect[2] + rect[3] + 2.0        # over point_in_rect's reach, 0.9 m pad included
                if (min(a[0], b[0]) - r <= rect[0] <= max(a[0], b[0]) + r
                        and min(a[1], b[1]) - r <= rect[1] <= max(a[1], b[1]) + r):
                    near.append(rect)
        if width is not None:
            # At an oblique approach a strip can nick a corner between centre-line samples.
            strip = make_rect((a[0]+b[0])/2, (a[1]+b[1])/2, length, width,
                              math.atan2(b[1]-a[1], b[0]-a[0]))
            if any(rect_overlap(strip, rect, .25) for rect in near):
                return False
        for k in range(n + 1):
            p = (a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n)
            if self.field(*p) < 0.6:
                return False
            if width is None and k and k < n and any(point_in_rect(rect, *p, 0.9) for rect in near):
                return False
        # Steep slopes make footways cling to terraces: reject climbs over 30 percent.
        climb = abs(self.ground(*b) - self.ground(*a)) / max(length, 1)
        return climb < 0.3

    def footways(self, plan, shore, roots, limit=60.0, width=None):
        """Connect each house to the nearest point of the growing footway network."""
        pending = list(plan.houses)
        segments, best = [], {}

        def nearest(p, a, b):
            dx, dz = b[0] - a[0], b[1] - a[1]
            t = max(0.0, min(1.0, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dz) / max(dx * dx + dz * dz, 1e-9)))
            return (a[0] + t * dx, a[1] + t * dz)

        def consider(house, a, b=None, reach=limit):
            for door in self.doors(house):
                q = a if b is None else nearest(door, a, b)
                dist = math.dist(door, q)
                key = id(house)
                if dist < reach and (key not in best or dist < best[key][0]) \
                        and self.segment_clear(door, q, shore, width):
                    best[key] = (dist, door, q)
        for h in pending:
            for q in roots:
                consider(h, q, reach=150.0)
        while True:
            options = [(best[id(h)][0], n, h) for n, h in enumerate(pending) if id(h) in best]
            if not options:
                break
            _, _, h = min(options)
            _, door, q = best[id(h)]
            segments.append((q, door))
            h['door'] = door
            pending.remove(h)
            for other in pending:
                consider(other, q, door)
        plan.paths.extend(segments)
        plan.notes['unconnected_doors'] = len(pending)
        return segments



SAIL_POOL = ['SAILBOAT', 'SAILBOAT_7M', 'SAILBOAT', 'SAILBOAT_7M', 'CRUISER']
MOTOR_POOL = ['CRUISER', 'SPEEDBOAT', 'RUNABOUT', 'CRUISER', 'SPEEDBOAT']
SMALL_POOL = ['SKIFF', 'RUNABOUT', 'SKIFF', 'SAILBOAT_7M']


def pick_boats(rng, n, pool):
    return [rng.choice(pool) for _ in range(n)]


def rear_node(row, extra=1.5):
    fr = row['frame']
    return fr.world(row['x_w'] + DECK_HALF + row['length'] + extra,
                    row['z0'] + row['wharf_len'] / 2)


def plan_village(P, name, site, rng, houses=48, rows=(6, 5)):
    plan = P.new_plan(name, 'village', site['shore'])
    plan.site = site
    shore = P.shore(site, 250)
    anchor = site['shore']
    up = P.uphill(*site['shore'], 10.0)
    centre = (site['shore'][0] + up[0] * 45, site['shore'][1] + up[1] * 45)
    for n, count in enumerate(rows):
        for c in range(count, 2, -1):
            if P.row(plan, shore, anchor, c, SHED_RED, rng, 150, extra=14 if n == 0 else 4, toward=centre):
                break
    # Seven berths in all (BOAT_SCENE_BERTHS is 32 for the whole world): a four-boat jetty, a
    # two-boat jetty on this or the second wharf, and a free visitor slot on the first wharf's face.
    big = {-1: pick_boats(rng, 2, SMALL_POOL), 1: pick_boats(rng, 2, SAIL_POOL)}
    small = {-1: ['SKIFF'], 1: ['SAILBOAT_7M']}
    if plan.rows and P.berths_left(plan) > 0:
        row = plan.rows[0]
        span = row['wharf_len']
        P.pier(plan, row['frame'], row['z0'] + span * 0.3, row['x_w'], big)
        second = plan.rows[1] if len(plan.rows) > 1 else row
        z = second['z0'] + second['wharf_len'] * (0.5 if second is not row else 0.66)
        P.pier(plan, second['frame'], z, second['x_w'], small)
        P.landing(plan, row['frame'], row['z0'], span, lambda z: row['x_w'],
                  {1: [('WORKBOAT', 'visit')]})
    P.houses(plan, shore, centre, houses, rng, 190, spacing=5.5)
    roots = [rear_node(r) for r in plan.rows]
    if not roots:
        # no wharf row on this coast: the network grows from the waterline at the village centre
        roots = [(site['shore'][0] + up[0] * 6, site['shore'][1] + up[1] * 6)]
    P.footways(plan, shore, roots)
    plan.notes['shore'] = shore
    return plan


def wharf_options(P, shore, anchor, wharf_len, want=10):
    """Wharves of WHARF_LEN fitted to the coast near ANCHOR, best first.

    Straight frontage comes first (the pilot's choice). Where the coast has none, the frame is
    turned to the least-squares line of the contour, which follows a curved waterfront by its
    chord, and then the wharf is cut into 8 m docks that step more often and further (a tighter arc).
    """
    wharves = []
    for fit, chunk, spread, step in ((False, 3, 2.6, 2.2), (True, 3, 2.6, 2.2), (True, 2, 2.6, 2.2),
                                     (True, 2, 3.6, 3.2)):
        for _, fr, z0, _, xs in P.frontage(shore, anchor, wharf_len, 130, 9.0, fit=fit):
            wharf = Wharf.fit(fr, z0, xs, chunk=chunk, spread=spread, step=step, smooth=P.smooth)
            if wharf:
                wharf.curved = fit
                wharves.append(wharf)
            if len(wharves) >= want:
                break
        if wharves:
            break
    return wharves


def plan_marina(P, name, site, rng_seed, fingers=3):
    shore = P.shore(site, 170)
    spacing = 13.5
    wharf_len = 8 + (fingers - 1) * spacing + 17
    wharves = wharf_options(P, shore, site['shore'], wharf_len)
    best = None
    for attempt in range(len(wharves) + 1):
        if attempt < len(wharves):
            wharf = wharves[attempt]
        elif best is None:
            return None
        else:
            wharf = best[1]
        fr, z0 = wharf.fr, wharf.z0
        rng = random.Random(rng_seed)
        mark = P.mark()
        plan = P.new_plan(name, 'marina', site['shore'])
        plan.site = site
        if P.add_wharf(plan, wharf):
            for k in range(fingers):
                z = z0 + 4 + k * spacing
                last = k == fingers - 1       # the landing below takes this finger's berth
                P.pier(plan, fr, z, wharf.x(z), {-1: pick_boats(rng, 2, SAIL_POOL),
                                                  1: pick_boats(rng, 1 if last else 2, MOTOR_POOL)})
            P.landing(plan, fr, z0, wharf.length, wharf.x,
                      {1: [('WORKBOAT', 'visit')], -1: [('CRUISER', 'visit')]})
        count = len(plan.berths) + (len(plan.docks) - len(wharf.segments)
                                    if P.berths_left(plan) <= 0 else 0)
        if attempt == len(wharves) and count:
            build_marina_land(P, plan, shore, wharf, rng)
            plan.notes['wharf'] = wharf.describe()
            plan.notes['shore'] = shore
            P.plans.append(plan)
            return plan
        P.rollback(mark)
        if best is None or count > best[0]:
            best = (count, wharf)
    return None


def build_marina_land(P, plan, shore, wharf, rng):
    """Service building behind the wharf and a lane to it."""
    fr, z0 = wharf.fr, wharf.z0
    zc = z0 + wharf.length / 2
    back = wharf.x(zc) + DECK_HALF
    for ahead in (10.5, 14.5, 18.5, 24.5):
        for dz in (0, 6, -6, 12, -12):
            w, d = 14.0, 9.0
            rect = make_rect(*fr.world(back + ahead + w / 2, zc + dz), w, d, fr.angle)
            if P.dry(rect, 0.9, 3.0, 1.0) and P.free(rect, 3.0) and P.relief(rect, 3.0)[0] <= HOUSE_RELIEF:
                house = dict(x=rect[0], z=rect[1], width=w, depth=d, angle=fr.angle,
                             colour=(228, 224, 205), rect=rect, plinth=P.relief(rect, 3.0)[0])
                plan.houses.append(house)
                P.obstacles.append((rect, 'house'))
                P.footways(plan, shore, [fr.world(back + 1.2, zc + dz)])
                return house
    return None


def plan_fishing(P, name, site, rng_seed):
    shore = P.shore(site, 170)
    wharf_len = 3 * 12.2 + 13 + 3
    wharves = wharf_options(P, shore, site['shore'], wharf_len)
    best = None
    for attempt in range(len(wharves) + 1):
        if attempt < len(wharves):
            wharf = wharves[attempt]
        elif best is None:
            return None
        else:
            wharf = best[1]
        fr, z0 = wharf.fr, wharf.z0
        rng = random.Random(rng_seed)
        mark = P.mark()
        plan = P.new_plan(name, 'fishing', site['shore'])
        plan.site = site
        if P.add_wharf(plan, wharf):
            zp = z0 + 6.5
            P.pier(plan, fr, zp, wharf.x(zp), {-1: ['WORKBOAT', 'WORKBOAT'], 1: ['WORKBOAT', 'CRUISER']})
            P.wharf_berths(plan, wharf, z0 + 13.5, ['WORKBOAT'])
            P.landing(plan, fr, z0, wharf.length, wharf.x,
                      {1: [('WORKBOAT', 'visit')], -1: [('WORKBOAT', 'visit')]})
        count = len(plan.berths) + (len(plan.docks) - len(wharf.segments)
                                    if P.berths_left(plan) <= 0 else 0)
        if attempt == len(wharves) and count:
            build_fishing_land(P, plan, shore, wharf, rng)
            plan.notes['wharf'] = wharf.describe()
            plan.notes['shore'] = shore
            P.plans.append(plan)
            return plan
        P.rollback(mark)
        if best is None or count > best[0]:
            best = (count, wharf)
    return None


def build_fishing_land(P, plan, shore, wharf, rng):
    """Hardstand, a fish hall and net loft behind the wharf, a derrick and stacked crates."""
    fr, z0, wharf_len = wharf.fr, wharf.z0, wharf.length
    back = max(x for _, _, x in wharf.segments) + DECK_HALF
    depth = 8.0
    hard = make_rect(*fr.world(back + depth / 2, z0 + wharf_len / 2), depth, wharf_len, fr.angle)
    top = DECK + 0.02
    if P.dry(hard, 0.3, 3.0, 0.0):
        top = max(top, P.relief(hard, 3.0)[2] + 0.05)
        plan.platforms.append(dict(rect=hard, angle=fr.angle, colour=(138, 138, 132), top=top))
        P.obstacles.append((hard, 'platform'))
    for length, width, z_off, colour in ((24.0, 14.0, wharf_len * 0.30, GREY_BUILDINGS[0]),
                                          (14.0, 10.0, wharf_len * 0.74, GREY_BUILDINGS[3])):
        for gap in (0.0, 4.0, 8.0):
            rect = make_rect(*fr.world(back + depth + gap + length / 2, z0 + z_off), length, width, fr.angle)
            spread, _, high = P.relief(rect)
            if P.dry(rect, 0.3, 2.5, 0.2) and spread <= 2.6 and P.free(rect, 1.2):
                base = max(DECK + 0.02, high + 0.05)
                shed = dict(x=rect[0], z=rect[1], length=length, width=width, angle=fr.angle,
                            colour=colour, open_bay=False, rect=rect, base=base,
                            roof=GREY_ROOF, hall=True)
                plan.sheds.append(shed)
                P.obstacles.append((rect, 'shed'))
                break
    # Derrick and net racks: the recipe is about 30 m by 40 m.
    for ahead in (back + depth + 24, back + depth + 30):
        rect = make_rect(*fr.world(ahead, z0 + wharf_len * 0.5), 22.0, 34.0, fr.angle)
        if P.dry(rect, 0.3, 3.0, 0.0) and P.free(rect, 0.5) and P.relief(rect, 3.0)[0] <= 3.0:
            plan.props.append(dict(kind='workshop', pos=(rect[0], rect[1]), angle=fr.angle))
            P.obstacles.append((rect, 'prop'))
            break
    colours = [(196, 118, 52), (70, 104, 122), (150, 150, 140), (186, 168, 96)]
    for k in range(18):
        z = z0 + 3 + (k * 3.1) % (wharf_len - 6)
        x = back + 1.2 + (k % 3) * 1.6
        plan.props.append(dict(kind='crates', pos=fr.world(x, z), angle=fr.angle, y=top,
                               count=1 + (k % 3), colour=colours[k % 4]))
    P.footways(plan, shore, [fr.world(back + 4.0, z0 + wharf_len / 2)])


def plan_group(P, name, site, rng, count=5):
    plan = P.new_plan(name, 'boathouse', site['shore'])
    plan.site = site
    shore = P.shore(site, 120)
    row = P.row(plan, shore, site['shore'], count, SHED_MIXED, rng, 90)
    if row is None and count > 3:
        row = P.row(plan, shore, site['shore'], 3, SHED_MIXED, rng, 90)
    if row is None:
        # a gently curved shore: follow the arc's chord
        row = P.row(plan, shore, site['shore'], count, SHED_MIXED, rng, 90, fit=True)
    if row is None and count > 3:
        row = P.row(plan, shore, site['shore'], 3, SHED_MIXED, rng, 90, fit=True)
    if row is None:
        return None
    fr, x_w = row['frame'], row['x_w']
    boat = [rng.choice(['SKIFF', 'RUNABOUT'])]            # drawn always: the stream stays stable
    if P.berths_left(plan) > 0:
        P.pier(plan, fr, row['z0'] + row['wharf_len'] * 0.5, x_w, {-1: boat})
    P.plans.append(plan)
    return plan


def select_sites(world):
    """Role sites as dicts with simulation shore/approach positions, spawn village first."""
    out = {}
    for role, lst in world.atlas_sites.items():
        entries = []
        for rank, s in enumerate(lst):
            ax, ay = s['approach'] % world.S, s['approach'] // world.S
            if not world.in_crop(ax, ay) or s['approach'] not in world.reachable:
                continue
            entries.append(dict(role=role, rank=rank, score=s['score'], approach=world.to_sim(ax, ay),
                                shore=world.to_sim(s['x'], s['y']),
                                failing=s['approach'] in getattr(world, 'failing_sites', ())))
        out[role] = entries
    return out


SPAWN_HOUSES = 56           # beyond the pilot: the spawn village, which the 3,072-part scene holds (G3b)
MIN_VILLAGE_HOUSES = 24     # a village that cannot hold this many houses on its coast is dropped
SITE_GAP_M = {'village': 500, 'marina': 400, 'fishing': 500, 'boathouse': 250}
# G0 capacity targets (docs/PROCEDURAL_WORLD_PLAN.md): 2-4 villages, 3-6 marinas, 1-2 fishing
# harbours, 15+ boathouse groups. The planner aims at these quotas and reports what it reaches.
QUOTA = {'village': 3, 'marina': 4, 'fishing': 2, 'boathouse': 15}
LEGACY = {'village': 1, 'marina': 1, 'fishing': 1}


def plan(world, names, group_count=5, routes=None, exclude=(), quota=None, limits=None):
    """Dress the world with the role mix the coast can hold.

    The spawn place is dressed first, then (as in the G1b pilot) one marina, one fishing harbour
    and `group_count` boathouse groups, so those keep their layout; further villages, marinas,
    fishing harbours and groups follow up to the quota. `routes` are coarse (points, hull)
    polylines in simulation X/Z that no dock may squeeze; `exclude` holds (role, rank) pairs
    that failed a check on the finished mesh. `limits` caps the berths per role and for the spawn
    place, so that a world with more sites than hulls shares them (None: the pilot's allocation).
    """
    quota = dict(QUOTA, **(quota or {}))
    P = Planner(world, world.seed)
    P.routes = RouteIndex(routes or [])
    P.exclude = set(exclude)
    P.limits = dict(limits or {})
    P.smooth = limits is not None            # turned docks on bent coasts (the pilot keeps its steps)
    P.tried = set()
    sites = select_sites(world)
    if limits is not None:
        # G3b: sites whose coarse leg failed come last (stable, so rank order is otherwise kept);
        # the pilot seed keeps its sites and its known narrow gap.
        sites = {role: sorted(entries, key=lambda e: e['failing']) for role, entries in sites.items()}
    P.reserved.append(make_rect(0, -122, 76, 270, 0))
    for role in sites:
        for e in sites[role]:
            P.reserved.append(make_rect(e['approach'][0], e['approach'][1], 52, 52, 0))
    # The spawn is a village or marina approach at the origin: keep its disc and run free of docks.
    P.obstacles.append((make_rect(0, 0, 60, 60, 0), 'keepout'))
    P.obstacles.append((make_rect(0, -60, 40, 160, 0), 'keepout'))
    spawn_role = next(r for r in ('village', 'marina') for e in sites[r] if math.dist(e['approach'], (0, 0)) < 1)
    spawn = next(e for e in sites[spawn_role] if math.dist(e['approach'], (0, 0)) < 1)
    rng = random.Random(world.seed * 31 + 7)
    made = {role: [] for role in sites}

    def name_for(role):
        return names[role][len(made[role]) % len(names[role])]

    def try_site(role, e, build, checked=True):
        mark = P.mark()
        plan = build(name_for(role))
        reason = None
        if plan is None:
            reason = 'no_fit'
        elif checked:
            block = P.routes.blocked(plan.docks)
            if block:
                reason, detail = 'blocks_passage', block
            elif role == 'village' and len(plan.houses) < MIN_VILLAGE_HOUSES:
                reason = 'too_few_parcels'
        if reason:
            P.rollback(mark)
            P.dropped.append(dict(role=role, rank=e['rank'], shore=[round(v, 1) for v in e['shore']],
                                  reason=reason, **({'at': detail} if reason == 'blocks_passage' else {})))
            return None
        return plan

    def far(role, e):
        return all(math.dist(e['shore'], p.centre) >= (SITE_GAP_M[role] if p.role == role else 120)
                   for p in P.plans)

    builders = {
        'village': lambda e: (lambda n: plan_village(P, n, e, rng, houses=48 if made['village'] == [] else 40,
                                                     rows=(6, 5) if made['village'] == [] else (4, 3))),
        'marina': lambda e: (lambda n: plan_marina(P, n, e, world.seed + 11 + 7 * len(made['marina']))),
        'fishing': lambda e: (lambda n: plan_fishing(P, n, e, world.seed + 23 + 7 * len(made['fishing']))),
    }

    def fill(role, count):
        for e in sites[role]:
            if len(made[role]) >= count:
                break
            if (role, e['rank']) in P.exclude or (role, e['rank']) in P.tried or e is spawn \
                    or not far(role, e):
                continue
            P.tried.add((role, e['rank']))
            plan = try_site(role, e, builders[role](e))
            if plan is not None:
                if role == 'village':
                    P.plans.append(plan)
                made[role].append(plan)
                plan.site = e

    # 1. the spawn place (never dropped: the player starts there)
    if spawn_role == 'village':
        village = plan_village(P, names['village'][0], spawn, rng,
                               houses=48 if limits is None else SPAWN_HOUSES)
        P.plans.append(village)
    else:
        village = plan_marina(P, names['marina'][0], spawn, world.seed + 11)
        if village is None:
            raise AssertionError('the spawn marina has no wharf')
    made[spawn_role].append(village)
    spawn_block = P.routes.blocked(village.docks)
    P.spawn = dict(role=spawn_role, rank=spawn['rank'], blocks=spawn_block)
    # 2. the pilot's marina, fishing harbour and groups, then the rest of the mix
    for role in ('marina', 'fishing'):
        fill(role, LEGACY[role])
    picked = [dict(shore=p.centre) for p in P.plans]
    groups = []
    for e in sorted(sites['boathouse'], key=lambda e: (e['failing'] and limits is not None, -e['score'])):
        if len(groups) >= group_count:
            break
        if (('boathouse', e['rank']) in P.exclude or any(math.dist(e['shore'], o['shore']) < 600 for o in groups)
                or any(math.dist(e['shore'], o['shore']) < 300 for o in picked)):
            continue
        groups.append(e)
    legacy_names = names['boathouse']
    spare = [n for k, n in enumerate(legacy_names) if k >= 2 or k not in (g['rank'] for g in groups)]
    used = set()
    for n, e in enumerate(groups):
        name = legacy_names[e['rank']] if e['rank'] < 2 else spare.pop(0)
        used.add(name)
        plan = try_site('boathouse', e, lambda _n, e=e, name=name, n=n: plan_group(
            P, name, e, random.Random(world.seed * 13 + n)))
        if plan is not None:
            plan.site = e
            made['boathouse'].append(plan)
    P.legacy_count = len(P.plans)        # plans past this are G3 extras, the first to go under a budget
    # 3. the remaining quota
    for role in ('village', 'marina', 'fishing'):
        fill(role, quota[role])
    free_names = [n for n in legacy_names if n not in used]
    serial = len(groups)
    done = {id(e) for e in groups}
    for e in sorted(sites['boathouse'], key=lambda e: (e['failing'] and limits is not None, -e['score'])):
        if len(made['boathouse']) >= quota['boathouse']:
            break
        if id(e) in done or ('boathouse', e['rank']) in P.exclude or not free_names:
            continue
        if any(math.dist(e['shore'], p.centre) < SITE_GAP_M['boathouse'] for p in P.plans):
            continue
        name = free_names.pop(0)
        serial += 1
        plan = try_site('boathouse', e, lambda _n, e=e, name=name, serial=serial: plan_group(
            P, name, e, random.Random(world.seed * 13 + serial)))
        if plan is not None:
            plan.site = e
            made['boathouse'].append(plan)
    P.sites = made
    P.quota = quota
    return P
