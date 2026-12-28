#!/usr/bin/env python3
"""G2a coarse navigation over the coast atlas (docs/PROCEDURAL_WORLD_PLAN.md, step G2).

For each accepted atlas candidate this chooses a launch and destinations from the provisional
role sites, routes them on the hull-clear lattice (16 m cells, atlas distance field) and checks
turning room, bends and the journey proof along actual routes. Attempts are scored and bounded;
every failing leg gets a machine-readable repair reason. src/worldgen/coast_routes.c does the work, and
coast_place.c the turn and the spawn of a bake; this module calls them and writes the reports.

    python3 tools/coast_navigation.py --seeds 1-100 --out build/coast_navigation
    python3 tools/coast_navigation.py --seeds 5 --overlay 5 --out build/coast_navigation

Legs (launch to each destination): ferry (other villages, 10 m hull), fishing (harbours, 10 m),
ground (best harbour to open water in the outer ring, 10 m), leisure (marinas and boathouse
groups, 6 m) and the passage trip (launch through the journey's through-passages in order, 6 m).
"""
import argparse
import ctypes
import functools
import json
import math
import sys
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import coast_atlas as atlas
from coast_atlas import BYTES, FLAG, I32, INTS, NUMBER
from worldgen import bind

G0 = atlas.G0
# The numbers of src/worldgen/coast_routes.c, for the reports.
NAV = {
    'snap_cells': 5,            # a site approach may snap this far to hull-clear water
    'room_search_m': 160,       # turning circle must sit within this reach of the site approach
    'bend_deg': 70,             # a chord turn sharper than this needs turning room
    'bend_chord_cells': 4,      # chord length (64 m) used to ignore lattice staircases
    'bend_room_cells': 3,       # turning room is searched this far around a sharp bend
    'ground_clear_m': 200,      # open-water fishing ground: hull-clear depth
    'ground_min_m': 1000,       # ... straight distance from its harbour
    'ground_ring_m': 1500,      # ... and within this distance of the crop edge (outer islands)
    'trip_max_m': 14000,        # the passage trip stays inside the G0 trip scale
    'launch_tries': 3,
    'detour_flag': 3.0,         # information only: legs this circuitous are listed
    'min_reached': {'village': G0['village_count'][0], 'marina': G0['marina_count'][0],
                    'fishing': G0['fishing_count'][0], 'boathouse': G0['boathouse_min']},
}
ROLES = atlas.ROLES

KINDS = ('ferry', 'leisure', 'fishing', 'ground', 'trip')
FAULTS = (None, 'pinch', 'pinch', 'pond', 'boundary_shortcut', 'boundary_shortcut', 'no_turning_room',
          'sharp_bend', 'no_fishing_ground', 'no_reachable_fishing_harbour', 'passages_unreached',
          'one_island_bypass', 'trip_too_long')
(SITE_SHUT, PINCH, POND, OUTSIDE_CROP, BOUNDARY_STRIP, NO_TURNING_ROOM, SHARP_BEND, NO_GROUND, NO_HARBOUR,
 PASSAGES_UNREACHED, ONE_ISLAND, TOO_LONG) = range(1, len(FAULTS))


class CLeg(ctypes.Structure):
    _fields_ = [(k, I32) for k in ('kind', 'fault', 'role', 'hull_m', 'site', 'start', 'goal', 'at', 'clear_m',
                                   'length_m', 'sharp_bends', 'first', 'count', 'passages', 'reached',
                                   'islands')] + [('detour', NUMBER), ('turning_room', FLAG)]


class CRoutes(ctypes.Structure):
    _fields_ = [('legs', ctypes.POINTER(CLeg)), ('cells', INTS), ('trip_passages', INTS)] + [
        (k, I32) for k in ('leg_count', 'cell_count', 'launch', 'launch_role', 'tried')] + [
        ('reached', I32 * 4), ('score', I32), ('median_detour', NUMBER), ('ok', FLAG)]


class CPlace(ctypes.Structure):
    _fields_ = [('grid', atlas.CGrid)] + [
        (k, I32) for k in ('side', 'cells', 'turns', 'spawn', 'role', 'site', 'run')] + [
        ('height', INTS), ('clear_m', INTS), ('reachable', BYTES), ('reachable_count', I32),
        ('roles', atlas.CSites * 4)]


@functools.cache
def library():
    coast, sites = ctypes.POINTER(atlas.Coast), ctypes.POINTER(atlas.CSites)
    routes, turned = ctypes.POINTER(CRoutes), ctypes.POINTER(CPlace)
    return bind((('coast_place', I32, [coast, turned]), ('coast_place_free', None, [turned]),
                 ('coast_routes', I32, [coast, sites, I32, I32, routes]),
                 ('coast_routes_free', None, [routes])))


