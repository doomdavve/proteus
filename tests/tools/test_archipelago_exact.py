#!/usr/bin/env python3
"""G2b exact navigation: deliberate failures the coarse pass cannot see.

Each fixture is a small water mesh (square cells, wound like the bake) with a hand-built coarse
leg record in the shape tools/coast_navigation.py writes (`ok`, `route_m`, `site`). The coarse
record says "ok" in every case; the exact check has to find the pier tip, the pier gap, the
pinch or the dead end the 16 m atlas lattice does not hold.
"""
import collections
import heapq
import json
import math
import random
import struct
import sys
import tempfile
import types
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import archipelago_atlas_bake as atlas_bake  # noqa: E402
import archipelago_exact as exact  # noqa: E402
import archipelago_settlements as settle  # noqa: E402
import archipelago_voyages as voyages  # noqa: E402
import generate_archipelago as gen  # noqa: E402
import map_pack  # noqa: E402
import route_search  # noqa: E402
import water_mesh  # noqa: E402

BOUNDS = (0, 0, 640, 400)


def channel(z0=100, z1=260, x0=0, x1=640):
    """Land everywhere but a straight channel (simulation X/Z metres)."""
    return lambda x, z: not (x0 <= x < x1 and z0 <= z < z1)


def build(is_land, bounds=BOUNDS):
    return exact.BakedWorld.from_cells(bounds, is_land)


def crop(p, bounds=BOUNDS):
    """Crop-relative metres of a simulation point under a zero-turn frame."""
    return [bounds[2] - p[0], bounds[3] - p[1]]


FRAME = types.SimpleNamespace(sim=lambda p: (BOUNDS[2] - p[0], BOUNDS[3] - p[1]))


def leg(points, hull=10, kind='ferry', role='village', site=None):
    return {'kind': kind, 'role': role, 'hull_m': hull, 'ok': True, 'turning_room': True,
            'site': dict(zip(('x_m', 'y_m'), crop(site or points[-1]))),
            'route_m': [crop(p) for p in points]}


def judge(world, record, launch):
    ex = exact.Exact(world, launch)
    ex.launch_front, ex.moved = ex.settle_launch(record['hull_m'])
    return exact.judge(ex, FRAME, record, launch)


