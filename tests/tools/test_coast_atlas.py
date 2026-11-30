#!/usr/bin/env python3
"""G1a coast atlas: G0 constants, adversarial fixtures, determinism and output files."""
import json
import os
import sys
import tempfile
import unittest
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import coast_atlas as atlas  # noqa: E402

G0_EXPECTED = {
    'crop_m': 6000, 'halo_m': 1000, 'hull_radius_player_m': 6, 'hull_radius_fishing_m': 10,
    'shore_clearance_m': 12, 'turn_radius_m': 30, 'island_area_m2': 250000,
    'island_breadth_m': 300, 'island_min_count': 3, 'passage_width_min_m': 40,
    'passage_width_max_m': 250, 'passage_bank_m': 300, 'passage_length_m': 400,
    'passage_open_factor': 2, 'journey_min_passages': 2, 'journey_min_islands': 3,
    'boundary_clear_m': 50, 'village_count': (2, 4), 'village_frontage_m': 150,
    'village_shelf_m2': 20000, 'village_shelf_reach_m': 150, 'marina_count': (3, 6),
    'marina_pier_m': 120, 'fishing_count': (1, 2), 'fishing_quay_m': 80, 'boathouse_min': 15,
    'boathouse_shore_m': 30, 'building_plinth_m': 4, 'discovery_seeds': 16, 'heldout_seeds': 16,
}

# accepted candidate per discovery seed (same layouts as G1a except seed 7, moved by the
# capacity gate); regenerate from summary.json when the generator changes
ACCEPTED = {1: 6, 2: 3, 3: 3, 4: 6, 5: 0, 6: 0, 7: 4, 8: 1, 9: 0, 10: 1, 11: 1, 12: 0,
            13: 3, 14: 0, 15: 0, 16: 1}


def _detail_iou_worker(args):
    """ProcessPoolExecutor worker: accepted flag, skerry count and layout IoU."""
    seed, index = args
    attempt, res, grid = atlas.run_candidate(seed, index, 16)
    base = atlas.candidate_elevation(seed, index, grid, False)
    iou = atlas.mask_iou(atlas.land_blocks(grid, base), atlas.land_blocks(grid, res['elev']))
    detail = attempt['detail']
    return seed, attempt['accepted'], detail.get('skerries', 0), iou, detail.get('withheld', False)


