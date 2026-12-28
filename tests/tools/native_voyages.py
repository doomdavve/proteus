"""Pieces, berths and whole voyages of the native planner (tools/route_search.py), for test_archipelago_exact.py.

Conventions: simulation X/Z metres; a pose is (x, z, heading) with the path heading atan2(dx, -dz),
so the forward vector is (sin h, -cos h) and the right vector (cos h, sin h). A path craft moves
forward only: it leaves a berth bow first and returns bow first, so docking is a sweeping arc in
from the open side (no reversing).
"""
import ctypes
import math

import archipelago_settlements as settle
from archipelago_voyages import ROUTE_CLEAR, Router  # noqa: F401
import route_search

STEP = 16                      # routing lattice, metres (BOAT_ROUTE_SEARCH_STEP)
DOCK_SPEED = 2.2               # metres per second on the dock arcs and lines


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
