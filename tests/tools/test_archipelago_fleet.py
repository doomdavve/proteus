#!/usr/bin/env python3
"""G4b: voyage generation edge cases with fake routing (no bake, a fraction of a second).

The planners in tools/archipelago_fleet.py take their legs and trips as callables, so the cases a
real seed rarely hits (no second village, a harbour whose sea has no open-water path, a leg that
fails the exact checks, too many pieces) are checked here with straight pieces.
"""
import math
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import archipelago_fleet as fleet  # noqa: E402
import archipelago_voyages as V  # noqa: E402


def berth(site, kind, recipe='WORKBOAT', at=(0.0, 0.0)):
    return dict(id=f'{site.lower()}_{kind}', recipe=recipe, x=at[0], z=at[1], heading=0.0,
                site=site, free=True)


def site(name, role, at, recipes=(('visit', 'WORKBOAT'),)):
    free = [berth(name, k, r, at) for k, r in recipes]
    return fleet.Site(name, role, at, at, free)


def straight(a, b, dwell=0.0, speed=10.0, count=3):
    """COUNT line pieces from A to B, the last one ending in a dwell."""
    pts = [(a[0] + (b[0] - a[0]) * i / count, a[1] + (b[1] - a[1]) * i / count) for i in range(count + 1)]
    pieces = [V.line_piece(p, q, speed) for p, q in zip(pts, pts[1:])]
    pieces[-1].dwell = dwell
    return pieces


def legs_between(sites, fail=(), count=3):
    by = {s.visit['id']: s for s in sites if s.visit}

    def leg(a, b):
        if (a['id'], b['id']) in fail or (by[a['id']].name, by[b['id']].name) in fail:
            raise fleet.LegFail('no fillet-safe route')
        return straight(by[a['id']].centre, by[b['id']].centre, fleet.FERRY_DWELL, count=count)
    return leg


class Ferry(unittest.TestCase):
    def test_no_second_village_skips_the_ferry_with_a_reason(self):
        drops = []
        one = [site('SALTVIK', 'village', (0, 0))]
        self.assertIsNone(fleet.plan_ferry(one, legs_between(one), drops))
        self.assertEqual(drops[0]['reason'], 'no_second_village')
        self.assertEqual(drops[0]['craft'], 'ferry')
        drops = []
        self.assertIsNone(fleet.plan_ferry([], legs_between([]), drops))
        self.assertEqual(drops[0]['reason'], 'no_second_village')

    def test_two_villages_make_a_run_that_ends_back_home(self):
        v = [site('SALTVIK', 'village', (0, 0)), site('HAMNHOLM', 'village', (2000, 0))]
        drops = []
        ferry = fleet.plan_ferry(v, legs_between(v), drops)
        self.assertEqual(drops, [])
        self.assertEqual(ferry.extra['tour'], ['SALTVIK', 'HAMNHOLM', 'SALTVIK'])
        self.assertEqual([b for b, _ in ferry.stops], ['hamnholm_visit', 'saltvik_visit'])
        # Each call is a dwell piece, strictly increasing, and the path ends on the last one.
        pieces = [n for _, n in ferry.stops]
        self.assertEqual(pieces, sorted(set(pieces)))
        self.assertTrue(all(ferry.pieces[n].dwell > 0 for n in pieces))
        self.assertEqual(pieces[-1], len(ferry.pieces) - 1)

    def test_calls_stop_at_four_and_follow_the_nearest_village(self):
        v = [site(f'V{i}', 'village', (i * 900.0, 0)) for i in range(7)]
        ferry = fleet.plan_ferry(v, legs_between(v, count=1), [])
        self.assertEqual(len(ferry.stops), fleet.MAX_CALLS)
        self.assertEqual(ferry.extra['tour'][:3], ['V0', 'V1', 'V2'])
        self.assertEqual(ferry.stops[-1][0], 'v0_visit')

    def test_a_village_without_a_safe_leg_is_dropped_and_named(self):
        v = [site('A', 'village', (0, 0)), site('B', 'village', (1000, 0)),
             site('C', 'village', (2000, 0))]
        drops = []
        ferry = fleet.plan_ferry(v, legs_between(v, fail={('B', 'C')}), drops)
        self.assertEqual(ferry.extra['tour'], ['A', 'B', 'A'])
        self.assertEqual([d['reason'] for d in drops], ['no_fillet_safe_leg'])
        self.assertEqual(drops[0]['site'], 'C')

    def test_no_pair_that_can_sail_drops_the_whole_ferry(self):
        v = [site('A', 'village', (0, 0)), site('B', 'village', (1000, 0))]
        drops = []
        self.assertIsNone(fleet.plan_ferry(v, legs_between(v, fail={('A', 'B'), ('B', 'A')}), drops))
        self.assertEqual(drops[-1]['reason'], 'no_navigable_village_pair')

    def test_a_run_over_the_piece_capacity_loses_its_last_call(self):
        v = [site('A', 'village', (0, 0)), site('B', 'village', (1000, 0)),
             site('C', 'village', (2000, 0))]
        drops = []
        ferry = fleet.plan_ferry(v, legs_between(v, count=25), drops, pieces_cap=60)
        self.assertEqual(ferry.extra['tour'], ['A', 'B', 'A'])
        self.assertEqual(drops[0]['reason'], 'path_pieces')
        self.assertEqual(drops[0]['site'], 'C')


