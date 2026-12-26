"""The native site geometry (src/worldgen/site_ground.h) for the settlement planner.

Rectangles are (cx, cz, half_x, half_z, cos, sin), as in archipelago_settlements.
"""
import ctypes
import functools
import struct
from array import array

from worldgen import address, bind, doubles

OTHER, DOCK, BUILDING = range(3)                  # SiteKind
SAMPLES = 64                                      # SITE_FRONT_SAMPLES
OBSTACLE = struct.Struct('=6d2i')                 # SiteObstacle
NUMBER, SIZE, DATA = ctypes.c_double, ctypes.c_size_t, ctypes.c_void_p


class Point(ctypes.Structure):
    _fields_ = [('x', NUMBER), ('z', NUMBER)]


class Rect(ctypes.Structure):
    _fields_ = [(k, NUMBER) for k in ('x', 'z', 'half_x', 'half_z', 'c', 's')]


class Grid(ctypes.Structure):
    _fields_ = [('side', ctypes.c_int), ('cell', NUMBER), ('origin_i', NUMBER), ('origin_j', NUMBER),
                ('height', DATA), ('ground', DATA)]


class Query(ctypes.Structure):
    _fields_ = [('anchor', Point), ('toward', Point), ('facing', ctypes.c_bool), ('fit', ctypes.c_bool)] + [
        (k, NUMBER) for k in ('length', 'radius', 'spread', 'step')] + [('reserved', DATA), ('reserved_count', SIZE)]


class Front(ctypes.Structure):
    _fields_ = [(k, NUMBER) for k in ('score', 'x', 'z', 'angle', 'middle')] + [
        ('coast', NUMBER * SAMPLES), ('order', ctypes.c_uint32)]


@functools.cache
def library():
    flag, grid, query, number = ctypes.c_bool, ctypes.POINTER(Grid), ctypes.POINTER(Query), ctypes.POINTER(NUMBER)
    return bind((
        ('site_height', NUMBER, [grid, NUMBER, NUMBER]),
        ('site_surface', NUMBER, [grid, NUMBER, NUMBER]),
        ('site_uphill', Point, [grid, NUMBER, NUMBER, NUMBER, flag]),
        ('site_rects_overlap', flag, [Rect, Rect, NUMBER]),
        ('site_rects_hold', flag, [DATA, SIZE, NUMBER, NUMBER, NUMBER]),
        ('site_dry', flag, [grid, Rect, NUMBER, NUMBER, NUMBER]),
        ('site_wet', flag, [grid, Rect, NUMBER, NUMBER, NUMBER]),
        ('site_relief', None, [grid, Rect, NUMBER, number, number]),
        ('site_free', flag, [DATA, SIZE, Rect, NUMBER, ctypes.c_int]),
        ('site_path_clear', flag, [grid, DATA, SIZE, Point, Point, NUMBER]),
        ('site_shore_create', DATA, [grid, NUMBER, NUMBER, NUMBER, NUMBER]),
        ('site_shore_destroy', None, [DATA]),
        ('site_shore_covers', flag, [DATA, NUMBER, NUMBER]),
        ('site_shore_at', NUMBER, [DATA, NUMBER, NUMBER]),
        ('site_shore_least', NUMBER, [DATA, Rect, NUMBER, NUMBER]),
        ('site_front_samples', SIZE, [query]),
        ('site_front_limit', SIZE, [query]),
        ('site_fronts', SIZE, [grid, DATA, query, ctypes.POINTER(Front)])))


class Rects:
    """A fixed set of rectangles."""

    def __init__(self, rects):
        self.count, self.data = len(rects), doubles(v for r in rects for v in r)

    def hold(self, x, z, pad):
        """Whether X/Z is in any of them, grown by PAD."""
        return library().site_rects_hold(address(self.data), self.count, x, z, pad)


