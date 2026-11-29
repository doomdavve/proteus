#!/usr/bin/env python3
"""G2a coarse navigation over the coast atlas (docs/PROCEDURAL_WORLD_PLAN.md, step G2).

For each accepted atlas candidate this chooses a launch and destinations from the provisional
role sites, routes them on the hull-clear lattice (16 m cells, atlas distance field) and checks
turning room, bends and the journey proof along actual routes. Attempts are scored and bounded;
every failing leg gets a machine-readable repair reason. Standard library only, integer costs
and canonical ordering, so the results are repeatable. The atlas generator (coast_atlas.py) is
not changed: this module only reads its analysis, so the shipped and pilot bakes are unaffected.

    python3 tools/coast_navigation.py --seeds 1-100 --out build/coast_navigation
    python3 tools/coast_navigation.py --seeds 5 --overlay 5 --out build/coast_navigation

Legs (launch to each destination): ferry (other villages, 10 m hull), fishing (harbours, 10 m),
ground (best harbour to open water in the outer ring, 10 m), leisure (marinas and boathouse
groups, 6 m) and the passage trip (launch through the journey's through-passages in order, 6 m).
"""
import argparse
import heapq
import json
import math
import sys
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import coast_atlas as atlas

G0 = atlas.G0
INF = 1 << 60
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
ROLES = ('village', 'marina', 'fishing', 'boathouse')
HULL = {'ferry': 10, 'fishing': 10, 'ground': 10, 'leisure': 6, 'trip': 6}


def need_clear(hull):
    """Centreline distance to shore a hull of this radius needs (hull plus shore clearance)."""
    return hull + G0['shore_clearance_m']


def need_turn(hull):
    return G0['turn_radius_m'] + need_clear(hull)


