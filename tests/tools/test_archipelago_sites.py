#!/usr/bin/env python3
"""G3a: site fitting on synthetic coasts (docs/PROCEDURAL_WORLD_PLAN.md, step G3).

Fast fixtures for the shore-local frames and checks of tools/archipelago_settlements.py: a wharf
fitted to a curved cove with fingers on the local normal, a steep parcel that takes no house, a
dock that squeezes a coarse route and a site that is dropped for it, and the berth cap.
No clock and no files.
"""
import heapq
import math
from pathlib import Path
import random
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import archipelago_settlements as settle  # noqa: E402
import site_ground  # noqa: E402


class Coast:
    """Minimal world for the Planner: `height(x, z)` is the elevation field (land above 0), sampled
    every 4 m over 1 km each way."""

    def __init__(self, height, seed=1):
        self.height, self.seed = height, seed

    def site_ground(self):
        heights = [self.height(1000 - 4 * i, 1000 - 4 * j) for j in range(501) for i in range(501)]
        return site_ground.Ground(501, 4, (250, 250), [round(1000 * h) for h in heights],
                                  [max(h, 0.0) for h in heights])


def cove(radius=60.0):
    """Water inside a round cove of RADIUS about the origin, land around it; the shore is the
    circle, its inland normal points away from the origin."""
    return Coast(lambda x, z: math.hypot(x, z) - radius)


def straight(slope=0.05):
    """A straight coast at x = 0 (water for x < 0), rising by SLOPE per metre inland."""
    return Coast(lambda x, z: x * slope if x > 0 else x * 0.5)


class WharfFit(unittest.TestCase):
    def test_wharf_follows_a_curved_cove(self):
        world = cove(60.0)
        planner = settle.Planner(world)
        anchor = (60.0, 0.0)
        shore = planner.shore(dict(shore=anchor), 170)
        wharves = settle.wharf_options(planner, shore, anchor, 52.0)
        self.assertTrue(wharves, 'a 52 m wharf fits a 60 m radius cove')
        wharf = wharves[0]
        # every dock end lies on the coast contour (the cove's circle, within the 2.2 m step)
        for start, end in wharf.docks():
            for p in (start, end):
                self.assertLess(abs(math.hypot(*p) - 60.0), 3.5, p)
        # the docks step with the arc: the run is not one straight line
        offsets = [x for _, _, x in wharf.segments]
        self.assertGreater(max(offsets) - min(offsets), 0.8)
        self.assertGreaterEqual(len(wharf.segments), 4)

    def test_fingers_stand_on_the_local_shore_normal(self):
        world = cove(70.0)
        planner = settle.Planner(world)
        anchor = (70.0, 0.0)
        shore = planner.shore(dict(shore=anchor), 170)
        plan = settle.plan_marina(planner, 'TEST', dict(shore=anchor, role='marina', rank=0), 3)
        self.assertIsNotNone(plan, 'the marina fits the cove')
        fingers = [d for d in plan.docks if math.dist(*d) > 14.0]
        self.assertTrue(fingers, 'fingers were built')
        for start, end in fingers:
            mid = ((start[0] + end[0]) / 2, (start[1] + end[1]) / 2)
            normal = math.atan2(mid[1], mid[0])                       # the cove's radial direction
            along = math.atan2(end[1] - start[1], end[0] - start[0])
            off = abs((math.degrees(along - normal) + 90) % 180 - 90)
            self.assertLess(off, 32.0, 'finger %s is %.0f degrees off the local normal' % (mid, off))

    def test_straight_coast_keeps_the_pilot_layout(self):
        world = straight()
        planner = settle.Planner(world)
        shore = planner.shore(dict(shore=(0.0, 0.0)), 170)
        wharves = settle.wharf_options(planner, shore, (0.0, 0.0), 52.0)
        self.assertTrue(wharves)
        self.assertFalse(getattr(wharves[0], 'curved', True), 'straight frontage is tried first')


