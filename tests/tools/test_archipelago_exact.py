#!/usr/bin/env python3
"""G2b exact navigation: deliberate failures the coarse pass cannot see.

Each fixture is a small water mesh (square cells, wound like the bake) with a hand-built coarse
leg record in the shape tools/coast_navigation.py writes (`ok`, `route_m`, `site`). The coarse
record says "ok" in every case; the exact check has to find the pier tip, the pier gap, the
pinch or the dead end the 16 m atlas lattice does not hold.
"""
import json
import sys
import tempfile
import types
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import archipelago_atlas_bake as atlas_bake  # noqa: E402
import archipelago_exact as exact  # noqa: E402
import map_pack  # noqa: E402

BOUNDS = (0, 0, 640, 400)


def channel(z0=100, z1=260, x0=0, x1=640):
    """Land everywhere but a straight channel (simulation X/Z metres)."""
    return lambda x, z: not (x0 <= x < x1 and z0 <= z < z1)


def build(is_land, bounds=BOUNDS):
    return exact.BakedWorld.from_cells(bounds, is_land)


def crop(p, bounds=BOUNDS):
    """Crop-relative metres of a simulation point under a zero-turn frame."""
    return [bounds[2] - p[0], bounds[3] - p[1]]


FRAME = types.SimpleNamespace(sim=lambda p: (BOUNDS[2] - p[0], BOUNDS[3] - p[1]))


def leg(points, hull=10, kind='ferry', role='village', site=None):
    return {'kind': kind, 'role': role, 'hull_m': hull, 'ok': True, 'turning_room': True,
            'site': dict(zip(('x_m', 'y_m'), crop(site or points[-1]))),
            'route_m': [crop(p) for p in points]}


def judge(world, record, launch):
    ex = exact.Exact(world, launch)
    ex.launch_front, ex.moved = ex.settle_launch(record['hull_m'])
    return exact.judge(ex, FRAME, record, launch)