class CoastAtlas(unittest.TestCase):
    def test_constants_mirror_g0(self):
        self.assertEqual(atlas.G0, G0_EXPECTED)
        self.assertEqual(len(atlas.DISCOVERY_SEEDS), 16)
        self.assertEqual(len(atlas.HELDOUT_SEEDS), 16)
        self.assertFalse(set(atlas.DISCOVERY_SEEDS) & set(atlas.HELDOUT_SEEDS))
        source = (ROOT / "tools" / "coast_atlas.py").read_text()
        self.assertEqual(source.count('250000'), 1)   # threshold lives only in the G0 block

    def test_fixtures_fail_their_gates(self):
        for name, (_, gate) in atlas.FIXTURES.items():
            diag, _, _ = atlas.run_fixture(name)
            with self.subTest(fixture=name):
                if gate is None:
                    self.assertTrue(all(diag['gates'][g] for g in ('islands', 'journey', 'diversity')))
                else:
                    self.assertFalse(diag['gates'][gate])
                if name == 'enclosed_pond':
                    self.assertTrue(diag['gates']['islands'])
                if name == 'pinched_channel':
                    self.assertEqual(diag['passages'], [])
                if name == 'cropped_land':
                    self.assertEqual(len(diag['substantial_ids']), 2)
                if name == 'parallel_tracks':
                    self.assertEqual(len(diag['passages']), 4)
        diag, _, _ = atlas.run_fixture('boundary_shortcut', {'boundary_clear_m': 0})
        self.assertTrue(diag['gates']['journey'])

    def test_seed_deterministic_and_bounded(self):
        blobs = []
        for _ in range(2):
            with tempfile.TemporaryDirectory() as out:
                atlas.process_seed((3, 16, 1, out))
                blobs.append(((Path(out) / 'seeds' / 'seed-003.json').read_bytes(),
                              (Path(out) / 'seeds' / 'seed-003.png').read_bytes()))
        self.assertEqual(blobs[0], blobs[1])
        text = blobs[0][0].decode()
        doc = json.loads(text)
        self.assertEqual(doc['recipe'], atlas.RECIPE)
        self.assertLessEqual(len(doc['attempts']), 2)
        for attempt in doc['attempts']:
            for key in ('controls', 'reasons', 'analysis', 'crop_hash', 'derived_seed'):
                self.assertIn(key, attempt)
        self.assertNotIn('timing', text)

    def test_main_writes_sheets(self):
        with tempfile.TemporaryDirectory() as out:
            self.assertEqual(atlas.main(['--seeds', '3', '--retries', '0', '--jobs', '1',
                                         '--out', out]), 0)
            for name in ('atlas-custom-final.png', 'atlas-custom-first.png'):
                self.assertTrue((Path(out) / name).read_bytes().startswith(b'\x89PNG'))
            for name in ('summary.json', 'timings.json'):
                self.assertTrue((Path(out) / name).exists())

    def test_open_sea_fixture_fails_only_capacity(self):
        diag, _, _ = atlas.run_fixture('open_sea_archipelago')
        gates = diag['gates']
        self.assertTrue(gates['islands'] and gates['journey'] and gates['diversity'])
        self.assertFalse(gates['capacity'])
        self.assertIn('village', diag['capacity']['short'])
        self.assertIn('marina', diag['capacity']['short'])

    def test_capacity_report_flags_shortage(self):
        roles = ('village', 'marina', 'fishing', 'boathouse')
        sites = {r: [] for r in roles}
        stats = {r: {'separated': 99, 'candidate_cells': 99} for r in roles}
        self.assertTrue(atlas.capacity_report(sites, stats)['ok'])
        stats['marina']['separated'] = atlas.G0['marina_count'][0] - 1
        report = atlas.capacity_report(sites, stats)
        self.assertFalse(report['ok'])
        self.assertEqual(report['short'], ['marina'])

    def test_site_spacing(self):
        self.assertGreaterEqual(atlas.DERIVED['separation_m']['village'], 400)
        _, res, grid = atlas.run_candidate(3, 0, atlas.DERIVED['cell_m'])
        sep = atlas.DERIVED['separation_m']
        pts = [(role, s['x'], s['y']) for role, lst in res['arrays']['sites'].items() for s in lst]
        self.assertTrue(pts)
        for n, (ra, xa, ya) in enumerate(pts):
            for rb, xb, yb in pts[n + 1:]:
                d = max(abs(xa - xb), abs(ya - yb)) * grid.cell
                if ra == rb:
                    need = sep[ra]
                elif 'boathouse' in (ra, rb):
                    need = sep['boathouse_cross']
                else:
                    need = sep['cross_role']
                self.assertGreaterEqual(d, need, (ra, rb))

    def test_derived_seed_changes_with_index(self):
        self.assertNotEqual(atlas.derive_seed(5, 0), atlas.derive_seed(5, 1))
        self.assertEqual(atlas.derive_seed(5, 1), atlas.derive_seed(5, 1))

    def test_detail_keeps_layout_iou(self):
        jobs = list(ACCEPTED.items())
        with ProcessPoolExecutor(max_workers=min(8, os.cpu_count() or 1)) as pool:
            results = list(pool.map(_detail_iou_worker, jobs))
        withheld = 0
        for (seed, index), (s, accepted, skerry_count, iou, held) in zip(jobs, results):
            with self.subTest(seed=seed, index=index):
                self.assertEqual(s, seed)
                self.assertIs(accepted, True)
                withheld += held
                self.assertTrue(skerry_count > 0 or held)
                self.assertGreaterEqual(iou, 0.85)
        self.assertLessEqual(withheld, 2)       # detail that breaks a gate is the exception

    def test_detail_deterministic(self):
        grid = atlas.candidate_grid(16)
        elev = atlas.candidate_elevation(3, 2, grid, False)
        seed = atlas.derive_seed(3, 2)
        shore_a = atlas.add_shore_detail(grid, elev, seed)
        shore_b = atlas.add_shore_detail(grid, elev, seed)
        self.assertEqual(shore_a, shore_b)
        protect = bytearray(grid.P)
        skerry_a, stats_a = atlas.add_skerries(grid, shore_a, seed, protect)
        skerry_b, stats_b = atlas.add_skerries(grid, shore_a, seed, protect)
        self.assertEqual(skerry_a, skerry_b)
        self.assertEqual(stats_a, stats_b)
        out, stats = atlas.add_skerries(grid, shore_a, seed, bytearray([1]) * grid.P)
        self.assertEqual(out, shore_a)
        self.assertEqual(stats, {'skerries': 0})

    def test_mask_iou_basics(self):
        self.assertEqual(atlas.mask_iou([], []), 1.0)
        self.assertEqual(atlas.mask_iou([True], [True]), 1.0)
        self.assertEqual(atlas.mask_iou([True], [False]), 0.0)
        self.assertEqual(atlas.mask_iou([True, False], [False, True]), 0.0)
        self.assertEqual(atlas.mask_iou([True, True], [True, False]), 0.5)

    def test_no_detail_flag(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.assertEqual(atlas.main(['--seeds', '3', '--retries', '0', '--jobs', '1',
                                         '--no-detail', '--out', tmp]), 0)
            summary = json.loads((Path(tmp) / 'summary.json').read_text())
            self.assertIsNone(summary[0]['per_seed'][0]['detail_iou_128m'])


if __name__ == '__main__':
    unittest.main()