def need_clear(hull):
    """Centreline distance to shore a hull of this radius needs (hull plus shore clearance)."""
    return hull + G0['shore_clearance_m']


def need_turn(hull):
    return G0['turn_radius_m'] + need_clear(hull)


def metres(grid, cell):
    """Crop-relative metres (east, south) of a lattice cell."""
    return ((cell % grid.S - grid.c0) * grid.cell, (cell // grid.S - grid.c0) * grid.cell)


def located(grid, cell):
    x, y = metres(grid, cell)
    return {'cell': [cell % grid.S, cell // grid.S], 'x_m': x, 'y_m': y}


def turned_cell(grid, cell, turns):
    """Where CELL is after TURNS clockwise quarter turns, as `place` turns a coast."""
    x, y = cell % grid.S, cell // grid.S
    for _ in range(turns):
        x, y = grid.S - 1 - y, x
    return y * grid.S + x


def straight_m(grid, a, b):
    return math.hypot(a % grid.S - b % grid.S, a // grid.S - b // grid.S) * grid.cell


def place(grid, res):
    """The accepted coast RES turned so that the boat starts with open water ahead, or None: `turns`
    clockwise quarter turns, the `spawn` cell and the `role` it belongs to, the clear `run` in cells, and
    the turned `elev`, `dm` and `sites` with the set of `reachable` cells."""
    coast, p = atlas.packed(grid, res['arrays'], res['elev']), CPlace()
    atlas.checked(library().coast_place(coast, p))
    try:
        if p.spawn < 0:
            return None
        joined = ctypes.string_at(p.reachable, p.cells)
        return {'turns': p.turns, 'role': ROLES[p.role], 'spawn': p.spawn, 'run': p.run,
                'elev': p.height[:p.cells], 'dm': p.clear_m[:p.cells], 'sites': atlas.site_lists(p.roles),
                'reachable': {i for i, v in enumerate(joined) if v}}
    finally:
        library().coast_place_free(p)


def leg_report(grid, leg, routes, passages, options):
    """One native leg as a JSON record; `_path` holds its cells."""
    fault, kind, hull = leg.fault, KINDS[leg.kind], leg.hull_m
    rec = {'kind': kind, 'role': 'journey' if leg.role < 0 else ROLES[leg.role], 'hull_m': hull,
           'site': None if leg.site < 0 else located(grid, leg.site), 'ok': not fault}
    if kind == 'trip':
        through = [passages[n] for n in routes.trip_passages[:leg.passages]]
        rec['passages'] = [p['id'] for p in through]
    if leg.count:
        rec.update(length_m=leg.length_m, sharp_bends=leg.sharp_bends,
                   _path=routes.cells[leg.first:leg.first + leg.count])
        if kind == 'trip':
            rec['islands'] = sorted({b for p in through for b in p['banks']})
        else:
            straight = straight_m(grid, leg.start, leg.goal)
            rec.update(straight_m=int(straight), detour=leg.detour)
            if kind == 'ground':
                rec['ground'] = located(grid, leg.goal)
            else:
                rec.update(straight_m=int(max(straight, grid.cell)), turning_room=leg.turning_room)
    if not fault:
        return rec
    rec['reason'] = FAULTS[fault]
    if leg.at >= 0 and fault != TOO_LONG:
        rec['at'] = located(grid, leg.at)
    if fault == SITE_SHUT:
        rec['detail'] = 'site front'
    if fault == PINCH or (fault == SITE_SHUT and kind != 'ground'):
        rec.update(width_m=2 * leg.clear_m, need_width_m=2 * need_clear(hull))
    elif fault == OUTSIDE_CROP:
        rec['via'] = 'outside_crop'
    elif fault == BOUNDARY_STRIP:
        inset = grid.cells(options.get('boundary_clear_m', G0['boundary_clear_m']))
        rec.update(via='boundary_strip', need_inset_m=inset * grid.cell)
    elif fault in (NO_TURNING_ROOM, SHARP_BEND):
        rec.update(best_clear_m=leg.clear_m, need_clear_m=need_turn(hull))
    elif fault == PASSAGES_UNREACHED:
        rec.update(reached=leg.reached, need=G0['journey_min_passages'])
    elif fault == ONE_ISLAND:
        rec.update(islands=leg.islands, need=G0['journey_min_islands'])
    elif fault == TOO_LONG:
        rec['need_m'] = NAV['trip_max_m']
    return rec


def navigate(grid, arrays, sites=None, launch=None, options=None, tries=None):
    """Coarse navigation for one analysed field. `launch` is an approach cell (atlas launch by
    default); several launch candidates are tried and the best score is kept."""
    options = options or {}
    sites = arrays['sites'] if sites is None else sites
    coast, routes = atlas.packed(grid, arrays), CRoutes()
    atlas.checked(library().coast_routes(coast, atlas.site_table(sites), -1 if launch is None else launch,
                                         tries or NAV['launch_tries'], routes))
    try:
        if not routes.leg_count:
            return {'ok': False, 'score': 0, 'launch': None, 'reasons': ['launch: no village or marina'],
                    'legs': [], 'tried': 0}, None
        legs = [leg_report(grid, leg, routes, arrays['passages'], options)
                for leg in routes.legs[:routes.leg_count]]
        reached = dict(zip(ROLES, routes.reached))
        role = 'point' if routes.launch_role < 0 else ROLES[routes.launch_role]
        rep = {'ok': routes.ok, 'score': routes.score, 'launch': dict(role=role, **located(grid, routes.launch)),
               'reached': reached, 'sites': {r: len(sites.get(r, [])) for r in ROLES},
               'median_detour': routes.median_detour or 0, 'tried': routes.tried}
    finally:
        library().coast_routes_free(routes)
    ground, trip = legs[-2:]
    reasons = [] if trip['ok'] else ['journey: ' + trip['reason']]
    reasons += ['reach: %s %d of %d (need %d)' % (r, reached[r], rep['sites'][r], need)
                for r, need in NAV['min_reached'].items() if reached[r] < need]
    reasons += [] if ground['ok'] else ['ground: ' + ground['reason']]
    out = [{k: v for k, v in leg.items() if k != '_path'} for leg in legs]
    if options.get('routes'):
        # G2b: keep each routed leg as crop-relative metres (east, south) so the exact checks can
        # sweep the very path the coarse pass accepted.
        for rec, leg in zip(out, legs):
            if '_path' in leg:
                rec['route_m'] = [list(metres(grid, c)) for c in leg['_path']]
    return dict(rep, reasons=reasons, legs=out), {'legs': legs}


# ---------------------------------------------------------------------------------------------
# Seed loop, overlays and reports
# ---------------------------------------------------------------------------------------------
LEG_COLOUR = {'ferry': 22, 'fishing': 18, 'ground': 18, 'leisure': 17, 'trip': 15}


def overlay(grid, res, drawn, label, scale=2):
    cv = atlas.render_map(grid, res, scale, label)
    for l in drawn['legs']:
        colour = LEG_COLOUR[l['kind']] if l['ok'] else 23
        for c in l.get('_path', [])[::2]:
            x, y = metres(grid, c)
            cv.rect(x // grid.cell * scale, y // grid.cell * scale, scale, scale, colour)
        if not l['ok'] and l.get('at'):
            cx, cy = l['at']['cell']
            x, y = (cx - grid.c0) * scale, (cy - grid.c0) * scale
            cv.rect(x - 4, y - 4, 9, 9, 23)
            cv.rect(x - 2, y - 2, 5, 5, 20)
    return cv


def run_seed(args):
    seed, cell_m, retries, best_of, out_dir, want_overlay, routes = args
    attempts, passing = [], []
    t0 = time.perf_counter()
    drawn = None
    for index in range(retries + 1):
        t1 = time.perf_counter()
        attempt, res, grid = atlas.run_candidate(seed, index, cell_m)
        rec = {'index': index, 'atlas_ok': attempt['accepted'], 'atlas_reasons': attempt['reasons'],
               'controls': attempt['controls']}
        if attempt['accepted']:
            nav_rep, d = navigate(grid, res['arrays'], options={'routes': True} if routes else None)
            rec['nav'] = nav_rep
            rec['accepted'] = nav_rep['ok']
            if nav_rep['ok']:
                passing.append((nav_rep['score'], -index, index))
                if want_overlay and (drawn is None or nav_rep['score'] > drawn[0]):
                    drawn = (nav_rep['score'], index, overlay(grid, res, d, 'S%d A%d NAV' % (seed, index)))
        else:
            rec['nav'] = None
            rec['accepted'] = False
        if not rec['accepted'] and want_overlay and drawn is None and attempt['accepted']:
            drawn = (-1, index, overlay(grid, res, d, 'S%d A%d NAV FAIL' % (seed, index)))
        rec['seconds'] = round(time.perf_counter() - t1, 2)
        attempts.append(rec)
        if len(passing) >= best_of:
            break
    chosen = max(passing)[2] if passing else None
    if want_overlay and drawn is not None:
        (Path(out_dir) / 'overlays').mkdir(parents=True, exist_ok=True)
        (Path(out_dir) / 'overlays' / ('nav-%03d.png' % seed)).write_bytes(drawn[2].png())
    doc = {'seed': seed, 'accepted_candidate': chosen, 'attempts': attempts}
    return doc, round(time.perf_counter() - t0, 2)


def histogram(docs):
    """Failure reasons of all rejected attempts (atlas reasons by gate, nav reasons by kind)."""
    hist = {}
    for d in docs:
        for a in d['attempts']:
            if a['accepted']:
                continue
            if not a['atlas_ok']:
                keys = ['atlas ' + r.split(':')[0] for r in a['atlas_reasons']]
            else:
                keys = ['nav ' + r.split(' (')[0] for r in a['nav']['reasons']]
                for l in a['nav']['legs']:
                    if not l['ok'] and l.get('reason'):
                        keys.append('leg %s %s' % (l['kind'], l['reason']))
            for k in keys:
                hist[k] = hist.get(k, 0) + 1
    return dict(sorted(hist.items(), key=lambda kv: (-kv[1], kv[0])))


def set_summary(name, docs):
    n = len(docs)
    acc = sum(1 for d in docs if d['accepted_candidate'] is not None)
    first_atlas = sum(1 for d in docs if d['attempts'][0]['atlas_ok'])
    first_all = sum(1 for d in docs if d['attempts'][0]['accepted'])
    return {'set': name, 'seeds': [d['seed'] for d in docs], 'count': n, 'accepted': acc,
            'first_attempt_atlas': first_atlas, 'first_attempt_navigation': first_all,
            'attempts_total': sum(len(d['attempts']) for d in docs),
            'attempts_atlas_ok': sum(1 for d in docs for a in d['attempts'] if a['atlas_ok']),
            'attempts_nav_ok': sum(1 for d in docs for a in d['attempts'] if a['accepted']),
            'reason_histogram': histogram(docs)}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--seeds', help='comma list/ranges (default 1-100 and the held-out set)')
    ap.add_argument('--out', default='build/coast_navigation')
    ap.add_argument('--cell', type=int, default=atlas.DERIVED['cell_m'])
    ap.add_argument('--retries', type=int, default=atlas.DERIVED['retry_limit'])
    ap.add_argument('--best-of', type=int, default=1,
                    help='score this many passing attempts and keep the best (default: first)')
    ap.add_argument('--overlay', help='seeds that also get an overhead route overlay PNG')
    ap.add_argument('--routes', action='store_true',
                    help='keep every routed leg as crop-relative metres (G2b exact checks)')
    ap.add_argument('--jobs', type=int, default=0)
    args = ap.parse_args(argv)
    if args.jobs <= 0:
        import os
        args.jobs = max(1, min(8, os.cpu_count() or 1))
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    overlays = set(atlas.parse_seeds(args.overlay)) if args.overlay else set()
    sets = [('custom', atlas.parse_seeds(args.seeds))] if args.seeds else \
        [('seeds-1-100', list(range(1, 101))), ('heldout', list(atlas.HELDOUT_SEEDS))]
    summaries, timings, per_seed = [], {}, {}
    t0 = time.perf_counter()
    for name, seeds in sets:
        work = [(s, args.cell, args.retries, args.best_of, str(out), s in overlays, args.routes)
                for s in seeds]
        if args.jobs > 1:
            with ProcessPoolExecutor(max_workers=args.jobs) as pool:
                results = list(pool.map(run_seed, work))
        else:
            results = [run_seed(w) for w in work]
        docs = [r[0] for r in results]
        for d, (_, secs) in zip(docs, results):
            timings[str(d['seed'])] = secs
            per_seed[str(d['seed'])] = d
        summaries.append(set_summary(name, docs))
    wall = round(time.perf_counter() - t0, 1)
    discovery = [per_seed[str(s)] for s in atlas.DISCOVERY_SEEDS if str(s) in per_seed]
    if discovery:
        summaries.append(set_summary('discovery 1-16', discovery))
    doc = {'recipe': atlas.RECIPE, 'navigation': NAV, 'sets': summaries,
           'per_seed': [per_seed[k] for k in sorted(per_seed, key=int)]}
    (out / 'navigation-summary.json').write_text(json.dumps(doc, indent=1, sort_keys=True) + '\n')
    (out / 'navigation-timings.json').write_text(json.dumps(
        {'wall_seconds': wall, 'per_seed_seconds': timings}, indent=1, sort_keys=True) + '\n')
    for s in summaries:
        print('%s: %d seeds, accepted %d, first attempt atlas %d / navigation %d, attempts %d '
              '(atlas ok %d, nav ok %d)' % (s['set'], s['count'], s['accepted'],
                                           s['first_attempt_atlas'], s['first_attempt_navigation'],
                                           s['attempts_total'], s['attempts_atlas_ok'],
                                           s['attempts_nav_ok']))
        for k, v in list(s['reason_histogram'].items())[:12]:
            print('    %4d  %s' % (v, k))
    print('wall %.1f s' % wall)
    return 0


if __name__ == '__main__':
    sys.exit(main())