class Obstacles(list):
    """What the plans must keep clear of: (rect, tag) in world coordinates. A 'dock:NAME' belongs to the
    settlement NAME; 'house' and 'shed' are buildings. A packed copy follows every change."""

    def __init__(self):
        super().__init__()
        self.packed, self.owners = array('B'), {}

    def pack(self, item):
        rect, tag = item
        kind, owner = OTHER, -1
        if tag.startswith('dock:'):
            kind, owner = DOCK, self.owners.setdefault(tag[5:], len(self.owners))
        elif tag in ('house', 'shed'):
            kind = BUILDING
        self.packed.frombytes(OBSTACLE.pack(*rect, kind, owner))

    def append(self, item):
        super().append(item)
        self.pack(item)

    def __iadd__(self, items):
        for item in items:
            self.append(item)
        return self

    extend = __iadd__

    def remove(self, item):
        del self[self.index(item)]

    def __delitem__(self, at):
        super().__delitem__(at)
        if isinstance(at, slice) and at.stop is None and at.step is None:
            del self.packed[len(self) * OBSTACLE.size:]
            return
        self.packed = array('B')
        for item in self:
            self.pack(item)

    # The packed copy would miss these.
    insert = pop = clear = sort = reverse = __setitem__ = __imul__ = None

    def free(self, rect, margin, own=None):
        """RECT keeps MARGIN from all of them; docks need only 0.05 m, and OWN's docks may be touched."""
        return library().site_free(address(self.packed), len(self), Rect(*rect), margin,
                                   self.owners.get(own, -1))


class Ground:
    """The height field and the shaped ground of a world, square grids of SIDE cells in atlas order."""

    def __init__(self, side, cell, origin, height, ground):
        self.height_mm, self.shaped = array('i', height), doubles(ground)
        if side < 2 or len(self.height_mm) != side * side or len(self.shaped) != side * side:
            raise ValueError('height grids of the wrong size')
        self.lib = library()
        self.grid = Grid(side, cell, *origin, address(self.height_mm), address(self.shaped))

    def height(self, x, z):
        return self.lib.site_height(self.grid, x, z)

    def surface(self, x, z):
        return self.lib.site_surface(self.grid, x, z)

    def uphill(self, x, z, reach, shaped=False):
        up = self.lib.site_uphill(self.grid, x, z, reach, shaped)
        return up.x, up.z

    def dry(self, rect, floor, step, pad):
        return self.lib.site_dry(self.grid, Rect(*rect), floor, step, pad)

    def wet(self, rect, depth, step, pad):
        return self.lib.site_wet(self.grid, Rect(*rect), depth, step, pad)

    def relief(self, rect, step):
        """(lowest, highest) shaped ground under RECT."""
        low, high = NUMBER(), NUMBER()
        self.lib.site_relief(self.grid, Rect(*rect), step, low, high)
        return low.value, high.value

    def path_clear(self, obstacles, a, b, width=None):
        return self.lib.site_path_clear(self.grid, address(obstacles.packed), len(obstacles), Point(*a),
                                        Point(*b), width or 0)

    def fronts(self, shore, anchor, length, radius, spread, step, reserved, toward=None, fit=False):
        """Straight runs of coast, best first: (score, x, z, angle, middle, local x of the coast)."""
        reserved = Rects(reserved)
        query = Query(Point(*anchor), Point(*(toward or (0, 0))), bool(toward), fit, length, radius, spread,
                      step, address(reserved.data), reserved.count)
        samples, limit = self.lib.site_front_samples(query), self.lib.site_front_limit(query)
        if not limit:
            raise ValueError('a front out of range')
        fronts = (Front * limit)()
        count = self.lib.site_fronts(self.grid, shore.shore, query, fronts)
        return [(f.score, f.x, f.z, f.angle, f.middle, f.coast[:samples]) for f in fronts[:count]]


class Shore:
    """Signed distance to the coast on a local grid: positive on land, negative in water."""

    def __init__(self, ground, x, z, radius, step=4.0):
        self.shore = None
        self.key, self.lib = (x, z, radius, step), library()
        self.shore = self.lib.site_shore_create(ground.grid, x, z, radius, step)
        if not self.shore:
            raise ValueError('no shore grid of this size')

    def __del__(self):
        if self.shore:
            self.lib.site_shore_destroy(self.shore)

    def covers(self, x, z):
        return self.lib.site_shore_covers(self.shore, x, z)

    def at(self, x, z):
        return self.lib.site_shore_at(self.shore, x, z)

    def least(self, rect, step, pad):
        return self.lib.site_shore_least(self.shore, Rect(*rect), step, pad)
