"""The settlements of an atlas bake, as src/worldgen/settle.h has them.

The native planner works on the bare height field, before the water is meshed. `Planner` prepares its
brief and turns its plans, or those of a recipe's `layout` file, into plain data: houses, boathouses,
docks, berths, footways and props, each with a world position and a heading.

Simulation X/Z throughout (x = -east). A rectangle is (cx, cz, half_x, half_z, cos, sin) where the
local x axis is (cos, sin).
"""
import ctypes
import functools
import json
import math
from pathlib import Path

import site_ground
from worldgen import address, bind, doubles

ROLES = ('village', 'marina', 'fishing', 'boathouse')
# Length and beam. In the order of SettleBoat.
BOATS = {'SKIFF': (4.5, 1.9), 'RUNABOUT': (5.8, 2.15), 'SAILBOAT': (8.4, 2.65),
         'CRUISER': (7.6, 2.8), 'SPEEDBOAT': (8.1, 2.25), 'SAILBOAT_7M': (7.0, 2.35),
         'WORKBOAT': (11.0, 3.7)}
DECK = 1.6                    # SETTLE_DECK
DECK_HALF = 2.1               # SETTLE_DOCK_HALF
BERTH_CAP = 128               # BOAT_SCENE_BERTHS: moored hulls the scene definition can hold
PLATFORM, HALL_ROOF = (138, 138, 132), (110, 118, 124)
# G0 capacity targets (docs/PROCEDURAL_WORLD_PLAN.md): 2-4 villages, 3-6 marinas, 1-2 fishing
# harbours, 15+ boathouse groups. The planner aims at these quotas and reports what it reaches.
QUOTA = {'village': 3, 'marina': 4, 'fishing': 2, 'boathouse': 15}
NUMBER, I32, FLAG, SIZE = ctypes.c_double, ctypes.c_int32, ctypes.c_bool, ctypes.c_size_t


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


class Colour(ctypes.Structure):
    _fields_ = [(k, ctypes.c_uint8) for k in 'rgb']


Point, Rect = site_ground.Point, site_ground.Rect


class Site(ctypes.Structure):
    _fields_ = [('role', I32), ('rank', I32), ('approach', Point), ('shore', Point), ('last', FLAG),
                ('excluded', FLAG)]


class Route(ctypes.Structure):
    _fields_ = [('first', I32), ('count', I32), ('hull_m', NUMBER)]


class Brief(ctypes.Structure):
    _fields_ = [('ground', site_ground.Grid), ('seed', ctypes.c_uint32), ('sites', ctypes.POINTER(Site)),
                ('site_count', SIZE), ('routes', ctypes.POINTER(Route)), ('route_count', SIZE),
                ('route_points', ctypes.c_void_p), ('quota', I32 * 4)]


class Line(ctypes.Structure):
    _fields_ = [('a', Point), ('b', Point)]


class House(ctypes.Structure):
    _fields_ = [('rect', Rect), ('angle', NUMBER), ('relief', NUMBER), ('door', Point), ('joined', FLAG),
                ('colour', Colour)]


class Shed(ctypes.Structure):
    _fields_ = [('rect', Rect), ('angle', NUMBER), ('floor', NUMBER), ('relief', NUMBER), ('open_bay', FLAG), ('hall', FLAG),
                ('colour', Colour)]


class Berth(ctypes.Structure):
    _fields_ = [('at', Point), ('aft', Point), ('bow', Point), ('heading', NUMBER), ('boat', I32),
                ('visitor', FLAG), ('hull', Colour), ('trim', Colour)]


class Platform(ctypes.Structure):
    _fields_ = [('rect', Rect), ('angle', NUMBER), ('top', NUMBER)]


class Prop(ctypes.Structure):
    _fields_ = [('at', Point), ('angle', NUMBER), ('y', NUMBER), ('crates', I32), ('colour', Colour)]


class Wharf(ctypes.Structure):
    _fields_ = [('angle', NUMBER), ('bend', NUMBER), ('length', NUMBER), ('docks', I32), ('curved', FLAG)]


class Settlement(ctypes.Structure):
    _fields_ = [('name', ctypes.c_char * 12), ('role', I32), ('rank', I32), ('centre', Point)] + [
        (k + '_count', I32) for k in ('house', 'shed', 'dock', 'berth', 'path', 'prop', 'platform')] + [
        ('unjoined', I32), ('look', I32), ('houses', House * 56), ('sheds', Shed * 11), ('docks', Line * 16),
        ('berths', Berth * 16), ('paths', Line * 80), ('props', Prop * 19), ('platform', Platform),
        ('wharf', Wharf)]


class Block(ctypes.Structure):
    _fields_ = [('at', Point), ('clear_m', NUMBER), ('need_m', NUMBER), ('hull_m', NUMBER),
                ('blocked', FLAG), ('end', FLAG)]

    def report(self):
        """Where docks squeeze a route, or None."""
        return dict(at=[round(self.at.x), round(self.at.z)], clear_m=round(self.clear_m, 1),
                    need_m=round(self.need_m, 1), hull_m=round(self.hull_m), apron=self.end) \
            if self.blocked else None


