"""Voyages for the coast-atlas pilot bake (G1b-3): hull-clear paths, services and gulls.

Plans the three journeys on the emitted mesh (`AtlasWorld.shore_distance`, `body_at`, the berth
hulls) and describes them in the shared data the native code already consumes: independent open
`BoatRoutePath`s (lines and circular arcs, at most BOAT_ROUTE_PATH_PIECES), `BoatSceneVessel`s and
`BoatSceneService`s (resident/visitor over a berth). Each service repeats (`runs`, `repeat_ticks`,
the native-only extension of boat_service) so the timetable is bounded data, not a loop in code.

Conventions: simulation X/Z metres; a pose is (x, z, heading) with the path heading atan2(dx, -dz),
so the forward vector is (sin h, -cos h) and the right vector (cos h, sin h). A path craft moves
forward only: it leaves a berth bow first and returns bow first, so docking is a sweeping arc in
from the open side (no reversing).
"""
import heapq
import math

import archipelago_settlements as settle

TICKS = 120
LEAD_MIN = 8.0   # straight metres the docking arcs keep clear before/after
LEADS = (110.0, 80.0, 55.0, 36.0, 22.0, 14.0, 8.0)                     # straight metres kept clear before and after a docking arc
PIECES = 72                    # BOAT_ROUTE_PATH_PIECES
ROUTE_CLEAR = 22.0             # centreline distance to shore on open legs (hull radius 10 + 12)
STEP = 16                      # routing lattice, metres
DOCK_SPEED = 2.2               # metres per second on the dock arcs and lines
SPEEDS = {'ferry': 10.0, 'fishing': 4.6, 'leisure': 7.0}
TURN_R = [60, 40, 28, 20, 14, 10, 7]  # fillet radii tried in turn


def wrap(a):
    return math.atan2(math.sin(a), math.cos(a))


def fwd(h):
    return (math.sin(h), -math.cos(h))


def right(h):
    return (math.cos(h), math.sin(h))


class Piece:
    """A line or an arc with the geometry the native pieces need (before ticks are chosen)."""

    def __init__(self, kind, p0, p1, h0, h1, centre=None, radius=0.0, a0=0.0, sweep=0.0,
                 speed=None, dwell=0.0):
        self.kind, self.p0, self.p1, self.h0, self.h1 = kind, p0, p1, h0, h1
        self.centre, self.radius, self.a0, self.sweep = centre, radius, a0, sweep
        self.speed, self.dwell = speed, dwell

    @property
    def length(self):
        if self.kind == 'L':
            return math.dist(self.p0, self.p1)
        return self.radius * abs(self.sweep)

    def at(self, u):
        """Position at fraction U of the length (geometry only)."""
        if self.kind == 'L':
            return (self.p0[0] + (self.p1[0] - self.p0[0]) * u, self.p0[1] + (self.p1[1] - self.p0[1]) * u)
        a = self.a0 + self.sweep * u
        return (self.centre[0] + self.radius * math.cos(a), self.centre[1] + self.radius * math.sin(a))

    def heading_at(self, u):
        if self.kind == 'L':
            return self.h0
        return wrap(self.h0 + self.sweep * u)


def line_piece(p0, p1, speed):
    h = math.atan2(p1[0] - p0[0], -(p1[1] - p0[1]))
    return Piece('L', p0, p1, h, h, speed=speed)


def arc_start(pos, h0, radius, dh, speed):
    """Arc from POS heading H0 turning by DH (signed, heading increases to the right)."""
    s = 1 if dh > 0 else -1
    a0 = math.atan2(-s * math.sin(h0), -s * math.cos(h0))
    centre = (pos[0] - radius * math.cos(a0), pos[1] - radius * math.sin(a0))
    a1 = a0 + dh
    end = (centre[0] + radius * math.cos(a1), centre[1] + radius * math.sin(a1))
    return Piece('A', pos, end, h0, wrap(h0 + dh), centre, radius, a0, dh, speed=speed)


def arc_end(pos, h1, radius, dh, speed):
    """Arc ending at POS heading H1 after turning by DH."""
    s = 1 if dh > 0 else -1
    a1 = math.atan2(-s * math.sin(h1), -s * math.cos(h1))
    centre = (pos[0] - radius * math.cos(a1), pos[1] - radius * math.sin(a1))
    a0 = a1 - dh
    start = (centre[0] + radius * math.cos(a0), centre[1] + radius * math.sin(a0))
    return Piece('A', start, pos, wrap(h1 - dh), h1, centre, radius, a0, dh, speed=speed)


