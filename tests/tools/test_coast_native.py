#!/usr/bin/env python3
"""The native coast generator gives what its plain Python definition gives, field by field."""
from concurrent.futures import ProcessPoolExecutor
import os
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'tools'), str(ROOT / 'tests/tools')]
import coast_atlas as atlas  # noqa: E402
import plain_coast as plain  # noqa: E402

# Accepted at once, accepted after others, short of sites, short of a journey, and a seed past 32 bits.
CANDIDATES = [(5, 0), (22, 1), (3, 0), (7, 4), (24, 0), (12, 0), (2**32 + 9, 0), (1, 6)]


def difference(ours, reference):
    """The names of what differs between two results of analyze_field."""
    bad = [k for k in reference['arrays'] if ours['arrays'][k] != reference['arrays'][k]]
    return bad + [k for k in reference['diag'] if ours['diag'][k] != reference['diag'][k]]


def candidate(job):
    attempt, res, _ = atlas.run_candidate(*job, 16)
    expected, reference, _ = plain.run_candidate(*job, 16)
    bad = difference(res, reference) + [k for k in expected if attempt[k] != expected[k]]
    return job, bad + ['elev'] * (res['elev'] != reference['elev']), attempt['accepted']


class NativeCoast(unittest.TestCase):
    def test_candidates(self):
        with ProcessPoolExecutor(max_workers=min(8, os.cpu_count() or 1)) as pool:
            results = list(pool.map(candidate, CANDIDATES))
        for job, bad, _ in results:
            with self.subTest(candidate=job):
                self.assertEqual(bad, [])
        self.assertEqual({accepted for _, _, accepted in results}, {True, False})

    def test_fixtures(self):
        for name, (builder, _) in atlas.FIXTURES.items():
            grid, elev, launch, _ = builder()
            for options in ({}, {'boundary_clear_m': 0}):
                with self.subTest(fixture=name, options=options):
                    self.assertEqual(difference(atlas.analyze_field(grid, elev, launch, options),
                                                plain.analyze_field(grid, elev, launch, options)), [])

    def test_empty_fields(self):
        grid = atlas.Grid(atlas.FIXTURE_CROP, atlas.FIXTURE_HALO, 16)
        for level in (-1000, 1000):
            elev = [level] * grid.P
            self.assertEqual(difference(atlas.analyze_field(grid, elev), plain.analyze_field(grid, elev)), [])

    def test_refusals(self):
        for grid in (atlas.Grid(160, 5, 16), atlas.Grid(4, 63, 16), atlas.Grid(160, 63, 0)):
            with self.assertRaises(ValueError):
                atlas.analyze_field(grid, [0] * grid.P)
        grid = atlas.Grid(160, 63, 16)
        with self.assertRaises(ValueError):
            atlas.analyze_field(grid, [0] * grid.P, launch=(0, grid.S))


if __name__ == '__main__':
    unittest.main()