def line(a, b, step=16):
    n = int(max(abs(b[0] - a[0]), abs(b[1] - a[1])) // step)
    return [(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n) for i in range(n + 1)]


class Exactness(unittest.TestCase):
    def test_clean_channel_agrees(self):
        world = build(channel())
        route = line((80, 180), (560, 180))
        rec = judge(world, leg(route), route[0])
        self.assertEqual(rec['category'], 'agree_pass', rec)
        self.assertEqual(rec['coarse_path']['spans'], [])
        self.assertGreaterEqual(rec['coarse_path']['min_clear_m'], 40)

    def test_pier_tip_the_atlas_cannot_see(self):
        # a 6 m pier reaches 76 m into a 160 m channel; the coarse route runs down its middle
        pier = lambda x, z: 297 <= x < 303 and 100 <= z < 176
        land = channel()
        world = build(lambda x, z: land(x, z) or pier(x, z))
        route = line((80, 180), (560, 180))
        rec = judge(world, leg(route), route[0])
        spans = rec['coarse_path']['spans']
        self.assertTrue(any(s['clip'] for s in spans), rec['coarse_path'])
        self.assertTrue(299 <= spans[0]['at'][0] <= 301 or spans[0]['at'][0] < 320)
        # the exact router steers round the tip: coarse said ok, the coarse path does not hold
        self.assertEqual(rec['repair'], 'ok')
        self.assertEqual(rec['category'], 'repaired')

    def test_pier_gap_no_hull_fits(self):
        # two piers leave a 16 m gap: a 10 m hull and its 12 m clearance cannot pass
        a = lambda x, z: 297 <= x < 303 and 100 <= z < 172
        b = lambda x, z: 297 <= x < 303 and 188 <= z < 260
        land = channel()
        world = build(lambda x, z: land(x, z) or a(x, z) or b(x, z))
        route = line((80, 180), (560, 180))
        rec = judge(world, leg(route), route[0])
        self.assertTrue(rec['coarse_ok'] and not rec['exact_ok'], rec)
        self.assertEqual(rec['category'], 'coarse_pass_exact_fail')
        self.assertEqual(rec['exact_reason'], 'no_exact_route')
        self.assertTrue(rec['coarse_path']['clips'] >= 1)
        # a 6 m leisure hull needs 36 m for the contract, so it fails too, without touching
        small = judge(world, leg(route, hull=6, kind='leisure', role='marina'), route[0])
        self.assertEqual(small['category'], 'coarse_pass_exact_fail')

    def test_pinch_short_of_the_contract(self):
        # a 40 m opening: a 10 m hull clears it (20 m each side) but not with 12 m to spare
        top = lambda x, z: 270 <= x < 330 and 100 <= z < 160
        bottom = lambda x, z: 270 <= x < 330 and 200 <= z < 260
        land = channel()
        world = build(lambda x, z: land(x, z) or top(x, z) or bottom(x, z))
        route = line((80, 180), (560, 180))
        rec = judge(world, leg(route), route[0])
        path = rec['coarse_path']
        self.assertEqual(path['clips'], 0)
        self.assertGreaterEqual(path['short'], 1)
        self.assertEqual(rec['category'], 'coarse_pass_exact_fail')
        # a wider opening (64 m) passes both
        wide = build(lambda x, z: land(x, z) or (270 <= x < 330 and (100 <= z < 148 or 212 <= z < 260)))
        self.assertEqual(judge(wide, leg(route), route[0])['category'], 'agree_pass')

    def test_dead_end_has_no_turning_room(self):
        # a 50 m inlet 260 m long off a wide channel: the coarse leg ends in it
        sea = lambda x, z: 260 <= z < 400
        inlet = lambda x, z: 300 <= x < 350 and 40 <= z < 260
        world = build(lambda x, z: not (sea(x, z) or inlet(x, z)))
        route = line((80, 330), (325, 330)) + line((325, 320), (325, 60))
        rec = judge(world, leg(route, site=(325, 60)), route[0])
        self.assertFalse(rec['turning_room']['ok'], rec['turning_room'])
        self.assertEqual(rec['exact_reason'], 'no_turning_room')
        self.assertEqual(rec['category'], 'coarse_pass_exact_fail')
        # the same site on the open channel front has room
        open_site = judge(world, leg(line((80, 330), (500, 330)), site=(500, 330)), (80, 330))
        self.assertTrue(open_site['turning_room']['ok'])

    def test_boundary_strip(self):
        world = build(channel(0, 260))
        near = exact.Exact(world, (80, 150)).sweep(line((80, 20), (560, 20)), 10)
        self.assertFalse(near['boundary_ok'])
        self.assertEqual(near['boundary_m'], 20)

    def test_launch_front_moves_off_a_pier(self):
        # a launch 5 m from a pier is moved to the nearest point that holds the contract
        land = channel()
        pier = lambda x, z: 100 <= x < 140 and 100 <= z < 175
        world = build(lambda x, z: land(x, z) or pier(x, z))
        ex = exact.Exact(world, (120, 180))
        front, moved = ex.settle_launch(10)
        self.assertTrue(front['found'])
        self.assertGreater(front['moved_m'], 0)
        self.assertGreaterEqual(ex.clear(moved), exact.need_clear(10) - exact.TOLERANCE_M)


class Reading(unittest.TestCase):
    def test_header_round_trip_matches_the_mesh(self):
        land = channel(60, 140)
        pier = lambda x, z: 100 <= x < 108 and 60 <= z < 100
        world = build(lambda x, z: land(x, z) or pier(x, z), (0, 0, 320, 200))
        with tempfile.TemporaryDirectory() as directory:
            text = map_pack.water_header('archipelago', 'test', world.vertices, world.triangles)
            path = Path(directory) / 'water.h'
            path.write_text(text)
            again = exact.BakedWorld.from_header(path, (0, 0, 320, 200))
        self.assertEqual(again.water_count, world.water_count)
        for p in ((50, 80), (104, 70), (104, 120), (200, 30)):
            self.assertAlmostEqual(again.shore_distance(*p, 64), world.shore_distance(*p, 64), 3)
            self.assertEqual(again.body_at(*p) >= 0, world.body_at(*p) >= 0)

    def test_frame_turns_and_translates(self):
        manifest = {'atlas': {'quarter_turns_clockwise': 0},
                    'bounds_simulation_xz': [-1664, -1312, 4320, 4672]}
        self.assertEqual(exact.Frame(manifest).sim((576, 4080)), (3744, 592))    # seed 5 launch
        manifest['atlas']['quarter_turns_clockwise'] = 4
        self.assertEqual(exact.Frame(manifest).sim((576, 4080)), (3744, 592))    # full turn
        manifest['atlas']['quarter_turns_clockwise'] = 1
        self.assertEqual(exact.Frame(manifest).sim((0, 0)), (4320 - 5984, 4672))

    def test_bake_drops_zero_area_slivers_only(self):
        vertices = [(0, 0, 0), (1, 0, 0), (0, 0, 1), (.5, 0, 0), (.25, 0, 0), (5, 3, 5)]
        triangles = [((0, 1, 2), 'a'), ((0, 3, 4), 'sliver'), ((3, 1, 2), 'b'), ((0, 2, 5), 'land')]
        world = types.SimpleNamespace(vertices=vertices, triangles=triangles, water_count=3,
                                      terrain_end=4)
        atlas_bake.AtlasWorld.drop_slivers(world)
        self.assertEqual([t[1] for t in world.triangles], ['a', 'b', 'land'])
        self.assertEqual((world.water_count, world.terrain_end, world.sliver_triangles), (2, 3, 1))


def plain_search(router, start, goal, thr, relax=130.0, blocked=(), relax_start=None, relax_goal=None):
    """The definition of the answer of the native search behind Router.astar."""
    rs = relax if relax_start is None else relax_start
    rg = relax if relax_goal is None else relax_goal
    base, x0, z0, nxl, nzl = router.base_lattice(thr)
    step = voyages.STEP

    def cell(p):
        return round((p[0] - x0) / step), round((p[1] - z0) / step)

    stamped = {(cell(q)[0] + i, cell(q)[1] + j) for q in blocked for i in range(-2, 3) for j in range(-2, 3)
               if math.hypot(i, j) * step < 24}

    def ok(i, j):
        if not (0 <= i < nxl and 0 <= j < nzl) or (i, j) in stamped:
            return False
        p = x0 + i * step, z0 + j * step
        return bool(base[j * nxl + i]) or ((math.dist(p, start) < rs or math.dist(p, goal) < rg)
                                           and router.clear(*p) >= 4.0)

    def snap(p):
        c = cell(p)
        for r in range(6):
            for i in range(-r, r + 1):
                for j in range(-r, r + 1):
                    if max(abs(i), abs(j)) == r and ok(c[0] + i, c[1] + j):
                        return c[0] + i, c[1] + j
        raise RuntimeError(f'route end not clear {p}')

    s, g = snap(start), snap(goal)
    queue, best, came = [(0, s)], {s: 0.0}, {}
    while queue:
        _, c = heapq.heappop(queue)
        if c == g:
            path = [c]
            while c in came:
                c = came[c]
                path.append(c)
            return [(x0 + i * step, z0 + j * step) for i, j in reversed(path)]
        for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            n = c[0] + i, c[1] + j
            if ok(*n) and (not (i and j) or (ok(n[0], c[1]) and ok(c[0], n[1]))):
                cost = best[c] + (1.4142 if i and j else 1.0)
                if cost < best.get(n, 1e18):
                    best[n], came[n] = cost, c
                    heapq.heappush(queue, (cost + 1.35 * math.hypot(g[0] - n[0], g[1] - n[1]), n))
    raise RuntimeError(f'no route {start} -> {goal} at clearance {thr}')



TURN_R = 60, 40, 28, 20, 14, 10, 7


def fillet(points, speed):
    pieces, corner = route_search.round_corners(points, TURN_R)
    if corner:
        raise RuntimeError(f'corner {corner.point} {corner.turn} {corner.room_in:.6f} {corner.room_out:.6f}')
    return [voyages.from_native(p, speed) for p in pieces]


def plain_fillet(points, speed, radii=TURN_R):
    """The definition of the answer of the native corner rounding."""
    n, used, cur, pieces = len(points), 0.0, points[0], []

    def line_to(end):
        if math.dist(cur, end) > 1e-6:
            pieces.append(voyages.line_piece(cur, end, speed))

    for k in range(1, n - 1):
        p, c, q = points[k - 1], points[k], points[k + 1]
        h = math.atan2(c[0] - p[0], -(c[1] - p[1]))
        dh = voyages.wrap(math.atan2(q[0] - c[0], -(q[1] - c[1])) - h)
        if abs(dh) < 1e-4:
            line_to(c)
            used, cur = 0.0, c
            continue
        room_in = math.dist(p, c) * (0.98 if k == 1 else 1.0) - used
        room_out = math.dist(c, q) * (0.98 if k == n - 2 else 0.5)
        r = next((r for r in radii if r * math.tan(abs(dh) / 2) <= min(room_in, room_out)), None)
        if r is None:
            raise RuntimeError(f'corner {k} {dh} {room_in:.6f} {room_out:.6f}')
        used = r * math.tan(abs(dh) / 2)
        forward = voyages.fwd(h)
        arc = voyages.arc_start((c[0] - used * forward[0], c[1] - used * forward[1]), h, r, dh, speed)
        line_to(arc.p0)
        pieces.append(arc)
        cur = arc.p1
    line_to(points[-1])
    return pieces


def plain_blocker(router, resting, x, z, h, recipe, ignore):
    """The definition of the answer of the native hull check behind Harbour.blocker."""
    world, hull = router.w, voyages.Harbour.rect(x, z, h, recipe)
    if router.clear(x, z) < math.hypot(*settle.BOATS[recipe]) / 2 + 6:
        for px, pz in settle.rect_points(hull, 1.5):
            px, pz = round(px * 10) / 10, round(pz * 10) / 10
            if world.shore_distance(px, pz, 8) < .15 or world.body_at(px, pz) < 0:
                return 'shore'
    return next((b['id'] for b in resting if b['id'] not in ignore
                 and abs(b['x'] - x) <= 45 and abs(b['z'] - z) <= 45 and settle.rect_overlap(
                     hull, voyages.Harbour.rect(b['x'], b['z'], b['heading'], b['recipe']), .1)), None)


def plain_sweep(router, resting, pieces, recipe, ignore):
    for (x, z), h in voyages.sample_pieces(pieces, 2.0):
        what = plain_blocker(router, resting, x, z, h, recipe, ignore)
        if what:
            return round(x), round(z), what
    return None


def plain_docking(router, resting, b, recipe, ignore):
    """The definition of the ways out of and into a berth (route_search.Harbour.dockings)."""
    speed, h, pos = voyages.DOCK_SPEED, b['heading'], (b['x'], b['z'])

    def ahead(p, heading, metres):
        return p[0] + metres * voyages.fwd(heading)[0], p[1] + metres * voyages.fwd(heading)[1]

    def arc_to(end, h1, radius, dh):
        s = 1 if dh > 0 else -1
        a1 = math.atan2(-s * math.sin(h1), -s * math.cos(h1))
        centre = end[0] - radius * math.cos(a1), end[1] - radius * math.sin(a1)
        a0 = a1 - dh
        start = centre[0] + radius * math.cos(a0), centre[1] + radius * math.sin(a0)
        return voyages.Piece('A', start, end, voyages.wrap(h1 - dh), h1, centre, radius, a0, dh, speed=speed)

    def clear(*pieces):
        return plain_sweep(router, resting, pieces, recipe, ignore) is None

    outs = [[p] for p in (voyages.line_piece(pos, ahead(pos, h, run), speed) for run in (28, 20)) if clear(p)]
    ins = []
    for side in (1, -1):
        if router.w.body_at(pos[0] + side * 8 * math.cos(h), pos[1] + side * 8 * math.sin(h)) < 0:
            continue
        for radius in (24, 18, 30, 12):
            for degrees in (28, 36, 22, 45, 60, 80, 100, 120, 140):
                dh = side * math.radians(degrees)
                line = voyages.line_piece(pos, ahead(pos, h, 8), speed)
                arc = voyages.arc_start(line.p1, h, radius, dh, speed)
                if clear(line, arc, voyages.line_piece(arc.p1, ahead(arc.p1, arc.h1, 8), speed)):
                    outs.append([line, arc])
                tail = ahead(pos, h, -8)
                arc, line = arc_to(tail, h, radius, dh), voyages.line_piece(tail, pos, speed)
                if clear(voyages.line_piece(ahead(arc.p0, arc.h0, -8), arc.p0, speed), arc, line):
                    ins.append([arc, line])
    return outs, ins


def heading_to(far, from_pos):
    return math.atan2(far[0] - from_pos[0], -(far[1] - from_pos[1]))


class PlainVoyages:
    """The definition of the answers of the native planner behind voyages.trip and ferry_leg, on top of
    the searches, lines and hull checks that have their own definitions here."""

    def __init__(self, harbour, searches):
        self.harbour, self.router, self.searches = harbour, harbour.r, searches

    def search(self, a, b, blocked=()):
        self.searches -= 1
        if self.searches < 0:
            raise RuntimeError
        return self.router.astar(a, b, blocked=blocked)

    def join(self, p0, h0, p1, h1, recipe, ignore, aprons):
        def turn(p, q, h):
            return abs(voyages.wrap(heading_to(q, p) - h))

        def near(p):
            return min(math.dist(a, b) for a in (p.p0, p.p1) for b in (p0, p1)) < 240

        def roomy(p):
            return self.router.clear(*p) >= 11 or any(math.dist(p, e) < 140 for e in aprons)

        for lead in (110, 80, 55, 36, 22, 14, 8):
            a = p0[0] + lead * voyages.fwd(h0)[0], p0[1] + lead * voyages.fwd(h0)[1]
            g = p1[0] - lead * voyages.fwd(h1)[0], p1[1] - lead * voyages.fwd(h1)[1]
            blocked = []
            while len(blocked) < 3:
                try:
                    cells = self.search(a, g, blocked)
                except RuntimeError:
                    blocked = 3 * [None]
                    break
                cells = [a] + [c for c in cells[1:-1] if math.dist(c, a) > 24 and math.dist(c, g) > 24] + [g]
                if len(cells) > 2 and turn(a, cells[1], h0) > 1.05:
                    blocked.append(cells[1])
                elif len(cells) > 2 and turn(cells[-2], g, h1) > 1.05:
                    blocked.append(cells[-2])
                else:
                    break
            if len(blocked) == 3:
                continue
            safe = []
            for margin in (6, 2, 0, -3, -6, -9):
                try:
                    pieces = plain_fillet([p0] + self.router.simplify(cells, 22 + margin, 240) + [p1], 0)
                except RuntimeError:
                    continue
                if self.harbour.sweep_ok([p for p in pieces if near(p)], recipe, ignore) \
                        and all(roomy(p) for p, _ in voyages.sample_pieces(pieces, 4.0)):
                    safe.append(pieces)
            if safe:
                return min(safe, key=len)
        raise RuntimeError

    def ways(self, berth, aimed):
        number, stand, hull = self.harbour.berth(berth)
        outs, ins = [[[voyages.from_native(p, voyages.DOCK_SPEED) for p in way] for way in ways]
                     for ways in self.harbour.native.dockings(stand, hull, [number])]
        if not outs or not ins:
            raise RuntimeError
        off = lambda a, b: abs(voyages.wrap(a - b))
        outs.sort(key=lambda w: off(w[-1].h1, heading_to(aimed, w[-1].p1)))
        ins.sort(key=lambda w: off(w[0].h0, heading_to(w[0].p0, aimed)))
        return outs[:4], ins[:4]

    def aim(self, a, b):
        return next((c for c in self.search(a, b) if math.dist(c, a) >= 130), b)

    def leg(self, a, b, speed, dwell):
        pa, pb = (a['x'], a['z']), (b['x'], b['z'])
        outs, _ = self.ways(a, self.aim(pa, pb))
        _, ins = self.ways(b, self.aim(pb, pa))
        for out in outs:
            for way in ins:
                try:
                    mid = self.join(out[-1].p1, out[-1].h1, way[0].p0, way[0].h0, a['recipe'],
                                    {a['id'], b['id']}, (out[-1].p1, way[0].p0))
                except RuntimeError:
                    continue
                for p in mid:
                    p.speed = speed
                way[-1].dwell = dwell
                return out + mid + way
        raise RuntimeError

    def trip(self, b, far, speed, dwell):
        outs, ins = self.ways(b, self.aim((b['x'], b['z']), far))
        for out in outs:
            end = out[-1]
            try:
                first = self.join(end.p1, end.h1, far, heading_to(far, end.p1), b['recipe'], {b['id']},
                                  (end.p1,))
            except RuntimeError:
                continue
            turns = [voyages.arc_start(first[-1].p1, first[-1].h1, 45, s * math.pi, speed * .6) for s in (1, -1)]
            turn = next((t for t in turns if all(self.router.clear(*p) >= 30
                                                 for p, _ in voyages.sample_pieces([t], 6.0))), None)
            for way in ins if turn else ():
                try:
                    back = self.join(turn.p1, turn.h1, way[0].p0, way[0].h0, b['recipe'], {b['id']}, (way[0].p0,))
                except RuntimeError:
                    continue
                for p in first + back:
                    p.speed = speed
                turn.dwell = dwell
                return out + first + [turn] + back + way
        raise RuntimeError


class Rounding(unittest.TestCase):
    def test_fillet(self):
        def answer(f, pts):
            try:
                return [vars(p) for p in f(pts, 3.5)]
            except RuntimeError as e:
                return str(e)

        rng, rounded, tight, straight = random.Random(12), 0, 0, 0
        for k in range(3000):
            pts, h = [(rng.uniform(-3000, 3000), rng.uniform(-3000, 3000))], rng.uniform(-4, 4)
            for _ in range(rng.randint(1, 9)):
                step = rng.uniform(8, 400) if k % 2 else 16 * rng.randint(1, 20)
                pts.append((pts[-1][0] + step * math.sin(h), pts[-1][1] - step * math.cos(h)))
                h += rng.choice((0.0, 5e-5, rng.uniform(-3, 3), rng.uniform(-.5, .5)))
            want = answer(plain_fillet, pts)
            self.assertEqual(answer(fillet, pts), want, pts)
            tight += isinstance(want, str)
            rounded += not isinstance(want, str) and any(p['kind'] == 'A' for p in want)
            straight += not isinstance(want, str) and any(p['kind'] == q['kind'] == 'L'
                                                          for p, q in zip(want, want[1:]))
        self.assertGreater(min(rounded, tight, straight), 50)
        there_and_back = [(0.0, 0.0), (100.0, 0.0), (0.0, 0.0)]
        self.assertEqual(answer(fillet, there_and_back), answer(plain_fillet, there_and_back))
        with self.assertRaises(ValueError):
            fillet([(0.0, 0.0), (math.nan, 1.0)], 1)


class Tables(unittest.TestCase):
    """The indexes and memos of the route planning give the answers of the plain definitions."""

    @classmethod
    def setUpClass(cls):
        rng = random.Random(22)
        islands = [(rng.uniform(0, 960), rng.uniform(0, 800), rng.uniform(16, 70)) for _ in range(22)]
        cls.bounds = (0, 0, 960, 800)
        cls.world = build(lambda x, z: any(math.hypot(x - ix, z - iz) < r for ix, iz, r in islands)
                          or (600 <= x < 616 and z < 500), cls.bounds)
        p, q, r = (100.0, 0.0, 100.0), (100.000000001, 0.0, 160.0), (100.0, 0.0, 190.0)
        n = len(cls.world.vertices)                     # a sliver, which the point test accepts far out
        cls.world.vertices += [(-x, y, z) for x, y, z in (p, q, r)]
        cls.world.triangles.insert(0, ((n, n + 1, n + 2), (45, 79, 104)))
        cls.world.water_count += 1
        cls.world.body.insert(0, 77)
        cls.router = voyages.Router(cls.world, {}, origin=(480, 400))

    def points(self, count, seed):
        rng = random.Random(seed)
        return [(rng.uniform(-70, 1030), rng.uniform(-70, 870)) for _ in range(count)]

    def test_route_search(self):
        rng, found, failed = random.Random(5), 0, 0
        for k in range(150):
            a, b = self.points(2, 1000 + k)
            kw = dict(thr=rng.choice((22.0, 16.0)), blocked=self.points(rng.choice((0, 0, 2)), 5000 + k))
            if k % 3 == 0:
                kw.update(relax_start=0.0, relax_goal=rng.choice((0.0, 130)))
            try:
                want = plain_search(self.router, a, b, **kw)
                found += 1
            except RuntimeError as e:
                want, failed = str(e), failed + 1
            try:
                got = self.router.astar(a, b, **kw)
            except RuntimeError as e:
                got = str(e)
            self.assertEqual(got, want, (a, b, kw))
        self.assertGreater(min(found, failed), 20)

    def test_clear(self):
        """The native clearance is the bake's own shore distance and water, read at whole metres."""
        world, near, far, land = self.world, 0, 0, 0
        for x, z in self.points(4000, 7):
            got, key = self.router.clear(x, z), (round(x), round(z))
            shore = world.shore_distance(*key, 60) if world.body_at(*key) >= 0 else -1.0
            if got < 0:
                land += 1       # or in a grid cell that the shore crosses, or in another water
                self.assertTrue(shore < 12 or world.body_at(*key) != world.body_at(480, 400), (x, z))
            elif abs(got - (shore - 0.7)) < 1e-9:
                near += 1
            else:
                far += 1        # the grid answers from below
                self.assertTrue(37 < got <= shore + 0.7, (x, z, got, shore))
        self.assertGreater(min(near, far, land), 200)

    def test_simplify(self):
        def blocked(p, q, thr):
            n = max(1, int(math.dist(p, q) / 6.0))
            return any(self.router.clear(p[0] + (q[0] - p[0]) * i / n, p[1] + (q[1] - p[1]) * i / n) < thr
                       for i in range(n + 1))

        def plain(pts, thr, reach):
            out, i = [pts[0]], 0
            while i < len(pts) - 1:
                i = next((j for j in range(min(len(pts) - 1, i + reach), i + 1, -1)
                          if not blocked(pts[i], pts[j], thr)), i + 1)
                out.append(pts[i])
            merged = [out[0]]
            for b, c in zip(out[1:], out[2:]):
                a = merged[-1]
                turn = math.atan2(c[0] - b[0], b[1] - c[1]) - math.atan2(b[0] - a[0], a[1] - b[1])
                if abs(voyages.wrap(turn)) > 0.02:
                    merged.append(b)
            return merged + [out[-1]]

        shorter = 0
        for k in range(20):
            try:
                pts = self.router.astar(*self.points(2, 1000 + k))
            except RuntimeError:
                continue
            for thr, reach in ((28, 240), (22, 240), (13, 240), (22, 5)):
                got = self.router.simplify(pts, thr, reach)
                self.assertEqual(got, plain(pts, thr, reach) if len(pts) > 1 else pts)
                shorter += len(got) < len(pts)
        self.assertGreater(shorter, 20)

    def test_first_below_is_clear(self):
        for k in range(300):
            p, q = self.points(2, k)
            n = max(1, int(math.dist(p, q) / 6.0))
            clear = [self.router.clear(p[0] + (q[0] - p[0]) * i / n, p[1] + (q[1] - p[1]) * i / n)
                     for i in range(n + 1)]
            want = next(((i, v) for i, v in enumerate(clear) if v < 20), None)
            self.assertEqual(self.router.first_below(p, q, 20), want)

    def test_shore_distance_and_body(self):
        def segment(p, a, b):
            dx, dz = b[0] - a[0], b[1] - a[1]
            t = max(0, min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dz) / (dx * dx + dz * dz)))
            ox, oz = p[0] - a[0] - t * dx, p[1] - a[1] - t * dz
            return math.sqrt(ox * ox + oz * oz)

        world, rng = self.world, random.Random(9)
        shore = [[(-world.vertices[i][0], world.vertices[i][2]) for i in edge] for edge in world.shore_edges]
        triangles = [[(-world.vertices[i][0], world.vertices[i][2]) for i in ids] for ids, _ in world.triangles]
        near = [(p[0] + rng.uniform(-9, 9), p[1] + rng.uniform(-9, 9)) for p, _ in rng.sample(shore, 60)]
        sliver = [(100.0, z) for z in (70.0, 100.0, 130.0, 189.0, 250.0)]
        for x, z in self.points(60, 1) + near + sliver + [p for p, _ in rng.sample(shore, 20)]:
            for limit in (8, 60, 64):
                want = min([limit] + [segment((x, z), p, q) for p, q in shore])
                self.assertEqual(world.shore_distance(x, z, limit), want)
            body = -1
            for n, pts in enumerate(triangles):
                if not all(math.floor(min(p[k] for p in pts) / 64) <= math.floor(v / 64)
                           <= math.floor(max(p[k] for p in pts) / 64) for k, v in ((0, x), (1, z))):
                    continue
                cross = [(b[0] - a[0]) * (z - a[1]) - (b[1] - a[1]) * (x - a[0])
                         for a, b in zip(pts, pts[1:] + pts[:1])]
                if min(cross) >= -1e-6 or max(cross) <= 1e-6:
                    body = world.body[n]
                    break
            self.assertEqual(world.body_at(x, z), body, (x, z))
        self.assertEqual(world.body_at(100.0, 70.0), 77)      # on the sliver's line, off its bounds

    def harbour(self):
        berths = [dict(id=f'b{n}', x=x, z=z, heading=n * .7, free=n % 3 == 0,
                       recipe=list(settle.BOATS)[n % len(settle.BOATS)])
                  for n, (x, z) in enumerate(self.points(60, 3))]
        return berths, voyages.Harbour(self.world, self.router, berths)

    def test_hull_checks(self):
        berths, harbour = self.harbour()
        resting = [b for b in berths if not b['free']]
        rng, seen = random.Random(6), collections.Counter()

        def check(count):
            for _ in range(count):
                b = rng.choice(berths)
                at = b['x'] + rng.uniform(-12, 12), b['z'] + rng.uniform(-12, 12), rng.uniform(-4, 4)
                recipe, ignore = rng.choice(list(settle.BOATS)), {rng.choice(berths)['id'], 'slot'}
                want = plain_blocker(self.router, resting, *at, recipe, ignore)
                self.assertEqual(harbour.blocker(*at, recipe, ignore), want, (at, recipe, ignore))
                seen[want if want in (None, 'shore') else 'hull'] += 1
        check(1000)
        harbour.occupy('b0')
        resting.append(berths[0])
        check(100)
        harbour.vacate('b1')
        resting.remove(berths[1])
        check(100)
        self.assertGreater(min(seen[k] for k in (None, 'shore', 'hull')), 50)
        self.assertEqual(harbour.occupied, {b['id'] for b in resting})

    def test_sweeps(self):
        berths, harbour = self.harbour()
        resting = [b for b in berths if not b['free']]
        rng, blocked = random.Random(7), 0
        for k in range(120):
            (x, z), = self.points(1, 300 + k)
            first = voyages.arc_start((x, z), rng.uniform(-4, 4), rng.uniform(12, 60), rng.uniform(-2, 2), 1)
            end = first.p1[0] + 50 * math.sin(first.h1), first.p1[1] - 50 * math.cos(first.h1)
            pieces = [first, voyages.line_piece(first.p1, end, 1)]
            want = plain_sweep(self.router, resting, pieces, 'SKIFF', {'b2'})
            self.assertEqual(harbour.first_block(pieces, 'SKIFF', {'b2'}), want)
            self.assertEqual(harbour.sweep_ok(pieces, 'SKIFF', {'b2'}), want is None)
            blocked += want is not None
        self.assertTrue(20 < blocked < 100, blocked)

    def test_docking(self):
        berths, harbour = self.harbour()
        resting = [b for b in berths if not b['free']]
        found = failed = 0
        for b in berths[:24]:
            want = plain_docking(self.router, resting, b, b['recipe'], {b['id']})
            number, stand, hull = harbour.berth(b)
            got = harbour.native.dockings(stand, hull, [number])
            self.assertEqual([[[vars(voyages.from_native(p, voyages.DOCK_SPEED)) for p in way] for way in ways]
                              for ways in got], [[[vars(p) for p in way] for way in ways] for ways in want], b)
            found += all(want)
            failed += not all(want)
        self.assertGreater(min(found, failed), 3)

    def test_voyages(self):
        berths, harbour = self.harbour()
        ready = [b for b in berths if all(harbour.native.dockings(*harbour.berth(b)[1:], [harbour.berth(b)[0]]))]
        rng, planned, failed, spent = random.Random(3), collections.Counter(), 0, 0
        for k in range(60):
            a, b = rng.sample(ready, 2)
            far, = self.points(1, 700 + k)
            searches = rng.choice((3, 12, 40))
            for kind in ('leg', 'trip'):
                plain, self.router.budget = PlainVoyages(harbour, searches), searches
                want = got = None
                try:
                    want = plain.leg(a, b, 8.0, 20) if kind == 'leg' else plain.trip(a, far, 8.0, 20)
                except RuntimeError:
                    failed += 1
                try:
                    got = (voyages.ferry_leg(harbour, self.router, a['id'], b['id'], 8.0, 20) if kind == 'leg'
                           else voyages.trip(harbour, self.router, a, far, 8.0, 20))
                    planned[kind] += 1
                    self.assertEqual(self.router.budget, plain.searches)
                except RuntimeError as e:
                    spent += 'budget' in str(e)
                self.assertEqual(got and [vars(p) for p in got], want and [vars(p) for p in want], (kind, a, b, far))
        self.router.budget = None
        self.assertGreater(min(planned['leg'], planned['trip'], failed, spent), 4, (planned, failed, spent))

    def test_rectangles_skipped_by_distance(self):
        rng, hits = random.Random(8), 0
        for _ in range(4000):
            a, b = [settle.make_rect(rng.uniform(-25, 25), rng.uniform(-25, 25), rng.uniform(.2, 30),
                                     rng.uniform(.2, 8), rng.uniform(-4, 4)) for _ in 'ab']
            margin = rng.choice((0.0, -1e-6, .1, 5.5))
            apart = False
            for ax, az in ((a[4], a[5]), (-a[5], a[4]), (b[4], b[5]), (-b[5], b[4])):
                lo, hi = [], []
                for q in (a, b):
                    c = q[0] * ax + q[1] * az
                    e = abs(q[4] * ax + q[5] * az) * q[2] + abs(-q[5] * ax + q[4] * az) * q[3]
                    lo.append(c - e)
                    hi.append(c + e)
                apart = apart or hi[0] + margin <= lo[1] or hi[1] + margin <= lo[0]
            self.assertEqual(settle.rect_overlap(a, b, margin), not apart)
            hits += not apart
        self.assertGreater(hits, 100)


