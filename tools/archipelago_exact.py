#!/usr/bin/env python3
"""G2b exact navigation checks on a baked archipelago (docs/PROCEDURAL_WORLD_PLAN.md, step G2).

The G2a coarse pass (tools/coast_navigation.py) routes on the atlas's 16 m lattice. This tool
re-checks every coarse leg against the FINAL collision geometry: the compiled `water.h` of a bake
(the water triangles `boat_map_water` loads; piers are cut out of it, so pier tips and decks are
shore edges too) and the bake manifest. Nothing here reads the atlas. The coarse routes come from
`coast_navigation.py --routes` (crop-relative metres), are turned into simulation X/Z with the
manifest's quarter turns and bounds, and are swept as follows:

* hull sweep: the centreline of the routed polyline is sampled every 2 m; the hull circle (6 m
  leisure/trip, 10 m ferry/fishing) must keep the G0 12 m shore clearance (`contract`) and must
  never touch shore (`clip`, clearance below the hull radius). Within 130 m of a route end (the
  harbour apron) only the no-clip rule applies. The 12 m holds to within 1 m (lattice staircase). Clearance is `Router.clear` of the pilot's voyage
  router: exact shore-segment distance (0.7 m conservative) within 48 m of shore, the chamfered
  8 m grid beyond.
* turning room: a hull-clear circle of 30 m (centre clearance 30 + hull + 12 m) within 160 m of
  every ferry, fishing and marina front and within 48 m of every chord bend over 70 degrees.
* boundary: every sample stays 50 m inside the crop.
* repair: a leg whose coarse path fails is re-routed with the pilot's `Router.astar` at the hull's
  clearance between anchors 600 m apart along the coarse corridor, simplified and swept again; a
  leg is exact-clear when some path sweeps clean.

    python3 tools/coast_navigation.py --seeds 5 --routes --out build/g2b/routes
    python3 tools/archipelago_exact.py --bake build/g2b/seed5 --coarse build/g2b/routes/navigation-summary.json
"""
import argparse
import json
import math
import re
import sys
import time
from pathlib import Path

import archipelago_atlas_bake as bake
import archipelago_voyages as voyages

CLEARANCE_M = 12          # G0 navigation clearance from shore and piers
TURN_M = 30               # G0 hull-clear turning circle
BOUNDARY_M = 50           # G0 distance from the crop edge
TOLERANCE_M = 1.0         # the 12 m clearance holds to within this (mesh/lattice staircase)
APRON_M = 130             # route ends: only the no-clip rule applies this close to an end
ROOM_REACH_M = 160        # turning room is sought within this reach of a site front
BEND_DEG = 70
BEND_CHORD_M = 64
BEND_ROOM_M = 48
ANCHOR_M = 600
SAMPLE_M = 2.0
HULL = {'ferry': 10, 'fishing': 10, 'ground': 10, 'leisure': 6, 'trip': 6}


def need_clear(hull):
    return hull + CLEARANCE_M


def need_turn(hull):
    return TURN_M + need_clear(hull)