class Parcels(unittest.TestCase):
    def houses(self, world, shore_at=(0.0, 0.0)):
        planner = settle.Planner(world)
        shore = planner.shore(dict(shore=shore_at), 250)
        plan = settle.Plan('T', 'village', shore_at)
        centre = (shore_at[0] + 45, shore_at[1])
        planner.houses(plan, shore, centre, 30, random.Random(3), 190, spacing=5.5)
        return plan.houses

    def test_gentle_rock_takes_houses_with_plinths_within_four_metres(self):
        houses = self.houses(straight(0.09))
        self.assertGreaterEqual(len(houses), 10)
        self.assertLessEqual(max(h['plinth'] for h in houses), settle.PLINTH_MAX)

    def test_a_steep_parcel_takes_no_house(self):
        # a 60 percent slope: every footprint spans well over the 3.4 m ground range
        self.assertEqual(self.houses(straight(0.6)), [])


class Blocking(unittest.TestCase):
    ROUTE = ([(-300.0, 0.0), (300.0, 0.0)], 10)

    def test_a_pier_across_a_route_squeezes_it(self):
        index = settle.RouteIndex([self.ROUTE])
        pier = [((-20.0, 400.0), (-20.0, 6.0))]                    # a finger reaching the route
        found = index.blocked(pier)
        self.assertIsNotNone(found)
        self.assertLess(found['clear_m'], found['need_m'])
        self.assertFalse(found['apron'])

    def test_a_distant_pier_and_the_route_ends_pass(self):
        index = settle.RouteIndex([self.ROUTE])
        self.assertIsNone(index.blocked([((-20.0, 400.0), (-20.0, 60.0))]))
        # within 130 m of a route end only the hull itself must clear
        near_end = [((280.0, 400.0), (280.0, 16.0))]
        self.assertIsNone(index.blocked(near_end))
        self.assertIsNotNone(index.blocked([((280.0, 400.0), (280.0, 8.0))]))

    def test_a_site_that_blocks_a_passage_is_dropped_for_the_next(self):
        # A straight coast (land from x = 60) with the spawn village at the origin and two marina
        # sites 600 m either way. A coarse route runs along x = 30 past the north site, 300 m
        # from either end: its fingers would reach into it, so that site is dropped.
        world = Coast(lambda x, z: (x - 60.0) * 0.05 if x > 60.0 else (x - 60.0) * 0.5)
        world.S = 3000
        world.reachable = None
        world.to_sim = lambda gx, gy: (gx, gy - 1000)
        world.in_crop = lambda x, y: True

        def site(sx, sz, shore_x):
            return dict(x=shore_x, y=sz + 1000, score=1.0, approach=(sz + 1000) * 3000 + sx)
        world.atlas_sites = {'village': [site(0, 0, 60)],
                             'marina': [site(30, 600, 60), site(30, -600, 60)],
                             'fishing': [], 'boathouse': []}
        world.reachable = {s['approach'] for lst in world.atlas_sites.values() for s in lst}
        names = {'village': ['ONE', 'TWO'], 'marina': ['NORTH', 'SOUTH'], 'fishing': ['F'], 'boathouse': ['B']}
        route = ([(30.0, 300.0), (30.0, 900.0)], 10)
        planner = settle.plan(world, names, group_count=0, routes=[route],
                              quota={'village': 1, 'marina': 1, 'fishing': 0, 'boathouse': 0})
        marinas = [p for p in planner.plans if p.role == 'marina']
        self.assertEqual(len(marinas), 1)
        self.assertLess(marinas[0].centre[1], 0, 'the southern site was used')
        self.assertEqual(marinas[0].name, 'NORTH', 'the first marina made takes the first name')
        dropped = [d for d in planner.dropped if d['role'] == 'marina']
        self.assertEqual([(d['rank'], d['reason']) for d in dropped], [(0, 'blocks_passage')])
        self.assertLess(dropped[0]['at']['clear_m'], dropped[0]['at']['need_m'])
        # without the route the northern site is the first marina
        free = settle.plan(world, names, group_count=0, routes=[],
                           quota={'village': 1, 'marina': 1, 'fishing': 0, 'boathouse': 0})
        self.assertGreater([p for p in free.plans if p.role == 'marina'][0].centre[1], 0)
        self.assertEqual(free.dropped, [])


