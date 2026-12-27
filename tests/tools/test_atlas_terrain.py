"""The native terrain of the atlas bakes and the plain definitions in plain_terrain.py agree on every bit."""
import math
from pathlib import Path
import random
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import archipelago_atlas_bake as bake  # noqa: E402
import native_terrain  # noqa: E402
import plain_terrain  # noqa: E402
import water_mesh  # noqa: E402
import world_recipe  # noqa: E402

SEED = 5                                       # not Lofoten: another seed, origin and coast


class AtlasTerrain(unittest.TestCase):
    def check(self, step, recipe=None):
        native, plain = (world(SEED, step, recipe=recipe) for world in (bake.AtlasWorld, plain_terrain.PlainWorld))
        a, b = native.uncut_terrain(), plain.uncut_terrain()
        self.assertGreater(a.filled_pockets, 500)
        self.assertEqual(a.filled_pockets, b.filled_pockets)
        self.assertTrue(native.shaped_heights() == plain.shaped_heights(), 'heights')
        for key in ('water', 'land'):          # bytes, so that a signed zero counts
            self.assertTrue(getattr(a, key).tobytes() == getattr(b, key).tobytes(), key)
        self.assertTrue(a.colours == b.colours, 'colours')
        self.assertTrue(native.ground_table() == plain.ground_table(), 'ground table')
        self.assertTrue(native.geography_cache.get('shore_segments')
                        == plain.geography_cache.get('shore_segments'), 'shoreline')
        return a

    def test_coarse_shore(self):
        self.check(16)

    def test_every_recipe_part(self):
        recipe = world_recipe.load(ROOT / 'tests/tools/mixed_recipe.json')
        self.assertEqual({s.kind for s in recipe.stamps}, {'peak', 'ridge', 'cliff', 'sea_cliff'})
        self.assertTrue(recipe.relief and recipe.shore_rough and recipe.boulders and recipe.shore
                        and recipe.bands and recipe.village_shelf_m)
        self.land_map(self.check(8, recipe))

    def test_faults(self):
        world = bake.AtlasWorld(SEED, 8)
        world.elev = [700000] * len(world.elev)
        world.geography_cache = {}
        with self.assertRaisesRegex(ValueError, 'ground above 655.35 m'):
            world.shaped_heights()
        with self.assertRaisesRegex(ValueError, 'expected the Lofoten range grid'):
            native_terrain.range_sidecar(world, None)

    def land_map(self, terrain):
        """Heights and crossings on the finished mesh against a search of the triangles nearby."""
        vertices, _, land, _, _ = terrain.cut([])
        cells = {}
        for ids in land:
            face = [(-vertices[i][0], *vertices[i][1:]) for i in ids]
            (x0, x1), (z0, z1) = ((math.floor(min(p[k] for p in face) / 32),
                                   math.floor(max(p[k] for p in face) / 32)) for k in (0, 2))
            for i in range(x0, x1 + 1):
                for j in range(z0, z1 + 1):
                    cells.setdefault((i, j), []).append(face)

        def height(x, z):
            for a, b, c in cells.get((math.floor(x / 32), math.floor(z / 32)), ()):
                area = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])
                if abs(area) >= 1e-9:
                    u = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / area
                    v = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / area
                    if min(u, v, 1 - u - v) >= -1e-6:
                        return u * a[1] + v * b[1] + (1 - u - v) * c[1]

        def crossings(a, b):
            dx, dz, shares = b[0] - a[0], b[1] - a[1], []
            (x0, x1), (z0, z1) = ((math.floor(min(a[k], b[k]) / 32), math.floor(max(a[k], b[k]) / 32))
                                  for k in (0, 1))
            for face in (f for j in range(z0, z1 + 1) for i in range(x0, x1 + 1) for f in cells.get((i, j), ())):
                for p, q in zip(face, face[1:] + face[:1]):
                    ex, ez, px, pz = q[0] - p[0], q[2] - p[2], p[0] - a[0], p[2] - a[1]
                    cross = dx * ez - dz * ex
                    if abs(cross) >= 1e-9:
                        t, u = (px * ez - pz * ex) / cross, (px * dz - pz * dx) / cross
                        if 0 < t < 1 and -1e-6 <= u <= 1 + 1e-6:
                            shares.append(t)
            return shares

        native, rng, dry = water_mesh.Land(vertices, land), random.Random(3), 0
        places = [(rng.uniform(-3000, 3000), rng.uniform(-3000, 3000)) for _ in range(6000)]
        places += [(-vertices[ids[0]][0], vertices[ids[0]][2]) for ids in rng.sample(land, 2000)]
        for x, z in places:
            want = height(x, z)
            self.assertEqual(native.height(x, z), want)
            dry += want is not None
        self.assertGreater(dry, 3000)
        self.assertLess(dry, len(places) - 1000)
        for x, z in places[-1000:]:
            b = x + rng.uniform(-60, 60), z + rng.uniform(-60, 60)
            self.assertEqual(list(native.crossings((x, z), b)), crossings((x, z), b))


if __name__ == '__main__':
    unittest.main()
