#!/usr/bin/env python3
"""The scene text and manifest records of a bake's traffic, from made-up native results (no bake).

tests/worldgen/validate_world_traffic.c checks the traffic itself."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import archipelago_fleet as fleet  # noqa: E402

BERTHS = {'saltvik_visit': 'SALTVIK', 'tern_visit': 'TERN', 'tern_dock': 'TERN'}


def line(x0, x1, seconds, dwell=0):
    p = fleet.Piece(0, dwell_ticks=dwell * fleet.TICKS)
    p.shape.line = fleet.Line(x0, 0, x1, 0, seconds * fleet.TICKS, 1 / fleet.TICKS, 9, 2)
    return p


def craft(ident, vessel, kind, calls, pieces, start=0, **more):
    c = fleet.NativeCraft(id=ident, vessel=vessel, kind=kind, target=-1, call_count=len(calls),
                          start_tick=start * fleet.TICKS, repeat_ticks=600 * fleet.TICKS, runs=24, length_m=200,
                          least_radius_m=20, **more)
    c.calls[:len(calls)] = [fleet.Call(*k) for k in calls]
    c.path.count = len(pieces)
    c.path.pieces[:len(pieces)] = pieces
    c.total_ticks = sum(p.timed.ticks + p.dwell_ticks for p in pieces)
    return c


def traffic():
    """A ferry between two villages and a fishing boat."""
    t = fleet.Traffic.__new__(fleet.Traffic)
    t.sites, t.berth_ids, t.berth_sites, t.leg = ['SALTVIK', 'TERN'], list(BERTHS), BERTHS, None
    t.crafts = [fleet.Craft(c, t.sites, t.berth_ids) for c in (
        craft(b'ferry_tour', b'ferry', 0, [(1, 0), (0, 2)],
              [line(0, 100, 20, 90), line(100, 50, 10), line(50, 0, 10, 90)]),
        craft(b'fishing_trip_1', b'fisher_1', 1, [(2, 0)], [line(0, 50, 10, 150), line(50, 0, 10)], 30, home=1,
              far=(50, 0)))]
    t.period, t.runs, t.least, t.drops = 600 * fleet.TICKS, 24, (140.2, 'ferry_tour', 'fishing_trip_1'), []
    t.flocks = [dict(id='tern_gulls', x=1.5, z=2.0, count=8, seed=5, radius=24, height=9, follow=-1)]
    return t


class Records(unittest.TestCase):
    def test_timetable(self):
        self.assertEqual(traffic().timetable(), [
            ('ferry_tour', 'docked', 'tern_visit', 20, 110), ('ferry_tour', 'docked', 'saltvik_visit', 130, 220),
            ('fishing_trip_1', 'leaves', 'tern_dock', 30, 30), ('fishing_trip_1', 'at its turn', '', 40, 190),
            ('fishing_trip_1', 'back at', 'tern_dock', 200, 0)])

    def test_manifest(self):
        m = traffic().manifest()
        self.assertEqual((m['period_s'], m['runs'], m['covers_hours'], m['min_separation_m']), (600, 24, 4, 140))
        ferry, boat = m['craft']
        self.assertEqual((ferry['berth'], ferry['service'], ferry['calls'], ferry['tour']),
                         ('tern_visit', 'visitor', ['tern_visit', 'saltvik_visit'], ['SALTVIK', 'TERN', 'SALTVIK']))
        self.assertEqual((boat['berth'], boat['service'], boat['home'], boat['ground'], boat['start_s']),
                         ('tern_dock', 'resident', 'TERN', [50, 0], 30))
        self.assertNotIn('period_s', boat)      # only a craft with a period of its own has one

    def test_scene(self):
        text = '\n'.join(traffic().scene())
        for part in ('.actor_count = 2', '.vessel_count = 2', '.service_count = 2', '.flock_count = 1',
                     '.later_count = 1, .later = { { .berth = "saltvik_visit", .dock_piece = 2 } }',
                     '.shape.line = { 0.0, 0.0, 100.0, 0.0, 2400, BOAT_TICK_SECONDS, 9.0, 2.0 }, .dwell_ticks = 10800'):
            self.assertEqual(text.count(part), 1, part)
        self.assertEqual(text.count('{'), text.count('}'))

    def test_drops(self):
        t = traffic()

        def drop(kind, reason, settlement=-1, voyage=(), **more):
            return t.drop(fleet.NativeDrop(kind=kind, reason=reason, settlement=settlement,
                                           voyage=fleet.Voyage(*voyage), **more))
        failed = (fleet.UNPLANNED, 3, 2, 0, 5)
        why = 'no fillet-safe route (failed tries: search 2, hull 5)'
        self.assertEqual(drop(0, fleet.NO_LEG, 1, failed, reach=1), dict(
            craft='ferry_call', site='TERN', reason='no_fillet_safe_leg',
            detail=dict(leg='SALTVIK->TERN', message=f'ferry leg saltvik_visit->tern_visit: {why}')))
        self.assertEqual(drop(0, fleet.NO_VILLAGE_PAIR), dict(
            craft='ferry', site=None, reason='no_navigable_village_pair',
            detail=dict(detail_last=f'SALTVIK->TERN: ferry leg saltvik_visit->tern_visit: {why}')))
        self.assertEqual(drop(0, fleet.NO_SECOND_VILLAGE, leave=0)['detail'], dict(detail_villages=['SALTVIK']))
        self.assertEqual(drop(0, fleet.NO_SECOND_VILLAGE, leave=-1)['detail'], dict(detail_villages=[]))
        self.assertEqual(drop(1, fleet.NO_GROUND_ROUTE, 1, failed, count=2)['detail'],
                         dict(tried=2, message=f'trip: {why}'))
        self.assertEqual(drop(2, fleet.NO_TRIP, 1)['detail'], dict(tried=0, message='no site within range'))
        long = fleet.LONG, 0, 0, 0, 0, 0, 40, 1600.4
        self.assertEqual(drop(2, fleet.NO_TRIP, 1, long, count=1)['detail']['message'], 'trip of 1600 s (limit 1500)')
        self.assertEqual(drop(1, fleet.HULL_BLOCKED, 1, berth=2, blocker=fleet.SHORE, at=(1.6, 2))['detail'],
                         dict(berth='tern_dock', at=(2, 2), blocked_by='shore'))
        self.assertIsNone(drop(1, fleet.NO_BERTH, 1)['detail'])


class Beside(unittest.TestCase):
    def test_the_file_is_there_after_the_block(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / 'out'
            with fleet.beside(path.write_text, 'done'):
                pass
            self.assertEqual(path.read_text(), 'done')

    def test_a_failure_is_raised_with_its_reason(self):
        def fail():
            raise ValueError('no space')
        with self.assertRaisesRegex(ValueError, 'no space'):
            with fleet.beside(fail):
                pass
        with self.assertRaisesRegex(KeyError, 'body'):      # the block's own failure comes first
            with fleet.beside(fail):
                raise KeyError('body')


if __name__ == "__main__":
    unittest.main()