class Islet(gen.World):
    """A small real terrain: one round island, meshed by the shared machinery."""
    bounds = (-256, -256, 256, 256)

    def field(self, x, z):
        return 110.3 - math.hypot(x - 8, z + 5) + 18 * math.sin(x / 37), 30

    def ground(self, x, z):
        return max(0, self.field(x, z)[0]) * .3


def raw(values):
    """SurfaceFace doubles as triangles of points."""
    return water_mesh.tuples(water_mesh.tuples(values, 3), 3)


def plain_split(triangle, points):
    """TRIANGLE as triangles split at the POINTS inside its edges."""
    ring = []
    for a, b in zip(triangle, triangle[1:] + triangle[:1]):
        ring.append(a)
        dx, dz = b[0] - a[0], b[2] - a[2]
        square = dx * dx + dz * dz
        if square >= 1e-8:
            splits = []
            for p in points:
                t = ((p[0] - a[0]) * dx + (p[2] - a[2]) * dz) / square
                if 1e-5 < t < 1 - 1e-5 and abs(dx * (p[2] - a[2]) - dz * (p[0] - a[0])) / math.sqrt(square) < .00015:
                    splits.append((t, p))
            ring.extend(p for _, p in sorted(splits))
    if len(ring) == 3:
        return [triangle]
    centre = (sum(p[0] for p in triangle) / 3, 0, sum(p[2] for p in triangle) / 3)
    return [(centre, a, b) for a, b in zip(ring, ring[1:] + ring[:1])]


