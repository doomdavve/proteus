"""The native route search and voyage planning (src/core/boat_route_*.h) for the world bake.

Loads the shared library that the build target `route_search` makes. PROTEUS_ROUTE_SEARCH names a
library from another build tree.
"""
import ctypes
import os
import sys
from array import array
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NAME = {'darwin': 'libroute_search.dylib', 'win32': 'route_search.dll'}.get(sys.platform, 'libroute_search.so')
FOUND, NONE, START, GOAL, CAPACITY = range(5)     # BoatRouteSearchResult
ROUNDED, CORNER = range(2)                        # BoatRouteRoundResult
LINE, ARC = range(2)                              # BoatRoutePathKind
BLOCK_CLEAR, BLOCK_SHORE = -1, -2                 # boat_route_harbour_blocker
DOCKINGS = 74                                     # BOAT_ROUTE_HARBOUR_DOCKINGS
VOYAGE_PIECES = 1024                              # more than any voyage has
VOYAGE_FAILURES = {1: 'a berth has no docking sweep', 2: 'no open water joins the ends', 3: 'no fillet-safe route',
                   4: 'no room to turn at the far point', 5: 'route search budget spent'}


class Point(ctypes.Structure):
    _fields_ = [('x', ctypes.c_double), ('z', ctypes.c_double)]


class Water(ctypes.Structure):
    _fields_ = [(k, ctypes.c_double) for k in ('min_x', 'min_z', 'max_x', 'max_z')] + [
        ('shore', ctypes.c_void_p), ('shore_count', ctypes.c_size_t),
        ('water', ctypes.c_void_p), ('water_count', ctypes.c_size_t), ('origin', Point)]


class Query(ctypes.Structure):
    _fields_ = [('start', Point), ('goal', Point), ('clearance', ctypes.c_double),
                ('start_apron', ctypes.c_double), ('goal_apron', ctypes.c_double),
                ('avoid', ctypes.POINTER(Point)), ('avoid_count', ctypes.c_size_t)]


class Piece(ctypes.Structure):
    _fields_ = [('kind', ctypes.c_int), ('start', Point), ('end', Point),
                ('start_heading', ctypes.c_double), ('end_heading', ctypes.c_double), ('centre', Point),
                ('radius', ctypes.c_double), ('start_angle', ctypes.c_double), ('sweep', ctypes.c_double)]


class Corner(ctypes.Structure):
    _fields_ = [('point', ctypes.c_size_t), ('turn', ctypes.c_double),
                ('room_in', ctypes.c_double), ('room_out', ctypes.c_double)]


class Hull(ctypes.Structure):
    _fields_ = [('length', ctypes.c_double), ('beam', ctypes.c_double)]


class Stand(ctypes.Structure):
    _fields_ = [('at', Point), ('heading', ctypes.c_double)]


class Ignore(ctypes.Structure):
    _fields_ = [('ids', ctypes.POINTER(ctypes.c_int)), ('count', ctypes.c_size_t)]


class Docking(ctypes.Structure):
    _fields_ = [('pieces', Piece * 2), ('count', ctypes.c_size_t)]


class Tries(ctypes.Structure):
    _fields_ = [(k, ctypes.c_uint) for k in ('search', 'corner', 'hull', 'shore')]


class Limits(ctypes.Structure):
    _fields_ = [('clearance', ctypes.c_double), ('searches', ctypes.POINTER(ctypes.c_int)),
                ('tries', ctypes.POINTER(Tries))]


class Join(ctypes.Structure):
    _fields_ = [('start', Stand), ('end', Stand), ('start_apron', ctypes.c_bool), ('end_apron', ctypes.c_bool),
                ('hull', Hull), ('ignore', Ignore)]


class Berth(ctypes.Structure):
    _fields_ = [('id', ctypes.c_int), ('stand', Stand), ('hull', Hull)]


class Voyage(ctypes.Structure):
    _fields_ = [(k, ctypes.c_size_t) for k in ('count', 'leave', 'turn', 'enter')]


_library = None


