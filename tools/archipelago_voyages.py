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
import ctypes
import math

import archipelago_settlements as settle
import route_search

TICKS = 120
PIECES = 96                    # BOAT_ROUTE_PATH_PIECES
ROUTE_CLEAR = 22.0             # centreline distance to shore on open legs (hull radius 10 + 12)
STEP = 16                      # routing lattice, metres (BOAT_ROUTE_SEARCH_STEP)
DOCK_SPEED = 2.2               # metres per second on the dock arcs and lines
SPEEDS = {'ferry': 10.0, 'fishing': 4.6, 'leisure': 7.0}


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


def from_native(p, speed):
    ends = (p.start.x, p.start.z), (p.end.x, p.end.z), p.start_heading, p.end_heading
    if p.kind == route_search.LINE:
        return Piece('L', *ends, speed=speed)
    return Piece('A', *ends, (p.centre.x, p.centre.z), p.radius, p.start_angle, p.sweep, speed=speed)


def to_native(p):
    kind = route_search.LINE if p.kind == 'L' else route_search.ARC
    return route_search.Piece(kind, p.p0, p.p1, p.h0, p.h1, p.centre or (0, 0), p.radius, p.a0, p.sweep)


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
    """Berth poses, static hulls and the checks a docking sweep has to pass. The checks are native code
    that the game shares (`route_search`, src/core/boat_route_harbour.c)."""

    def __init__(self, world, router, berths):
        self.w, self.r = world, router
        self.berths = {b['id']: b for b in berths}
        self.numbers = {b['id']: n for n, b in enumerate(berths)}
        self.names = [b['id'] for b in berths]
        self.native = route_search.Harbour(router.chart)
        self.occupied = set()    # an empty berth holds no hull until a resident craft is placed
        for b in berths:
            if not b.get('free'):
                self.occupy(b['id'])

    def occupy(self, berth_id):
        """A resident craft rests at BERTH_ID between its trips: its hull now blocks other sweeps."""
        b = self.berths[berth_id]
        self.native.moor(*self.berth(b))
        self.occupied.add(berth_id)

    def vacate(self, berth_id):
        """The opposite of `occupy`, for a craft that is not kept after all."""
        self.native.leave(self.numbers[berth_id])
        self.occupied.discard(berth_id)

    @staticmethod
    def rect(x, z, h, recipe, pad=0.0):
        length, beam = settle.BOATS[recipe]
        d = fwd(h)
        return settle.make_rect(x, z, length + pad, beam + pad, math.atan2(d[1], d[0]))

    def berth(self, b):
        return self.numbers[b['id']], (b['x'], b['z'], b['heading']), settle.BOATS[b['recipe']]

    def ignored(self, ids):
        return [self.numbers[k] for k in ids if k in self.numbers]

    def named(self, blocker):
        return 'shore' if blocker == route_search.BLOCK_SHORE else self.names[blocker]

    def blocker(self, x, z, h, recipe, ignore=()):
        """None when the hull at (X, Z) heading H is in clear water and touches no other berth hull;
        otherwise 'shore' or the id of the berth whose hull it overlaps."""
        n = self.native.blocker((x, z, h), settle.BOATS[recipe], self.ignored(ignore))
        return None if n == route_search.BLOCK_CLEAR else self.named(n)

    def first_block(self, pieces, recipe, ignore):
        """(x, z, what) of the first sample of PIECES whose hull is blocked, or None."""
        found = self.native.sweep([to_native(p) for p in pieces], settle.BOATS[recipe], self.ignored(ignore))
        return found and (round(found[1]), round(found[2]), self.named(found[0]))

    def sweep_ok(self, pieces, recipe, ignore):
        return self.first_block(pieces, recipe, ignore) is None

# --- timing --------------------------------------------------------------------------------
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


def planned(harbour, router, call, *arguments):
    """The answer of the native planner CALL, within and at the cost of ROUTER's budget."""
    left = None if router.budget is None else ctypes.c_int(router.budget)
    try:
        return call(*arguments, ROUTE_CLEAR, left)
    finally:
        if left is not None:
            router.budget = left.value


def voyage_pieces(pieces, voyage, speed, dwell):
    """Pieces with speeds: slow at the berths and in the turn, with the stay after the turn or, on a
    voyage without one, at the end (as boat_route_voyage_path)."""
    out = [from_native(p, DOCK_SPEED if n < voyage.leave or n >= voyage.enter else speed)
           for n, p in enumerate(pieces)]
    if voyage.turn < voyage.count:
        out[voyage.turn].speed = speed * 0.6
        out[voyage.turn].dwell = dwell
    else:
        out[-1].dwell = dwell
    return out


def trip(harbour, router, berth, far, speed, dwell):
    """Resident round trip: out from BERTH to FAR (turn around, dwell there) and back in."""
    try:
        return voyage_pieces(*planned(harbour, router, harbour.native.trip, harbour.berth(berth), far), speed, dwell)
    except RuntimeError as e:
        raise RuntimeError(f'trip: {e}') from e


def ferry_leg(harbour, router, a, b, speed, dwell):
    ends = [harbour.berth(harbour.berths[k]) for k in (a, b)]
    try:
        return voyage_pieces(*planned(harbour, router, harbour.native.leg, *ends), speed, dwell)
    except RuntimeError as e:
        raise RuntimeError(f'ferry leg {a}->{b}: {e}') from e
