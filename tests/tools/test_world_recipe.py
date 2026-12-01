#!/usr/bin/env python3
"""TW1: recipe validation and the skyline measure, on synthetic data (no bake, no waiting)."""
import copy
import json
import math
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import skyline_measure as sky  # noqa: E402
import world_recipe as wr  # noqa: E402

GOOD = json.loads((ROOT / "tools/recipes/lofoten.json").read_text())


def parse(doc):
    return wr.parse(json.dumps(doc).encode())


class RecipeTest(unittest.TestCase):
    def rejects(self, doc, text):
        with self.assertRaises(wr.RecipeError) as caught:
            parse(doc)
        self.assertIn(text, str(caught.exception))
        self.assertNotIn("\n", str(caught.exception))

    def edit(self, fn):
        doc = copy.deepcopy(GOOD)
        fn(doc)
        return doc

    def test_shipped_recipe(self):
        r = wr.load(ROOT / "tools/recipes/lofoten.json")
        self.assertEqual((r.name, r.seed), ("lofoten", 22))
        self.assertEqual(len(r.sha256), 64)
        self.assertEqual(r.color(10), (78, 116, 62))
        self.assertEqual(r.color(45), (104, 112, 74))
        self.assertEqual(r.color(500), (226, 230, 234))

    def test_rejects(self):
        self.rejects(self.edit(lambda d: d.update(extra=1)), "unknown key 'extra'")
        self.rejects(self.edit(lambda d: d["relief"].update(gain=1)), "unknown key 'gain'")
        self.rejects(self.edit(lambda d: d.pop("seed")), "missing key 'seed'")
        self.rejects(self.edit(lambda d: d.update(seed="22")), "seed must be")
        self.rejects(self.edit(lambda d: d.update(name="a b")), "name must be")
        self.rejects(self.edit(lambda d: d["relief"].update(gain_m="260")), "relief.gain_m must be a number")
        self.rejects(self.edit(lambda d: d["relief"].update(gain_m=True)), "must be a number")
        self.rejects(self.edit(lambda d: d["relief"].update(gain_m=600)), "ground limit")
        self.rejects(self.edit(lambda d: d["relief"].pop("ridge")), "missing 'ridge'")
        self.rejects(self.edit(lambda d: d["palette"].reverse()), "needs below_m")
        self.rejects(self.edit(lambda d: d["palette"][1].update(below_m=40)), "above the previous band")
        self.rejects(self.edit(lambda d: d["palette"][0].update(rgb=[1, 2])), "three integers")
        self.rejects(self.edit(lambda d: d["palette"][0].update(rgb=[1, 2, 256])), "three integers")

    def test_non_finite_and_bad_json(self):
        for text in (b'{"name":"x","version":1,"seed":1,"relief":{"gain_m":NaN}}',
                     b'{"name":"x","version":1,"seed":1,"relief":{"gain_m":Infinity}}'):
            with self.assertRaises(wr.RecipeError) as caught:
                wr.parse(text)
            self.assertIn("not allowed", str(caught.exception))
        with self.assertRaises(wr.RecipeError):
            wr.parse(b"{")
        with self.assertRaises(wr.RecipeError):
            wr.parse(b"[]")

    def test_overflowing_number_is_not_finite(self):
        with self.assertRaises(wr.RecipeError):
            wr.parse(b'{"name":"x","version":1,"seed":1,"relief":{"gain_m":1e999}}')

    def test_optional_parts_and_identity(self):
        r = parse({"name": "plain", "version": 1, "seed": 3})
        self.assertIsNone(r.relief)
        self.assertEqual(r.bands, ())
        self.assertNotEqual(r.sha256, wr.parse(b'{"name":"plain","version":1,"seed":4}').sha256)

    def test_immutable(self):
        r = parse(GOOD)
        with self.assertRaises(Exception):
            r.name = "x"
        with self.assertRaises(Exception):
            r.relief.gain_m = 1.0


def grid(cols, rows, heights=None, step=32):
    cm = [0] * (cols * rows)
    for (i, j), h in (heights or {}).items():
        cm[j * cols + i] = int(h * 100)
    return sky.Ground(0, 0, step, cols, rows, cm)