def library():
    global _library
    if _library is None:
        path = os.environ.get('PROTEUS_ROUTE_SEARCH') or str(ROOT / 'build' / NAME)
        try:
            lib = ctypes.CDLL(path)
        except OSError as e:
            raise SystemExit(f'route search library: {e}\n'
                             'Build it with: cmake --build build --target route_search') from e
        points, number, size, chart = (ctypes.POINTER(Point), ctypes.c_double, ctypes.c_size_t, ctypes.c_void_p)
        berth, limits, pieces, voyage = map(ctypes.POINTER, (Berth, Limits, Piece, Voyage))
        stand, dockings = ctypes.POINTER(Stand), ctypes.POINTER(Docking)
        for name, result, arguments in (
                ('create', chart, [ctypes.POINTER(Water)]),
                ('destroy', None, [chart]),
                ('clear', number, [chart, number, number]),
                ('blocked', ctypes.c_int, [chart, points, points, number, ctypes.POINTER(number)]),
                ('lattice', chart, [chart, number, ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int)]),
                ('search', ctypes.c_int, [chart, ctypes.POINTER(Query), points, size, ctypes.POINTER(size)]),
                ('straighten', size, [chart, points, size, number, size, points]),
                ('harbour_create', chart, [chart]),
                ('harbour_destroy', None, [chart]),
                ('harbour_moor', ctypes.c_bool, [chart, ctypes.c_int, stand, Hull]),
                ('harbour_leave', None, [chart, ctypes.c_int]),
                ('harbour_blocker', ctypes.c_int, [chart, stand, Hull, Ignore]),
                ('harbour_sweep', ctypes.c_int, [chart, ctypes.POINTER(Piece), size, Hull, Ignore, stand]),
                ('harbour_dockings', ctypes.c_bool, [chart, stand, Hull, Ignore, dockings, ctypes.POINTER(size),
                                                     dockings, ctypes.POINTER(size)]),
                ('voyage_join', ctypes.c_int, [chart, ctypes.POINTER(Join), limits, pieces, size,
                                               ctypes.POINTER(size)]),
                ('voyage_leg', ctypes.c_int, [chart, berth, berth, limits, pieces, size, voyage]),
                ('voyage_trip', ctypes.c_int, [chart, berth, Point, limits, pieces, size, voyage]),
                ('round', ctypes.c_int, [points, size, ctypes.POINTER(number), size, ctypes.POINTER(Piece),
                                         size, ctypes.POINTER(size), ctypes.POINTER(Corner)])):
            own = name == 'round' or name.startswith(('harbour_', 'voyage_'))
            f = getattr(lib, ('boat_route_' if own else 'boat_route_chart_') + name)
            f.restype, f.argtypes = result, arguments
        _library = lib
    return _library


def points(items):
    return (Point * len(items))(*items)


def round_corners(items, radii):
    """(pieces, None): lines and arcs through the points ITEMS, each corner with the first of RADII that
    fits; or (None, the corner that none of them fits)."""
    capacity, count, corner = max(1, 2 * len(items)), ctypes.c_size_t(), Corner()
    pieces = (Piece * capacity)()
    result = library().boat_route_round(points(items), len(items), (ctypes.c_double * len(radii))(*radii),
                                        len(radii), pieces, capacity, count, corner)
    if result == CORNER:
        return None, corner
    if result != ROUNDED:
        raise ValueError(f'route rounding failed ({result})')
    return pieces[:count.value], None


class Chart:
    """The clearance chart of the water around ORIGIN. SHORE: edges ((x, z), (x, z)); WATER: triangles
    of three (x, z). A forked worker may use its copy freely."""

    def __init__(self, bounds, shore, water, origin):
        self.chart = None
        self.lib = library()
        shore, water = (array('d', (v for shape in shapes for p in shape for v in p)) for shapes in (shore, water))
        self.chart = self.lib.boat_route_chart_create(Water(
            *bounds, shore.buffer_info()[0], len(shore) // 4, water.buffer_info()[0], len(water) // 6,
            Point(*origin)))
        if not self.chart:
            raise ValueError('no route chart for this water')

    def __del__(self):
        if self.chart:
            self.lib.boat_route_chart_destroy(self.chart)

    def clear(self, x, z):
        return self.lib.boat_route_chart_clear(self.chart, x, z)

    def blocked(self, p, q, clearance):
        """(number, clearance) of the first sample of the segment P-Q under CLEARANCE, or None."""
        found = ctypes.c_double()
        n = self.lib.boat_route_chart_blocked(self.chart, Point(*p), Point(*q), clearance, found)
        return None if n < 0 else (n, found.value)

    def lattice(self, clearance):
        """(cells, columns, rows): 1 for each open lattice point, row by row."""
        columns, rows = ctypes.c_int(), ctypes.c_int()
        cells = self.lib.boat_route_chart_lattice(self.chart, clearance, columns, rows)
        if not cells:
            raise MemoryError
        nx, nz = columns.value, rows.value
        cells = ctypes.string_at(cells, (nx + 2) * (nz + 2))
        return b''.join(cells[nz + 3 + j::nz + 2][:nx] for j in range(nz)), nx, nz

    def search(self, start, goal, clearance, start_apron, goal_apron, avoid=()):
        """(result, points of the route)."""
        query = Query(Point(*start), Point(*goal), clearance, start_apron, goal_apron, points(avoid), len(avoid))
        capacity, count = 1024, ctypes.c_size_t()
        while True:
            path = (Point * capacity)()
            result = self.lib.boat_route_chart_search(self.chart, query, path, capacity, count)
            if result != CAPACITY:
                break
            capacity = count.value
        if result > CAPACITY:
            raise RuntimeError(f'route search failed ({result})')
        return result, [(p.x, p.z) for p in path[:count.value]]

    def straighten(self, path, clearance, reach):
        out = (Point * len(path))()
        n = self.lib.boat_route_chart_straighten(self.chart, points(path), len(path), clearance, reach, out)
        return [(p.x, p.z) for p in out[:n]]


