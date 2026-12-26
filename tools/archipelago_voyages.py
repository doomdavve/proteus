"""Routing, hull sweeps and timing primitives for the voyages of a coast-atlas bake (G1b-3, G4b).

Plans paths on the emitted mesh (`AtlasWorld.shore_distance`, `body_at`, the berth hulls) and
describes them as the shared data the native code already consumes: independent open
`BoatRoutePath`s (lines and circular arcs, at most BOAT_ROUTE_PATH_PIECES), repeated by services
(`runs`, `repeat_ticks`). `archipelago_fleet` chooses the craft of any seed from its discovered
sites with these primitives, phases the timetable and writes the scene data.

Conventions: simulation X/Z metres; a pose is (x, z, heading) with the path heading atan2(dx, -dz),
so the forward vector is (sin h, -cos h) and the right vector (cos h, sin h). A path craft moves
forward only: it leaves a berth bow first and returns bow first, so docking is a sweeping arc in
from the open side (no reversing).
"""
import math

import archipelago_settlements as settle
import route_search

TICKS = 120
LEAD_MIN = 8.0   # straight metres the docking arcs keep clear before/after
LEADS = (110.0, 80.0, 55.0, 36.0, 22.0, 14.0, 8.0)                     # straight metres kept clear before and after a docking arc
PIECES = 96                    # BOAT_ROUTE_PATH_PIECES
ROUTE_CLEAR = 22.0             # centreline distance to shore on open legs (hull radius 10 + 12)
STEP = 16                      # routing lattice, metres (BOAT_ROUTE_SEARCH_STEP)
DOCK_SPEED = 2.2               # metres per second on the dock arcs and lines
SPEEDS = {'ferry': 10.0, 'fishing': 4.6, 'leisure': 7.0}
POINT_CLEAR_M = 0.15           # hull outline points keep this far from the shore (the C validator asks for 0)
NEAR_M = 45                    # resting hulls farther off along an axis cannot touch a sweeping hull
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
    """Routes through the body of water around ORIGIN. The clearance chart, the search and the
    straightening are native code that the game shares (`route_search`, src/core/boat_route_search.c);
    the exact hull sweeps verify finished paths."""

    def __init__(self, world, hulls, origin=(0.0, 0.0)):
        self.w = world
        self.hulls = hulls
        self.lattice = {}        # clearance -> base lattice
        self.budget = None       # route searches left for the current trip (None: unlimited); deterministic
        flat = [(-x, z) for x, _, z in world.vertices]
        self.chart = route_search.Chart(
            world.bounds, [(flat[a], flat[b]) for a, b in world.shore_edges],
            [[flat[i] for i in ids] for ids, _ in world.triangles[:world.water_count]], origin)
        self.clear = self.chart.clear     # metres to the shore (60 at most), -1 on land

    def first_below(self, p, q, thr):
        """The first sample of the segment P-Q, 6 m apart, where `clear` is under THR, as (number,
        clearance), or None."""
        return self.chart.blocked(p, q, thr)

    def base_lattice(self, thr):
        """(cells, x0, z0, columns, rows): the routing lattice, 1 where a point keeps THR from shore."""
        base = self.lattice.get(thr)
        if base is None:
            base = self.lattice[thr] = self.chart.lattice(thr)
        cells, nxl, nzl = base
        return cells, self.w.bounds[0] + 40, self.w.bounds[1] + 40, nxl, nzl

    def reach(self, start, thr=ROUTE_CLEAR, apron=130.0):
        """The lattice cells joined to START through water of clearance THR; cells within APRON metres
        of START only need 4 m (the harbour apron), as in `astar`. Returns a set of (i, j)."""
        base, x0, z0, nxl, nzl = self.base_lattice(thr)
        seen, stack = set(), []
        reach = int(apron / STEP) + 1
        ci, cj = round((start[0] - x0) / STEP), round((start[1] - z0) / STEP)
        for di in range(-reach, reach + 1):
            for dj in range(-reach, reach + 1):
                i, j = ci + di, cj + dj
                if 0 <= i < nxl and 0 <= j < nzl and math.hypot(di, dj) * STEP < apron \
                        and (base[j * nxl + i] or self.clear(x0 + i * STEP, z0 + j * STEP) >= 4.0):
                    seen.add((i, j))
                    stack.append((i, j))
        while stack:
            i, j = stack.pop()
            for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                n = (i + di, j + dj)
                if 0 <= n[0] < nxl and 0 <= n[1] < nzl and n not in seen and base[n[1] * nxl + n[0]]:
                    seen.add(n)
                    stack.append(n)
        return seen

    def joined(self, reach, point, apron=130.0, thr=ROUTE_CLEAR):
        """True when a cell within APRON metres of POINT is in REACH (see `reach`)."""
        _, x0, z0, _, _ = self.base_lattice(thr)
        ci, cj = round((point[0] - x0) / STEP), round((point[1] - z0) / STEP)
        n = int(apron / STEP) + 1
        return any((ci + di, cj + dj) in reach for di in range(-n, n + 1) for dj in range(-n, n + 1)
                   if math.hypot(di, dj) * STEP < apron)

    def cell_of(self, p, thr=ROUTE_CLEAR):
        _, x0, z0, _, _ = self.base_lattice(thr)
        return (round((p[0] - x0) / STEP), round((p[1] - z0) / STEP))

    def astar(self, start, goal, thr=ROUTE_CLEAR, relax=130.0, blocked=(), relax_start=None,
              relax_goal=None):
        """Cell path from START to GOAL through water of centreline clearance THR; a point within
        RELAX metres of either end accepts a smaller clearance (the harbour apron). RELAX_START and
        RELAX_GOAL override it per end (0: that end has no apron)."""
        if self.budget is not None:
            self.budget -= 1
            if self.budget < 0:
                raise RuntimeError('route search budget spent')
        result, path = self.chart.search(start, goal, thr, relax if relax_start is None else relax_start,
                                         relax if relax_goal is None else relax_goal, blocked)
        if result in (route_search.START, route_search.GOAL):
            raise RuntimeError(f'route end not clear {start if result == route_search.START else goal}')
        if result == route_search.NONE:
            raise RuntimeError(f'no route {start} -> {goal} at clearance {thr}')
        return path

    def simplify(self, pts, thr, reach=90):
        """PTS with the points a straight line of clearance THR can pass left out."""
        return self.chart.straighten(pts, thr, reach)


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
            if not b.get('free'):      # an empty berth holds no hull until a resident craft is placed
                self.rects[b['id']] = self.rect(b['x'], b['z'], b['heading'], b['recipe'])
        self.near = None         # see `near_rects`
        self.memo = {}
        self.dock_cache = {}
        self.centres = {b['id']: (b['x'], b['z']) for b in berths}

    def occupy(self, berth_id):
        """A resident craft rests at BERTH_ID between its trips: its hull now blocks other sweeps."""
        b = self.berths[berth_id]
        self.rects[berth_id] = self.rect(b['x'], b['z'], b['heading'], b['recipe'])
        self.near = None
        self.dock_cache.clear()

    def vacate(self, berth_id):
        """The opposite of `occupy`, for a craft that is not kept after all."""
        if self.rects.pop(berth_id, None):
            self.near = None
            self.dock_cache.clear()

    def near_rects(self, x, z):
        """The resting hulls whose berth is within NEAR_M of (X, Z) along both axes, and perhaps a few
        more, in `rects` order, as (id, berth, hull)."""
        if self.near is None:
            self.near = {}
            for k, o in self.rects.items():
                c = self.centres[k]
                for i in range(math.floor((c[0] - NEAR_M - 1) / 32), math.floor((c[0] + NEAR_M + 1) / 32) + 1):
                    for j in range(math.floor((c[1] - NEAR_M - 1) / 32),
                                   math.floor((c[1] + NEAR_M + 1) / 32) + 1):
                        self.near.setdefault((i, j), []).append((k, c, o))
        return self.near.get((math.floor(x / 32), math.floor(z / 32)), ())

    @staticmethod
    def rect(x, z, h, recipe, pad=0.0):
        length, beam = settle.BOATS[recipe]
        d = fwd(h)
        return settle.make_rect(x, z, length + pad, beam + pad, math.atan2(d[1], d[0]))

    def point_ok(self, x, z):
        # Memoised on a 0.1 m lattice and evaluated at the lattice point, so the answer for a point
        # never depends on which neighbour asked first (parallel workers and the final check agree).
        key = (round(x * 10), round(z * 10))
        v = self.memo.get(key)
        if v is None:
            qx, qz = key[0] / 10, key[1] / 10
            v = self.memo[key] = (self.w.shore_distance(qx, qz, 8) >= POINT_CLEAR_M and self.w.body_at(qx, qz) >= 0)
        return v

    def blocker(self, x, z, h, recipe, ignore=()):
        """None when the hull at (X, Z) heading H is in clear water and touches no other berth hull;
        otherwise 'shore' or the id of the berth whose hull it overlaps."""
        length, beam = settle.BOATS[recipe]
        reach = math.hypot(length / 2, beam / 2) + 1.0
        # The grid underestimates clearance, so a clear grid cell proves the hull is off the shore.
        if self.r.clear(x, z) < reach + 5.0:
            r = self.rect(x, z, h, recipe)
            if not all(self.point_ok(*q) for q in settle.rect_points(r, 1.5)):
                return 'shore'
        else:
            r = None
        for k, c, o in self.near_rects(x, z):
            if k in ignore:
                continue
            if abs(c[0] - x) > NEAR_M or abs(c[1] - z) > NEAR_M:
                continue
            if r is None:
                r = self.rect(x, z, h, recipe)
            if settle.rect_overlap(r, o, 0.1):
                return k
        return None

    def hull_ok(self, x, z, h, recipe, ignore=()):
        return self.blocker(x, z, h, recipe, ignore) is None

    def first_block(self, pieces, recipe, ignore):
        """(x, z, what) of the first sample of PIECES whose hull is blocked, or None."""
        for pos, h in sample_pieces(pieces, 2.0):
            what = self.blocker(pos[0], pos[1], h, recipe, ignore)
            if what:
                return round(pos[0]), round(pos[1]), what
        return None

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
                errors.append((lead, 'astar', str(e)[:22]))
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
        tried = {}                 # polyline -> why it failed, if it did
        for margin in (6, 2, 0, -3, -6, -9):
            poly = router.simplify(cells, thr + margin, reach=240)
            if tuple(poly) in tried:
                if tried[tuple(poly)]:
                    errors.append((lead, margin, tried[tuple(poly)]))
                continue
            pts = [p0] + poly + [p1]
            tried[tuple(poly)] = None
            try:
                pieces = fillet(pts, 0)
            except RuntimeError as e:
                tried[tuple(poly)] = str(e)[:30]
                errors.append((lead, margin, str(e)[:30]))
                continue
            if hull and not harbour.sweep_ok(near_ends(pieces, p0, p1), *hull):
                tried[tuple(poly)] = 'hull'
                errors.append((lead, margin, 'hull'))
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


# --- helpers for the planners in archipelago_fleet.py ---------------------------------------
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
