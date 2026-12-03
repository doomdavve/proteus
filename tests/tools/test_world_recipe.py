#!/usr/bin/env python3
"""TW1: recipe validation and the skyline measure, on synthetic data (no bake, no waiting)."""
import copy
import json
import math
import random
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import archipelago_atlas_bake as atlas_bake  # noqa: E402
import skyline_measure as sky  # noqa: E402
import world_boulders as wb  # noqa: E402
import world_recipe as wr  # noqa: E402
import world_stamps as ws  # noqa: E402

GOOD = json.loads((ROOT / "tools/recipes/lofoten-tw1.json").read_text())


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
        r = wr.load(ROOT / "tools/recipes/lofoten-tw1.json")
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

    def test_shore_bands(self):
        wet, weed, rock = [40, 40, 40], [70, 60, 30], [120, 120, 120]
        r = parse(self.edit(lambda d: d.update(shore=[
            {"below_m": 1, "within_m": 6, "rgb": wet},
            {"below_m": 3, "within_m": 12, "rgb": weed},
            {"below_m": 8, "within_m": 30, "rgb": rock}])))
        self.assertEqual(len(r.shore), 3)
        self.assertEqual(r.shore_color(0.5, 2), tuple(wet))
        self.assertEqual(r.shore_color(0.5, 8), tuple(weed))     # low, but past the wet band
        self.assertEqual(r.shore_color(2, 2), tuple(weed))
        self.assertEqual(r.shore_color(5, 2), tuple(rock))
        self.assertIsNone(r.shore_color(9, 2))                    # above every band: the palette
        self.assertIsNone(r.shore_color(0.5, 30))                 # low ground far inland
        self.assertEqual(parse(GOOD).shore, ())
        self.assertIsNone(parse(GOOD).shore_color(0, 0))

    def test_shore_tone(self):
        r = parse(self.edit(lambda d: d.update(shore=[
            {"below_m": 1, "within_m": 6, "rgb": [100, 100, 250], "tone": 20}])))
        self.assertEqual(r.shore[0][3], 20)
        self.assertEqual(r.shore_top, 1)
        self.assertEqual(r.shore_color(0, 0), (100, 100, 250))
        self.assertEqual(r.shore_color(0, 0, lambda: 0.5), (100, 100, 250))
        self.assertEqual(r.shore_color(0, 0, lambda: 1.0), (110, 110, 255))
        self.assertEqual(r.shore_color(0, 0, lambda: 0.0), (90, 90, 240))

    def test_shore_rejects(self):
        band = {"below_m": 1, "within_m": 6, "rgb": [1, 2, 3]}
        def shore(value):
            return self.edit(lambda d: d.update(shore=value))
        self.rejects(shore([]), "shore must be a list of 1..8 bands")
        self.rejects(shore(band), "shore must be a list")
        self.rejects(shore([band] * 9), "1..8 bands")
        self.rejects(shore([dict(band, depth=1)]), "shore[0] has unknown key 'depth'")
        self.rejects(shore([{"below_m": 1, "rgb": [1, 2, 3]}]), "shore[0] is missing 'within_m'")
        self.rejects(shore([dict(band, within_m=-1)]), "shore[0].within_m must be in 0..48")
        self.rejects(shore([dict(band, within_m=49)]), "shore[0].within_m must be in 0..48")
        self.rejects(shore([dict(band, below_m=700)]), "shore[0].below_m must be in")
        self.rejects(shore([dict(band, tone=65)]), "shore[0].tone must be in 0..64")
        self.rejects(shore([band, dict(band, rgb=[1, 2])]), "shore[1].rgb must be three integers")

    def test_bake_land_color_reads_shore_then_palette(self):
        r = parse(self.edit(lambda d: d.update(shore=[{"below_m": 2, "within_m": 10,
                                                       "rgb": [9, 9, 9], "tone": 4}])))
        world = SimpleNamespace(recipe=r, inland_m=lambda x, z: abs(x), vnoise=lambda *_: 0.5)
        color = lambda x, y: atlas_bake.AtlasWorld.land_color(world, x, 0, y)
        self.assertEqual(color(5, 1), (9, 9, 9))
        self.assertEqual(color(20, 1), r.color(1))
        self.assertEqual(color(5, 3), r.color(3))

    def test_bake_inland_m(self):
        """The shoreline is the land triangles' edges at height 0, nothing else."""
        r = parse(self.edit(lambda d: d.update(shore=[{"below_m": 2, "within_m": 20,
                                                       "rgb": [9, 9, 9]}])))
        world = SimpleNamespace(recipe=r)
        land = [((0, 0, 0), (0, 0, 8), (-8, 1, 0)),      # shoreline along X = 0 from Z 0 to 8
                ((-8, 1, 0), (0, 0, 8), (-8, 2, 8))]     # inland: no edge at height 0
        atlas_bake.AtlasWorld.land_shoreline(world, land)
        inland = lambda x, z: atlas_bake.AtlasWorld.inland_m(world, x, z)
        self.assertAlmostEqual(inland(-5, 4), 5)
        self.assertAlmostEqual(inland(-3, -4), 5)
        self.assertEqual(inland(-200, 4), math.inf)    # beyond the widest band
        world = SimpleNamespace(recipe=parse(GOOD))
        atlas_bake.AtlasWorld.land_shoreline(world, land)
        self.assertFalse(hasattr(world, "shoreline"))   # no shore bands: no work

    def test_immutable(self):
        r = parse(GOOD)
        with self.assertRaises(Exception):
            r.name = "x"
        with self.assertRaises(Exception):
            r.relief.gain_m = 1.0