class Router:
    """Routing on a clearance grid: metres from each spawn-water cell to the nearest shore, built
    once (shore segments stamped into CELL-metre cells, flood fill for the water, chamfer
    distances). `clear` is a table lookup; the exact hull sweeps verify finished paths."""
    CELL = 8.0

    def __init__(self, world, hulls, origin=(0.0, 0.0)):
        self.w = world
        self.hulls = hulls
        self.origin = origin     # a point of the water body the router floods from
        b = world.bounds
        self.x0, self.z0 = b[0], b[1]
        self.nx = int((b[2] - b[0]) / self.CELL) + 1
        self.nz = int((b[3] - b[1]) / self.CELL) + 1
        self.exact = {}
        self.lattice = {}
        self.build_grid()

    def build_grid(self):
        nx, nz, C = self.nx, self.nz, self.CELL
        wall = bytearray(nx * nz)
        for segs in self.w.shore_segments().values():
            for p, q in segs:
                n = max(1, int(math.dist(p, q) / 2.0))
                for i in range(n + 1):
                    x = p[0] + (q[0] - p[0]) * i / n
                    z = p[1] + (q[1] - p[1]) * i / n
                    ix, iz = int((x - self.x0) / C), int((z - self.z0) / C)
                    if 0 <= ix < nx and 0 <= iz < nz:
                        wall[iz * nx + ix] = 1
        sx, sz = int((self.origin[0] - self.x0) / C), int((self.origin[1] - self.z0) / C)
        water = bytearray(nx * nz)
        stack = [sz * nx + sx]
        water[stack[0]] = 1
        while stack:
            c = stack.pop()
            ix, iz = c % nx, c // nx
            for n in ((c - 1) if ix else -1, (c + 1) if ix < nx - 1 else -1,
                      (c - nx) if iz else -1, (c + nx) if iz < nz - 1 else -1):
                if n >= 0 and not water[n] and not wall[n]:
                    water[n] = 1
                    stack.append(n)
        INF = 1e9
        d = [0.0 if (wall[i] or not water[i]) else INF for i in range(nx * nz)]
        a, dg = C, C * 1.4142
        for iz in range(nz):
            row = iz * nx
            for ix in range(nx):
                i = row + ix
                v = d[i]
                if v == 0.0:
                    continue
                if ix and d[i - 1] + a < v:
                    v = d[i - 1] + a
                if iz:
                    if d[i - nx] + a < v:
                        v = d[i - nx] + a
                    if ix and d[i - nx - 1] + dg < v:
                        v = d[i - nx - 1] + dg
                    if ix < nx - 1 and d[i - nx + 1] + dg < v:
                        v = d[i - nx + 1] + dg
                d[i] = v
        for iz in range(nz - 1, -1, -1):
            row = iz * nx
            for ix in range(nx - 1, -1, -1):
                i = row + ix
                v = d[i]
                if v == 0.0:
                    continue
                if ix < nx - 1 and d[i + 1] + a < v:
                    v = d[i + 1] + a
                if iz < nz - 1:
                    if d[i + nx] + a < v:
                        v = d[i + nx] + a
                    if ix < nx - 1 and d[i + nx + 1] + dg < v:
                        v = d[i + nx + 1] + dg
                    if ix and d[i + nx - 1] + dg < v:
                        v = d[i + nx - 1] + dg
                d[i] = v
        # Cell centres sit up to half a diagonal from the shore line: report conservatively.
        self.grid = [(-1.0 if not water[i] else max(0.0, d[i] - 4.0)) for i in range(nx * nz)]

    def clear(self, x, z):
        """Metres to the shore (60 at most), -1 on land. The grid decides far from shore; within
        FAR metres of it the exact shore distance is used (memoised on a 1 m lattice, 0.7 m
        conservative)."""
        ix, iz = int((x - self.x0) / self.CELL), int((z - self.z0) / self.CELL)
        if not (0 <= ix < self.nx and 0 <= iz < self.nz):
            return -1.0
        g = self.grid[iz * self.nx + ix]
        if g < 0:
            return -1.0
        if g > 48.0:
            return min(g - 11.0, 60.0)
        key = (round(x), round(z))
        v = self.exact.get(key)
        if v is None:
            v = self.exact[key] = (self.w.shore_distance(key[0], key[1], 60)
                                   if self.w.body_at(key[0], key[1]) >= 0 else -1.0)
        return v - 0.7 if v >= 0 else -1.0

    def segment_ok(self, p, q, thr, step=6.0):
        n = max(1, int(math.dist(p, q) / step))
        return all(self.clear(p[0] + (q[0] - p[0]) * i / n, p[1] + (q[1] - p[1]) * i / n) >= thr
                   for i in range(n + 1))

    def astar(self, start, goal, thr=ROUTE_CLEAR, relax=130.0, blocked=(), relax_start=None,
              relax_goal=None):
        """Cell path from START to GOAL through water of centreline clearance THR; a point within
        RELAX metres of either end accepts a smaller clearance (the harbour apron). RELAX_START and
        RELAX_GOAL override it per end (0: that end has no apron)."""
        rs = relax if relax_start is None else relax_start
        rg = relax if relax_goal is None else relax_goal
        b = self.w.bounds
        x0, z0 = b[0] + 40, b[1] + 40

        nxl, nzl = int((b[2] - b[0] - 80) / STEP) + 1, int((b[3] - b[1] - 80) / STEP) + 1
        base = self.lattice.get(thr)
        if base is None:
            base = self.lattice[thr] = bytearray(
                1 if self.clear(x0 + i * STEP, z0 + j * STEP) >= thr else 0
                for j in range(nzl) for i in range(nxl))

        stamped = set()
        for q in blocked:
            ci, cj = round((q[0] - x0) / STEP), round((q[1] - z0) / STEP)
            for di in range(-2, 3):
                for dj in range(-2, 3):
                    if math.hypot(di, dj) * STEP < 24:
                        stamped.add((ci + di, cj + dj))

        def ok(i, j):
            if not (0 <= i < nxl and 0 <= j < nzl):
                return False
            x, z = x0 + i * STEP, z0 + j * STEP
            if (i, j) in stamped:
                return False
            if base[j * nxl + i]:
                return True
            if abs(x - start[0]) > rs and abs(x - goal[0]) > rg:
                return False
            near = math.dist((x, z), start) < rs or math.dist((x, z), goal) < rg
            return near and self.clear(x, z) >= 4.0

        def cell(p):
            return (round((p[0] - x0) / STEP), round((p[1] - z0) / STEP))

        def snap(p):
            c = cell(p)
            for r in range(0, 6):
                for dx in range(-r, r + 1):
                    for dz in range(-r, r + 1):
                        if max(abs(dx), abs(dz)) == r and ok(c[0] + dx, c[1] + dz):
                            return (c[0] + dx, c[1] + dz)
            raise RuntimeError(f'route end not clear {p}')

        s, g = snap(start), snap(goal)
        weight = 1.35
        openq = [(0, s)]
        best = {s: 0.0}
        came = {}
        moves = [(1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)]
        while openq:
            _, c = heapq.heappop(openq)
            if c == g:
                path = [c]
                while c in came:
                    c = came[c]
                    path.append(c)
                path.reverse()
                return [(x0 + i * STEP, z0 + j * STEP) for i, j in path]
            for dx, dz in moves:
                n = (c[0] + dx, c[1] + dz)
                if not ok(*n):
                    continue
                if dx and dz and not (ok(c[0] + dx, c[1]) and ok(c[0], c[1] + dz)):
                    continue
                cost = best[c] + (1.4142 if dx and dz else 1.0)
                if cost < best.get(n, 1e18):
                    best[n] = cost
                    came[n] = c
                    heapq.heappush(openq, (cost + weight * math.hypot(g[0] - n[0], g[1] - n[1]), n))
        raise RuntimeError(f'no route {start} -> {goal} at clearance {thr}')

    def simplify(self, pts, thr, reach=90):
        out = [pts[0]]
        i = 0
        while i < len(pts) - 1:
            j = min(len(pts) - 1, i + reach)
            while j > i + 1 and not self.segment_ok(pts[i], pts[j], thr):
                j -= 1
            out.append(pts[j])
            i = j
        # Merge vertices that are (nearly) on one line.
        merged = [out[0]]
        for k in range(1, len(out) - 1):
            a, b, c = merged[-1], out[k], out[k + 1]
            h0 = math.atan2(b[0] - a[0], -(b[1] - a[1]))
            h1 = math.atan2(c[0] - b[0], -(c[1] - b[1]))
            if abs(wrap(h1 - h0)) > 0.02:
                merged.append(b)
        merged.append(out[-1])
        return merged


