#!/usr/bin/env python3
"""G1b-1: the coast-atlas bake mode of generate_archipelago.py (seed 5, 16 m shore lattice).

Checks the emitted pack independently of the generator's own assertions and that the shipped
default bake is untouched.
"""
from collections import Counter, defaultdict, deque
import hashlib
import json
import math
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import map_pack  # noqa: E402

SEED = 5
CLEAR = 18                     # hull 6 m + 12 m shore clearance (G0)


def segment_distance(p, a, b):
    dx, dz = b[0] - a[0], b[1] - a[1]
    t = max(0, min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dz) / (dx * dx + dz * dz)))
    return math.hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dz)


class AtlasBake(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory()
        cls.out = Path(cls.directory.name)
        subprocess.run([sys.executable, str(ROOT / "tools/generate_archipelago.py"),
                        "--coast-atlas-seed", str(SEED), "--shore-step", "16",
                        "--output", str(cls.out)], check=True, capture_output=True)
        cls.manifest = json.loads((cls.out / "manifest.json").read_text())
        vertices, triangles, water, _ = map_pack.read_pack(cls.out / "scenery.bin")
        cls.xz = [(-v[0], v[2]) for v in vertices]
        cls.triangles = triangles
        cls.water = triangles[:water]
        edges = defaultdict(list)
        for n, (ids, _) in enumerate(cls.water):
            for a, b in zip(ids, ids[1:] + ids[:1]):
                edges[tuple(sorted((a, b)))].append(n)
        cls.edges = edges
        adjacent = defaultdict(list)
        for owners in edges.values():
            if len(owners) == 2:
                adjacent[owners[0]].append(owners[1])
                adjacent[owners[1]].append(owners[0])
        cls.body = {}
        cls.shore = [edge for edge, owners in edges.items() if len(owners) == 1]
        cls.segments = defaultdict(list)
        for a, b in cls.shore:
            p, q = cls.xz[a], cls.xz[b]
            for cx in range(math.floor(min(p[0], q[0]) / 64) - 1, math.floor(max(p[0], q[0]) / 64) + 2):
                for cz in range(math.floor(min(p[1], q[1]) / 64) - 1,
                                math.floor(max(p[1], q[1]) / 64) + 2):
                    cls.segments[(cx, cz)].append((p, q))
        cls.adjacent = adjacent

    @classmethod
    def tearDownClass(cls):
        cls.directory.cleanup()

    def shore_distance(self, x, z):
        return min((segment_distance((x, z), p, q)
                    for p, q in self.segments.get((math.floor(x / 64), math.floor(z / 64)), ())),
                   default=64)

    def triangle_at(self, x, z):
        for n, (ids, _) in enumerate(self.water):
            pts = [self.xz[i] for i in ids]
            if min(p[0] for p in pts) - .01 <= x <= max(p[0] for p in pts) + .01 \
                    and min(p[1] for p in pts) - .01 <= z <= max(p[1] for p in pts) + .01:
                cross = [(b[0] - a[0]) * (z - a[1]) - (b[1] - a[1]) * (x - a[0])
                         for a, b in zip(pts, pts[1:] + pts[:1])]
                if min(cross) >= -1e-6 or max(cross) <= 1e-6:
                    return n
        return None

    def component(self, start):
        seen, pending = {start}, deque([start])
        while pending:
            for m in self.adjacent[pending.popleft()]:
                if m not in seen:
                    seen.add(m)
                    pending.append(m)
        return seen

    def test_topology(self):
        self.assertLessEqual(max(len(o) for o in self.edges.values()), 2)
        degree = Counter(i for edge in self.shore for i in edge)
        self.assertEqual(set(degree.values()), {2}, 'shore edges form closed loops')
        for ids, _ in self.water:
            a, b, c = [self.xz[i] for i in ids]
            area = (b[1] - a[1]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[1] - a[1])
            self.assertNotEqual(area, 0)

    def test_budget(self):
        counts = self.manifest['counts']
        self.assertLessEqual(counts['triangles'], 650_000)
        self.assertLessEqual(counts['scenery_bytes'], 6_000_000)
        self.assertEqual(counts['triangles'], len(self.triangles))
        self.assertEqual(counts['water_triangles'], len(self.water))
        header = (self.out / "water.h").read_text()
        self.assertEqual(header.count('{ {'), len(self.water))
        self.assertIn(f'archipelago_navigation_triangles = {len(self.water)}', header)

    def test_spawn_and_forward_run(self):
        spawn = self.triangle_at(0, 0)
        self.assertIsNotNone(spawn)
        self.assertGreaterEqual(self.shore_distance(0, 0), CLEAR)
        run = 0
        while self.shore_distance(0, -(run + 8)) >= CLEAR and self.triangle_at(0, -(run + 8)) \
                is not None and run < 200:
            run += 8
        self.assertGreaterEqual(run, 60)
        self.assertGreaterEqual(self.manifest['spawn']['clear_run_m'], 60)
        self.main = self.component(spawn)
        self.assertGreater(len(self.main), len(self.water) // 2)

    def test_places_are_reachable_water(self):
        main = self.component(self.triangle_at(0, 0))
        places = self.manifest['places']
        self.assertGreaterEqual(len(places), 6)
        roles = {p['role'] for p in places}
        self.assertTrue({'village', 'marina', 'fishing', 'boathouse'} <= roles)
        for place in places:
            x, z = place['position']
            n = self.triangle_at(x, z)
            self.assertIn(n, main, place['name'])
            self.assertGreaterEqual(self.shore_distance(x, z), CLEAR, place['name'])
            self.assertEqual(place['name'], place['name'].upper())
            self.assertLessEqual(len(place['name']), 12)
            if 'capture' in place:
                self.assertEqual(place['capture']['start'], place['position'])
        places_h = (self.out / "places.h").read_text()
        self.assertEqual(places_h.count('{ "'), len(places))

    def test_atlas_provenance(self):
        atlas = self.manifest['atlas']
        self.assertEqual(atlas['seed'], SEED)
        self.assertTrue(all(atlas['gates'].values()))
        self.assertGreaterEqual(len(atlas['sites']['village']), 2)

    def test_default_bake_untouched(self):
        shipped = ROOT / "assets/geometry/archipelago"
        manifest = json.loads((shipped / "manifest.json").read_text())
        self.assertEqual(hashlib.sha256((shipped / "scenery.bin").read_bytes()).hexdigest(),
                         manifest['scenery_sha256'])
        self.assertEqual(manifest['seed'], 41717)
        self.assertEqual(manifest['recipe'], 7)


if __name__ == "__main__":
    unittest.main()