class Drop(ctypes.Structure):
    _fields_ = [('role', I32), ('rank', I32), ('fault', I32), ('block', Block)]


class Settled(ctypes.Structure):
    _fields_ = [('count', I32), ('drop_count', I32), ('start', Block), ('plans', Settlement * 32),
                ('drops', Drop * 120)]


FAULTS = ('no_fit', 'blocks_passage', 'too_few_parcels')    # SettleFault


@functools.cache
def library():
    return bind((('settle_blocked', Block, [ctypes.POINTER(Brief), ctypes.POINTER(Line), SIZE]),))


class Plan:
    """Everything one settlement adds, in world coordinates."""

    def __init__(self, name, role, centre, site):
        self.name, self.role, self.centre, self.site = name, role, centre, site
        self.houses, self.sheds, self.docks, self.berths = [], [], [], []
        self.paths, self.props, self.platforms, self.rows = [], [], [], []
        self.wharf = None

    def add_house(self, x, z, width, depth, angle, colour, door=None):
        self.houses.append(dict(x=x, z=z, width=width, depth=depth, angle=angle, colour=tuple(colour),
                                rect=make_rect(x, z, width, depth, angle), door=door))

    def add_shed(self, x, z, length, width, angle, colour, floor, open_bay, hall):
        self.sheds.append(dict(x=x, z=z, length=length, width=width, angle=angle, colour=tuple(colour),
                               rect=make_rect(x, z, length, width, angle), base=floor, open_bay=open_bay,
                               roof=HALL_ROOF if hall else None))

    def add_berth(self, x, z, heading, boat, visitor, aft, bow, hull, trim):
        length, beam = BOATS[boat]
        self.berths.append(dict(
            x=x, z=z, heading=heading, recipe=boat, visitor=visitor, ties=[tuple(aft), tuple(bow)],
            deck=DECK, paint=(tuple(hull), tuple(trim)), site=self.name,
            hull=make_rect(x, z, length + .6, beam + .5, math.atan2(-math.cos(heading), math.sin(heading)))))

    def add_platform(self, x, z, depth, length, angle, top):
        self.platforms.append(dict(rect=make_rect(x, z, depth, length, angle), angle=angle, top=top,
                                   colour=PLATFORM))

    def add_prop(self, x, z, angle, y, crates, colour):
        """A stack of CRATES on Y, or without any a workshop yard."""
        self.props.append(dict(kind='crates', pos=(x, z), angle=angle, y=y, count=crates, colour=tuple(colour))
                          if crates else dict(kind='workshop', pos=(x, z), angle=angle))


def dock_rect(start, end):
    return make_rect((start[0] + end[0]) / 2, (start[1] + end[1]) / 2, math.dist(start, end),
                     2 * DECK_HALF, math.atan2(end[1] - start[1], end[0] - start[0]))


