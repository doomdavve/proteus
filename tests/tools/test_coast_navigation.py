#!/usr/bin/env python3
"""G2a coarse navigation: deliberate-failure fixtures, determinism and output files.

Each fixture is a synthetic field analysed by the atlas, with hand-placed sites, so every
gate of the navigation (hull clearance, turning room, pond, boundary, journey proof) fails on
its own, with a machine-readable reason and place.
"""
import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import coast_atlas as atlas  # noqa: E402
import coast_navigation as nav  # noqa: E402


def site(grid, x, y):
    """A site whose approach is the padded cell of zero-based interior coordinate (x, y)."""
    return {'x': x + 1, 'y': y + 1, 'score': 1, 'approach': (y + 1) * grid.S + x + 1}


def sites_of(grid, **roles):
    out = {r: [] for r in nav.ROLES}
    for role, pts in roles.items():
        out[role] = [site(grid, x, y) for x, y in pts]
    return out


def analysed(painter, launch_xy, options=None):
    grid, elev = painter.finish()
    res = atlas.analyze_field(grid, elev, painter.pad(*launch_xy), options or {})
    return grid, res['arrays']


def legs_by(report, kind):
    return [l for l in report['legs'] if l['kind'] == kind]


def run(painter, launch_xy, **roles):
    grid, arrays = analysed(painter, launch_xy)
    launch = site(grid, *launch_xy)['approach']
    report, _ = nav.navigate(grid, arrays, sites_of(grid, **roles), launch, tries=1)
    return report, grid


def triple(gap=6):
    p = atlas.Painter()
    atlas._row_triple(p, gap=gap)
    return p