def line(a, b, step=16):
    n = int(max(abs(b[0] - a[0]), abs(b[1] - a[1])) // step)
    return [(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n) for i in range(n + 1)]


class Exactness(unittest.TestCase):
    def test_clean_channel_agrees(self):
        world = build(channel())
        route = line((80, 180), (560, 180))
        rec = judge(world, leg(route), route[0])
        self.assertEqual(rec['category'], 'agree_pass', rec)
        self.assertEqual(rec['coarse_path']['spans'], [])
        self.assertGreaterEqual(rec['coarse_path']['min_clear_m'], 40)

    def test_pier_tip_the_atlas_cannot_see(self):
        # a 6 m pier reaches 76 m into a 160 m channel; the coarse route runs down its middle
        pier = lambda x, z: 297 <= x < 303 and 100 <= z < 176
        land = channel()
        world = build(lambda x, z: land(x, z) or pier(x, z))
        route = line((80, 180), (560, 180))
        rec = judge(world, leg(route), route[0])
        spans = rec['coarse_path']['spans']
        self.assertTrue(any(s['clip'] for s in spans), rec['coarse_path'])
        self.assertTrue(299 <= spans[0]['at'][0] <= 301 or spans[0]['at'][0] < 320)
        # the exact router steers round the tip: coarse said ok, the coarse path does not hold
        self.assertEqual(rec['repair'], 'ok')
        self.assertEqual(rec['category'], 'repaired')

    def test_pier_gap_no_hull_fits(self):
        # two piers leave a 16 m gap: a 10 m hull and its 12 m clearance cannot pass
        a = lambda x, z: 297 <= x < 303 and 100 <= z < 172
        b = lambda x, z: 297 <= x < 303 and 188 <= z < 260
        land = channel()
        world = build(lambda x, z: land(x, z) or a(x, z) or b(x, z))
        route = line((80, 180), (560, 180))
        rec = judge(world, leg(route), route[0])
        self.assertTrue(rec['coarse_ok'] and not rec['exact_ok'], rec)
        self.assertEqual(rec['category'], 'coarse_pass_exact_fail')
        self.assertEqual(rec['exact_reason'], 'no_exact_route')
        self.assertTrue(rec['coarse_path']['clips'] >= 1)
        # a 6 m leisure hull needs 36 m for the contract, so it fails too, without touching
        small = judge(world, leg(route, hull=6, kind='leisure', role='marina'), route[0])
        self.assertEqual(small['category'], 'coarse_pass_exact_fail')

    def test_pinch_short_of_the_contract(self):
        # a 40 m opening: a 10 m hull clears it (20 m each side) but not with 12 m to spare
        top = lambda x, z: 270 <= x < 330 and 100 <= z < 160
        bottom = lambda x, z: 270 <= x < 330 and 200 <= z < 260
        land = channel()
        world = build(lambda x, z: land(x, z) or top(x, z) or bottom(x, z))
        route = line((80, 180), (560, 180))
        rec = judge(world, leg(route), route[0])
        path = rec['coarse_path']
        self.assertEqual(path['clips'], 0)
        self.assertGreaterEqual(path['short'], 1)
        self.assertEqual(rec['category'], 'coarse_pass_exact_fail')
        # a wider opening (64 m) passes both
        wide = build(lambda x, z: land(x, z) or (270 <= x < 330 and (100 <= z < 148 or 212 <= z < 260)))
        self.assertEqual(judge(wide, leg(route), route[0])['category'], 'agree_pass')

    def test_dead_end_has_no_turning_room(self):
        # a 50 m inlet 260 m long off a wide channel: the coarse leg ends in it
        sea = lambda x, z: 260 <= z < 400
        inlet = lambda x, z: 300 <= x < 350 and 40 <= z < 260
        world = build(lambda x, z: not (sea(x, z) or inlet(x, z)))
        route = line((80, 330), (325, 330)) + line((325, 320), (325, 60))
        rec = judge(world, leg(route, site=(325, 60)), route[0])
        self.assertFalse(rec['turning_room']['ok'], rec['turning_room'])
        self.assertEqual(rec['exact_reason'], 'no_turning_room')
        self.assertEqual(rec['category'], 'coarse_pass_exact_fail')
        # the same site on the open channel front has room
        open_site = judge(world, leg(line((80, 330), (500, 330)), site=(500, 330)), (80, 330))
        self.assertTrue(open_site['turning_room']['ok'])

    def test_boundary_strip(self):
        world = build(channel(0, 260))
        near = exact.Exact(world, (80, 150)).sweep(line((80, 20), (560, 20)), 10)
        self.assertFalse(near['boundary_ok'])
        self.assertEqual(near['boundary_m'], 20)

    def test_launch_front_moves_off_a_pier(self):
        # a launch 5 m from a pier is moved to the nearest point that holds the contract
        land = channel()
        pier = lambda x, z: 100 <= x < 140 and 100 <= z < 175
        world = build(lambda x, z: land(x, z) or pier(x, z))
        ex = exact.Exact(world, (120, 180))
        front, moved = ex.settle_launch(10)
        self.assertTrue(front['found'])
        self.assertGreater(front['moved_m'], 0)
        self.assertGreaterEqual(ex.clear(moved), exact.need_clear(10) - exact.TOLERANCE_M)


class Reading(unittest.TestCase):
    def test_header_round_trip_matches_the_mesh(self):
        land = channel(60, 140)
        pier = lambda x, z: 100 <= x < 108 and 60 <= z < 100
        world = build(lambda x, z: land(x, z) or pier(x, z), (0, 0, 320, 200))
        with tempfile.TemporaryDirectory() as directory:
            text = map_pack.water_header('archipelago', 'test', world.vertices, world.triangles)
            path = Path(directory) / 'water.h'
            path.write_text(text)
            again = exact.BakedWorld.from_header(path, (0, 0, 320, 200))
        self.assertEqual(again.water_count, world.water_count)
        for p in ((50, 80), (104, 70), (104, 120), (200, 30)):
            self.assertAlmostEqual(again.shore_distance(*p, 64), world.shore_distance(*p, 64), 3)
            self.assertEqual(again.body_at(*p) >= 0, world.body_at(*p) >= 0)

    def test_frame_turns_and_translates(self):
        manifest = {'atlas': {'quarter_turns_clockwise': 0},
                    'bounds_simulation_xz': [-1664, -1312, 4320, 4672]}
        self.assertEqual(exact.Frame(manifest).sim((576, 4080)), (3744, 592))    # seed 5 launch
        manifest['atlas']['quarter_turns_clockwise'] = 4
        self.assertEqual(exact.Frame(manifest).sim((576, 4080)), (3744, 592))    # full turn
        manifest['atlas']['quarter_turns_clockwise'] = 1
        self.assertEqual(exact.Frame(manifest).sim((0, 0)), (4320 - 5984, 4672))

    def test_bake_drops_zero_area_slivers_only(self):
        vertices = [(0, 0, 0), (1, 0, 0), (0, 0, 1), (.5, 0, 0), (.25, 0, 0), (5, 3, 5)]
        triangles = [((0, 1, 2), 'a'), ((0, 3, 4), 'sliver'), ((3, 1, 2), 'b'), ((0, 2, 5), 'land')]
        world = types.SimpleNamespace(vertices=vertices, triangles=triangles, water_count=3,
                                      terrain_end=4)
        atlas_bake.AtlasWorld.drop_slivers(world)
        self.assertEqual([t[1] for t in world.triangles], ['a', 'b', 'land'])
        self.assertEqual((world.water_count, world.terrain_end, world.sliver_triangles), (2, 3, 1))


if __name__ == '__main__':
    unittest.main()