class Planner:
    """The settlements of one world: `plans` with the start's harbour first, every dock, the sites
    `dropped` and why, and the coarse ROUTES ((points, hull radius) in simulation X/Z) that no dock may
    squeeze. SITES are those of `select_sites`, GROUND a site_ground.Ground."""

    def __init__(self, seed, routes, ground, sites):
        self.seed, self.ground = seed, ground
        self.sites = {(s['role'], s['rank']): s for role in ROLES for s in sites[role]}
        self.plans, self.docks, self.dropped, self.spawn = [], [], [], None
        self.layout, self.rows = None, {}
        # The start's own water, and what a recipe adds.
        self.keep_out = [make_rect(0, 0, 60, 60, 0), make_rect(0, -60, 40, 160, 0)]
        routes = [r for r in routes if len(r[0]) > 1]
        self.points = doubles(v for points, _ in routes for p in points for v in p)
        self.routes, first = (Route * len(routes))(), 0
        for route, (points, hull) in zip(self.routes, routes):
            route.first, route.count, route.hull_m = first, len(points), hull
            first += len(points)

    def brief(self):
        table = (Site * len(self.sites))(*(
            Site(ROLES.index(s['role']), s['rank'], Point(*s['approach']), Point(*s['shore']), s['failing'])
            for s in self.sites.values()))
        return Brief(self.ground.grid, self.seed, table, len(table), self.routes, len(self.routes),
                     address(self.points), (I32 * 4)(*(QUOTA[r] for r in ROLES)))

    def blocked(self, docks):
        """Where DOCKS, (start, end) pairs, squeeze a route most, or None."""
        lines = (Line * len(docks))(*(Line(Point(*a), Point(*b)) for a, b in docks))
        return library().settle_blocked(self.brief(), lines, len(docks)).report()

    def read(self, world, docks):
        """Take the settlements and all the DOCKS of the finished WORLD (Settled)."""
        xz, rgb = (lambda p: (p.x, p.z)), (lambda c: (c.r, c.g, c.b))
        place = lambda it: (it.rect.x, it.rect.z, 2 * it.rect.half_x, 2 * it.rect.half_z, it.angle)
        self.docks = docks
        for n, s in enumerate(world.plans[:world.count]):
            plan = Plan(s.name.decode(), ROLES[s.role], xz(s.centre), self.sites[ROLES[s.role], s.rank])
            for h in s.houses[:s.house_count]:
                plan.add_house(*place(h), rgb(h.colour), xz(h.door) if h.joined else None)
                plan.houses[-1]['plinth'] = h.relief
            for h in s.sheds[:s.shed_count]:
                plan.add_shed(*place(h), rgb(h.colour), h.floor, h.open_bay, h.hall)
                plan.sheds[-1]['plinth'] = h.relief
            for b in s.berths[:s.berth_count]:
                plan.add_berth(b.at.x, b.at.z, b.heading, tuple(BOATS)[b.boat], b.visitor, xz(b.aft), xz(b.bow),
                               rgb(b.hull), rgb(b.trim))
            if s.platform_count:
                plan.add_platform(*place(s.platform), s.platform.top)
            for p in s.props[:s.prop_count]:
                plan.add_prop(*xz(p.at), p.angle, p.y, p.crates, rgb(p.colour))
            plan.docks = [(xz(d.a), xz(d.b)) for d in s.docks[:s.dock_count]]
            plan.paths = [(xz(d.a), xz(d.b)) for d in s.paths[:s.path_count]]
            for dock, first, count, width in self.rows.get(n, ()):
                plan.rows.append(dict(wharf=plan.docks[dock], sheds=plan.sheds[first:first + count], width=width))
            if s.wharf.docks:
                plan.wharf = dict(normal_degrees=round(math.degrees(s.wharf.angle), 1),
                                  bend_m=round(s.wharf.bend, 1), docks=s.wharf.docks,
                                  length_m=round(s.wharf.length, 1), curved_fit=s.wharf.curved)
            self.plans.append(plan)
        self.spawn = dict(role=self.plans[0].role, rank=self.plans[0].site['rank'], blocks=world.start.report())
        for d in world.drops[:world.drop_count]:
            site, block = self.sites[ROLES[d.role], d.rank], d.block.report()
            self.dropped.append(dict(role=site['role'], rank=d.rank, shore=[round(v, 1) for v in site['shore']],
                                     reason=FAULTS[d.fault], **(dict(at=block) if block else {})))

    def load(self, path, hillside=False, dressed=False):
        """Take the settlements of a layout file. HILLSIDE takes the other houses and footways of a village that
        has them. DRESSED takes the villages too that only a dressed world has."""
        doc = json.loads(Path(path).read_text())
        if doc['seed'] != self.seed:
            raise ValueError(f'{path} is for seed {doc["seed"]}')
        settlements = doc['settlements'] + (doc['dressed'] if dressed else [])
        self.layout = (Settlement * len(settlements))()
        for n, (s, p) in enumerate(zip(self.layout, settlements)):
            homes = p['hillside'] if hillside and 'hillside' in p else p
            s.name, s.role, s.rank, s.centre = p['name'].encode(), ROLES.index(p['role']), p['rank'], Point(*p['centre'])
            fill(s, 'house', [House(rect(*h[:5]), h[4], 0, Point(*(h[6] if len(h) > 6 else (0, 0))), len(h) > 6,
                                    Colour(*h[5])) for h in homes.get('houses', ())])
            fill(s, 'shed', [Shed(rect(*h[:5]), h[4], h[6], 0, h[7], h[8], Colour(*h[5]))
                             for h in p.get('sheds', ())])
            fill(s, 'berth', [Berth(Point(x, z), Point(*aft), Point(*bow), heading, list(BOATS).index(boat), visitor,
                                    Colour(*hull), Colour(*trim))
                              for x, z, heading, boat, visitor, aft, bow, hull, trim in p.get('berths', ())])
            fill(s, 'prop', [Prop(Point(x, z), angle, y, crates, Colour(*colour))
                             for x, z, angle, y, crates, colour in p.get('props', ())])
            for q in p.get('platforms', ()):
                s.platform, s.platform_count = Platform(rect(*q[:5]), q[4], q[5]), 1
            fill(s, 'dock', [Line(Point(a, b), Point(c, d)) for a, b, c, d in p['docks']])
            fill(s, 'path', [Line(Point(a, b), Point(c, d)) for a, b, c, d in homes.get('paths', ())])
            self.rows[n] = p.get('rows', ())


def rect(x, z, width, depth, angle):
    return Rect(*make_rect(x, z, width, depth, angle))


def fill(settlement, kind, items):
    """Put ITEMS in the array of KIND, which raises an error when it has too little room."""
    getattr(settlement, kind + 's')[:len(items)] = items
    setattr(settlement, kind + '_count', len(items))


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
                                failing=s['approach'] in world.failing_sites))
        out[role] = entries
    return out