class Fishing(unittest.TestCase):
    harbour = site('FISKELAGE', 'fishing', (0, 0), (('dock', 'WORKBOAT'), ('visit', 'WORKBOAT')))

    def trip(self, berth_, far, speed, dwell):
        return straight((0, 0), far, dwell) + straight(far, (0, 0))

    def test_a_fishing_boat_goes_out_and_back(self):
        drops = []
        craft = fleet.plan_fishing(self.harbour, [(1500.0, 0.0)], self.trip, [], drops)
        self.assertEqual(craft.berth, 'fiskelage_dock')
        self.assertEqual(craft.extra['ground'], (1500.0, 0.0))
        self.assertEqual(drops, [])

    def test_no_open_water_ground_is_a_named_drop(self):
        drops = []
        self.assertIsNone(fleet.plan_fishing(self.harbour, [], self.trip, [], drops))
        self.assertEqual(drops[0]['reason'], 'no_open_water_ground')
        self.assertEqual(drops[0]['site'], 'FISKELAGE')

    def test_a_harbour_with_no_open_water_path_is_a_named_drop(self):
        def blocked(*_):
            raise fleet.LegFail('no fillet-safe route')
        drops = []
        self.assertIsNone(fleet.plan_fishing(self.harbour, [(1500.0, 0.0), (0.0, 1500.0)], blocked, [],
                                             drops))
        self.assertEqual(drops[0]['reason'], 'no_route_to_open_water')
        self.assertIn('no fillet-safe route', drops[0]['detail']['message'])

    def test_grounds_of_two_harbours_stay_apart(self):
        drops = []
        grounds = [(1500.0, 0.0), (1600.0, 0.0), (0.0, 1500.0)]
        craft = fleet.plan_fishing(self.harbour, grounds, self.trip, [(1500.0, 0.0)], drops)
        self.assertEqual(craft.extra['ground'], (0.0, 1500.0))

    def test_a_harbour_without_a_free_work_boat_berth_is_a_named_drop(self):
        marina = site('M', 'fishing', (0, 0), (('dock', 'CRUISER'),))
        drops = []
        self.assertIsNone(fleet.plan_fishing(marina, [(1500.0, 0.0)], self.trip, [], drops))
        self.assertEqual(drops[0]['reason'], 'no_free_workboat_berth')


class Leisure(unittest.TestCase):
    def setUp(self):
        self.a = site('GASTHAMN', 'marina', (0, 0), (('dock', 'CRUISER'), ('visit', 'WORKBOAT')))
        self.b = site('BATVIK', 'marina', (3000, 0), (('dock', 'CRUISER'),))
        self.groups = [site('BADHUS', 'boathouse', (1500, 800), ()), site('NOTHUS', 'boathouse', (2500, -900), ())]

    def trip(self, berth_, far, speed, dwell):
        return straight((0, 0), far, dwell) + straight(far, (0, 0))

    def test_two_craft_go_between_distinct_sites(self):
        drops = []
        homes = [(self.a, self.a.free[0]), (self.b, self.b.free[0])]
        craft = fleet.plan_leisure(homes, self.groups + [self.b], self.trip, drops, lambda x, z: 100)
        self.assertEqual(len(craft), 2)
        self.assertEqual(len({c.extra['target'] for c in craft}), 2)
        self.assertTrue(all(c.extra['target'] != c.home.name for c in craft))
        self.assertEqual(craft[0].berth, 'gasthamn_dock')
        self.assertEqual(drops, [])

    def test_a_home_without_a_trip_is_dropped_and_the_shortfall_recorded(self):
        def blocked(berth_, *_):
            if berth_['id'] == 'gasthamn_dock':
                raise fleet.LegFail('no fillet-safe route')
            return self.trip(berth_, *_)
        homes = [(self.a, self.a.free[0]), (self.b, self.b.free[0])]
        drops = []
        craft = fleet.plan_leisure(homes, self.groups, blocked, drops, lambda x, z: 100)
        self.assertEqual(len(craft), 1)
        self.assertEqual([d['reason'] for d in drops], ['no_trip_from_site', 'fewer_than_wanted'])
        self.assertEqual(drops[0]['site'], 'GASTHAMN')

    def test_no_target_in_range_is_a_named_drop(self):
        far = [site('FAR', 'boathouse', (40000, 0), ())]
        drops = []
        craft = fleet.plan_leisure([(self.a, self.a.free[0])], far, self.trip, drops, lambda x, z: 100)
        self.assertEqual(craft, [])
        self.assertEqual(drops[0]['reason'], 'no_trip_from_site')


