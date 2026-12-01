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


def check_voyages(test, manifest):
    """G4b: generated voyages from the discovered sites (any dressed seed)."""
    v = manifest['voyages']
    test.assertIsNotNone(v)
    kinds = [c['kind'] for c in v['craft']]
    places = {p['name']: p['role'] for p in manifest['places']}
    sites = {s['name']: s['role'] for s in manifest['settlements']}
    fishing = [n for n, r in sites.items() if r == 'fishing']
    dropped = {(d['craft'], d['site']): d['reason'] for d in v['drops']}
    for d in v['drops']:
        test.assertTrue(d['reason'] and d['craft'], d)
    ferry = [c for c in v['craft'] if c['kind'] == 'ferry']
    villages = [n for n, r in sites.items() if r == 'village']
    if len(villages) >= 2 and ('ferry', None) not in dropped:
        test.assertEqual(len(ferry), 1, v['drops'])
        calls = ferry[0]['calls']
        test.assertTrue(2 <= len(calls) <= 4, calls)
        test.assertGreaterEqual(len({b.split('_')[0] for b in calls}), 2)
        test.assertEqual(calls[-1], ferry[0]['tour'][0].lower() + '_visit')   # back where it began
        test.assertTrue(all(sites[n] == 'village' for n in ferry[0]['tour']))
    fishers = [c for c in v['craft'] if c['kind'] == 'fisher']
    test.assertEqual(len(fishers) + sum(1 for (k, _) in dropped if k == 'fisher'), len(fishing), v['drops'])
    # Two leisure craft between distinct sites; a seed that cannot route a second one says so.
    test.assertGreaterEqual(kinds.count('leisure'), 1, v['drops'])
    if kinds.count('leisure') < 2:
        test.assertIn(('leisure', None), dropped, v['drops'])
    homes = {c['home'] for c in v['craft'] if c['kind'] == 'leisure'}
    test.assertEqual(len(homes), kinds.count('leisure'))
    for c in v['craft']:
        if c['kind'] == 'leisure':
            test.assertNotEqual(c['target'], c['home'])
            test.assertIn(c['target'], sites)
        test.assertTrue(c['exact']['hull_swept'])
        test.assertLessEqual(c['pieces'], 96)
    test.assertGreaterEqual(v['covers_hours'], 2.0)
    test.assertGreater(v['min_separation_m'], 100)
    test.assertEqual(len({c['berth'] for c in v['craft']}), len(v['craft']))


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
        cls.vertices = vertices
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
        if not hasattr(self, 'cells'):
            type(self).cells = defaultdict(list)
            for n, (ids, _) in enumerate(self.water):
                pts = [self.xz[i] for i in ids]
                for cx in range(math.floor(min(p[0] for p in pts) / 64),
                                math.floor(max(p[0] for p in pts) / 64) + 1):
                    for cz in range(math.floor(min(p[1] for p in pts) / 64),
                                    math.floor(max(p[1] for p in pts) / 64) + 1):
                        self.cells[(cx, cz)].append((n, pts))
        for n, pts in self.cells.get((math.floor(x / 64), math.floor(z / 64)), ()):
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
        self.assertLessEqual(counts['triangles'], 700_000)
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

    def rect_points(self, x, z, width, depth, angle, step=1.5):
        c, s = math.cos(angle), math.sin(angle)
        nx, nz = max(1, math.ceil(width / step)), max(1, math.ceil(depth / step))
        return [(x + c * u - s * v, z + s * u + c * v)
                for u in [-width / 2 + width * i / nx for i in range(nx + 1)]
                for v in [-depth / 2 + depth * j / nz for j in range(nz + 1)]]

    def test_settlements_are_dressed(self):
        """G1b-2: counts, free visitor berths, and the life.h tables match the manifest."""
        settlements = {s['name']: s for s in self.manifest['settlements']}
        roles = Counter(s['role'] for s in settlements.values())
        # G3a: the role mix reaches the G0 capacity (2-4 villages, 3-6 marinas, 1-2 fishing
        # harbours, 15 boathouse groups) and the pilot's own places keep their dressing.
        self.assertTrue(2 <= roles['village'] <= 4, roles)
        self.assertTrue(3 <= roles['marina'] <= 6, roles)
        self.assertTrue(1 <= roles['fishing'] <= 2, roles)
        self.assertGreaterEqual(roles['boathouse'], 15)
        village = next(s for s in settlements.values() if s['role'] == 'village')
        self.assertGreaterEqual(village['houses'], 48)
        self.assertGreaterEqual(village['boathouses'], 6)
        for name in ('SALTVIK', 'GASTHAMN', 'FISKELAGE', 'BADHUS', 'NOTHUS', 'STRANDHUS', 'BOTVIK', 'KLINTHUS'):
            self.assertIn(name, settlements)
        berths = [b for s in settlements.values() for b in s['berths']]
        self.assertLessEqual(len(berths), 128, 'BOAT_SCENE_BERTHS')
        self.assertGreater(len(berths), 32, 'G4a: boats at every site, past the old 32-hull cap')
        self.assertEqual(len({b['id'] for b in berths}), len(berths))
        for s in settlements.values():
            if s['name'] in ('SALTVIK', 'GASTHAMN', 'FISKELAGE'):
                self.assertTrue(s['free_visitor_berths'], s['name'])
            if s['role'] in ('village', 'marina', 'fishing'):
                self.assertIsNotNone(s['approach'], s['name'])
        for b in berths:
            self.assertLessEqual(len(b['id']), 23)
        life = (self.out / "life.h").read_text()
        self.assertIn(f'#define ARCHIPELAGO_MOORING_COUNT {len(berths)}u', life)
        self.assertIn(f'.berth_count = {len(berths)},', life)
        berth_table = life.split('.traffic_present', 1)[0]      # the vessel table repeats recipes later
        self.assertEqual(berth_table.count('.recipe = BOAT_SCENE_BERTH_'), len(berths))
        windows = self.manifest['counts']['residential_windows']
        self.assertIn(f'#define ARCHIPELAGO_WINDOW_COUNT {windows}u', life)
        # the scene draws three panes per window within 430 m of the player: no more than the
        # 3,072-part scene holds where the player spawns (other villages are 1 km or more away)
        self.assertLessEqual(self.manifest['site_discovery']['caps']['scene_parts_near_spawn']['parts'],
                             3072, 'window panes must fit the 3,072-part scene')

    def test_berth_hulls_are_clear_water(self):
        """Every moored hull lies in the spawn water body, 0.3 m from any shore or pier edge."""
        main = self.component(self.triangle_at(0, 0))
        sizes = {'SKIFF': (4.5, 1.9), 'RUNABOUT': (5.8, 2.15), 'SAILBOAT': (8.4, 2.65),
                 'CRUISER': (7.6, 2.8), 'SPEEDBOAT': (8.1, 2.25), 'SAILBOAT_7M': (7.0, 2.35),
                 'WORKBOAT': (11.0, 3.7)}
        hulls = []
        for s in self.manifest['settlements']:
            for b in s['berths']:
                length, beam = sizes[b['recipe']]
                angle = math.atan2(-math.cos(b['heading_radians']), math.sin(b['heading_radians']))
                for p in self.rect_points(b['x'], b['z'], length, beam, angle):
                    self.assertIn(self.triangle_at(*p), main, b['id'])
                    self.assertGreaterEqual(self.shore_distance(*p), 0.3, b['id'])
                hulls.append((b['id'], b['x'], b['z'], max(sizes[b['recipe']]) / 2))
                self.assertEqual(len(b['ties']), 2)
        for n, (a, ax, az, ar) in enumerate(hulls):
            for b, bx, bz, br in hulls[n + 1:]:
                self.assertGreater(math.hypot(ax - bx, az - bz), min(ar, br), (a, b))

    def test_buildings_stand_on_dry_stepped_ground(self):
        """Footprints are dry with 1 m to spare; plinths stay within the G0 4 m."""
        for s in self.manifest['settlements']:
            for b in s['buildings']:
                self.assertLessEqual(b['plinth_m'], 4.0, (s['name'], b))
                for p in self.rect_points(b['x'], b['z'], b['width_m'], b['depth_m'],
                                          b['angle_radians'], 3.0):
                    self.assertIsNone(self.triangle_at(*p), (s['name'], b))
                    self.assertGreaterEqual(self.shore_distance(*p), 0.3, (s['name'], b))

    def test_relief_rises_above_the_atlas(self):
        relief = self.manifest['relief']
        self.assertGreaterEqual(relief['max_ground_m'], 55)
        tops = [max(v[1] for v in self.vertices) for _ in (0,)]
        self.assertGreaterEqual(tops[0], 55)

    def test_pilot_seed_keeps_its_voyages(self):
        check_voyages(self, self.manifest)
        kinds = {c['kind'] for c in self.manifest['voyages']['craft']}
        self.assertEqual(kinds, {'ferry', 'fisher', 'leisure'})

    def test_default_bake_untouched(self):
        shipped = ROOT / "assets/geometry/archipelago"
        manifest = json.loads((shipped / "manifest.json").read_text())
        self.assertEqual(hashlib.sha256((shipped / "scenery.bin").read_bytes()).hexdigest(),
                         manifest['scenery_sha256'])
        self.assertEqual(manifest['seed'], 41717)
        self.assertEqual(manifest['recipe'], 7)