def ignored(ids):
    return Ignore((ctypes.c_int * len(ids))(*ids), len(ids))


class Harbour:
    """The hulls at rest, by number, on the water of CHART. A stand is (x, z, heading), a hull
    (length, beam), and IGNORE the numbers of the hulls to look past."""

    def __init__(self, chart):
        self.harbour = None
        self.chart, self.lib = chart, library()      # the native harbour borrows the chart
        self.harbour = self.lib.boat_route_harbour_create(chart.chart)
        if not self.harbour:
            raise MemoryError

    def __del__(self):
        if self.harbour:
            self.lib.boat_route_harbour_destroy(self.harbour)

    def moor(self, number, stand, hull):
        if not self.lib.boat_route_harbour_moor(self.harbour, number, self.stand(stand), Hull(*hull)):
            raise ValueError(f'hull {hull} cannot rest at {stand}')

    def leave(self, number):
        self.lib.boat_route_harbour_leave(self.harbour, number)

    @staticmethod
    def stand(stand):
        x, z, heading = stand
        return Stand(Point(x, z), heading)

    def blocker(self, stand, hull, ignore=()):
        """BLOCK_CLEAR, BLOCK_SHORE or the number of the hull in the way."""
        return self.lib.boat_route_harbour_blocker(self.harbour, self.stand(stand), Hull(*hull), ignored(ignore))

    def sweep(self, pieces, hull, ignore=()):
        """(blocker, x, z) of the first blocked place along PIECES, or None."""
        where = Stand()
        blocker = self.lib.boat_route_harbour_sweep(self.harbour, (Piece * len(pieces))(*pieces), len(pieces),
                                                    Hull(*hull), ignored(ignore), where)
        return None if blocker == BLOCK_CLEAR else (blocker, where.at.x, where.at.z)

    def dockings(self, stand, hull, ignore=()):
        """(ways out, ways in): lists of piece lists, best first."""
        leave, enter = (Docking * DOCKINGS)(), (Docking * DOCKINGS)()
        leaves, enters = ctypes.c_size_t(), ctypes.c_size_t()
        self.lib.boat_route_harbour_dockings(self.harbour, self.stand(stand), Hull(*hull), ignored(ignore),
                                             leave, leaves, enter, enters)
        return tuple([list(d.pieces[:d.count]) for d in ways[:n.value]]
                     for ways, n in ((leave, leaves), (enter, enters)))

    def plan(self, call, arguments, clearance, searches, out):
        """The pieces of the native planner CALL, which fills OUT. SEARCHES: a c_int with the route
        searches left, or None. Raises RuntimeError with the reason when there is no safe voyage."""
        tries, pieces = Tries(), (Piece * VOYAGE_PIECES)()
        limits = Limits(clearance, searches and ctypes.pointer(searches), ctypes.pointer(tries))
        result = call(self.harbour, *arguments, limits, pieces, VOYAGE_PIECES, out)
        if result in VOYAGE_FAILURES:
            failed = ', '.join(f'{k} {getattr(tries, k)}' for k, _ in Tries._fields_ if getattr(tries, k))
            raise RuntimeError(VOYAGE_FAILURES[result] + (f' (failed tries: {failed})' if failed else ''))
        if result:
            raise ValueError(f'voyage planning failed ({result})')
        return pieces

    def join(self, start, end, aprons, hull, ignore, clearance, searches=None):
        """Pieces from the stand START to the stand END through open water."""
        count = ctypes.c_size_t()
        join = Join(self.stand(start), self.stand(end), *aprons, Hull(*hull), ignored(ignore))
        return self.plan(self.lib.boat_route_voyage_join, (join,), clearance, searches, count)[:count.value]

    def berth(self, berth):
        number, stand, hull = berth
        return Berth(number, self.stand(stand), Hull(*hull))

    def leg(self, start, end, clearance, searches=None):
        """(pieces, Voyage) from one berth to another, each (number, stand, hull)."""
        voyage = Voyage()
        pieces = self.plan(self.lib.boat_route_voyage_leg, (self.berth(start), self.berth(end)), clearance,
                           searches, voyage)
        return pieces[:voyage.count], voyage

    def trip(self, berth, far, clearance, searches=None):
        """(pieces, Voyage) from a berth to open water at FAR, round, and home."""
        voyage = Voyage()
        pieces = self.plan(self.lib.boat_route_voyage_trip, (self.berth(berth), Point(*far)), clearance,
                           searches, voyage)
        return pieces[:voyage.count], voyage