def plain_subtract(triangle, cutter):
    """(pieces of TRIANGLE outside the convex CUTTER, pieces inside)."""
    x, z = ([p[k] for p in cutter] for k in (0, 1))
    if (max(p[0] for p in triangle) < min(x) or min(p[0] for p in triangle) > max(x)
            or max(p[2] for p in triangle) < min(z) or min(p[2] for p in triangle) > max(z)):
        return [triangle], []

    def fan(polygon):
        return [(polygon[0], polygon[i], polygon[i + 1]) for i in range(1, len(polygon) - 1)]
    polygon, out = list(triangle), []
    for a, b in zip(cutter, cutter[1:] + cutter[:1]):
        inside, outside = [], []
        for p, q in zip(polygon, polygon[1:] + polygon[:1]):
            dp, dq = ((b[0] - a[0]) * (v[2] - a[1]) - (b[1] - a[1]) * (v[0] - a[0]) for v in (p, q))
            (inside if dp >= 0 else outside).append(p)
            if (dp >= 0) != (dq >= 0):
                t = dp / (dp - dq)
                cross = (p[0] + t * (q[0] - p[0]), 0, p[2] + t * (q[2] - p[2]))
                inside.append(cross)
                outside.append(cross)
        out += fan(outside)
        polygon = inside
        if len(polygon) < 3:
            break
    return out, fan(polygon)