class Nav:
    def __init__(self, grid, arrays, sites=None, launch=None, options=None):
        self.grid = grid
        self.a = arrays
        self.sites = sites if sites is not None else arrays['sites']
        self.dm = arrays['dm']
        self.cls = arrays['cls']
        self.opts = options or {}
        self.mask = {6: arrays['pass6'], 10: arrays['pass10']}
        self.launch = launch
        S = grid.S
        self.nb = ((1, 10), (-1, 10), (S, 10), (-S, 10), (S + 1, 14), (S - 1, 14), (1 - S, 14),
                   (-S - 1, 14))
        self.runs = {}
        self.widest = None
        self.diag_cache = {}

    # -- geometry ------------------------------------------------------------------------
    def m(self, cell):
        """Crop-relative metres (east, south) of a lattice cell."""
        g = self.grid
        return ((cell % g.S - g.c0) * g.cell, (cell // g.S - g.c0) * g.cell)

    def at(self, cell):
        x, y = self.m(cell)
        return {'cell': [cell % self.grid.S, cell // self.grid.S], 'x_m': x, 'y_m': y}

    def straight_m(self, a, b):
        g = self.grid
        return math.hypot(a % g.S - b % g.S, a // g.S - b // g.S) * g.cell

    def snap(self, cell, hull):
        """Nearest hull-clear cell within snap_cells (ring order, then index), else None."""
        mask, S = self.mask[hull], self.grid.S
        if mask[cell]:
            return cell
        for r in range(1, NAV['snap_cells'] + 1):
            best = None
            for dy in range(-r, r + 1):
                for dx in range(-r, r + 1):
                    if max(abs(dx), abs(dy)) == r:
                        j = cell + dy * S + dx
                        if mask[j] and (best is None or j < best):
                            best = j
            if best is not None:
                return best
        return None

    # -- search ------------------------------------------------------------------------
    def flood(self, hull, src, stop=None):
        """Dijkstra over the hull-clear mask from `src`; returns (dist, parent). Costs are
        integers that prefer mid-channel water. `stop(cell)` ends the search early."""
        mask, dm, nb = self.mask[hull], self.dm, self.nb
        dist = {src: 0}
        par = {src: -1}
        heap = [(0, src)]
        done = set()
        while heap:
            dd, j = heapq.heappop(heap)
            if j in done:
                continue
            done.add(j)
            if stop is not None and stop(j):
                break
            for o, w in nb:
                k = j + o
                if mask[k] and k not in done:
                    d = dm[k]
                    nd = dd + w * (16 + 3200 // (d if d > 16 else 16))
                    if nd < dist.get(k, INF):
                        dist[k] = nd
                        par[k] = j
                        heapq.heappush(heap, (nd, k))
        return dist, par, done

    def run(self, hull, src):
        key = (hull, src)
        if key not in self.runs:
            targets = self.targets(hull)
            left = set(targets)
            left.discard(src)

            def stop(j):
                left.discard(j)
                return not left
            self.runs[key] = self.flood(hull, src, stop)
        return self.runs[key]

    def targets(self, hull):
        out = set()
        for role in ROLES:
            for s in self.sites.get(role, []):
                c = self.snap(s['approach'], hull)
                if c is not None:
                    out.add(c)
        return out

    @staticmethod
    def walk(par, cell):
        path = []
        while cell != -1:
            path.append(cell)
            cell = par[cell]
        path.reverse()
        return path

    def length_m(self, path):
        S = self.grid.S
        steps = 0
        for a, b in zip(path, path[1:]):
            steps += 10 if abs(a - b) in (1, S) else 14
        return steps * self.grid.cell // 10

    # -- checks ----------------------------------------------------------------------------
    def turn_room(self, cell, hull, dist, reach_m=None):
        """Is there a hull-clear circle of radius >= 30 m near `cell` on reachable water?
        Returns (ok, best centreline clearance seen, cell of the best room)."""
        S, dm = self.grid.S, self.dm
        r = (reach_m or NAV['room_search_m']) // self.grid.cell
        need = need_turn(hull)
        best, where = -1, cell
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                j = cell + dy * S + dx
                if j in dist and dm[j] > best:
                    best, where = dm[j], j
        return best >= need, best, where

    def bends(self, path, hull):
        """Sharp chord turns on a path without turning room; returns the failing cells."""
        step = NAV['bend_chord_cells']
        pts = path[::step]
        if pts[-1] != path[-1]:
            pts.append(path[-1])
        S, dm = self.grid.S, self.dm
        need = need_turn(hull)
        room = NAV['bend_room_cells']
        sharp = 0
        bad = []
        for a, b, c in zip(pts, pts[1:], pts[2:]):
            h0 = math.atan2(b // S - a // S, b % S - a % S)
            h1 = math.atan2(c // S - b // S, c % S - b % S)
            turn = abs((math.degrees(h1 - h0) + 180) % 360 - 180)
            if turn > NAV['bend_deg']:
                sharp += 1
                best = max(dm[b + dy * S + dx] for dy in range(-room, room + 1)
                           for dx in range(-room, room + 1))
                if best < need:
                    bad.append((b, best))
        return sharp, bad

    # -- diagnosis of unreachable destinations ----------------------------------------------
    def widest_from(self, src, inset_cells):
        """Widest-path (maximin hull clearance) search over crop water from `src`."""
        key = (src, inset_cells)
        if key in self.diag_cache:
            return self.diag_cache[key]
        g, dm, cls = self.grid, self.dm, self.cls
        S = g.S
        lo, hi = g.c0 + inset_cells, g.c1 - inset_cells
        best = {src: dm[src]}
        par = {src: -1}
        heap = [(-dm[src], src)]
        done = set()
        while heap:
            nd, j = heapq.heappop(heap)
            if j in done:
                continue
            done.add(j)
            for o, _ in self.nb:
                k = j + o
                if cls[k] == 0 and lo <= k % S < hi and lo <= k // S < hi and k not in done:
                    v = min(-nd, dm[k])
                    if v > best.get(k, -1):
                        best[k] = v
                        par[k] = j
                        heapq.heappush(heap, (-v, k))
        self.diag_cache[key] = (best, par)
        return best, par

    def diagnose(self, src, dst, hull):
        """Why `dst` cannot be reached from `src` for this hull: boundary shortcut, pinch or
        enclosed water (pond). Includes the width and the place of the narrowest point."""
        g = self.grid
        need = need_clear(hull)
        inset = g.cells(self.opts.get('boundary_clear_m', G0['boundary_clear_m']))
        full, fpar = self.widest_from(src, 0)
        if dst not in full:
            # water that joins the launch's sea only outside the crop (or not at all)
            outer, _ = self.widest_from(src, -g.Hc)
            if dst in outer and outer[dst] >= need:
                return {'reason': 'boundary_shortcut', 'via': 'outside_crop', 'at': self.at(dst)}
            return {'reason': 'pond', 'at': self.at(dst)}
        if full[dst] >= need:
            return {'reason': 'boundary_shortcut', 'via': 'boundary_strip', 'at': self.at(dst),
                    'need_inset_m': inset * g.cell}
        # narrowest point of the widest path: the first cell where it falls to the bottleneck
        path = self.walk(fpar, dst)
        low = min(path, key=lambda c: (self.dm[c], c))
        return {'reason': 'pinch', 'width_m': 2 * self.dm[low], 'need_width_m': 2 * need,
                'at': self.at(low)}

    # -- legs ----------------------------------------------------------------------------------
    def leg(self, kind, role, site, src, hull, extra=None):
        """Route launch cell `src` to the approach of `site` for this hull; returns a record."""
        rec = {'kind': kind, 'role': role, 'hull_m': hull, 'site': self.at(site['approach'])
               if site is not None else None}
        goal = self.snap(site['approach'], hull) if site is not None else None
        dist, par, _ = self.run(hull, src)
        if goal is None:
            best = max(self.dm[site['approach'] + dy * self.grid.S + dx]
                       for dy in range(-NAV['snap_cells'], NAV['snap_cells'] + 1)
                       for dx in range(-NAV['snap_cells'], NAV['snap_cells'] + 1))
            rec.update(ok=False, reason='pinch', width_m=2 * best, need_width_m=2 * need_clear(hull),
                       at=self.at(site['approach']), detail='site front')
            return rec
        if goal not in dist:
            rec.update(ok=False, **self.diagnose(src, goal, hull))
            return rec
        path = self.walk(par, goal)
        length = self.length_m(path)
        straight = max(self.straight_m(src, goal), self.grid.cell)
        sharp, bad = self.bends(path, hull)
        rec.update(length_m=length, straight_m=int(straight), detour=round(length / straight, 2),
                   sharp_bends=sharp)
        if role == 'boathouse':
            room = (True, 0, goal)           # boathouse groups need a hull-clear approach only
        else:
            room = self.turn_room(goal, hull, dist)
        rec['turning_room'] = room[0]
        if not room[0]:
            rec.update(ok=False, reason='no_turning_room', best_clear_m=room[1],
                       need_clear_m=need_turn(hull), at=self.at(site['approach']))
        elif bad:
            rec.update(ok=False, reason='sharp_bend', best_clear_m=bad[0][1],
                       need_clear_m=need_turn(hull), at=self.at(bad[0][0]))
        else:
            rec['ok'] = True
        rec['_path'] = path
        return rec

    def ground_leg(self, harbour, src):
        """Best fishing harbour to open water in the outer ring (10 m hull)."""
        g, S = self.grid, self.grid.S
        hull = HULL['ground']
        start = self.snap(harbour['approach'], hull)
        rec = {'kind': 'ground', 'role': 'fishing', 'hull_m': hull, 'site': self.at(harbour['approach'])}
        if start is None:
            rec.update(ok=False, reason='pinch', at=self.at(harbour['approach']), detail='site front')
            return rec
        fetch = self.a['fetch_max']
        exposed = atlas.DERIVED['exposed_fetch_m'] // g.cell
        clear = NAV['ground_clear_m']
        ring = NAV['ground_ring_m'] // g.cell
        lo, hi = g.c0, g.c1
        far = NAV['ground_min_m']

        def ok_ground(j):
            x, y = j % S, j // S
            edge = min(x - lo, hi - 1 - x, y - lo, hi - 1 - y)
            return (self.dm[j] >= clear and fetch[j] >= exposed and 0 <= edge <= ring
                    and self.straight_m(start, j) >= far)
        dist, par, done = self.flood(hull, start, ok_ground)
        goal = next((j for j in sorted(done, key=lambda c: (dist[c], c)) if ok_ground(j)), None)
        if goal is None:
            rec.update(ok=False, reason='no_fishing_ground', at=self.at(start))
            return rec
        path = self.walk(par, goal)
        sharp, bad = self.bends(path, hull)
        length = self.length_m(path)
        rec.update(ok=not bad, length_m=length, straight_m=int(self.straight_m(start, goal)),
                   detour=round(length / max(self.straight_m(start, goal), g.cell), 2),
                   sharp_bends=sharp, ground=self.at(goal), _path=path)
        if bad:
            rec.update(reason='sharp_bend', at=self.at(bad[0][0]), best_clear_m=bad[0][1],
                       need_clear_m=need_turn(hull))
        return rec

    def trip(self, src, passages):
        """Launch through the journey's through-passages in order (6 m hull)."""
        hull = HULL['trip']
        rec = {'kind': 'trip', 'role': 'journey', 'hull_m': hull, 'site': None, 'passages': []}
        dist, par, _ = self.run(hull, src)
        by_comp = [p for p in passages if p['separating']]
        reach = []
        for p in by_comp:
            ends = [p['cells'][0], p['cells'][-1]]
            near = min(ends, key=lambda c: (dist.get(c, INF), c))
            if near in dist:
                reach.append((dist[near], p['id'], p, near))
        reach.sort(key=lambda t: (t[0], t[1]))
        chosen, islands = [], set()
        for item in reach:
            chosen.append(item)
            islands.update(item[2]['banks'])
            if len(chosen) >= G0['journey_min_passages'] and len(islands) >= G0['journey_min_islands']:
                break
        if len(chosen) < G0['journey_min_passages']:
            rec.update(ok=False, reason='passages_unreached', reached=len(reach),
                       need=G0['journey_min_passages'])
            return rec
        if len(islands) < G0['journey_min_islands']:
            rec.update(ok=False, reason='one_island_bypass', islands=len(islands),
                       need=G0['journey_min_islands'])
            return rec
        # chain: launch -> p1 near end -> across p1 -> p2 near end (flood from p1's far end)
        path = []
        cur_par, cur_dist, cur_src = par, dist, src
        for n, (_, _, p, near) in enumerate(chosen):
            if n:
                far_prev = path[-1]
                cur_dist, cur_par, _ = self.flood(hull, far_prev, lambda j, t=p: j in (t['cells'][0], t['cells'][-1]))
                ends = [p['cells'][0], p['cells'][-1]]
                near = min(ends, key=lambda c: (cur_dist.get(c, INF), c))
                if near not in cur_dist:
                    rec.update(ok=False, reason='passages_unreached', reached=n,
                               need=G0['journey_min_passages'])
                    return rec
            leg = self.walk(cur_par, near)
            across = p['cells'] if near == p['cells'][0] else p['cells'][::-1]
            path.extend(leg[1:] if path else leg)
            path.extend(across)
            rec['passages'].append(p['id'])
        length = self.length_m(path)
        sharp, bad = self.bends(path, hull)
        rec.update(length_m=length, sharp_bends=sharp, islands=sorted(islands), _path=path)
        if length > NAV['trip_max_m']:
            rec.update(ok=False, reason='trip_too_long', need_m=NAV['trip_max_m'])
        elif bad:
            rec.update(ok=False, reason='sharp_bend', at=self.at(bad[0][0]), best_clear_m=bad[0][1],
                       need_clear_m=need_turn(hull))
        else:
            rec['ok'] = True
        return rec


def launch_candidates(nav):
    """Atlas launch first, then village and marina approaches (canonical order, deduplicated)."""
    out, seen = [], set()
    first = nav.launch
    if first is not None:
        out.append(('given', first))
        seen.add(first)
    for role in ('village', 'marina'):
        for s in nav.sites.get(role, []):
            c = s['approach']
            if c not in seen:
                seen.add(c)
                out.append((role, c))
    return out[:NAV['launch_tries']]


def navigate_from(nav, role, src, passages):
    """Evaluate every leg from one launch; returns the nav report."""
    legs = []
    sites = nav.sites
    hull = 10
    launch_site = None
    for kind, r, h in (('ferry', 'village', 10), ('leisure', 'marina', 6), ('leisure', 'boathouse', 6)):
        for s in sites.get(r, []):
            if s['approach'] == src:
                launch_site = s
                continue
            legs.append(nav.leg(kind, r, s, nav.snap(src, h) or src, h))
    fishing = sorted(sites.get('fishing', []), key=lambda s: (-s['score'], s['approach']))
    for s in fishing:
        legs.append(nav.leg('fishing', 'fishing', s, nav.snap(src, hull) or src, hull))
    ground = None
    for s in fishing:
        if any(l['kind'] == 'fishing' and l['ok'] and l['site']['cell'] == [s['approach'] % nav.grid.S,
                                                                          s['approach'] // nav.grid.S]
               for l in legs):
            ground = nav.ground_leg(s, nav.snap(src, hull) or src)
            break
    if ground is None:
        ground = {'kind': 'ground', 'role': 'fishing', 'hull_m': hull, 'site': None, 'ok': False,
                  'reason': 'no_reachable_fishing_harbour'}
    legs.append(ground)
    legs.append(nav.trip(nav.snap(src, 6) or src, passages))
    return legs


def summarize_legs(nav, legs, role, src):
    counts = {r: 0 for r in ROLES}
    total = {r: len(nav.sites.get(r, [])) for r in ROLES}
    for l in legs:
        if l['ok'] and l['kind'] in ('ferry', 'fishing', 'leisure'):
            counts[l['role']] += 1
    if role == 'village':
        counts['village'] += 1                 # the launch itself is a village
    elif role == 'marina':
        counts['marina'] += 1
    trip = next(l for l in legs if l['kind'] == 'trip')
    ground = next(l for l in legs if l['kind'] == 'ground')
    need = NAV['min_reached']
    reasons = []
    if not trip['ok']:
        reasons.append('journey: ' + trip['reason'])
    for r in ROLES:
        if counts[r] < need[r]:
            reasons.append('reach: %s %d of %d (need %d)' % (r, counts[r], total[r], need[r]))
    if not ground['ok']:
        reasons.append('ground: ' + ground['reason'])
    detours = sorted(l['detour'] for l in legs if l['ok'] and 'detour' in l)
    median = detours[len(detours) // 2] if detours else 0
    turn_ok = sum(1 for l in legs if l.get('turning_room'))
    ok = not reasons
    frac = sum(min(counts[r], need[r]) / need[r] for r in ROLES) / len(ROLES)
    score = ((1000 if ok else 0) + (500 if trip['ok'] else 0) + (200 if ground['ok'] else 0)
             + int(300 * frac) + max(0, 200 - int(50 * median)) + min(turn_ok, 20))
    return {'ok': ok, 'score': score, 'launch': dict(role=role, **nav.at(src)),
            'reached': counts, 'sites': total, 'median_detour': median, 'reasons': reasons}


def navigate(grid, arrays, sites=None, launch=None, options=None, tries=None):
    """Coarse navigation for one analysed field. `launch` is an approach cell (atlas launch by
    default); several launch candidates are tried and the best score is kept."""
    nav = Nav(grid, arrays, sites, launch, options)
    if launch is None:
        info = arrays['journey'].get('launch')
        if info:
            nav.launch = info['y'] * grid.S + info['x']
    passages = arrays['passages']
    best = None
    cands = launch_candidates(nav)
    if not cands:
        return {'ok': False, 'score': 0, 'launch': None, 'reasons': ['launch: no village or marina'],
                'legs': [], 'tried': 0}, None
    for role, src in cands[:tries or NAV['launch_tries']]:
        if role == 'given':
            role = 'village' if any(s['approach'] == src for s in nav.sites.get('village', [])) else \
                ('marina' if any(s['approach'] == src for s in nav.sites.get('marina', [])) else 'point')
        legs = navigate_from(nav, role, src, passages)
        rep = summarize_legs(nav, legs, role, src)
        if best is None or (rep['score'], -src) > (best[0]['score'], -best[2]):
            best = (rep, legs, src)
        if rep['ok']:
            break
    rep, legs, _ = best
    out = [{k: v for k, v in l.items() if k != '_path'} for l in legs]
    if nav.opts.get('routes'):
        # G2b: keep each routed leg as crop-relative metres (east, south) so the exact checks can
        # sweep the very path the coarse pass accepted.
        for rec, l in zip(out, legs):
            if l.get('_path'):
                rec['route_m'] = [list(nav.m(c)) for c in l['_path']]
    rep = dict(rep, legs=out, tried=len(cands[:tries or NAV['launch_tries']]))
    return rep, {'legs': legs, 'nav': nav}


# ---------------------------------------------------------------------------------------------
# Seed loop, overlays and reports
# ---------------------------------------------------------------------------------------------
LEG_COLOUR = {'ferry': 22, 'fishing': 18, 'ground': 18, 'leisure': 17, 'trip': 15}


def overlay(grid, res, drawn, label, scale=2):
    cv = atlas.render_map(grid, res, scale, label)
    S = grid.S
    nav = drawn['nav']
    for l in drawn['legs']:
        colour = LEG_COLOUR[l['kind']] if l['ok'] else 23
        for c in l.get('_path', [])[::2]:
            x, y = nav.m(c)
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
