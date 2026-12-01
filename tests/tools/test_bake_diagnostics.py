#!/usr/bin/env python3
"""G5f: the archipelago bake's diagnostics and failure record, driven by stubs and a fake clock.

No real bake runs and nothing waits: the clocks are injected, so every duration is exact.
"""
import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import archipelago_atlas_bake as bake_tool  # noqa: E402
import bake_diagnostics as diagnostics  # noqa: E402


class Clock:
    """Virtual wall, CPU and worker-CPU seconds, advanced by hand."""

    def __init__(self):
        self.wall = self.own = self.kids = 0.0

    def tick(self, wall, own=None, kids=0.0):
        self.wall += wall
        self.own += wall if own is None else own
        self.kids += kids


def fresh(clock, geography=False):
    return diagnostics.Diagnostics(24, "9-atlas/3", geography, clock=lambda: clock.wall,
                                   cpu=lambda: clock.own, children=lambda: clock.kids)


class Timings(unittest.TestCase):
    def test_stage_times_are_exclusive_and_add_up(self):
        clock = Clock()
        diag = fresh(clock)
        with diag.stage('dressing'):
            clock.tick(2)
            with diag.stage('navigation'):
                clock.tick(5, own=1, kids=4)
            clock.tick(1)
        with diag.stage('dressing'):
            clock.tick(3)
        stages = diag.block()['stages']
        self.assertEqual(stages['dressing'],
                         {"runs": 2, "wall_s": 6.0, "cpu_s": 6.0, "children_cpu_s": 0.0})
        self.assertEqual(stages['navigation'],
                         {"runs": 1, "wall_s": 5.0, "cpu_s": 1.0, "children_cpu_s": 4.0})
        self.assertEqual(list(stages), ['navigation', 'dressing'])

    def test_block_is_versioned_and_complete(self):
        clock = Clock()
        diag = fresh(clock)
        diag.attempt(0, False, ['islands: 2 substantial (need 3)'])
        diag.attempt(1, True, [])
        diag.rebuild(0, 'sites_dropped', {'sites': ['KROKEN']})
        diag.rebuild(1, 'kept')
        block = diag.block(dropped_sites=[{'role': 'village'}],
                           voyage_drops=[{'craft': 'ferry', 'reason': 'no_slot'}],
                           result={'status': 'ok'})
        json.dumps(block)
        self.assertEqual((block['version'], block['seed'], block['recipe']),
                         (diagnostics.VERSION, 24, '9-atlas/3'))
        self.assertEqual(block['atlas_attempts'][0],
                         {'candidate': 0, 'accepted': False,
                          'reasons': ['islands: 2 substantial (need 3)']})
        self.assertTrue(block['atlas_attempts'][1]['accepted'])
        self.assertEqual([r['outcome'] for r in block['dressing_attempts']],
                         ['sites_dropped', 'kept'])
        self.assertEqual(block['voyage_drops'][0]['reason'], 'no_slot')
        self.assertIn('worker', block['timing_note'])


class Failure(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.out = Path(self.tmp.name) / 'world'

    def run_bake(self, stub):
        clock = Clock()
        old = bake_tool._bake
        bake_tool._bake = stub(clock)
        try:
            return bake_tool.bake(24, self.out, diag=fresh(clock))
        finally:
            bake_tool._bake = old

    def test_stage_failure_leaves_a_record_and_no_bake(self):
        def stub(clock):
            def run(seed, staging, *_):
                staging.mkdir(parents=True)
                (staging / 'water.h').write_text('partial')
                with bake_tool.DIAG.stage('meshing'):
                    clock.tick(7)
                    raise bake_tool.MeshProblem('water not manifold', (1.0, 2.0))
            return run
        with self.assertRaises(SystemExit) as caught:
            self.run_bake(stub)
        line = str(caught.exception.code)
        self.assertNotIn('\n', line)
        self.assertIn('seed 24', line)
        self.assertIn('stage meshing', line)
        self.assertIn('water not manifold', line)
        self.assertFalse(self.out.exists())
        self.assertFalse(self.out.with_name('world.partial').exists())
        record = json.loads(self.out.with_name('world.failure.json').read_text())
        self.assertEqual((record['status'], record['stage'], record['seed']),
                         ('failed', 'meshing', 24))
        self.assertEqual(record['stages']['meshing']['wall_s'], 7.0)

    def test_failure_keeps_an_earlier_bake_and_success_replaces_it(self):
        self.out.mkdir()
        (self.out / 'manifest.json').write_text('{"old": true}')
        (self.out / 'water.h').write_text('old')

        def failing(clock):
            def run(*_):
                raise bake_tool.BakeFailure('no luck')
            return run
        with self.assertRaises(SystemExit):
            self.run_bake(failing)
        self.assertEqual((self.out / 'water.h').read_text(), 'old')
        self.assertTrue(self.out.with_name('world.failure.json').exists())

        def working(clock):
            def run(seed, staging, *_):
                staging.mkdir(parents=True)
                (staging / 'water.h').write_text('new')
                (staging / 'manifest.json').write_text('{"new": true}')
                return {'new': True}
            return run
        self.assertEqual(self.run_bake(working), {'new': True})
        self.assertEqual((self.out / 'water.h').read_text(), 'new')
        self.assertEqual(json.loads((self.out / 'manifest.json').read_text()), {'new': True})
        self.assertFalse(self.out.with_name('world.failure.json').exists())
        self.assertFalse(self.out.with_name('world.partial').exists())

    def test_exhausted_atlas_names_every_rejection(self):
        calls = []

        def rejected(seed, index, cell):
            calls.append(index)
            return {'accepted': False, 'reasons': [f'islands: {index} substantial']}, None, None

        def stub(clock):
            def run(seed, staging, *_):
                bake_tool._ACCEPTED.pop(seed, None)
                bake_tool.accepted(seed)
            return run
        real = bake_tool.atlas.run_candidate
        bake_tool.atlas.run_candidate = rejected
        try:
            with self.assertRaises(SystemExit) as caught:
                self.run_bake(stub)
        finally:
            bake_tool.atlas.run_candidate = real
        self.assertGreater(len(calls), 1)
        line = str(caught.exception.code)
        self.assertIn('stage atlas', line)
        self.assertIn(f'candidate {calls[-1]}: islands: {calls[-1]} substantial', line)
        record = json.loads(self.out.with_name('world.failure.json').read_text())
        self.assertEqual([a['candidate'] for a in record['atlas_attempts']], calls)
        self.assertTrue(all(not a['accepted'] and a['reasons']
                            for a in record['atlas_attempts']))


if __name__ == '__main__':
    unittest.main()