class Timetable(unittest.TestCase):
    def crafts(self):
        v = [site('A', 'village', (0, 0)), site('B', 'village', (3000, 0))]
        ferry = fleet.plan_ferry(v, legs_between(v), [])
        fisher = fleet.Craft('fisher', None, None, 'WORKBOAT', 'f_dock',
                             straight((0, 6000), (3000, 6000), 150) + straight((3000, 6000), (0, 6000)),
                             None, ground=(3000, 6000))
        leisure = fleet.Craft('leisure', None, None, 'CRUISER', 'm_dock',
                              straight((0, -6000), (3000, -6000), 45) + straight((3000, -6000), (0, -6000)),
                              None, target='X', turn=(3000, -6000))
        return fleet.assign_ids(ferry, [fisher], [leisure])

    def test_labels_and_ids(self):
        c = self.crafts()
        self.assertEqual([x.id for x in c], ['ferry_tour', 'fishing_trip_1', 'leisure_trip_1'])
        self.assertEqual([x.vessel for x in c], ['ferry', 'fisher_1', 'cruiser_1'])
        looks = fleet.vessels_of(c)
        self.assertEqual([(n, r) for n, r, *_ in looks],
                         [('ferry', 'WORKBOAT'), ('fisher_1', 'WORKBOAT'), ('cruiser_1', 'CRUISER')])

    def test_services_repeat_over_two_hours_and_craft_stay_apart(self):
        c = self.crafts()
        services, period, runs, least = fleet.schedule(c)
        self.assertGreaterEqual(runs * period / V.TICKS, 2 * 3600)
        self.assertGreaterEqual(period / V.TICKS, fleet.MIN_PERIOD_S)
        self.assertGreater(least[0], 1000)
        self.assertEqual([s.kind for s in services], ['visitor', 'resident', 'resident'])
        ferry = services[0]
        self.assertEqual(len(ferry.later), 1)
        for s in services:
            self.assertLessEqual(s.timed.total, period)

    def test_scene_text_counts_vessels_calls_and_flocks(self):
        c = self.crafts()
        services, period, runs, least = fleet.schedule(c)
        text = '\n'.join(fleet.c_scene(services, fleet.vessels_of(c), [
            dict(id='g', x=0, z=0, count=5, seed=1, radius=20, height=9, follow=1)]))
        self.assertIn('.vessel_count = 3', text)
        self.assertIn('.service_count = 3', text)
        self.assertIn('.later_count = 1', text)
        self.assertIn('.follow_actor = 1', text)
        self.assertIn(f'.runs = {runs}', text)
        events = fleet.timetable(services)
        self.assertEqual([e[1] for e in events if e[0] == 'ferry_tour'], ['docked', 'docked'])
        self.assertTrue(all(math.isfinite(e[3]) for e in events))


class Beside(unittest.TestCase):
    def test_the_file_is_there_after_the_block(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / 'out'
            with fleet.beside(path.write_text, 'done'):
                pass
            self.assertEqual(path.read_text(), 'done')

    def test_a_failure_is_raised_with_its_reason(self):
        def fail():
            raise ValueError('no space')
        with self.assertRaisesRegex(ValueError, 'no space'):
            with fleet.beside(fail):
                pass
        with self.assertRaisesRegex(KeyError, 'body'):      # the block's own failure comes first
            with fleet.beside(fail):
                raise KeyError('body')


if __name__ == "__main__":
    unittest.main()