def plain_mesh(terrain, cutters):
    """The definition of water_mesh.Terrain.cut: every edge of the cut sea against every vertex near it."""
    sea, removed = [], [[] for _ in cutters]
    for triangle in raw(terrain.water):
        pieces = [triangle]
        for n, cutter in enumerate(cutters):
            parts = [plain_subtract(piece, cutter) for piece in pieces]
            pieces = [p for out, _ in parts for p in out]
            removed[n] += [p for _, inside in parts for p in inside]
        sea += pieces
    near = {}
    for p in sorted({(round(x, 4), 0, round(z, 4)) for t in sea for x, _, z in t}):
        for i in range(-1, 2):
            for j in range(-1, 2):
                near.setdefault((p[0] // 40 + i, p[2] // 40 + j), []).append(p)
    # No edge is longer than 40 m, so the vertices around its face's first corner are enough.
    water = [t for triangle in sea
             for t in plain_split(triangle, near[triangle[0][0] // 40, triangle[0][2] // 40])]
    indices, faces, colours = {}, ([], []), []
    for part, triangles in enumerate((water, raw(terrain.land))):
        for n, triangle in enumerate(triangles):
            *corners, solid = gen.mesh_triangle(triangle)
            ids = tuple(indices.setdefault(p, len(indices)) for p in corners)
            if solid:
                faces[part].append(ids)
                if part:
                    colours.append(terrain.colours[n])
    return list(indices), *faces, colours, [t for part in removed for t in part]


class WaterMesh(unittest.TestCase):
    """The native mesh (src/worldgen/water_mesh.h) gives the answers of the plain definitions."""

    def test_docks_cut_from_an_island_shore(self):
        terrain, split, taken = Islet(1).uncut_terrain(), 0, 0
        for seed in range(8):
            rng = random.Random(seed)
            world = Islet(1)
            for _ in range(seed * 2):
                x, z, a = rng.uniform(-170, 170), rng.uniform(-170, 170), rng.uniform(0, 7)
                world.docks.append(((x, z), (x + 30 * math.cos(a), z + 30 * math.sin(a))))
                world.docks.append((world.docks[-1][1], (x + 60 * math.cos(a + .1), z + 60 * math.sin(a + .1))))
            got, want = (f(world.dock_cutters()) for f in (terrain.cut, lambda c: plain_mesh(terrain, c)))
            for part, a, b in zip(('vertices', 'water', 'land', 'colours', 'removed'), got, want):
                self.assertEqual(len(a), len(b), (seed, part))
                self.assertTrue(a == b, (seed, part))
            # Zeros keep their sign in the pack.
            self.assertEqual([math.copysign(1, v) for p in got[0] for v in p],
                             [math.copysign(1, v) for p in want[0] for v in p])
            split += len(got[1]) - len(raw(terrain.water))
            taken += len(got[4])
        self.assertGreater(min(split, taken), 500)

    def plain_check(self, vertices, faces):
        owners = {}
        for n, (a, b, c) in enumerate(faces):
            for edge in ((a, b), (b, c), (c, a)):
                owners.setdefault(tuple(sorted(edge)), []).append(n)
        for edge, pair in owners.items():
            if len(pair) > 2:
                return f'water edge shared by {len(pair)} triangles', edge[0]
        shore = [edge for edge, pair in owners.items() if len(pair) == 1]
        for i, degree in collections.Counter(i for edge in shore for i in edge).items():
            if degree not in (2, 4):
                return 'Unstitched shoreline', i
        for a, b, c in faces:
            p, q, r = vertices[a], vertices[b], vertices[c]
            if not (q[2] - p[2]) * (r[0] - p[0]) - (q[0] - p[0]) * (r[2] - p[2]) > 1e-7:
                return 'inverted or empty water triangle', a
        beside, body, sizes = {}, [-1] * len(faces), []
        for pair in owners.values():
            for n in pair:
                beside.setdefault(n, []).extend(pair)
        for first in range(len(faces)):
            if body[first] < 0:
                body[first], pending, size = len(sizes), [first], 0
                while pending:
                    size += 1
                    for m in beside[pending.pop()]:
                        if body[m] < 0:
                            body[m] = len(sizes)
                            pending.append(m)
                sizes.append(size)
        return shore, body, sizes

    def test_checks(self):
        def answer(vertices, faces):
            try:
                return water_mesh.check(vertices, faces)
            except water_mesh.Unsound as problem:
                return str(problem), problem.vertex
        kinds, terrain = collections.Counter(), Islet(1).uncut_terrain()
        for seed in range(60):
            rng = random.Random(seed)
            world = Islet(1)
            for _ in range(seed % 5):
                x, z, a = rng.uniform(-170, 170), rng.uniform(-170, 170), rng.uniform(0, 7)
                world.docks.append(((x, z), (x + 90 * math.cos(a), z + 90 * math.sin(a))))
            vertices, faces, *_ = terrain.cut(world.dock_cutters())
            if seed % 3 == 1:                               # punch holes and part the water
                faces = [f for f in faces if rng.random() > .05 and abs(vertices[f[0]][0] - 128) > 20]
            elif seed % 3 == 2:
                f = rng.randrange(len(faces))
                faces.append(faces[f] if seed % 2 else (faces[f][0], len(vertices), len(vertices) + 1))
                vertices += [(900.0, 0.0, 900.0), (900.0, 0.0, 901.0)]
            want = self.plain_check(vertices, faces)
            self.assertEqual(answer(vertices, faces), want, seed)
            kinds[want[0] if len(want) == 2 else len(want[2]) > 1] += 1
            for area, as_float in ((1e-4, False), (1e-4, True), (3, False)):
                sliver = []
                for ids in faces:
                    a, b, c = (vertices[i] for i in ids)
                    if as_float:
                        a, b, c = ([struct.unpack('f', struct.pack('f', v))[0] for v in p] for p in (a, b, c))
                    cross = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2])
                    sliver.append(abs(cross) < 2 * area or (as_float and cross <= 1e-7))
                self.assertEqual(list(water_mesh.slivers(vertices, faces, area, as_float)), sliver)
                kinds[area, as_float] += sum(sliver)
        for kind in (True, False, 'Unstitched shoreline', 'inverted or empty water triangle', (3, False)):
            self.assertGreater(kinds[kind], 0, (kind, kinds))
        self.assertTrue(any('shared' in str(kind) for kind in kinds), kinds)
        square = [(0, 0, 0), (0, 0, 9), (9, 0, 9), (9, 0, 0)]
        self.assertEqual(answer(square, [(0, 1, 2), (0, 3, 2)]), self.plain_check(square, [(0, 1, 2), (0, 3, 2)]))
        for faces in ([], [(0, 1, 4)]):
            with self.assertRaises(ValueError):
                water_mesh.check(square, faces)

    def test_rounds_like_python(self):
        rng = random.Random(4)
        values = [n / 32 for n in range(-99, 99)] + [rng.uniform(-9000, 9000) for _ in range(3000)]
        values += [math.nextafter(v, s) for v in values[:198] for s in (-9999, 9999)]
        values += [n / 20000 for n in range(-3001, 3001, 2)] + [-1e-5, 1e-5, 0.0, -0.0]
        land = water_mesh.doubles(v for x in values for v in (x, 5, x, x + 9, 5, x, x, 5, x + 9))
        water = water_mesh.doubles((0, 0, 0, 9, 0, 0, 0, 0, 9))
        vertices, _, faces, _, _ = water_mesh.Terrain(water, land, [None] * len(values), 0).cut([])
        self.assertEqual(len(faces), len(values))
        for x, ids in zip(values, faces):
            self.assertEqual([vertices[i] for i in ids], [
                (round(-x, 4), 5, round(x, 4)), (round(-x - 9, 4), 5, round(x, 4)),
                (round(-x, 4), 5, round(x + 9, 4))])

    def test_rejects_bad_input(self):
        good, empty = water_mesh.doubles((0, 0, 0, 9, 0, 0, 0, 0, 9)), water_mesh.doubles(())
        for water in (empty, water_mesh.doubles([math.nan] * 9), water_mesh.doubles([1e9] * 9)):
            with self.assertRaises(ValueError):
                water_mesh.Terrain(water, empty, [], 0)
        terrain = water_mesh.Terrain(good, empty, [], 0)
        for cutter in ([(math.inf, 0)] * 4, [(0, 0)] * 3):
            with self.assertRaises(ValueError):
                terrain.cut([cutter])


if __name__ == '__main__':
    unittest.main()