class BakedWorld:
    """The compiled water of a bake, with the shore queries the pilot router expects. The query
    methods are the bake's own (`AtlasWorld`), so the exact geometry is read the way it is made."""
    shore_segments = bake.AtlasWorld.shore_segments
    shore_distance = bake.AtlasWorld.shore_distance
    body_at = bake.AtlasWorld.body_at
    water_cells = bake.AtlasWorld.water_cells
    near_shore = bake.AtlasWorld.near_shore
    validate = bake.AtlasWorld.validate
    vertex_xz = bake.AtlasWorld.vertex_xz

    def __init__(self, vertices, triangles, bounds):
        self.vertices = vertices                       # mesh X = -simulation X
        self.triangles = triangles                     # ((a, b, c), colour)
        self.water_count = len(triangles)
        self.bounds = tuple(bounds)
        self.validate()

    @classmethod
    def from_header(cls, path, bounds):
        text = Path(path).read_text()
        head, rest = text.split('archipelago_water_triangles[]', 1)
        number = r'(-?[\d.]+(?:e[-+]?\d+)?)'
        vertices = [tuple(float(v) for v in m) for m in re.findall(
            r'\{ %s' % number + r'f, %s' % number + r'f, %s' % number + r'f \},?\n', head)]
        triangles = [((int(m[0]), int(m[1]), int(m[2])), (int(m[3]), int(m[4]), int(m[5])))
                     for m in re.findall(
                         r'\{ \{ (\d+), (\d+), (\d+) \}, \{ (\d+), (\d+), (\d+), 255 \} \},', rest)]
        return cls(vertices, triangles, bounds)

    @classmethod
    def from_cells(cls, bounds, is_land, cell=8):
        """Fixture world: square cells of `cell` metres over BOUNDS (simulation X/Z), water where
        `is_land(x, z)` (cell centre) is false; two triangles per cell, wound like the bake."""
        x0, z0, x1, z1 = bounds
        index, vertices, triangles = {}, [], []

        def vertex(x, z):
            key = (-x, z)
            if key not in index:
                index[key] = len(vertices)
                vertices.append((float(-x), 0.0, float(z)))
            return index[key]
        for z in range(z0, z1, cell):
            for x in range(x0, x1, cell):
                if is_land(x + cell / 2, z + cell / 2):
                    continue
                a, b, c, d = (vertex(x, z), vertex(x + cell, z), vertex(x + cell, z + cell),
                              vertex(x, z + cell))
                triangles += [((a, b, c), (45, 79, 104)), ((a, c, d), (45, 79, 104))]
        return cls(vertices, triangles, bounds)


def resample(points, step):
    """Points every STEP metres (and the vertices) along a polyline."""
    out = [points[0]]
    for p, q in zip(points, points[1:]):
        n = max(1, int(math.dist(p, q) / step))
        out += [(p[0] + (q[0] - p[0]) * i / n, p[1] + (q[1] - p[1]) * i / n) for i in range(1, n + 1)]
    return out