class DressedOtherSeed(unittest.TestCase):
    """G3a/G4b: a seed beyond the pilot bakes fully dressed with its own generated voyages."""

    OTHER = 22

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory()
        out = Path(cls.directory.name)
        subprocess.run([sys.executable, str(ROOT / "tools/generate_archipelago.py"),
                        "--coast-atlas-seed", str(cls.OTHER), "--shore-step", "16",
                        "--output", str(out)], check=True, capture_output=True)
        cls.manifest = json.loads((out / "manifest.json").read_text())

    @classmethod
    def tearDownClass(cls):
        cls.directory.cleanup()

    def test_dressed_with_voyages(self):
        m = self.manifest
        self.assertNotIn('geography_only', m)
        check_voyages(self, m)
        self.assertGreaterEqual(m['spawn']['clear_run_m'], 60)
        self.assertIn(m['spawn']['role'], ('village', 'marina'))

    def test_role_mix_reaches_the_g0_capacity(self):
        found = self.manifest['site_discovery']['found']
        self.assertTrue(all(self.manifest['site_discovery']['met'].values()), found)
        self.assertTrue(2 <= found['village'] <= 4 and 3 <= found['marina'] <= 6
                        and 1 <= found['fishing'] <= 2 and found['boathouse'] >= 15, found)

    def test_sites_pass_their_entrance_checks_and_caps(self):
        d = self.manifest['site_discovery']
        for check in d['front_checks']:
            self.assertTrue(check['ok'], check)
            if 'turning_clear_m' in check:
                self.assertGreaterEqual(check['turning_clear_m'], check['need_clear_m'] - 1.0, check)
        caps = d['caps']
        self.assertLessEqual(caps['berths']['used'], caps['berths']['cap'])
        self.assertLessEqual(caps['scene_parts_near_spawn']['parts'], 3072)
        self.assertLessEqual(self.manifest['counts']['triangles'], 700_000)
        self.assertLessEqual(self.manifest['counts']['scenery_bytes'], 6_000_000)
        for entry in d['dropped']:
            self.assertIn('reason', entry)
        for s in self.manifest['settlements']:
            for b in s['buildings']:
                self.assertLessEqual(b['plinth_m'], 4.0, (s['name'], b))


