#!/usr/bin/env python3
"""The native turn, spawn and coarse routes give what their plain Python definitions give."""
from concurrent.futures import ProcessPoolExecutor
import os
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'tools'), str(ROOT / 'tests/tools')]
import coast_atlas as atlas  # noqa: E402
import coast_navigation as nav  # noqa: E402
import plain_navigation as plain  # noqa: E402
import test_coast_navigation as fixtures  # noqa: E402

# Unturned and turned coasts, with and without failing legs, and rejected ones.
CANDIDATES = [(5, 0), (6, 0), (22, 1), (24, 0), (103, 0), (12, 0), (3, 0), (7, 4)]


def difference(ours, reference):
    """What differs between two results of navigate."""
    (a, drawn), (b, expected) = ours, reference
    bad = [k for k in sorted(a.keys() | b.keys()) if a.get(k) != b.get(k)]
    paths = [[leg.get('_path') for leg in d['legs']] if d else None for d in (drawn, expected)]
    return bad + ['path'] * (paths[0] != paths[1])


def candidate(job):
    attempt, res, grid = atlas.run_candidate(*job, 16)
    ours, expected = nav.place(grid, res), plain.place(grid, res)
    bad = ['place'] if (ours is None) != (expected is None) else [
        k for k in expected or () if ours[k] != expected[k]]
    for options in ({'routes': True}, {}):
        bad += difference(nav.navigate(grid, res['arrays'], options=options),
                          plain.navigate(grid, res['arrays'], options=options))
    return job, bad, expected['turns'] if expected else None


def layouts():
    """The painted fields of the navigation tests: (painter, launch, sites by role, options)."""
    wall = [atlas.Painter() for _ in range(5)]
    for p, gap in zip(wall, (142, 144)):
        p.rect(0, 120, 140, 126)
        p.rect(gap, 120, 286, 126)
    wall[2].rect(40, 100, 250, 106)
    wall[3].rect(70, 90, 130, 170)
    wall[3].rect(136, 90, 196, 170)
    p = wall[4]
    p.rect(60, 100, 230, 230)
    p.rect(100, 100, 104, 130, 0)
    p.rect(150, 100, 154, 112, 0)
    p.rect(140, 112, 164, 136, 0)
    across = {'village': [(140, 100), (140, 170)], 'fishing': [(140, 170), (120, 100)]}
    boundary = {'marina': [(100, 200), (100, 160)]}
    return {
        'triple': (fixtures.triple(), (100, 74), {'village': [(100, 74), (170, 74)], 'marina': [(130, 74)],
                                                 'fishing': [(170, 74)], 'boathouse': [(120, 80)]}, {}),
        'narrow': (wall[0], (140, 100), across, {}),
        'gap': (wall[1], (140, 100), across, {}),
        'outside': (wall[2], (140, 70), {'village': [(140, 70), (140, 180)]}, {}),
        'bypass': (wall[3], (100, 74), {'village': [(100, 74)]}, {}),
        'inlets': (wall[4], (130, 70), {'village': [(130, 70)], 'marina': [(102, 128), (152, 124)],
                                        'fishing': [(190, 160)]}, {}),
        'boundary': (fixtures.boundary_painter(), (100, 200), boundary, {}),
        'no inset': (fixtures.boundary_painter(), (100, 200), boundary, {'boundary_clear_m': 0}),
        'pond': (fixtures.pond_painter(), (90, 118), {'village': [(90, 118)], 'marina': [(140, 74)]}, {}),
    }


class NativeNavigation(unittest.TestCase):
    def test_candidates(self):
        with ProcessPoolExecutor(max_workers=min(8, os.cpu_count() or 1)) as pool:
            results = list(pool.map(candidate, CANDIDATES))
        for job, bad, _ in results:
            with self.subTest(candidate=job):
                self.assertEqual(bad, [])
        self.assertGreater(len({turns for _, _, turns in results}), 2)

    def test_painted_fields(self):
        faults = set()
        for name, (painter, launch, roles, options) in layouts().items():
            grid, arrays = fixtures.analysed(painter, launch, options)
            sites, cell = fixtures.sites_of(grid, **roles), fixtures.site(grid, *launch)['approach']
            for tries in (1, 3):
                with self.subTest(field=name, tries=tries):
                    ours, expected = (m.navigate(grid, arrays, sites, cell, dict(options, routes=True), tries)
                                      for m in (nav, plain))
                    self.assertEqual(difference(ours, expected), [])
                    faults |= {leg.get('reason') for leg in expected[0]['legs']}
        self.assertLessEqual({'pinch', 'pond', 'boundary_shortcut', 'no_turning_room',
                              'no_reachable_fishing_harbour', 'passages_unreached'}, faults)

    def test_a_turned_world_knows_its_failing_sites(self):
        # The routes run on the unturned coast; seed 6 is turned and has sites they do not reach.
        import archipelago_atlas_bake as bake
        world = bake.AtlasWorld(6, 8)
        world.coarse_routes()
        self.assertTrue(world.rot and world.failing_sites)
        self.assertLessEqual(world.failing_sites, {s['approach'] for v in world.atlas_sites.values() for s in v})

    def test_no_launch(self):
        grid, arrays = fixtures.analysed(fixtures.triple(), (100, 74))
        arrays['journey']['launch'] = None
        self.assertEqual(nav.navigate(grid, arrays, fixtures.sites_of(grid)),
                         plain.navigate(grid, arrays, fixtures.sites_of(grid)))

    def test_refusals(self):
        grid, arrays = fixtures.analysed(fixtures.triple(), (100, 74))
        for launch in (0, grid.P):
            with self.assertRaises(ValueError):
                nav.navigate(grid, arrays, fixtures.sites_of(grid), launch)
        with self.assertRaises(ValueError):
            nav.navigate(grid, arrays, tries=4)


if __name__ == '__main__':
    unittest.main()
