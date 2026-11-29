#!/usr/bin/env python3
"""G3a: site fitting on synthetic coasts (docs/PROCEDURAL_WORLD_PLAN.md, step G3).

Fast fixtures for the shore-local frames and checks of tools/archipelago_settlements.py: a wharf
fitted to a curved cove with fingers on the local normal, a steep parcel that takes no house, a
dock that squeezes a coarse route and a site that is dropped for it, and the berth cap.
No clock and no files.
"""
import math
from pathlib import Path
import random
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import archipelago_settlements as settle  # noqa: E402


class Coast:
    """Minimal world for the Planner: `height(x, z)` is the elevation field (land above 0)."""

    def __init__(self, height, seed=1):
        self.height, self.seed = height, seed

    def field(self, x, z):
        return (self.height(x, z), 0)

    def ground(self, x, z):
        return max(self.height(x, z), 0.0)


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
        shore = settle.Shore(world, anchor[0], anchor[1], 170, 4.0)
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
        shore = settle.Shore(world, anchor[0], anchor[1], 170, 4.0)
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
        shore = settle.Shore(world, 0.0, 0.0, 170, 4.0)
        wharves = settle.wharf_options(planner, shore, (0.0, 0.0), 52.0)
        self.assertTrue(wharves)
        self.assertFalse(getattr(wharves[0], 'curved', True), 'straight frontage is tried first')


class Parcels(unittest.TestCase):
    def houses(self, world, shore_at=(0.0, 0.0)):
        planner = settle.Planner(world)
        shore = settle.Shore(world, shore_at[0], shore_at[1], 250, 4.0)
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


if __name__ == '__main__':
    unittest.main()