BOULDERS = {"every_m": 10, "size_m": [0.5, 2], "rgb": [110, 108, 100], "tone": 20}


def outward(faces, centre):
    """Signs of (b - a) x (c - a) . (face centre - CENTRE) over FACES ((a, b, c), ...)."""
    signs = set()
    for a, b, c in faces:
        u = [b[k] - a[k] for k in range(3)]
        v = [c[k] - a[k] for k in range(3)]
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        m = [(a[k] + b[k] + c[k]) / 3 - centre[k] for k in range(3)]
        signs.add(sum(n[k] * m[k] for k in range(3)) > 0)
    return signs


class ShoreRoughTest(unittest.TestCase):
    """TW4a-3: render-only roughness of the land next to the shoreline."""

    @staticmethod
    def strip():
        """Land west of a shoreline along X = 0 (Z 0..32): 8 m cells out to X = -24 (rings 1-3), whose
        west edge meets one 16 m cell (X -24..-40, Z 0..16) in a T-junction at (-24, 8)."""
        y = lambda x, z: 0.0 if x == 0 else 1.0 + 0.1 * -x
        land = []
        for x in range(0, -24, -8):
            for z in range(0, 32, 8):
                a, b = (x, y(x, z), z), (x, y(x, z + 8), z + 8)
                c, d = (x - 8, y(x - 8, z + 8), z + 8), (x - 8, y(x - 8, z), z)
                land += [(a, b, c), (a, c, d)]
        a, b = (-24, y(-24, 0), 0), (-24, y(-24, 16), 16)
        c, d = (-40, y(-40, 16), 16), (-40, y(-40, 0), 0)
        land += [(a, b, c), (a, c, d)]
        return land

    def rough(self, land, keep=1.0, **change):
        r = parse(dict(GOOD, shore_rough=dict(dict(height_m=5, jitter_m=2), **change)))
        world = SimpleNamespace(recipe=r, seed=22, once=lambda key, make: make(),
                                site_keep=lambda nears: None, sample=lambda array, x, z: keep,
                                vnoise=lambda tag, x, z: 0.5)
        return atlas_bake.AtlasWorld.rough_land(world, land)

    def test_recipe(self):
        r = parse(dict(GOOD, shore_rough={"height_m": 5}))
        self.assertEqual(r.shore_rough, wr.ShoreRough(5, 0))
        self.assertIsNone(parse(GOOD).shore_rough)
        def rejects(value, text):
            RecipeTest.rejects(self, dict(GOOD, shore_rough=value), text)
        rejects({"jitter_m": 1}, "shore_rough is missing 'height_m'")
        rejects({"height_m": 13}, "shore_rough.height_m must be in 0.1..12")
        rejects({"height_m": 2, "jitter_m": 4}, "shore_rough.jitter_m must be in 0..3")
        rejects({"height_m": 2, "depth": 1}, "shore_rough has unknown key 'depth'")

    def test_shoreline_stays_and_rings_fade(self):
        land = self.strip()
        out = self.rough(land)
        self.assertEqual(len(out), len(land))
        moved = {}
        for before, after in zip(land, out):
            for p, q in zip(before, after):
                self.assertEqual(moved.setdefault(p, q), q)       # one place per vertex
        for p, q in moved.items():
            if p[1] == 0:
                self.assertEqual(p, q)                            # the shoreline
            elif p[0] == -8:                                      # ring 1: lifted, not moved aside
                self.assertEqual((p[0], p[2]), (q[0], q[2]))
                self.assertTrue(0 <= q[1] - p[1] <= 5)
            elif p[0] <= -40:
                self.assertEqual(p, q)                            # ring 4 and beyond
            self.assertLessEqual(math.hypot(q[0] - p[0], q[2] - p[2]), 2 + 1e-9)
        self.assertTrue(any(q[1] > p[1] for p, q in moved.items() if p[0] == -8))
        self.assertTrue(any((q[0], q[2]) != (p[0], p[2]) for p, q in moved.items()))
        self.assertEqual(out, self.rough(land))                   # deterministic
        self.assertEqual(self.rough(land, keep=0.0), land)        # settlement grounds stay

    def test_t_junction_follows_the_coarse_edge(self):
        out = self.rough(self.strip())
        at = {}
        for before, after in zip(self.strip(), out):
            for p, q in zip(before, after):
                at[(p[0], p[2])] = q
        a, b, mid = at[(-24, 0)], at[(-24, 16)], at[(-24, 8)]
        self.assertNotEqual(a, (-24, 3.4, 0))                      # the ends moved
        for k in range(3):
            self.assertAlmostEqual(mid[k], (a[k] + b[k]) / 2)

    def test_absent_is_a_no_op(self):
        land = self.strip()
        world = SimpleNamespace(recipe=parse(GOOD))
        self.assertIs(atlas_bake.AtlasWorld.rough_land(world, land), land)