class CoastNavigation(unittest.TestCase):
    def test_positive_control_routes_turns_and_proves_journey(self):
        report, _ = run(triple(), (100, 74), village=[(100, 74), (170, 74)], marina=[(130, 74)])
        for leg in report['legs']:
            if leg['kind'] in ('ferry', 'leisure', 'trip'):
                self.assertTrue(leg['ok'], leg)
        trip = legs_by(report, 'trip')[0]
        self.assertEqual(len(trip['passages']), 2)
        self.assertEqual(len(trip['islands']), 3)
        ferry = legs_by(report, 'ferry')[0]
        self.assertTrue(ferry['turning_room'])
        self.assertEqual(report['launch']['role'], 'village')

    def test_pinch_below_hull_plus_clearance(self):
        # a wall across the whole region with a 32 m gap: below a 10 m hull plus 12 m clearance
        p = atlas.Painter()
        p.rect(0, 120, 140, 126)
        p.rect(142, 120, 286, 126)
        report, grid = run(p, (140, 100), village=[(140, 100), (140, 170)])
        ferry = legs_by(report, 'ferry')[0]
        self.assertFalse(ferry['ok'])
        self.assertEqual(ferry['reason'], 'pinch')
        self.assertLess(ferry['width_m'], ferry['need_width_m'])
        self.assertEqual(ferry['need_width_m'], 2 * nav.need_clear(10))
        self.assertLessEqual(abs(ferry['at']['cell'][1] - 121), 8)       # the gap's row
        # a 64 m gap clears the 10 m hull
        p = atlas.Painter()
        p.rect(0, 120, 140, 126)
        p.rect(144, 120, 286, 126)
        report, _ = run(p, (140, 100), village=[(140, 100), (140, 170)])
        self.assertTrue(legs_by(report, 'ferry')[0]['ok'])

    def test_site_without_turning_room(self):
        # sea in the north, a land block with a 64 m wide dead-end inlet and a 224 m basin
        p = atlas.Painter()
        p.rect(60, 100, 230, 230)
        p.rect(100, 100, 104, 130, 0)          # narrow inlet, 4 cells wide, 30 cells deep
        p.rect(150, 100, 154, 112, 0)          # wide basin neck ...
        p.rect(140, 112, 164, 136, 0)          # ... into a 24-cell basin
        report, grid = run(p, (130, 70), village=[(130, 70)], marina=[(102, 128), (152, 124)])
        by_cell = {tuple(l['site']['cell']): l for l in legs_by(report, 'leisure')}
        narrow = by_cell[(103, 129)]
        wide = by_cell[(153, 125)]
        self.assertFalse(narrow['ok'])
        self.assertEqual(narrow['reason'], 'no_turning_room')
        self.assertLess(narrow['best_clear_m'], narrow['need_clear_m'])
        self.assertTrue(wide['ok'], wide)

    def test_boundary_shortcut_cannot_reach_destination(self):
        grid, arrays = analysed(boundary_painter(), (100, 200))
        launch = site(grid, 100, 200)['approach']
        sites = sites_of(grid, marina=[(100, 200), (100, 160)])
        report, _ = nav.navigate(grid, arrays, sites, launch, tries=1)
        leg = legs_by(report, 'leisure')[0]
        self.assertFalse(leg['ok'])
        self.assertEqual(leg['reason'], 'boundary_shortcut')
        self.assertEqual(leg['via'], 'boundary_strip')
        # without the 50 m inset the same destination is reachable through the strip
        opts = {'boundary_clear_m': 0}
        grid, arrays = analysed(boundary_painter(), (100, 200), opts)
        report, _ = nav.navigate(grid, arrays, sites, launch, options=opts, tries=1)
        self.assertTrue(legs_by(report, 'leisure')[0]['ok'])

    def test_destination_connected_only_outside_the_crop(self):
        # a sea whose only link to the launch bay runs through the halo, outside the crop
        p = atlas.Painter()
        p.rect(40, 100, 250, 106)              # wall across the crop and most of the halo
        report, _ = run(p, (140, 70), village=[(140, 70), (140, 180)])
        ferry = legs_by(report, 'ferry')[0]
        self.assertFalse(ferry['ok'])
        self.assertEqual(ferry['reason'], 'boundary_shortcut')
        self.assertEqual(ferry['via'], 'outside_crop')

    def test_pond_locked_launch(self):
        report, _ = run(pond_painter(), (90, 118), village=[(90, 118)], marina=[(140, 74)])
        leg = legs_by(report, 'leisure')[0]
        self.assertFalse(leg['ok'])
        self.assertEqual(leg['reason'], 'pond')
        trip = legs_by(report, 'trip')[0]
        self.assertFalse(trip['ok'])
        self.assertEqual(trip['reason'], 'passages_unreached')
        self.assertFalse(report['ok'])
        self.assertIn('journey: passages_unreached', report['reasons'])

    def test_one_island_bypass_is_not_a_journey(self):
        # two islands and one channel: a loop round either island is not a journey
        p = atlas.Painter()
        p.rect(70, 90, 130, 170)
        p.rect(136, 90, 196, 170)
        report, _ = run(p, (100, 74), village=[(100, 74)])
        trip = legs_by(report, 'trip')[0]
        self.assertFalse(trip['ok'])
        self.assertIn(trip['reason'], ('passages_unreached', 'one_island_bypass'))
        self.assertFalse(report['ok'])

    def test_pinched_passages_give_no_trip(self):
        p = atlas.Painter()
        p.rect(70, 90, 110, 150)
        p.rect(112, 90, 152, 150)
        p.rect(154, 90, 194, 150)
        report, _ = run(p, (100, 74), village=[(100, 74)])
        self.assertEqual(legs_by(report, 'trip')[0]['reason'], 'passages_unreached')

    def test_deterministic(self):
        first, _ = run(triple(), (100, 74), village=[(100, 74), (170, 74)])
        second, _ = run(triple(), (100, 74), village=[(100, 74), (170, 74)])
        self.assertEqual(json.dumps(first, sort_keys=True), json.dumps(second, sort_keys=True))

    def test_seed_run_writes_summary_and_overlay(self):
        with tempfile.TemporaryDirectory() as out:
            self.assertEqual(nav.main(['--seeds', '5', '--retries', '0', '--jobs', '1',
                                       '--overlay', '5', '--out', out]), 0)
            doc = json.loads((Path(out) / 'navigation-summary.json').read_text())
            seed = doc['per_seed'][0]
            self.assertEqual(seed['accepted_candidate'], 0)
            attempt = seed['attempts'][0]
            self.assertTrue(attempt['accepted'])
            kinds = {l['kind'] for l in attempt['nav']['legs']}
            self.assertEqual(kinds, {'ferry', 'leisure', 'fishing', 'ground', 'trip'})
            for l in attempt['nav']['legs']:
                if not l['ok']:
                    self.assertIn('reason', l)
                    self.assertIn('at', l)
            self.assertTrue((Path(out) / 'overlays' / 'nav-005.png').read_bytes()
                            .startswith(b'\x89PNG'))
            timings = (Path(out) / 'navigation-timings.json').read_text()
            self.assertNotIn('seconds', json.dumps(doc.get('sets')))
            self.assertIn('per_seed_seconds', timings)


def boundary_painter():
    p = atlas.Painter()
    atlas._row_triple(p, 80, 140)
    p.rect(20, 170, 219, 176)
    return p


def pond_painter():
    p = atlas.Painter()
    atlas._row_triple(p)
    p.rect(84, 112, 96, 124, 0)
    return p


if __name__ == '__main__':
    unittest.main()