class BerthCap(unittest.TestCase):
    def test_a_site_past_its_limit_keeps_a_bare_finger(self):
        world = straight()
        planner = settle.Planner(world)
        planner.plans.append(settle.Plan('SPAWN', 'village', (0.0, 0.0)))   # the first plan is the spawn
        planner.limits = {'marina': 0}
        plan = planner.new_plan('M', 'marina', (0.0, 0.0))
        self.assertEqual(planner.berths_left(plan), 0)
        planner.limits = {'marina': 2}
        plan = planner.new_plan('M', 'marina', (0.0, 0.0))
        self.assertEqual(planner.berths_left(plan), 2)
        plan.berths = [{}, {}]
        self.assertEqual(planner.berths_left(plan), 0)

    def test_the_scene_cap_is_shared(self):
        planner = settle.Planner(straight())
        others = settle.Plan('A', 'village', (0, 0))
        others.berths = [{}] * settle.BERTH_CAP
        planner.plans.append(others)
        plan = settle.Plan('B', 'marina', (0, 0))
        self.assertEqual(planner.berths_left(plan), 0)

    def test_a_bent_wharf_turns_its_docks_and_joins_them(self):
        # G3b: x(z) bends by 2 m over 36 m; with `smooth` the docks join at knots and turn.
        fr = settle.Frame(0.0, 0.0, 0.0)
        segments = [(0.0, 12.0, 0.0), (12.0, 24.0, 1.0), (24.0, 36.0, 2.0)]
        stepped = settle.Wharf(fr, segments)
        turned = settle.Wharf(fr, segments, smooth=True)
        self.assertIsNone(stepped.knots)
        self.assertEqual(len(turned.docks()), len(stepped.docks()))
        angles = [math.atan2(b[1] - a[1], b[0] - a[0]) for a, b in turned.docks()]
        self.assertLess(max(angles) - min(angles), math.radians(10))
        self.assertGreater(max(angles) - min(angles), math.radians(1))
        # continuous: each dock starts within 1 m of where the last ended, and x(z) is linear
        for (a, b), (c, d) in zip(turned.docks(), turned.docks()[1:]):
            self.assertLess(math.dist(b, c), 1.0)
        self.assertAlmostEqual(turned.x(18.0), 1.0, places=6)   # knots (12, .5) and (24, 1.5)
        # a straight run keeps its single stepped description
        flat = settle.Wharf(fr, [(0.0, 12.0, 1.0), (12.0, 24.0, 1.2)], smooth=True)
        self.assertIsNone(flat.knots)

    def test_ribbon_cutters_share_the_joint_edge(self):
        import archipelago_atlas_bake as bake
        world = bake.AtlasWorld.__new__(bake.AtlasWorld)
        world.ribbon = True
        # two docks 0.6 m apart end to end, 0.5 degrees off line: the rectangles would cross at a
        # sliver, the ribbon cuts share one edge
        world.docks = [((0.0, 0.0), (11.5, 0.0)), ((10.9, 0.05), (22.4, 0.2)), ((50.0, 40.0), (50.0, 52.0))]
        cutters = world.dock_cutters()
        self.assertEqual(len(cutters), 3)
        first, second = cutters[0], cutters[1]
        shared = set(first) & set(second)
        self.assertEqual(len(shared), 2)
        self.assertEqual(len(cutters[2]), 4)
        world.ribbon = False
        self.assertEqual(len(world.dock_cutters()), 3)