class BoulderTest(unittest.TestCase):
    # A straight shore along Z at X = 0, land at X < 0 rising 0.25 m per metre (TW4a-2).
    SHORE = [((0, 0, z), (0, 0, z + 8), (-8, 2, z)) for z in range(0, 400, 8)]

    def place(self, segments=None, blocked=lambda x, z, r: False, seed="t",
              density=lambda x, z: 1.0, **change):
        settings = wr.Boulders(**dict(dict(every_m=10, size_m=(0.5, 2), rgb=(110, 108, 100),
                                           tone=20), **change))
        return wb.place(self.SHORE if segments is None else segments, settings,
                        random.Random(seed), blocked, density)

    def test_recipe(self):
        r = parse(dict(GOOD, boulders=BOULDERS))
        self.assertEqual(r.boulders, wr.Boulders(10, (0.5, 2), (110, 108, 100), 20))
        self.assertIsNone(parse(GOOD).boulders)
        self.assertIsNotNone(wr.load(ROOT / "tools/recipes/lofoten.json").boulders)
        def rejects(value, text):
            RecipeTest.rejects(self, dict(GOOD, boulders=value), text)
        rejects([], "boulders must be an object")
        rejects(dict(BOULDERS, depth=1), "boulders has unknown key 'depth'")
        rejects({"every_m": 10, "rgb": [1, 2, 3]}, "boulders is missing 'size_m'")
        rejects(dict(BOULDERS, every_m=1), "boulders.every_m must be in 2..1000")
        rejects(dict(BOULDERS, size_m=[2, 1]), "[smallest, largest]")
        rejects(dict(BOULDERS, size_m=[1]), "[smallest, largest]")
        rejects(dict(BOULDERS, size_m=[0.1, 1]), "boulders.size_m must be in 0.2..6")
        rejects(dict(BOULDERS, rgb=[1, 2]), "boulders.rgb must be three integers")
        rejects(dict(BOULDERS, tone=65), "boulders.tone must be in 0..64")

    def test_deterministic_spread_and_size(self):
        rocks = self.place()
        again = self.place()
        self.assertEqual([(r.x, r.z, r.radius) for r in rocks], [(r.x, r.z, r.radius) for r in again])
        self.assertNotEqual([r.x for r in rocks], [r.x for r in self.place(seed="u")])
        # About one cluster of 1-5 rocks per 10 m of the 400 m shore.
        self.assertTrue(40 <= len(rocks) <= 160, len(rocks))
        self.assertTrue(all(0.37 <= r.radius <= 2 for r in rocks))
        # Inland is -X: from 2 m inland to 1.8 m out, plus the cluster's spread along Z only.
        self.assertTrue(all(-2.0 <= r.x <= 1.8 for r in rocks))
        wet = [r for r in rocks if r.x > 0]
        self.assertTrue(0.2 < len(wet) / len(rocks) < 0.6)             # some in the water
        self.assertTrue(all(r.ground == max(wb.SEA_FLOOR_M, -0.25 * r.x) for r in rocks))
        self.assertLess(len(self.place(every_m=40)), len(rocks))
        sparse = self.place(density=lambda x, z: 0.2 if z < 200 else 2.0)
        self.assertLess(3 * sum(r.z < 200 for r in sparse), sum(r.z >= 200 for r in sparse))

    def test_blocked_and_cliffs(self):
        blocked = wb.Blocked([(0, 200, 10, 20, 1, 0)], [((-30, 50), (-30, 90))])
        rocks = self.place(blocked=blocked)
        self.assertFalse(any(blocked(r.x, r.z, r.radius) for r in rocks))
        self.assertFalse(any(174 <= r.z <= 226 for r in rocks))        # the obstacle and 6 m
        self.assertTrue(any(r.z < 170 for r in rocks) and any(r.z > 230 for r in rocks))
        steep = [((0, 0, z), (0, 0, z + 8), (-8, 60, z)) for z in range(0, 400, 8)]
        rocks = self.place(steep)
        self.assertTrue(rocks)
        self.assertTrue(all(r.x > 0 for r in rocks))                   # only at the foot, in water

    def test_faces(self):
        for rock in self.place():
            faces = wb.faces(rock, (110, 108, 100), 20)
            rings = 3 if rock.radius >= wb.SMALL_M else 2
            self.assertEqual(len(faces), 2 * (rings - 1) * rock.sides + rock.sides - 2)
            top = max(p[1] for f, _ in faces for p in f)
            low = min(p[1] for f, _ in faces for p in f)
            self.assertLess(low, min(rock.surface(rock.x, rock.z), rock.ground))   # sunk in
            self.assertGreater(top, rock.ground)
            self.assertGreaterEqual(low, -1.4)
            centre = (rock.x, (top + low) / 2, rock.z)
            self.assertEqual(outward([f for f, _ in faces], centre), {False})   # as boxes
            colours = {c for _, c in faces}
            self.assertTrue(all(0 <= k <= 255 for c in colours for k in c))

    def test_faces_wind_like_boxes(self):
        """Solids wind clockwise in simulation X/Z (outward once mesh X reflects it), and rocks
        (test_faces) wind the same way."""
        drawn = []
        world = SimpleNamespace(quad=lambda a, b, c, d, color: drawn.extend(((a, c, b), (a, d, c))))
        atlas_bake.gen.World.box(world, 0, 0, 2, 2, 0, 2, (1, 1, 1))
        self.assertEqual(outward(drawn, (0, 1, 0)), {False})

    def test_bake_gathers_segments(self):
        world = SimpleNamespace(recipe=parse(dict(GOOD, boulders=BOULDERS)), geography_cache={})
        land = [((0, 0, 0), (0, 0, 8), (-8, 1, 0)), ((-8, 1, 0), (0, 0, 8), (-8, 2, 8))]
        atlas_bake.AtlasWorld.land_shoreline(world, land)
        self.assertEqual(world.geography_cache["shore_segments"],
                         [((0, 0, 0), (0, 0, 8), (-8, 1, 0))])