def fillet(points, speed, radii=TURN_R):
    """Lines and arcs through POINTS; interior vertices are rounded with the largest radius that
    fits. The first and last segments keep their direction exactly."""
    n = len(points)
    cuts = []   # per interior vertex: the arc piece, or None when the vertex is straight
    used = 0.0  # tangent length the previous corner took from the shared segment
    for k in range(1, n - 1):
        p, c, q = points[k - 1], points[k], points[k + 1]
        h0 = math.atan2(c[0] - p[0], -(c[1] - p[1]))
        h1 = math.atan2(q[0] - c[0], -(q[1] - c[1]))
        dh = wrap(h1 - h0)
        if abs(dh) < 1e-4:
            cuts.append(None)
            used = 0.0
            continue
        room_in = math.dist(p, c) * (0.98 if k == 1 else 1.0) - used
        room_out = math.dist(c, q) * (0.98 if k == n - 2 else 0.5)
        piece = None
        for r in radii:
            t = r * math.tan(abs(dh) / 2)
            if t <= min(room_in, room_out):
                start = (c[0] - t * fwd(h0)[0], c[1] - t * fwd(h0)[1])
                piece = arc_start(start, h0, r, dh, speed)
                used = t
                break
        if piece is None:
            raise RuntimeError(f'corner {k}/{n} dh={math.degrees(dh):.0f} room {room_in:.0f}/{room_out:.0f}')
        cuts.append(piece)
    pieces = []
    cur = points[0]
    for k in range(1, n):
        arc = cuts[k - 1] if k < n - 1 else None
        end = arc.p0 if arc else points[k]
        if math.dist(cur, end) > 1e-6:
            pieces.append(line_piece(cur, end, speed))
        if arc:
            pieces.append(arc)
            cur = arc.p1
        else:
            cur = end
    return pieces


def sample_pieces(pieces, step=3.0):
    for p in pieces:
        n = max(1, int(p.length / step))
        for i in range(n + 1):
            yield p.at(i / n), p.heading_at(i / n)


def to_ticks(pieces, dwell_pieces=()):
    """Durations (ticks) and dwell ticks per piece from piece speeds; returns total ticks."""
    total = 0
    for p in pieces:
        p.ticks = max(1, round(p.length / p.speed * TICKS))
        p.dwell_ticks = round(p.dwell * TICKS)
        total += p.ticks + p.dwell_ticks
    return total