class Exact:
    """Exact checks of routed legs on one baked world, from one launch."""

    def __init__(self, world, launch):
        self.w = world
        self.launch = launch
        self.router = voyages.Router(world, None, origin=launch)
        self.body = world.body_at(*launch)     # the launch's water body
        self.wall = {}
        self.moved = launch
        self.launch_front = None
        self.x0, self.z0, self.x1, self.z1 = world.bounds

    def settle_launch(self, hull=10):
        """The nearest point within ROOM_REACH_M of the coarse launch that holds a hull's clearance
        contract (the launch itself when it does); the launch front is a harbour apron whose
        piers the coarse pass does not see."""
        need = need_clear(hull) - TOLERANCE_M
        here = self.clear(self.launch)
        best = None
        if here < need:
            r = int(ROOM_REACH_M // 8)
            for dz in range(-r, r + 1):
                for dx in range(-r, r + 1):
                    d = math.hypot(dx, dz) * 8
                    p = (self.launch[0] + dx * 8, self.launch[1] + dz * 8)
                    if d <= ROOM_REACH_M and (best is None or d < best[0]) and self.clear(p) >= need:
                        best = (d, p)
        moved = best[1] if best else self.launch
        return {'coarse_clear_m': round(here, 1), 'moved_m': round(best[0]) if best else 0,
                'exact_launch': [round(moved[0]), round(moved[1])], 'found': here >= need or bool(best)}, moved

    # -- clearance -------------------------------------------------------------------------
    def clear(self, p):
        """Metres to shore (0.7 m conservative), -1 on land or in water not joined to the launch.
        The router's grid calls a cell holding a shore segment land; those points are measured
        exactly instead."""
        c = self.router.clear(p[0], p[1])
        if c >= 0:
            return c
        key = (round(p[0]), round(p[1]))
        v = self.wall.get(key)
        if v is None:
            v = -1.0
            if self.w.body_at(*key) == self.body:
                v = max(0.0, self.w.shore_distance(key[0], key[1], 64) - 0.7)
            self.wall[key] = v
        return v

    def edge(self, p):
        return min(p[0] - self.x0, self.x1 - p[0], p[1] - self.z0, self.z1 - p[1])

    def sweep(self, points, hull):
        """Hull sweep of a polyline; returns spans where the clearance contract or the hull fails."""
        need = need_clear(hull)
        samples = resample(points, SAMPLE_M)
        total = sum(math.dist(p, q) for p, q in zip(points, points[1:]))
        start, end = points[0], points[-1]
        worst = (1e9, samples[0])
        edge_worst = (1e9, samples[0])
        spans, span = [], None
        run = 0.0
        for k, p in enumerate(samples):
            if k:
                run += math.dist(samples[k - 1], p)
            c = self.clear(p)
            apron = math.dist(p, start) < APRON_M or math.dist(p, end) < APRON_M
            bad = c < hull if apron else c < need - TOLERANCE_M
            if not apron and c < worst[0]:
                worst = (c, p)
            e = self.edge(p)
            if e < edge_worst[0]:
                edge_worst = (e, p)
            if bad:
                if span is None:
                    span = {'at': [round(p[0]), round(p[1])], 'at_m': round(run), 'min_clear_m': c,
                            'clip': c < hull, 'length_m': 0.0}
                span['min_clear_m'] = min(span['min_clear_m'], c)
                span['clip'] = span['clip'] or c < hull
                span['length_m'] += SAMPLE_M
            elif span is not None:
                spans.append(span)
                span = None
        if span is not None:
            spans.append(span)
        for s in spans:
            s['min_clear_m'] = round(s['min_clear_m'], 1)
            s['length_m'] = round(s['length_m'])
        return {'length_m': round(total), 'min_clear_m': round(worst[0], 1),
                'min_at': [round(worst[1][0]), round(worst[1][1])],
                'boundary_m': round(edge_worst[0]), 'spans': spans,
                'clips': sum(1 for s in spans if s['clip']),
                'short': sum(1 for s in spans if not s['clip']),
                'boundary_ok': edge_worst[0] >= BOUNDARY_M}

    # -- turning room --------------------------------------------------------------------------
    def room(self, centre, reach, hull):
        """Best centreline clearance within REACH metres of CENTRE (8 m lattice), and whether it
        gives a 30 m hull-clear circle."""
        need = need_turn(hull)
        best, where = -1.0, centre
        r = int(reach // 8)
        for dz in range(-r, r + 1):
            for dx in range(-r, r + 1):
                p = (centre[0] + dx * 8, centre[1] + dz * 8)
                if math.hypot(dx, dz) * 8 > reach:
                    continue
                c = self.clear(p)
                if c > best:
                    best, where = c, p
                    if best >= need:
                        return True, best, where
        return best >= need, best, where

    def bends(self, points, hull):
        """Chord turns over BEND_DEG on the path and those lacking turning room."""
        pts = resample(points, 16.0)
        step = int(BEND_CHORD_M // 16)
        pts = pts[::step] + ([pts[-1]] if (len(pts) - 1) % step else [])
        sharp, bad = 0, []
        for a, b, c in zip(pts, pts[1:], pts[2:]):
            h0 = math.atan2(b[1] - a[1], b[0] - a[0])
            h1 = math.atan2(c[1] - b[1], c[0] - b[0])
            if abs((math.degrees(h1 - h0) + 180) % 360 - 180) > BEND_DEG:
                sharp += 1
                ok, best, where = self.room(b, BEND_ROOM_M, hull)
                if not ok:
                    bad.append({'at': [round(b[0]), round(b[1])], 'best_clear_m': round(best, 1)})
        return sharp, bad

    # -- repair --------------------------------------------------------------------------------
    def reroute(self, points, hull):
        """A* at the hull's clearance between anchors along the coarse corridor; None if any
        piece has no route."""
        need = need_clear(hull)
        anchors, run = [points[0]], 0.0
        for p, q in zip(points, points[1:]):
            run += math.dist(p, q)
            if run >= ANCHOR_M:
                anchors.append(q)
                run = 0.0
        if math.dist(anchors[-1], points[-1]) > 1.0:
            anchors.append(points[-1])
        path = [points[0]]
        pieces = list(zip(anchors, anchors[1:]))
        for n, (a, b) in enumerate(pieces):
            # only the true route ends have a harbour apron; interior anchors need full clearance
            try:
                cells = self.router.astar(a, b, thr=need, relax_start=APRON_M if n == 0 else 0.0,
                                          relax_goal=APRON_M if n == len(pieces) - 1 else 0.0)
            except RuntimeError:
                return None
            path += self.router.simplify(cells, need)[1 if n else 0:]
        return path + [points[-1]]


# ---------------------------------------------------------------------------------------------
# Coarse legs -> exact verdicts
# ---------------------------------------------------------------------------------------------
class Frame:
    """Crop-relative metres of the coarse pass (east, south) to simulation X/Z of the bake."""

    def __init__(self, manifest):
        self.turns = manifest['atlas']['quarter_turns_clockwise']
        x0, z0, x1, z1 = manifest['bounds_simulation_xz']
        self.size, self.x1, self.z1 = x1 - x0, x1, z1

    def sim(self, p):
        x, y = p
        for _ in range(self.turns):
            x, y = self.size - y, x
        return (self.x1 - x, self.z1 - y)


def judge(ex, frame, leg, launch_sim):
    """Exact verdict of one coarse leg record."""
    hull = leg['hull_m']
    rec = {'kind': leg['kind'], 'role': leg['role'], 'hull_m': hull, 'coarse_ok': leg['ok'],
           'coarse_reason': leg.get('reason')}
    site = frame.sim((leg['site']['x_m'], leg['site']['y_m'])) if leg.get('site') else None
    rec['site'] = [round(site[0]), round(site[1])] if site else None
    path = [frame.sim(p) for p in leg['route_m']] if leg.get('route_m') else None
    if path and leg['kind'] != 'ground' and ex.moved != path[0]:      # the ground leg starts at its harbour
        path = [ex.moved] + path
    direct = None
    if leg['ok'] and path:
        rec['coarse_path'] = ex.sweep(path, hull)
        direct = rec['coarse_path']
    clean = direct is not None and not direct['spans'] and direct['boundary_ok']
    final = path if clean else None
    if not clean and site is not None and leg['kind'] != 'trip':
        # no usable coarse path (it failed, or it does not hold on the final mesh): re-route
        goal = frame.sim((leg['ground']['x_m'], leg['ground']['y_m'])) if leg['kind'] == 'ground' \
            else site
        found = ex.reroute(path, hull) if path else ex.reroute([ex.moved, goal], hull)
        rec['repair'] = 'none'
        if found:
            sweep = ex.sweep(found, hull)
            rec['repair_path'] = sweep
            if not sweep['spans'] and sweep['boundary_ok']:
                rec['repair'] = 'ok'
                final = found
    elif not clean and leg['kind'] == 'trip' and path:
        found = ex.reroute(path, hull)
        rec['repair'] = 'none'
        if found:
            sweep = ex.sweep(found, hull)
            rec['repair_path'] = sweep
            if not sweep['spans'] and sweep['boundary_ok']:
                rec['repair'] = 'ok'
                final = found
    # turning room at the site front (boathouse groups need an approach only) and at bends
    rec['turning_room'] = None
    if site is not None and leg['role'] != 'boathouse':
        ok, best, where = ex.room(site, ROOM_REACH_M, hull)
        rec['turning_room'] = {'ok': ok, 'best_clear_m': round(best, 1), 'need_clear_m': need_turn(hull),
                               'at': [round(where[0]), round(where[1])]}
    rec['bends'] = None
    if final:
        sharp, bad = ex.bends(final, hull)
        rec['bends'] = {'sharp': sharp, 'without_room': bad}
    reach = final is not None
    turn = rec['turning_room'] is None or rec['turning_room']['ok']
    bends = rec['bends'] is None or not rec['bends']['without_room']
    rec['exact_ok'] = bool(reach and turn and bends)
    if not reach:
        rec['exact_reason'] = 'no_exact_route' if leg['kind'] != 'trip' else 'no_exact_trip'
    elif not turn:
        rec['exact_reason'] = 'no_turning_room'
    elif not bends:
        rec['exact_reason'] = 'sharp_bend'
    rec['category'] = category(leg['ok'], rec)
    return rec


def category(coarse_ok, rec):
    exact = rec['exact_ok']
    if coarse_ok and exact:
        return 'repaired' if rec.get('repair') == 'ok' else 'agree_pass'
    if not coarse_ok and not exact:
        return 'agree_fail'
    return 'coarse_pass_exact_fail' if coarse_ok else 'coarse_fail_exact_pass'


def check_bake(bake_dir, coarse_path, seed=None):
    """Exact verdicts for every coarse leg of the bake's accepted candidate."""
    bake_dir = Path(bake_dir)
    manifest = json.loads((bake_dir / 'manifest.json').read_text())
    t0 = time.perf_counter()
    world = BakedWorld.from_header(bake_dir / 'water.h', manifest['bounds_simulation_xz'])
    seed = seed if seed is not None else manifest['atlas']['seed']
    doc = json.loads(Path(coarse_path).read_text())
    entry = next(d for d in doc['per_seed'] if d['seed'] == seed)
    index = manifest['atlas']['candidate']
    attempt = next(a for a in entry['attempts'] if a['index'] == index)
    nav = attempt['nav']
    frame = Frame(manifest)
    launch = frame.sim((nav['launch']['x_m'], nav['launch']['y_m']))
    ex = Exact(world, launch)
    ex.launch_front, ex.moved = ex.settle_launch()
    t_load = time.perf_counter() - t0
    legs = [judge(ex, frame, leg, launch) for leg in nav['legs']]
    counts = {}
    for l in legs:
        counts[l['category']] = counts.get(l['category'], 0) + 1
    return {'seed': seed, 'candidate': index, 'launch': [round(launch[0]), round(launch[1])],
            'launch_front': ex.launch_front,
            'water_triangles': world.water_count, 'counts': counts, 'legs': legs,
            'seconds': {'load': round(t_load, 1), 'legs': round(time.perf_counter() - t0 - t_load, 1)}}


def report(doc):
    lines = ['seed %d candidate %d launch %s: %d legs, %s  (load %.1f s, legs %.1f s)' % (
        doc['seed'], doc['candidate'], doc['launch'], len(doc['legs']),
        ', '.join('%s %d' % kv for kv in sorted(doc['counts'].items())),
        doc['seconds']['load'], doc['seconds']['legs'])]
    for l in doc['legs']:
        if l['category'] == 'agree_pass':
            continue
        cp = l.get('coarse_path') or {}
        tr = l.get('turning_room') or {}
        lines.append('  %-9s %-9s hull %2d site %-14s coarse %-4s %-17s exact %-4s %-22s min %s at %s%s%s' % (
            l['kind'], l['role'], l['hull_m'], l['site'], 'ok' if l['coarse_ok'] else 'FAIL',
            l['coarse_reason'] or '', 'ok' if l['exact_ok'] else 'FAIL', l.get('exact_reason', l['category']),
            cp.get('min_clear_m', '-'), cp.get('min_at', '-'),
            (' clips %d short %d' % (cp['clips'], cp['short'])) if cp else '',
            (' turn %s/%s' % (tr['best_clear_m'], tr['need_clear_m'])) if tr else ''))
    return '\n'.join(lines)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--bake', required=True, help='bake directory (water.h, manifest.json)')
    ap.add_argument('--coarse', required=True, help='navigation-summary.json from --routes')
    ap.add_argument('--seed', type=int, help='seed (default: the manifest atlas seed)')
    ap.add_argument('--out', help='write the JSON report here')
    args = ap.parse_args(argv)
    doc = check_bake(args.bake, args.coarse, args.seed)
    print(report(doc))
    if args.out:
        Path(args.out).write_text(json.dumps(doc, indent=1, sort_keys=True) + '\n')
    return 0


if __name__ == '__main__':
    sys.exit(main())