PEAK = {"kind": "peak", "at": [0, 0], "height_m": 400, "radius_m": 300}
RIDGE = {"kind": "ridge", "points": [[-200, 0], [200, 50]], "height_m": 300, "radius_m": 200}
SEA = {"kind": "sea_cliff", "points": [[370, -200], [370, 200]], "height_m": 90, "radius_m": 120}
CLIFF = {"kind": "cliff", "at": [0, 0], "radius_m": 400, "slope": 4}


def stamps(*docs):
    return parse({"name": "s", "version": 1, "seed": 1, "stamps": list(docs)}).stamps


class StampRecipeTest(unittest.TestCase):
    def rejects(self, text, doc, **change):
        doc = {k: v for k, v in dict(doc, **change).items() if v is not None}
        with self.assertRaises(wr.RecipeError) as caught:
            stamps(doc)
        self.assertIn(text, str(caught.exception))
        self.assertNotIn("\n", str(caught.exception))

    def test_accepts(self):
        peak, ridge, cliff = stamps(dict(PEAK, rough=0, sharp=2), RIDGE, CLIFF)
        self.assertEqual((peak.kind, peak.points, peak.rough, peak.sharp), ("peak", ((0, 0),), 0, 2))
        self.assertEqual((len(ridge.points), cliff.slope), (2, 4))
        self.assertEqual(parse({"name": "s", "version": 1, "seed": 1}).stamps, ())

    def test_rejects(self):
        self.rejects("kind must be one of cliff, peak, ridge, sea_cliff", PEAK, kind="volcano")
        self.rejects("kind must be one of", PEAK, kind=None)
        self.rejects("kind must be one of", PEAK, kind=["peak"])
        self.rejects("missing 'height_m'", PEAK, height_m=None)
        self.rejects("missing 'slope'", CLIFF, slope=None)
        self.rejects("unknown key 'slope'", PEAK, slope=2)
        self.rejects("unknown key 'height_m'", CLIFF, height_m=20)
        self.rejects("unknown key 'at'", RIDGE, at=[0, 0])
        self.rejects("height_m must be in 1..655.35", PEAK, height_m=656)
        self.rejects("radius_m must be in 32..3000", PEAK, radius_m=0)
        self.rejects("slope must be in 0.1..8", CLIFF, slope=9)
        self.rejects("rough must be in 0..1", RIDGE, rough=1.1)
        self.rejects("sharp must be in 0.25..4", PEAK, sharp=0)
        self.rejects("must be [x, z]", PEAK, at=[1, 2, 3])
        self.rejects("must be in -16000..16000", PEAK, at=[0, 20000])
        self.rejects("at must be a number", PEAK, at=[0, "1"])
        self.rejects("2..16 points", RIDGE, points=[[0, 0]])
        self.rejects("2..16 points", RIDGE, points=[[0, 0]] * 17)
        for text, listed in (("stamps must be a list", {}), ("stamps must be a list", [PEAK] * 129),
                             ("stamps[0] must be an object", ["peak"])):
            with self.assertRaises(wr.RecipeError) as caught:
                parse({"name": "s", "version": 1, "seed": 1, "stamps": listed})
            self.assertIn(text, str(caught.exception))

    def test_sea_cliff(self):
        s, = stamps(dict(SEA, rgb=[1, 2, 3]))
        self.assertEqual((s.height_m, len(s.points), s.rgb), (90, 2, (1, 2, 3)))
        self.assertIsNone(stamps(SEA)[0].rgb)
        self.rejects("missing 'height_m'", SEA, height_m=None)
        self.rejects("unknown key 'sharp'", SEA, sharp=1)
        self.rejects("unknown key 'rgb'", RIDGE, rgb=[1, 2, 3])
        self.rejects("height_m must be in", SEA, height_m=656)
        self.rejects("2..16 points", SEA, points=[[0, 0]])
        for bad in ([1, 2], [1, 2, 256], [1, 2, True], "red"):
            self.rejects("rgb must be three integers", SEA, rgb=bad)

    def test_village_shelf(self):
        doc = {"name": "s", "version": 1, "seed": 1}
        self.assertEqual(parse(doc).village_shelf_m, 0)
        self.assertEqual(parse(dict(doc, village_shelf_m=90)).village_shelf_m, 90)
        for bad in (-1, 401, "90", True):
            with self.assertRaises(wr.RecipeError):
                parse(dict(doc, village_shelf_m=bad))

    def test_shipped_recipes_parse(self):
        self.assertEqual(wr.load(ROOT / "tools/recipes/lofoten-tw1.json").sha256,
                         "21b660077f7e028d37207c925ca35eaee899bae93360438ddab509778c8d9bc1")
        self.assertEqual(wr.load(ROOT / "tools/recipes/lofoten-tw2.json").sha256,
                         "9c89bc965c7a0c2d352f01b22752775255e89f7db7dabad615c4339323118a24")
        shipped = wr.load(ROOT / "tools/recipes/lofoten.json").stamps
        self.assertEqual(sum(s.kind == "sea_cliff" for s in shipped), 5)

    def test_lofoten_keeps_village_shelf(self):
        # TW3: the TW1 recipe (no shelf) moved the HAMNHOLM visit berth about 8 m, and its ferry
        # leg then had no route at 22 m clearance. A 90 m shelf gives plain seed 22's docks and
        # all three ferry calls (a bake in build/tw3, not rerun here). Dropping it is a regression.
        self.assertEqual(wr.load(ROOT / "tools/recipes/lofoten-tw1.json").village_shelf_m, 0)
        for name in ("lofoten-tw2", "lofoten"):
            self.assertGreaterEqual(wr.load(ROOT / f"tools/recipes/{name}.json").village_shelf_m, 90)