class Rebuild(unittest.TestCase):
    """A rebuild that reuses the geography of the world before it equals one that does not."""

    @staticmethod
    def state(world):
        plans = [(p.name, p.role, p.docks, p.houses, p.sheds, p.berths, p.paths, p.props, p.platforms)
                 for p in world.planner.plans]
        return dict(vertices=world.vertices, triangles=world.triangles, shore=world.shore_edges,
                    body=world.body, heights=world.heights, plans=plans, docks=world.docks,
                    dropped=world.planner.dropped, failed=world.failed_sites, fronts=world.front_checks,
                    windows=world.windows, place=(world.bounds, world.rot, world.ox, world.oy, world.reachable),
                    sites=world.sites_report, pockets=world.filled_pockets)

    def test_excluded_site_and_ribbon(self):
        import archipelago_atlas_bake as bake
        first = bake.AtlasWorld(SEED, 16)
        first.build(True)
        gone = next(p for p in first.planner.plans[1:] if p.role == 'marina')
        exclude = {(gone.site['role'], gone.site['rank'])}
        for options in (dict(exclude=exclude), dict(exclude=exclude, ribbon=True, trim=3)):
            fresh = bake.AtlasWorld(SEED, 16, **options)
            fresh.build(True)
            again = bake.AtlasWorld(SEED, 16, base=first, **options)
            again.build(True)
            want, got = self.state(fresh), self.state(again)
            for key in want:
                self.assertEqual(got[key], want[key], key)
        # The ribbon retry keeps the plan: planning does not depend on how the docks are cut.
        plan = bake.AtlasWorld(SEED, 16, exclude, trim=3, base=first)
        plan.plan_dressing()
        retry = bake.AtlasWorld(SEED, 16, exclude, trim=3, ribbon=True, base=first)
        retry.build(True, plan.planner)
        for key, value in self.state(retry).items():
            self.assertEqual(value, want[key], key)


if __name__ == "__main__":
    unittest.main()