# --- hull sweeps ---------------------------------------------------------------------------
class Harbour:
    """Berth poses, static hulls and the checks a docking sweep has to pass."""

    def __init__(self, world, router, berths):
        self.w, self.r = world, router
        self.berths = {b['id']: b for b in berths}
        self.rects = {}
        for b in berths:
            self.rects[b['id']] = self.rect(b['x'], b['z'], b['heading'], b['recipe'])
        self.memo = {}
        self.dock_cache = {}
        self.centres = {b['id']: (b['x'], b['z']) for b in berths}

    @staticmethod
    def rect(x, z, h, recipe, pad=0.0):
        length, beam = settle.BOATS[recipe]
        d = fwd(h)
        return settle.make_rect(x, z, length + pad, beam + pad, math.atan2(d[1], d[0]))

    def point_ok(self, x, z):
        key = (round(x * 2), round(z * 2))
        v = self.memo.get(key)
        if v is None:
            v = self.memo[key] = (self.w.shore_distance(x, z, 8) >= 0.3 and self.w.body_at(x, z) >= 0)
        return v

    def hull_ok(self, x, z, h, recipe, ignore=()):
        length, beam = settle.BOATS[recipe]
        reach = math.hypot(length / 2, beam / 2) + 1.0
        # The grid underestimates clearance, so a clear grid cell proves the hull is off the shore.
        if self.r.clear(x, z) < reach + 5.0:
            r = self.rect(x, z, h, recipe)
            if not all(self.point_ok(*q) for q in settle.rect_points(r, 1.5)):
                return False
        else:
            r = None
        for k, o in self.rects.items():
            if k in ignore:
                continue
            c = self.centres[k]
            if abs(c[0] - x) > 45 or abs(c[1] - z) > 45:
                continue
            if r is None:
                r = self.rect(x, z, h, recipe)
            if settle.rect_overlap(r, o, 0.1):
                return False
        return True

    def sweep_ok(self, pieces, recipe, ignore):
        for pos, h in sample_pieces(pieces, 2.0):
            if not self.hull_ok(pos[0], pos[1], h, recipe, ignore):
                return False
        return True

    def free_sides(self, b):
        """Sides (+1 right, -1 left) with room for the hull one hull-beam away, best first."""
        h = b['heading']
        out = []
        for s in (1, -1):
            rr = right(h)
            x, z = b['x'] + s * 8 * rr[0], b['z'] + s * 8 * rr[1]
            if self.w.body_at(x, z) >= 0:
                out.append((self.w.shore_distance(x, z, 60), s))
        return [s for _, s in sorted(out, reverse=True)]

    def dock_options(self, b, recipe, ignore):
        """Every valid (leave, return) piece list for berth B: each side and radius that sweeps."""
        key = (b['id'], recipe, tuple(sorted(ignore)))
        if key in self.dock_cache:
            return self.dock_cache[key]
        h = b['heading']
        pos = (b['x'], b['z'])
        d = fwd(h)
        outs, ins = [], []
        for run in (28, 20):      # straight out along the berth axis (a path cannot back in)
            ahead = (pos[0] + run * d[0], pos[1] + run * d[1])
            out_line = line_piece(pos, ahead, DOCK_SPEED)
            if self.sweep_ok([out_line], recipe, ignore):
                outs.append([out_line])
        for s in (1, -1):
            if self.w.body_at(pos[0] + s * 8 * right(h)[0], pos[1] + s * 8 * right(h)[1]) < 0:
                continue
            for radius in (24, 18, 30, 12):
                for phi in (28, 36, 22, 45, 60, 80, 100, 120, 140):
                    dh = s * math.radians(phi)
                    line0 = line_piece(pos, (pos[0] + 8 * d[0], pos[1] + 8 * d[1]), DOCK_SPEED)
                    arc0 = arc_start(line0.p1, h, radius, dh, DOCK_SPEED)
                    tail = (pos[0] - 8 * d[0], pos[1] - 8 * d[1])
                    arc1 = arc_end(tail, h, radius, dh, DOCK_SPEED)
                    line1 = line_piece(tail, pos, DOCK_SPEED)
                    lead_out = line_piece(arc0.p1, (arc0.p1[0] + LEAD_MIN * fwd(arc0.h1)[0],
                                                    arc0.p1[1] + LEAD_MIN * fwd(arc0.h1)[1]), DOCK_SPEED)
                    lead_in = line_piece((arc1.p0[0] - LEAD_MIN * fwd(arc1.h0)[0],
                                          arc1.p0[1] - LEAD_MIN * fwd(arc1.h0)[1]), arc1.p0, DOCK_SPEED)
                    if self.sweep_ok([line0, arc0, lead_out], recipe, ignore):
                        outs.append([line0, arc0])
                    if self.sweep_ok([lead_in, arc1, line1], recipe, ignore):
                        ins.append([arc1, line1])
        if not outs or not ins:
            raise RuntimeError(f'berth {b["id"]} has no docking sweep')
        self.dock_cache[key] = (outs, ins)
        return outs, ins

    def dock_pieces(self, b, recipe, ignore, toward=None, away=None):
        """(leave, return) pieces; TOWARD/AWAY (points) pick the options that face them best."""
        outs, ins = self.dock_options(b, recipe, ignore)
        if toward:
            outs.sort(key=lambda p: abs(wrap(p[-1].h1 - heading_to(toward, p[-1].p1))))
        if away:   # arrival comes in from AWAY: its first heading should point from there
            ins.sort(key=lambda p: abs(wrap(p[0].h0 - heading_to(p[0].p0, away))))
        return outs[0], ins[0]

    def dock_ranked(self, b, recipe, ignore, toward=None, away=None, keep=4):
        """The KEEP best leave options and KEEP best return options, best first."""
        outs, ins = self.dock_options(b, recipe, ignore)
        if toward:
            outs.sort(key=lambda p: abs(wrap(p[-1].h1 - heading_to(toward, p[-1].p1))))
        if away:
            ins.sort(key=lambda p: abs(wrap(p[0].h0 - heading_to(p[0].p0, away))))
        return outs[:keep], ins[:keep]


def near_ends(pieces, p0, p1, reach=240.0):
    """The pieces that start or end within REACH metres of P0 or P1 (the hull-critical aprons)."""
    return [p for p in pieces
            if min(math.dist(p.p0, p0), math.dist(p.p1, p0), math.dist(p.p0, p1),
                   math.dist(p.p1, p1)) < reach]