def noise(tag, x, y):
    return 0.5 + 0.5 * math.sin(tag + 1.7 * x + 2.3 * y) * math.cos(0.9 * x - 1.3 * y)


class StampShapeTest(unittest.TestCase):
    SIZE, CELL = 60, 16

    def field(self, keep=1.0):
        n = self.SIZE
        land = [1000 if 5 <= i < 55 and 5 <= j < 55 else -1000 for j in range(n) for i in range(n)]
        return [2.0 if e > 0 else 0.5 for e in land], land, [keep] * (n * n)

    def raised(self, *docs, keep=1.0, noise=noise):
        heights, land, keeps = self.field(keep)
        ws.apply(heights, land, keeps, self.SIZE, self.CELL, (30, 30), stamps(*docs), noise)
        return heights

    def test_deterministic_and_bounded(self):
        a = self.raised(PEAK, RIDGE, CLIFF)
        self.assertEqual(a, self.raised(PEAK, RIDGE, CLIFF))
        before, land, _ = self.field()
        self.assertTrue(all(h == b for h, b, e in zip(a, before, land) if e <= 0))
        self.assertTrue(all(h >= b for h, b in zip(a, before)))
        self.assertLessEqual(max(a), 400)
        self.assertGreater(max(a), 150)

    def test_orientation(self):
        a = self.raised(dict(PEAK, at=[160, -80], rough=0, radius_m=120), noise=lambda *_: 0.5)
        k = 35 * self.SIZE + 20                   # x = -east, z = north: cell (30 - 10, 30 + 5)
        self.assertGreater(a[k], 2.0)
        mirrored = 25 * self.SIZE + 40
        self.assertEqual(a[mirrored], 2.0)
        mean = [sum((h - 2) * v for h, v in zip(a, axis) if h > 2) / sum(h - 2 for h in a if h > 2)
                for axis in ([i % self.SIZE for i in range(len(a))],
                             [i // self.SIZE for i in range(len(a))])]
        self.assertAlmostEqual(mean[0], 20, delta=1.5)
        self.assertAlmostEqual(mean[1], 35, delta=1.5)

    def test_shelves_and_shore_stay(self):
        before, _, _ = self.field()
        self.assertEqual(self.raised(PEAK, CLIFF, keep=0.0), before)
        a = self.raised(dict(PEAK, radius_m=3000), CLIFF)
        self.assertEqual(a[30 * self.SIZE + 5], 2.0)    # the first land cell from the water

    def test_cliff_steepens_only(self):
        wide = dict(PEAK, radius_m=3000)
        plain, steep = self.raised(wide), self.raised(wide, dict(CLIFF, at=[320, 0], radius_m=200))
        k = 30 * self.SIZE + 8
        self.assertGreater(steep[k], plain[k] * 2)
        self.assertTrue(all(s >= p for s, p in zip(steep, plain)))
        self.assertEqual(self.raised(CLIFF), self.field()[0])

    def test_not_a_smooth_cone(self):
        a = self.raised(dict(PEAK, rough=0.6))
        ring = [a[(30 + dj) * self.SIZE + 30 + di]
                for di, dj in ((8, 0), (0, 8), (-8, 0), (0, -8))]
        self.assertGreater(max(ring) - min(ring), 20)

    def test_sea_cliff_lifts_the_shore(self):
        # Cell (5, 30) is the first land cell at X = 400, cell (4, 30) the water beside it.
        a, before = self.raised(dict(SEA, rough=0)), self.field()[0]
        row = 30 * self.SIZE
        self.assertEqual([a[row + i] for i in (4, 5, 6)], [90, 90, 90])
        self.assertEqual(a[row + 3], before[row + 3])          # water no land vertex reads
        self.assertTrue(all(h >= b for h, b in zip(a, before)))
        self.assertLessEqual(max(a), 90)
        # A stretch, not the coast: past the radius the shore keeps its strip.
        self.assertEqual(a[10 * self.SIZE + 5], 2.0)
        self.assertEqual(a[row + 54], 2.0)
        self.assertEqual(a, self.raised(dict(SEA, rough=0)))

    def test_sea_cliff_keeps_the_shelves(self):
        before = self.field()[0]
        self.assertEqual(self.raised(SEA, keep=0.0), before)
        half = self.raised(dict(SEA, rough=0), keep=0.5)
        self.assertEqual(half[30 * self.SIZE + 5], 46.0)

    def test_sea_cliff_carries_the_wall_behind(self):
        wide = dict(PEAK, radius_m=3000, rough=0)
        low, high = self.raised(wide), self.raised(wide, dict(SEA, rough=0))
        k = 30 * self.SIZE + 7
        self.assertGreater(high[k], 90)
        self.assertGreater(high[k], low[k] + 40)
        self.assertEqual(low[k + 30], high[k + 30])

    def test_sea_cliff_breaks_its_top(self):
        a = self.raised(dict(SEA, rough=0.8))
        top = [a[j * self.SIZE + 5] for j in range(22, 39)]
        self.assertGreater(max(top) - min(top), 15)
        self.assertGreaterEqual(min(top), 90 * 0.2)

    def test_face_color(self):
        s = stamps(dict(SEA, rgb=[100, 110, 250]))
        flat = [(370, 5, 0), (378, 5, 0), (370, 6, 8)]
        face = [(370, 0, 0), (370, 0, 8), (366, 60, 0)]
        self.assertIsNone(ws.face_color(s, flat, noise))
        self.assertEqual(ws.face_color(s, face, lambda *_: 0.5), (100, 110, 250))
        self.assertEqual(ws.face_color(s, face, lambda *_: 1.0), (113, 123, 255))
        self.assertIsNone(ws.face_color(s, [(x - 300, y, z) for x, y, z in face], noise))
        self.assertIsNone(ws.face_color(stamps(SEA), face, noise))
        self.assertEqual(atlas_bake.AtlasWorld.face_color(
            SimpleNamespace(recipe=SimpleNamespace(stamps=s), vnoise=noise), flat), None)

    def test_shore_cells(self):
        _, land, _ = self.field()
        d = ws.shore_cells(land, self.SIZE)
        self.assertEqual((d[0], d[30 * self.SIZE + 5], d[30 * self.SIZE + 8]), (0, 1, 4))


class StampBakeTest(unittest.TestCase):
    """The bake's own checks, on a stub world: water at X > 0, a 60 x 60 cell map."""

    def world(self, *docs, shelf=0):
        n = 60
        return SimpleNamespace(
            recipe=parse({"name": "s", "version": 1, "seed": 1, "stamps": list(docs),
                          "village_shelf_m": shelf}),
            bounds=(-400, -400, 400, 400), S=n, ox=30, oy=30, vnoise=noise,
            elev=[1000 if i >= 30 else -1000 for j in range(n) for i in range(n)],
            field=lambda x, z: (-x, 0), atlas_sites={"village": [{"x": 40, "y": 30}]})

    def test_points_must_fit_the_map(self):
        def fails(text, *docs):
            with self.assertRaises(SystemExit) as caught:
                atlas_bake.AtlasWorld.recipe_stamps(self.world(*docs), [1.0] * 3600, [1.0] * 3600)
            self.assertIn(text, str(caught.exception))
        fails("stamps[1] at 500,0 is outside the map", dict(PEAK, at=[-80, 0]), dict(CLIFF, at=[500, 0]))
        fails("outside the map", dict(RIDGE, points=[[-80, 0], [-80, 401]]))
        fails("on water", dict(PEAK, at=[80, 0]))
        heights = [1.0] * 3600
        atlas_bake.AtlasWorld.recipe_stamps(self.world(dict(PEAK, at=[-200, 0]), RIDGE), heights,
                                            [1.0] * 3600)
        self.assertGreater(max(heights), 50)

    def test_village_shelf_widens_only(self):
        keep = [1.0] * 3600
        wide = atlas_bake.AtlasWorld.village_shelf(self.world(shelf=90), keep)
        self.assertEqual(keep, [1.0] * 3600)
        self.assertEqual(wide[30 * 60 + 50], 0.0)          # 160 m from the site, the shelf is 165 m
        self.assertEqual(wide[30 * 60 + 57], 1.0)          # 272 m away, past the 100 m fade
        self.assertTrue(all(w <= k for w, k in zip(wide, keep)))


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