class SkylineTest(unittest.TestCase):
    def test_flat_water_has_no_horizon(self):
        g = grid(40, 40)
        self.assertEqual(sky.horizon_deg(g, (640, 640), 90.0), 0.0)
        m = sky.measure(g, [(640, 640)])
        self.assertEqual((m["median_deg"], m["share_above"]), (0.0, 0.0))

    def test_wall_angle(self):
        # A 106 m wall from x = 1280 m (bearing 90): atan(100 / 1264) at the 6 m helm, 16 m steps.
        g = grid(80, 20, {(i, j): 106 for i in range(40, 80) for j in range(20)})
        a = sky.horizon_deg(g, (0, 320), 90.0)
        self.assertAlmostEqual(a, 4.52, delta=0.1)
        self.assertEqual(sky.horizon_deg(g, (0, 320), 270.0), 0.0)

    def test_far_plane_and_share(self):
        g = grid(200, 40, {(i, j): 300 for i in range(190, 200) for j in range(40)})
        self.assertEqual(sky.horizon_deg(g, (0, 640), 90.0, far_m=4500.0), 0.0)  # at 6080 m
        near = grid(80, 20, {(i, j): 106 for i in range(40, 80) for j in range(20)})
        m = sky.measure(near, [(0, 320)], bearings=4)  # N, E, S, W: only east sees the wall
        self.assertAlmostEqual(m["share_above"], 0.25)

    def test_points_are_water_and_clear(self):
        g = grid(60, 60, {(30, 30): 20})
        pts = sky.water_points(g, count=5)
        self.assertEqual(pts, sky.water_points(g, count=5))
        self.assertTrue(pts)
        for x, z in pts:
            self.assertGreaterEqual(((x - 960) ** 2 + (z - 960) ** 2) ** 0.5, sky.CLEAR_M)

    def test_points_same_when_only_heights_change(self):
        a, b = grid(60, 60, {(30, 30): 20}), grid(60, 60, {(30, 30): 500})
        self.assertEqual(sky.water_points(a), sky.water_points(b))

    def test_points_spread(self):
        # Every k-th cell in row-major order put most points in one column (TW1). On an open
        # square every quarter gets points and no two are close, whatever the row length.
        pts = sky.water_points(grid(60, 60), count=12)
        self.assertEqual(len(set(pts)), 12)
        mid = 30 * 32
        self.assertEqual(len({(x < mid, z < mid) for x, z in pts}), 4)
        self.assertGreaterEqual(min(math.dist(a, b) for k, a in enumerate(pts) for b in pts[:k]), 320)

    def test_spread_reaches_every_separate_water(self):
        big = [(i, j) for i in range(30) for j in range(30)]
        pond = [(60, 60), (61, 60)]
        self.assertTrue(set(sky.spread(big + pond, 4)) & set(pond))
        self.assertEqual(sky.spread(big + pond, 4)[0], (15, 15))

    def test_spread_is_order_free_and_bounded(self):
        cells = [(i, j) for j in range(5) for i in range(7)]
        self.assertEqual(sky.spread(cells, 4), sky.spread(cells[::-1], 4))
        self.assertEqual(sky.spread([], 4), [])
        self.assertEqual(len(sky.spread(cells[:2], 4)), 2)

    def test_same_land(self):
        a = grid(60, 60, {(30, 30): 20})
        self.assertTrue(sky.same_land(a, grid(60, 60, {(30, 30): 500})))
        self.assertFalse(sky.same_land(a, grid(60, 60, {(30, 31): 20})))

    def test_read_ground(self):
        text = ("#define ARCHIPELAGO_GROUND_X0 -64\n#define ARCHIPELAGO_GROUND_Z0 32\n"
                "#define ARCHIPELAGO_GROUND_STEP 32\n"
                "enum { archipelago_ground_columns = 2, archipelago_ground_rows = 2 };\n"
                "static const unsigned short archipelago_ground_cm[] = {\n    0, 150,\n    700, 0,\n};\n")
        g = sky.read_ground(text)
        self.assertEqual((g.x0, g.z0, g.height(-32, 32), g.height(-64, 64)), (-64, 32, 1.5, 7.0))


if __name__ == "__main__":
    unittest.main()