def join(harbour, router, start_piece_end, end_piece_start, thr=ROUTE_CLEAR, hull=None,
         aprons=(True, True)):
    """Pieces from the end of a departure to the start of an arrival through open water.

    START_PIECE_END / END_PIECE_START are (position, heading) of the departure arc's end and the
    arrival arc's start; the route leaves and arrives along those headings, on a straight lead
    of LEADS metres (longest first) that must keep the HULL (recipe, ignore) clear."""
    (p0, h0), (p1, h1) = start_piece_end, end_piece_start
    best = None
    last_error = None
    errors = []
    for lead in LEADS:
        a = (p0[0] + lead * fwd(h0)[0], p0[1] + lead * fwd(h0)[1])
        g = (p1[0] - lead * fwd(h1)[0], p1[1] - lead * fwd(h1)[1])
        blocked = []
        cells = None
        for _ in range(3):
            try:
                raw = router.astar(a, g, thr, blocked=blocked)
            except RuntimeError as e:
                last_error = (lead, 'astar', str(e)); errors.append((lead, 'astar'))
                break
            cells = [a] + [c for c in raw[1:-1] if math.dist(c, a) > 24 and math.dist(c, g) > 24] + [g]
            # The first and last segments must agree with the lead headings; block a cell that
            # makes the path arrive or leave against them and route again.
            bad = None
            if len(cells) > 2:
                if abs(wrap(heading_to(cells[1], a) - h0)) > 1.05:
                    bad = cells[1]
                elif abs(wrap(heading_to(g, cells[-2]) - h1)) > 1.05:
                    bad = cells[-2]
            if bad is None:
                break
            blocked.append(bad)
            cells = None
        if cells is None:
            continue
        for margin in (6, 2, 0, -3, -6, -9):
            poly = router.simplify(cells, thr + margin, reach=240)
            pts = [p0] + poly + [p1]
            try:
                pieces = fillet(pts, 0)
            except RuntimeError as e:
                last_error = (lead, margin, len(pts), str(e)); errors.append((lead, margin, str(e)[:30]))
                continue
            if hull and not harbour.sweep_ok(near_ends(pieces, p0, p1), *hull):
                last_error = 0; errors.append((lead, margin, 'hull'))
                continue
            if all(router.clear(*pos) >= 11 or min(math.dist(pos, p0) if aprons[0] else 1e9,
                                                   math.dist(pos, p1) if aprons[1] else 1e9) < 140
                   for pos, _ in sample_pieces(pieces, 4.0)):
                if best is None or len(pieces) < len(best):
                    best = pieces
        if best:
            return best
    raise RuntimeError(f'no fillet-safe route {p0}->{p1} ({errors})')


def find_slot(harbour, docks, centre, recipe, ignore, taken):
    """An alongside slot on one of DOCKS whose hull can leave bow first and return along an arc.

    Candidates run along each dock edge in 2 m steps, both ways; the one nearest CENTRE wins.
    Returns (pose dict with x, z, heading, side, pier point) and its (out, in) docking pieces."""
    length, beam = settle.BOATS[recipe]
    offset = settle.DECK_HALF + beam / 2 + 0.45
    cands = []
    for a, b in docks:
        seg = math.dist(a, b)
        if seg < 4:
            continue
        ux, uz = (b[0] - a[0]) / seg, (b[1] - a[1]) / seg
        for side in (1, -1):               # side of the dock the hull lies on
            nx, nz = -uz * side, ux * side
            n = int(seg / 2)
            for i in range(n + 1):
                t = i * seg / max(n, 1)
                px, pz = a[0] + ux * t + nx * offset, a[1] + uz * t + nz * offset
                for sign in (1, -1):
                    h = math.atan2(sign * ux, -sign * uz)
                    cands.append((math.dist((px, pz), centre), px, pz, h, (-nx, -nz)))
    cands.sort()
    for _, x, z, h, toward in cands:
        if not harbour.hull_ok(x, z, h, recipe, ignore):
            continue
        if any(settle.rect_overlap(harbour.rect(x, z, h, recipe), r, 0.5) for r in taken):
            continue
        pose = dict(id='slot', x=x, z=z, heading=h, recipe=recipe)
        harbour.berths['slot'] = pose
        try:
            out, inn = harbour.dock_pieces(pose, recipe, ignore | {'slot'})
        except RuntimeError:
            continue
        finally:
            del harbour.berths['slot']
        pier = (x + toward[0] * (beam / 2 + 0.45 + 1.0), z + toward[1] * (beam / 2 + 0.45 + 1.0))
        return dict(x=x, z=z, heading=h, pier=pier), out, inn
    raise RuntimeError('no docking slot found')


# --- timing --------------------------------------------------------------------------------
def set_speed(pieces, speed):
    for p in pieces:
        if p.speed is None or p.speed == 0:
            p.speed = speed
    return pieces


class Timed:
    """A path with ticks: the same cubic Hermite as boat_route_path, for planning and checks."""

    def __init__(self, pieces):
        self.pieces = pieces
        self.total = to_ticks(pieces)
        self.means = [p.length / (p.ticks / TICKS) for p in pieces]

    def pos(self, tick):
        if tick >= self.total:
            p = self.pieces[-1]
            return p.p1
        for i, p in enumerate(self.pieces):
            if tick < p.ticks:
                prev = self.means[i - 1] if i and not self.pieces[i - 1].dwell_ticks else 0
                nxt = self.means[i + 1] if i + 1 < len(self.pieces) and not p.dwell_ticks else 0
                mean = self.means[i]
                m0, m1 = min(mean, prev) / mean, min(mean, nxt) / mean
                u = tick / p.ticks
                u2, u3 = u * u, u * u * u
                prog = 3 * u2 - 2 * u3 + (u3 - 2 * u2 + u) * m0 + (u3 - u2) * m1
                return p.at(prog)
            tick -= p.ticks
            if tick < p.dwell_ticks:
                return p.p1
            tick -= p.dwell_ticks
        return self.pieces[-1].p1