class Plain:
    """Plain definitions of the native site geometry (src/worldgen/site_ground.h)."""

    def __init__(self, side, cell, origin, height, ground):
        self.side, self.cell, self.origin, self.grids = side, cell, origin, (height, ground)

    def sample(self, grid, x, z):
        u, v, n = self.origin[0] - x / self.cell, self.origin[1] - z / self.cell, self.side
        i, j = (min(max(math.floor(w), 0), n - 2) for w in (u, v))
        u, v, k = u - i, v - j, j * n + i
        return ((grid[k] * (1 - u) + grid[k + 1] * u) * (1 - v)
                + (grid[k + n] * (1 - u) + grid[k + n + 1] * u) * v)

    def height(self, x, z):
        return (self.sample(self.grids[0], x, z) - .5) / 1000

    def surface(self, x, z):
        return self.sample(self.grids[1], x, z)

    def uphill(self, x, z, h, shaped=False):
        f = self.surface if shaped else self.height
        gx, gz = f(x + h, z) - f(x - h, z), f(x, z + h) - f(x, z - h)
        length = math.hypot(gx, gz)
        return (gx / length, gz / length) if length > 1e-6 else (1.0, 0.0)

    def dry(self, rect, floor, step, pad):
        return all(self.height(*p) > floor for p in settle.rect_points(rect, step, pad))

    def wet(self, rect, depth, step, pad):
        return all(self.height(*p) <= -depth for p in settle.rect_points(rect, step, pad))

    def relief(self, rect, step):
        heights = [self.surface(*p) for p in settle.rect_points(rect, step)]
        return min(heights), max(heights)

    def path_clear(self, obstacles, a, b, width=None):
        length = math.dist(a, b)
        n = max(2, int(length / 2.5))
        buildings = [rect for rect, tag in obstacles if tag in ('house', 'shed')]
        points = [(a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n) for k in range(n + 1)]
        if width:
            strip = settle.make_rect((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, length, width,
                                     math.atan2(b[1] - a[1], b[0] - a[0]))
            met = any(settle.rect_overlap(strip, rect, .25) for rect in buildings)
        else:
            met = any(settle.point_in_rect(rect, *p, .9) for rect in buildings for p in points[1:-1])
        return (not met and all(self.height(*p) >= .6 for p in points)
                and abs(self.surface(*b) - self.surface(*a)) / max(length, 1) < .3)

    def coast_x(self, fr, z):
        wet = [self.height(*fr.world(float(k), z)) <= 0 for k in range(-30, 31)]
        return wet.index(False) - 30.5 if wet[0] and not all(wet) else None

    def fronts(self, shore, anchor, length, radius, spread, step, reserved, toward=None, fit=False):
        found, r = [], int(radius / 6)
        for i in range(-r, r + 1):
            for j in range(-r, r + 1):
                x, z = anchor[0] + i * 6.0, anchor[1] + j * 6.0
                if not shore.covers(x, z) or abs(shore.at(x, z)) > 3.0:
                    continue
                if any(settle.point_in_rect(rect, x, z, 6) for rect in reserved):
                    continue
                nx, nz = self.uphill(x, z, 10.0)
                if toward and (toward[0] - x) * nx + (toward[1] - z) * nz <= 0:
                    continue
                fr = settle.Frame(x, z, math.atan2(nz, nx))
                zs = [-length / 2 + k * step for k in range(int(length / step) + 1)]
                xs = [self.coast_x(fr, zz) for zz in zs]
                points = [(zz, v) for zz, v in zip(zs, xs) if v is not None]
                if fit and len(points) >= 3 and (None in xs or max(xs) - min(xs) > spread):
                    mz, mx = (sum(p[k] for p in points) / len(points) for k in (0, 1))
                    var = sum((p[0] - mz) ** 2 for p in points)
                    fr = settle.Frame(x, z, fr.angle - math.atan(
                        sum((p[0] - mz) * (p[1] - mx) for p in points) / var))
                    xs = [self.coast_x(fr, zz) for zz in zs]
                if None not in xs and max(xs) - min(xs) <= spread:
                    found.append((math.dist((x, z), anchor) / 100.0 + 0.2 * (max(xs) - min(xs)),
                                  x, z, fr.angle, (max(xs) + min(xs)) / 2, xs))
        return sorted(found, key=lambda front: front[0])


def plain_shore(ground, x, z, radius, step):
    """The grid of a shore, row by row: shortest paths to the other side over the eight neighbours."""
    n = int(2 * radius / step) + 1
    wet = [[ground.height(x - radius + i * step, z - radius + j * step) <= 0 for i in range(n)] for j in range(n)]

    def spread(source):
        best = {p: 0.0 for p in source}
        pending = [(0.0, p) for p in source]
        while pending:
            d, (i, j) = heapq.heappop(pending)
            if d > best[i, j]:
                continue
            for di, dj in ((-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1)):
                p, to = (i + di, j + dj), d + (step * 1.4142 if di and dj else step)
                if 0 <= p[0] < n and 0 <= p[1] < n and to < best.get(p, 1e9):
                    best[p] = to
                    heapq.heappush(pending, (to, p))
        return best
    sea, land = ([(i, j) for j in range(n) for i in range(n) if wet[j][i] == w] for w in (True, False))
    from_sea, from_land = spread(sea), spread(land)
    return [step / 2 - from_land[i, j] if wet[j][i] else from_sea[i, j] - step / 2 for j in range(n) for i in range(n)]


class SiteGround(unittest.TestCase):
    """The native geometry gives the answers of the plain definitions."""

    @classmethod
    def setUpClass(cls):
        rng, n = random.Random(8), 40
        height = []
        for j in range(n):
            for i in range(n):
                h = 3000 * math.sin(i / 5) + 2500 * math.cos(j / 6 + i / 11) + rng.randrange(-300, 300)
                height.append(round(h if h > 0 else 3 * h))
        shaped = [max(.5, h / 1000 * rng.uniform(1, 1.3)) for h in height]
        cls.size = (n, 16, (21, 17), height, shaped)
        cls.plain, cls.native = Plain(*cls.size), site_ground.Ground(*cls.size)

    def rects(self, count, seed, size=(1, 15)):
        rng = random.Random(seed)
        return [settle.make_rect(rng.uniform(-280, 330), rng.uniform(-340, 260), rng.uniform(*size),
                                 rng.uniform(*size), rng.uniform(-4, 4)) for _ in range(count)]

    def test_heights(self):
        rng = random.Random(1)
        for _ in range(3000):
            x, z, reach = rng.uniform(-420, 420), rng.uniform(-420, 420), rng.uniform(1, 20)
            for name in ('height', 'surface'):
                self.assertEqual(getattr(self.native, name)(x, z), getattr(self.plain, name)(x, z))
            for shaped in (False, True):
                self.assertEqual(self.native.uphill(x, z, reach, shaped), self.plain.uphill(x, z, reach, shaped))
        flat = site_ground.Ground(2, 16, (0, 0), [5] * 4, [5] * 4)
        self.assertEqual(flat.uphill(1, 2, 3), (1, 0))

    def test_rectangles(self):
        seen = set()
        for n, rect in enumerate(self.rects(2500, 2)):
            step, pad, level = 1.5 + n % 3, (0, .5, 1)[n % 3], (.03, .6, 1.5)[n % 3]
            answers = [(g.dry(rect, level, step, pad), g.wet(rect, level, step, pad), g.relief(rect, step))
                       for g in (self.native, self.plain)]
            self.assertEqual(*answers)
            seen.add(answers[0][:2])
        self.assertEqual(seen, {(False, False), (True, False), (False, True)})

    def test_obstacles(self):
        rng, tags = random.Random(3), ('dock:A', 'dock:B', 'hull', 'house', 'shed', 'keepout', 'platform')
        obstacles, counts = site_ground.Obstacles(), {True: 0, False: 0}
        lib = site_ground.library()
        for k, rect in enumerate(self.rects(900, 4, (2, 60))):
            for own in (None, 'A', 'C'):
                margin = rng.choice((0, .15, 5.5))
                want = not any(settle.rect_overlap(rect, r, .05 if tag.startswith('dock') else margin)
                               for r, tag in obstacles if not (own and tag == 'dock:' + own))
                self.assertEqual(obstacles.free(rect, margin, own), want)
                counts[want] += 1
            other = self.rects(1, k, (2, 60))[0]
            self.assertEqual(lib.site_rects_overlap(site_ground.Rect(*rect), site_ground.Rect(*other), .3),
                             settle.rect_overlap(rect, other, .3))
            obstacles.append((rect, rng.choice(tags)))
            if len(obstacles) > 9:                  # as a dropped site, and as the Saltvik houses
                if rng.random() < .5:
                    del obstacles[rng.randrange(4, 10):]
                else:
                    obstacles.remove(rng.choice(obstacles))
        self.assertGreater(min(counts.values()), 150)
        rects = [r for r, _ in obstacles]
        for x, z in ((rng.uniform(-300, 300), rng.uniform(-300, 300)) for _ in range(500)):
            self.assertEqual(site_ground.Rects(rects).hold(x, z, 8),
                             any(settle.point_in_rect(r, x, z, 8) for r in rects))

    def test_paths(self):
        rng, obstacles = random.Random(5), site_ground.Obstacles()
        for n, rect in enumerate(self.rects(160, 6)):
            obstacles.append((rect, ('house', 'shed', 'prop')[n % 3]))
        clear = 0
        for _ in range(4000):
            a = (rng.uniform(-280, 330), rng.uniform(-340, 260))
            b = (a[0] + rng.uniform(-40, 40), a[1] + rng.uniform(-40, 40))
            for width in (None, 1.8):
                want = self.plain.path_clear(obstacles, a, b, width)
                self.assertEqual(self.native.path_clear(obstacles, a, b, width), want, (a, b, width))
                clear += want
        self.assertGreater(clear, 500)

    def test_shore(self):
        shore = site_ground.Shore(self.native, 20.0, -30.0, 90, 4.0)
        want, n = plain_shore(self.plain, 20.0, -30.0, 90, 4.0), 46
        for k, d in enumerate(want):
            self.assertAlmostEqual(shore.at(-70 + k % n * 4, -120 + k // n * 4), d, 9)
        self.assertTrue(shore.covers(-70, 60) and not shore.covers(-70.1, 0) and not shore.covers(0, 60.1))
        self.assertAlmostEqual(shore.at(-68, -120), (want[0] + want[1]) / 2, 9)
        for rect in self.rects(200, 7):
            self.assertEqual(shore.least(rect, 6.0, 1.0),
                             min(shore.at(*p) for p in settle.rect_points(rect, 6.0, 1.0)))
        with self.assertRaises(ValueError):
            site_ground.Shore(self.native, 0, 0, 1, 4.0)

    def test_fronts(self):
        shore = site_ground.Shore(self.native, 20.0, -30.0, 170, 4.0)
        found = {False: 0, True: 0}
        for n in range(12):
            rng = random.Random(n)
            query = [(rng.uniform(-60, 100), rng.uniform(-110, 50)), rng.uniform(16, 60), 100,
                     rng.choice((3.0, 9.0)), 4.0, self.rects(3, n, (20, 50))]
            for more in ({}, {'fit': True}, {'toward': (20.0, 0.0)}):
                got = self.native.fronts(shore, *query, **more)
                self.assertEqual(got, self.plain.fronts(shore, *query, **more), (n, more))
                found[bool(more.get('fit'))] += len(got)
        self.assertGreater(min(found.values()), 100)
        self.assertGreater(found[True], found[False] / 2)
        for length, radius in ((1000, 50), (2, 50), (40, math.inf)):
            with self.assertRaises(ValueError):
                self.native.fronts(shore, (0, 0), length, radius, 3, 4, [])


if __name__ == '__main__':
    unittest.main()