class Service:
    def __init__(self, sid, vessel, berth, kind, pieces, start, repeat, runs, dock_piece=0, later=()):
        self.id, self.vessel, self.berth, self.kind = sid, vessel, berth, kind
        self.timed = Timed(pieces)
        self.start, self.repeat, self.runs, self.dock_piece = start, repeat, runs, dock_piece
        self.later = list(later)     # (berth, dock piece) of each call after the first

    def hull(self, tick):
        """Position of the craft at TICK, or None when absent; moored craft report the berth."""
        if tick < self.start:
            return None if self.kind == 'visitor' else self.timed.pieces[0].p0
        run = min((tick - self.start) // self.repeat, self.runs - 1) if self.runs > 1 else 0
        local = tick - self.start - run * (self.repeat if self.runs > 1 else 0)
        if local >= self.timed.total:
            return None if self.kind == 'visitor' else self.timed.pieces[0].p0
        return self.timed.pos(local)

    def travelling(self, tick):
        h = self.hull(tick)
        return h is not None


# --- the three voyages ---------------------------------------------------------------------
FERRY_DWELL = 90.0         # seconds moored at each call
FISH_DWELL = 150.0         # seconds the fishing boat lies at its ground
LEISURE_DWELL = 45.0
HOURS = 4.0                # repeats cover this much simulated time
# G4a: one multi-stop run: the ferry leaves SALTVIK, calls at GASTHAMN and FISKELAGE and returns to
# SALTVIK. FISKELAGE's visitor berth sits in a 30 m basin; when no fillet-safe arrival is found the
# tour falls back to SALTVIK - GASTHAMN - SALTVIK (G1b-3's dropped call) and records why.
FERRY_TOUR = ['saltvik_visit', 'gasthamn_visit', 'fiskelage_visit', 'saltvik_visit']
FERRY_FALLBACK = ['saltvik_visit', 'gasthamn_visit', 'saltvik_visit']
FISH_COLOURS = dict(hull=(203, 151, 53), deck=(156, 116, 65), trim=(70, 62, 45))


def turn_around(router, pos, h, radius=45):
    """Half-circle arc at POS heading H toward the side with open water; None if neither."""
    for s in (1, -1):
        arc = arc_start(pos, h, radius, s * math.pi, 0)
        if all(router.clear(*p) >= 30 for p, _ in sample_pieces([arc], 6.0)):
            return arc
    return None


def far_ground(router, harbour, berth, spawn_body_cells):
    """An open-water point 1.4-2.4 km out from BERTH, as far from the map centre as possible."""
    b = router.w.bounds
    cx, cz = (b[0] + b[2]) / 2, (b[1] + b[3]) / 2
    best = []
    step = 64
    for x in range(int(b[0]) + 200, int(b[2]) - 200, step):
        for z in range(int(b[1]) + 200, int(b[3]) - 200, step):
            d = math.dist((x, z), (berth['x'], berth['z']))
            if 1400 <= d <= 2400 and router.clear(x, z) >= 60 and router.w.body_at(x, z) == spawn_body_cells:
                best.append((-math.dist((x, z), (cx, cz)), x, z))
    best.sort()
    return [(x, z) for _, x, z in best]


def route(harbour, router, a_end, b_start, speed, hull, aprons=(True, True)):
    return set_speed(join(harbour, router, a_end, b_start, hull=hull, aprons=aprons), speed)


def end_pose(piece):
    return piece.p1, piece.h1


def start_pose(piece):
    return piece.p0, piece.h0


def heading_to(far, from_pos):
    return math.atan2(far[0] - from_pos[0], -(far[1] - from_pos[1]))


def trip(harbour, router, berth, far, speed, dwell):
    """Resident round trip: out from BERTH to FAR (turn around, dwell there) and back in."""
    bp = (berth['x'], berth['z'])
    aimed = aim(router, bp, far)
    outs, ins = harbour.dock_ranked(berth, berth['recipe'], {berth['id']}, toward=aimed, away=aimed)
    hull = (berth['recipe'], {berth['id']})
    last = None
    for out in outs:
        a_end = end_pose(out[-1])
        try:
            first = route(harbour, router, a_end, (far, heading_to(far, a_end[0])), speed, hull,
                          (True, False))
        except RuntimeError as e:
            last = e
            continue
        arrive = end_pose(first[-1])
        turn = turn_around(router, arrive[0], arrive[1])
        if turn is None:
            last = RuntimeError('no room to turn at the far ground')
            continue
        turn.speed = speed * 0.6
        turn.dwell = dwell
        for inn in ins:
            try:
                back = route(harbour, router, end_pose(turn), start_pose(inn[0]), speed, hull,
                             (False, True))
            except RuntimeError as e:
                last = e
                continue
            return set_speed(out, DOCK_SPEED) + first + [turn] + back + set_speed(inn, DOCK_SPEED)
    raise RuntimeError(f'trip: {last}')


def aim(router, frm, to, distance=130.0):
    """The point about DISTANCE metres along the open-water route from FRM to TO."""
    cells = router.astar(frm, to, ROUTE_CLEAR)
    for c in cells:
        if math.dist(c, frm) >= distance:
            return c
    return to


def ferry_leg(harbour, router, a, b, speed, dwell):
    ba, bb = harbour.berths[a], harbour.berths[b]
    pa, pb = (ba['x'], ba['z']), (bb['x'], bb['z'])
    outs, _ = harbour.dock_ranked(ba, ba['recipe'], {a}, toward=aim(router, pa, pb))
    _, ins = harbour.dock_ranked(bb, bb['recipe'], {b}, away=aim(router, pb, pa))
    last = None
    for out in outs:
        for inn in ins:
            try:
                mid = route(harbour, router, end_pose(out[-1]), start_pose(inn[0]), speed,
                            (ba['recipe'], {a, b}))
            except RuntimeError as e:
                last = e
                continue
            pieces = set_speed(out, DOCK_SPEED) + mid + set_speed(inn, DOCK_SPEED)
            pieces[-1].dwell = dwell
            return pieces
    raise RuntimeError(f'ferry leg {a}->{b}: {last}')


def pick_far(router, harbour, berth, body):
    """The first far ground, best first, that a round trip can reach and turn at."""
    last = None
    for far in far_ground(router, harbour, berth, body)[:12]:
        try:
            return far, trip(harbour, router, berth, far, SPEEDS['fishing'], FISH_DWELL)
        except RuntimeError as e:
            last = e
    raise RuntimeError(f'no fishing ground: {last}')


def build(world, records):
    """All voyage data for the baked world; RECORDS are the berth records (`berth_records`)."""
    berths = [dict(id=b['id'], x=b['x'], z=b['z'], heading=b['heading'], recipe=b['recipe'])
              for b in records]
    router = Router(world, {})
    harbour = Harbour(world, router, berths)
    body = world.body_at(0, 0)
    legs, skipped = [], None
    for tour in (FERRY_TOUR, FERRY_FALLBACK):
        try:
            legs = [(a, b, ferry_leg(harbour, router, a, b, SPEEDS['ferry'], FERRY_DWELL))
                    for a, b in zip(tour, tour[1:])]
            break
        except RuntimeError as e:
            skipped = str(e)[:200]
            print('ferry tour', tour, 'failed:', skipped, flush=True)
            legs = []
    if not legs:
        raise RuntimeError('no ferry tour')
    fish_far, fish = pick_far(router, harbour, harbour.berths['fiskelage_dock'], body)
    leisure_far = leisure = None
    for name in ('KLINTHUS', 'STRANDHUS', 'BADHUS', 'BOTVIK', 'NOTHUS'):
        plan = next(p for p in world.planner.plans if p.name == name)
        ap = plan.site['approach'] if plan.site.get('approach') else plan.centre
        sx, sz = plan.centre
        d = math.dist(ap, (sx, sz)) or 1.0
        for off in (0, 50, 100, 150):
            cand = (ap[0] + (ap[0] - sx) / d * off, ap[1] + (ap[1] - sz) / d * off)
            if router.clear(*cand) < 40:
                continue
            try:
                trial = trip(harbour, router, harbour.berths['gasthamn_dock'], cand,
                             SPEEDS['leisure'], LEISURE_DWELL)
            except RuntimeError as e:
                print('leisure', name, off, str(e)[:150], flush=True)
                continue
            if len(trial) > PIECES:
                print('leisure', name, off, 'pieces', len(trial), flush=True)
            if len(trial) <= PIECES:
                leisure_far, leisure, site = cand, trial, name
                break
        if leisure:
            break
    if leisure is None:
        raise RuntimeError('no leisure trip to a boathouse group')
    return dict(legs=legs, ferry_skipped=skipped if len(legs) < len(FERRY_TOUR) - 1 else None, fish=fish, fish_far=fish_far, leisure=leisure, leisure_far=leisure_far, leisure_site=site,
                harbour=harbour, router=router)


# --- timetable and C emission ----------------------------------------------------------------
def positions(service_or_fn, ticks):
    return [service_or_fn(t) for t in ticks]


def schedule(res, hours=HOURS):
    """Services with start ticks: a ferry chain, and fishing and leisure phases that keep every
    pair of craft apart over one common period (all repeat on it)."""
    legs = res['legs']
    totals = [Timed(p).total for _, _, p in legs]
    tour = sum(totals)
    period = -(-tour // 7200) * 7200          # whole minutes
    runs = int(math.ceil(hours * 3600 * TICKS / period))
    # One multi-stop service: the legs joined, every leg's last piece a dwell at its berth.
    joined, stops = [], []
    for a, b, pieces in legs:
        joined += pieces
        stops.append((b, len(joined) - 1))
    assert len(joined) <= PIECES, f'the ferry run has {len(joined)} pieces (capacity {PIECES})'
    ferry = [Service('ferry_tour', 'ferry', stops[0][0], 'visitor', joined, 0, period, runs,
                     stops[0][1], stops[1:])]
    fish_t, leis_t = Timed(res['fish']), Timed(res['leisure'])
    assert fish_t.total <= period and leis_t.total <= period, 'a trip is longer than the tour'
    sample = list(range(period, 2 * period, 10 * TICKS))

    def track(svc_pieces, offset):
        t = Timed(svc_pieces)
        return [t.pos((tk - offset) % period) if (tk - offset) % period < t.total
                else svc_pieces[0].p0 for tk in sample]

    ferry_track = [[s.hull(tk) for tk in sample] for s in ferry]

    def clearance(track_a, tracks):
        best = 1e9
        for other in tracks:
            for pa, pb in zip(track_a, other):
                if pb is not None:
                    best = min(best, math.dist(pa, pb))
        return best

    steps_all = list(range(0, period, 30 * TICKS))
    fish_tracks = {o: track(res['fish'], o) for o in steps_all}
    leis_tracks = {o: track(res['leisure'], o) for o in steps_all}
    best = None
    # Early departures first (a visitor should not wait an hour): the smallest windows whose best
    # pair separation is at least 150 m.
    for fish_limit, leis_limit in ((300, 600), (600, 1200), (1500, 2400), (period // TICKS,) * 2):
        for fo in [o for o in steps_all if o <= fish_limit * TICKS]:
            for lo in [o for o in steps_all if o <= leis_limit * TICKS]:
                score = min(clearance(fish_tracks[fo], ferry_track),
                            clearance(leis_tracks[lo], ferry_track),
                            clearance(leis_tracks[lo], [fish_tracks[fo]]))
                if best is None or score > best[0]:
                    best = (score, fo, lo)
        if best[0] >= 100:
            break
    score, fo, lo = best
    fisher = Service('fishing_trip', 'fisher', 'fiskelage_dock', 'resident', res['fish'], fo, period,
                     runs)
    leisure = Service('leisure_trip', 'cruiser', 'gasthamn_dock', 'resident', res['leisure'], lo,
                      period, runs)
    return ferry, fisher, leisure, period, runs, score


def num(v):
    return repr(float(v))


def piece_c(p):
    ticks = p.ticks
    seconds = ticks / TICKS
    peak = 1.5 * p.length / seconds
    accel = 6 * p.length / seconds ** 2 + (peak ** 2 / p.radius if p.kind == 'A' else 0)
    mv, ma = peak * 1.05 + 0.1, accel * 1.05 + 0.1
    if p.kind == 'L':
        shape = (f'.shape.line = {{ {num(p.p0[0])}, {num(p.p0[1])}, {num(p.p1[0])}, {num(p.p1[1])}, '
                 f'{ticks}, BOAT_TICK_SECONDS, {num(mv)}, {num(ma)} }}')
        kind = 'BOAT_ROUTE_PATH_LINE'
    else:
        a0 = math.atan2(math.sin(p.a0), math.cos(p.a0))
        shape = (f'.shape.arc = {{ {num(p.centre[0])}, {num(p.centre[1])}, {num(p.radius)}, '
                 f'{num(a0)}, {num(p.sweep)}, {ticks}, BOAT_TICK_SECONDS, {num(mv)}, {num(ma)} }}')
        kind = 'BOAT_ROUTE_PATH_ARC'
    return f'{{ .kind = {kind}, {shape}, .dwell_ticks = {p.dwell_ticks} }}'


VESSELS = [
    ('ferry', 'WORKBOAT', (43, 83, 90), (156, 116, 65), (222, 158, 58)),
    ('fisher', 'WORKBOAT', FISH_COLOURS['hull'], FISH_COLOURS['deck'], FISH_COLOURS['trim']),
    ('cruiser', 'CRUISER', (238, 236, 228), (150, 130, 100), (42, 82, 113)),
]
CRAFT = {'ferry': 'WORKBOAT', 'fisher': 'WORKBOAT', 'cruiser': 'CRUISER'}


def c_scene(ferry, fisher, leisure, period, runs, flocks):
    """Designated initialisers to append inside the archipelago_life scene (after `.berths`)."""
    services = ferry + [fisher, leisure]
    out = ['    .traffic_present = true,', f'    .traffic = {{ .actor_count = {len(services)}, .actors = {{']
    for s in services:
        out.append(f'        {{ .id = "{s.id}", .shape = WATERFRONT_ROUTE_OPEN_PATH,')
        out.append(f'          .recipe = WATERFRONT_CRAFT_WORKBOAT, .retain = 0xff, .speed = 5, .accel = 1,'
                   f' .period = {s.timed.total / TICKS!r},')
        out.append(f'          .open_path = {{ .count = {len(s.timed.pieces)}, .pieces = {{')
        out += [f'              {piece_c(p)},' for p in s.timed.pieces]
        out.append('          } } },')
    out.append('    } },')
    out.append('    .services_present = true, .vessel_count = 3, .vessels = {')
    for vid, recipe, hull, deck, trim in VESSELS:
        out.append(f'        {{ .id = "{vid}", .recipe = BOAT_SCENE_BERTH_{recipe},')
        out.append('          .appearance = { .hull = { %d, %d, %d, 255 }, .deck = { %d, %d, %d, 255 }, '
                   '.trim = { %d, %d, %d, 255 } } },' % (*hull, *deck, *trim))
    out.append('    },')
    out.append(f'    .service_count = {len(services)}, .services = {{')
    for s in services:
        kind = 'BOAT_SERVICE_VISITOR' if s.kind == 'visitor' else 'BOAT_SERVICE_RESIDENT'
        out.append(f'        {{ .id = "{s.id}", .vessel = "{s.vessel}", .berth = "{s.berth}", '
                   f'.route = "{s.id}", .kind = {kind}, .dock_piece = {s.dock_piece}, '
                   f'.start_tick = {s.start}, .repeat_ticks = {s.repeat}, .runs = {s.runs}'
                   + (f', .later_count = {len(s.later)}, .later = {{ '
                      + ', '.join(f'{{ .berth = "{b}", .dock_piece = {n} }}' for b, n in s.later)
                      + ' }' if s.later else '') + ' },')
    out.append('    },')
    out.append(f'    .gulls_present = true, .gulls = {{ .flock_count = {len(flocks)}, .flocks = {{')
    for f in flocks:
        out.append(f'        {{ .id = "{f["id"]}", .x = {num(f["x"])}f, .z = {num(f["z"])}f, '
                   f'.count = {f["count"]}, .seed = {f["seed"]}, .radius = {f["radius"]}, '
                   f'.height = {f["height"]}, .rate = .15f, .follow_actor = {f["follow"]}, '
                   f'.implicit_cues = true }},')
    out.append('    } },')
    return out


def timetable(ferry, fisher, leisure, period):
    """First-run events in seconds: (craft, event, where, begin, end)."""
    ev = []
    for s in ferry:
        at, t = 0, s.timed
        berths = {s.dock_piece: s.berth, **{n: b for b, n in s.later}}
        for i, p in enumerate(t.pieces):
            at += p.ticks
            if p.dwell_ticks:
                ev.append(('ferry', 'docked', berths.get(i, '?'), (s.start + at) / TICKS,
                           (s.start + at + p.dwell_ticks) / TICKS))
            at += p.dwell_ticks
    for s, name in ((fisher, 'fishing boat'), (leisure, 'leisure craft')):
        at = 0
        ev.append((name, 'leaves', s.berth, s.start / TICKS, s.start / TICKS))
        for p in s.timed.pieces:
            at += p.ticks
            if p.dwell_ticks:
                ev.append((name, 'at its ground', '', (s.start + at) / TICKS,
                           (s.start + at + p.dwell_ticks) / TICKS))
            at += p.dwell_ticks
        ev.append((name, 'back at', s.berth, (s.start + s.timed.total) / TICKS, 0))
    return ev
