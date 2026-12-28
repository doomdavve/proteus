"""Bake a coast_atlas height field as an archipelago world (Skerry Reach).

`python3 tools/generate_archipelago.py --coast-atlas-seed N --output DIR` calls bake() here
(DIR defaults to build/archipelago-pilot). The accepted atlas candidate's elevation field replaces
the fixed island skeleton and is meshed with the existing marching-triangle machinery
(World.terrain), dressed with settlements, berths and wharves, and given generated voyages and gulls
(--geography-only stops after the dressing). Hooks: manifest["atlas"]["sites"] (role sites with
approach points and starts), places.h and life.h. A dressed bake also writes
world.pack, the whole world in one file (tools/world_pack.py, docs/PROCEDURAL_WORLD.md); the other
files do not depend on it. manifest["diagnostics"] (bake_diagnostics.py) holds
the seed, recipe, atlas attempts and their rejection reasons, stage timings, dressing attempts and
drops; it is not an input of any generated file. A bake that fails writes DIR.failure.json and
exits with one line, leaving no partial DIR; a success replaces DIR's bake files with
manifest.json last. All coordinates are simulation X/Z: x = -east, z = north, with
the spawn at (0, 0) and heading 0 looking down -z, as for the shipped bake.
"""
import gc
import hashlib
import itertools
import json
import math
import time
import shutil
import struct
from pathlib import Path
import sys

import coast_atlas as atlas
import coast_navigation as navigation
import map_pack
import generate_archipelago as gen
import archipelago_settlements as settle
import archipelago_voyages as voyages
import archipelago_fleet as fleet
import archipelago_pack
import native_terrain
import range_place
import site_ground
import world_lay
import water_mesh
import world_pack
import world_recipe
import world_ocean
import saltvik
import lofoten_homestead
import bake_diagnostics as diagnostics
from bake_diagnostics import BakeFailure

CELL = atlas.DERIVED['cell_m']        # the atlas lattice; shore refinement subdivides it
CLEAR = atlas.G0['hull_radius_player_m'] + atlas.G0['shore_clearance_m']   # 18 m
# Relief (G1b-2): granite domes and ridges above the atlas heights; the shoreline is untouched.
# terrain_atlas.c holds the same numbers; these go to the manifest. Metres around a role site (and the
# 100 m fade beyond) that keep the atlas's gentle shelf.
RELIEF_KEEP = {'village': 75, 'marina': 70, 'fishing': 80, 'boathouse': 45}
DOME_M, TOP_M, SHOULDER_M = 32.0, 64.0, 8.0
ARRIVAL_M = {'village': 75, 'marina': 70, 'fishing': 70, 'boathouse': 60}
WANTED = {'village': 3, 'marina': 2, 'fishing': 2, 'boathouse': 2}


_ACCEPTED = {}


# Diagnostics of the bake in progress (bake_diagnostics.py). They go to manifest.json and the
# failure record only, never into the generated headers, scenery.bin or any hash.
DIAG = diagnostics.Diagnostics(None, None)
_ATTEMPTS = {}


def accepted(seed):
    """First accepted candidate of the seed, exactly as the atlas run would pick it."""
    if seed in _ACCEPTED:
        if not DIAG.attempts:
            DIAG.attempts = list(_ATTEMPTS[seed])
        return _ACCEPTED[seed]
    with DIAG.stage('atlas'):
        for index in range(atlas.DERIVED['retry_limit'] + 1):
            attempt, res, grid = atlas.run_candidate(seed, index, CELL)
            DIAG.attempt(index, attempt['accepted'], attempt['reasons'])
            if attempt['accepted']:
                _ACCEPTED[seed] = (index, attempt, res, grid)
                _ATTEMPTS[seed] = list(DIAG.attempts)
                return _ACCEPTED[seed]
        why = '; '.join(f"candidate {a['candidate']}: {', '.join(a['reasons']) or 'rejected'}"
                        for a in DIAG.attempts)
        raise BakeFailure(f'coast atlas has no accepted candidate in {len(DIAG.attempts)} '
                          f'attempts ({why})')


class AtlasWorld(gen.World):
    _water_map = None

    def __init__(self, seed, shore_step=CELL, recipe=None):
        self.geography_cache = {}              # what never depends on the docks, worked out once
        self.recipe = recipe                   # immutable world_recipe.Recipe or None
        if shore_step not in (8, 16):
            raise ValueError('shore step is 8 or 16 m')
        gen.World.__init__(self, seed)
        # The fixed skeleton's nodes, islands and routes do not apply to atlas geography.
        self.nodes, self.routes, self.corridors, self.islands, self.places = {}, [], [], [], []
        self.frame = None          # (ox, oz, cos, sin): local frame of the recipe being drawn
        self.step = self.shore_step = shore_step
        self.water_step = 2 * CELL
        for name, value in self.once('place', self.place).items():
            setattr(self, name, value)

    def once(self, key, make):
        """MAKE() for the first caller, kept for the rest."""
        if key not in self.geography_cache:
            self.geography_cache[key] = make()
        return self.geography_cache[key]

    def place(self):
        """Find the turn and the spawn of the accepted atlas candidate: the attributes they give."""
        before = set(vars(self))
        self.index, self.attempt, res, self.grid = accepted(self.seed)
        g, self.arrays, S = self.grid, res['arrays'], self.grid.S
        self.S = S
        turned = navigation.place(g, res)
        if turned is None:
            raise BakeFailure('no village or marina approach has a clear spawn run')
        self.rot, self.spawn_role, self.reachable = turned['turns'], turned['role'], turned['reachable']
        self.elev, self.dm, self.atlas_sites = turned['elev'], turned['dm'], turned['sites']
        self.ox, self.oy = turned['spawn'] % S, turned['spawn'] // S
        self.spawn_run_m = turned['run'] * CELL
        c0, C = g.c0, g.C
        # Crop vertices c0 .. c0+C-1 (5,984 m, a whole number of 32 m open-water cells).
        self.bounds = (-(c0 + C - 1 - self.ox) * CELL, (self.oy - c0 - C + 1) * CELL,
                       -(c0 - self.ox) * CELL, (self.oy - c0) * CELL)
        return {name: value for name, value in vars(self).items() if name not in before}

    # --- terrain interface used by World.terrain --------------------------------------------
    def grid_position(self, x, z):
        return self.ox - x / CELL, self.oy - z / CELL

    def sample(self, array, x, z):
        u, v, S = self.ox - x / CELL, self.oy - z / CELL, self.S
        iu, iv = math.floor(u), math.floor(v)
        iu, iv = 0 if iu < 0 else S - 2 if iu > S - 2 else iu, 0 if iv < 0 else S - 2 if iv > S - 2 else iv
        tu, tv, i = u - iu, v - iv, iv * S + iu
        return ((array[i] * (1 - tu) + array[i + 1] * tu) * (1 - tv)
                + (array[i + S] * (1 - tu) + array[i + S + 1] * tu) * tv)

    def field(self, x, z):
        # Half a millimetre below the integer field keeps a zero sample off the contour.
        return (self.sample(self.elev, x, z) - 0.5) / 1000.0, 0

    def shaped_heights(self):
        """The height of every atlas cell above the sea, with hills added on land (terrain_atlas.h).
        The contour, the water and every navigation result stay as the atlas made them."""
        return native_terrain.atlas_fields(self)

    def frame_xz(self, x, z):
        ox, oz, c, s = self.frame
        return ox + c * x - s * z, oz + s * x + c * z

    def ground(self, x, z):
        if self.frame:
            x, z = self.frame_xz(x, z)
        if not hasattr(self, 'heights'):
            self.heights = self.once('heights', self.shaped_heights)
        return self.sample(self.heights, x, z)

    def site_ground(self):
        """The height field and the shaped ground for the settlement planner."""
        def make():
            self.ground(0, 0)                      # shapes the heights
            return site_ground.Ground(self.S, CELL, (self.ox, self.oy), self.elev, self.heights)
        return self.once('site_ground', make)

    def terrain_height(self, x, z):
        if self.frame:
            x, z = self.frame_xz(x, z)
        return gen.World.terrain_height(self, x, z)

    def tri(self, points, color):
        """Draw into the native mesh, from the frame if there is one."""
        if self.frame:
            ox, oz, c, s = self.frame
            points = [(ox + c * x - s * z, y, oz + s * x + c * z) for x, y, z in points]
        self.laid.add(points, color)

    def land_map(self):
        return self.laid.land_map()

    def clearance(self, x, z):
        iu, iv = (round(t) for t in self.grid_position(x, z))
        return self.dm[iv * self.S + iu]

    # --- dressing (G1b-2) ------------------------------------------------------------------
    def crop_to_sim(self, p):
        """Crop-relative metres (east, south) of the atlas grid to simulation X/Z of this bake."""
        x0, z0, x1, z1 = self.bounds
        size, (x, y) = x1 - x0, p
        for _ in range(self.rot):
            x, y = size - y, x
        return (x1 - x, z1 - y)

    def uncut_terrain(self):
        return self.once('terrain', lambda: native_terrain.surface(self))

    def coarse_routes(self):
        """The G2a coarse legs of the accepted candidate as (simulation polyline, hull radius):
        the corridors docks must not squeeze (G3a)."""
        routes, self.failing_sites = self.once('routes', self.find_coarse_routes)
        return routes

    def find_coarse_routes(self):
        with DIAG.stage('navigation'):
            report, _ = navigation.navigate(self.grid, self.arrays, options={'routes': True})
        # G3b: the atlas sites whose own coarse leg failed (boundary shortcut, pinch, no turning
        # room, pond): the planner dresses the others first. The routes are on the unturned coast.
        failing = {navigation.turned_cell(self.grid, leg['site']['cell'][1] * self.S + leg['site']['cell'][0],
                                          self.rot)
                   for leg in report['legs'] if not leg['ok'] and leg.get('site')}
        return [([self.crop_to_sim(p) for p in leg['route_m']], leg['hull_m'])
                for leg in report['legs'] if leg.get('route_m')], failing

    class framed:
        """Draw a recipe in a local frame: x along the inland normal, z along the shore."""

        def __init__(self, world, x, z, angle):
            self.world, self.frame = world, (x, z, math.cos(angle), math.sin(angle))

        def __enter__(self):
            self.world.frame = self.frame
            self.windows = len(self.world.windows)
            self.boathouses = len(self.world.boathouses)
            return self

        def __exit__(self, *exc):
            w = self.world
            ox, oz, c, s = self.frame
            w.frame = None
            for win in w.windows[self.windows:]:
                lx, lz = -win['position'][0], win['position'][2]
                nx, nz = -win['normal'][0], win['normal'][2]
                win['position'] = [-(ox + c * lx - s * lz), win['position'][1], oz + s * lx + c * lz]
                win['normal'] = [-(c * nx - s * nz), 0, s * nx + c * nz]
            for b in w.boathouses[self.boathouses:]:
                b['x'], b['z'] = ox + c * b['x'] - s * b['z'], oz + s * b['x'] + c * b['z']
                b['angle'] = math.atan2(s, c)

    def is_saltvik(self, plan):
        return self.recipe is not None and self.recipe.saltvik and plan.name == 'SALTVIK'

    def open_docks(self):
        """The braced docks without skirts, under which the sea shows."""
        village = next((p for p in self.planner.plans if self.is_saltvik(p)), None)
        return [d for d in self.docks if d == lofoten_homestead.JETTY
                or village and d in village.docks]

    def deck_sea(self):
        """The water cut away for the open docks, as render-only triangles in mesh coordinates.
        Navigation and collision keep the cut."""
        rects = [settle.dock_rect(*d) for d in self.open_docks()]
        out = []
        for triangle in self.pier_water:
            x, z = (sum(p[axis] for p in triangle) / 3 for axis in (0, 2))
            if not any(settle.point_in_rect(rect, x, z, .01) for rect in rects):
                continue
            a, b, c = (tuple(map_pack.f32(f'{v:.4f}') for v in (-x, 0, z)) for x, _, z in triangle)
            # Rounding can empty a sliver or turn it over.
            if (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]) > 1e-3:
                out.append((a, b, c))
        return out

    def brief(self):
        """The settlement brief: the sites, the routes to keep free, and the layout of a recipe that has one."""
        recipe = self.recipe
        routes = self.coarse_routes()                      # also finds the failing sites
        planner = settle.Planner(self.seed, routes, self.site_ground(), settle.select_sites(self))
        if recipe is not None and recipe.layout:
            planner.load(world_recipe.LAYOUTS / recipe.layout, recipe.saltvik)
        return planner

    def lay(self, geography=False):
        """Settle, mesh, check and draw the world natively (world_lay.h). GEOGRAPHY allows a bad start."""
        terrain, recipe = self.uncut_terrain(), self.recipe
        planner, extra = self.brief(), []
        if recipe is not None and recipe.homestead:
            extra = [lofoten_homestead.JETTY]
            planner.keep_out += lofoten_homestead.keep_out(planner)
        boulders, shore = None, water_mesh.doubles(())
        if recipe is not None and recipe.boulders:
            b = recipe.boulders
            boulders = world_lay.BoulderStyle(b.every_m, *b.size_m, b.tone, settle.Colour(*b.rgb))
            shore = water_mesh.doubles(v for corners in self.geography_cache['shore_segments']
                                       for p in corners for v in p)
        self.laid = laid = world_lay.World(
            terrain, self.bounds, planner.brief(), planner.ground, gen.WATER, TRIANGLE_TARGET, boulders, shore,
            planner.layout, extra, planner.keep_out, geography)
        self.record(laid)
        c = laid.c
        if laid.status != world_lay.DONE:
            raise BakeFailure(self.failure(laid))
        self.planner = planner
        planner.read(c.settled.contents, laid.docks())
        self.docks, self.pier_water, self.filled_pockets = planner.docks, laid.removed(), terrain.filled_pockets
        self.water_count, self.terrain_end, self.sliver_triangles = c.water_count, c.land_end, c.slivers
        self.shore_edges, self.body, self.body_sizes = laid.water()
        self._water_map = laid.water_map()
        self.sites_report = self.place_sites()
        self.spawn_problem = c.start.problem()
        names = [p.name for p in planner.plans]
        self.pruned = [dict(site=names[n], kind='shed' if shed else 'house',
                            reason='water' if relief is None else 'plinth',
                            plinth_m=None if relief is None else round(relief, 2))
                       for n, shed, relief in laid.lost()]
        self.front_checks = [dict(site=names[f.plan], role=settle.ROLES[f.role], rank=f.rank, ok=not f.fault,
                                  **f.report()) for f in c.fronts[:c.front_count]]
        self.dropped_berths, self.max_plinth = c.lost_berths, c.relief
        if planner.layout is None:
            self.windows = laid.windows()
        else:
            self.draw_layout()
        if boulders:
            self.boulder_counts = {"placed": c.boulders, "drawn": c.boulders_drawn, "triangles": c.boulder_faces}
        self.vertices, self.triangles = laid.mesh()
        return self

    def record(self, laid):
        """Give the diagnostics each try of the native loop, and `earlier_drops` what it gave up."""
        self.earlier_drops, self.ribbon = [], False
        for attempt, events in itertools.groupby(laid.events, lambda e: e.attempt):
            events, self.ribbon = list(events), False
            for e in events:
                name = e.name.decode()
                drop = dict(role=settle.ROLES[e.front.role], rank=e.front.rank, site=name, stage='mesh')
                if e.outcome == world_lay.RIBBON:
                    DIAG.rebuild(attempt, 'sliver_ribbon_retry')
                    self.ribbon = True
                elif e.outcome == world_lay.SITE_CUT and name:
                    DIAG.rebuild(attempt, 'water_not_manifold', {'site': name})
                    self.earlier_drops.append(dict(drop, reason='water_not_manifold', detail={
                        'message': water_mesh.fault_message(e.water_fault, e.shared),
                        'at': [round(e.at.x), round(e.at.z)]}))
                elif e.outcome == world_lay.SITE_FRONT:
                    room = e.front.report()
                    self.earlier_drops.append(dict(drop, reason=room.pop('reason'), detail={
                        k: v for k, v in room.items() if k != 'hull_m'}))
                elif e.outcome == world_lay.TRIMMED:
                    DIAG.rebuild(attempt, 'triangle_budget', {'triangles_over_target': e.over})
                    self.earlier_drops.append(dict(role='boathouse', stage='mesh', reason='triangle_budget', detail={
                        'triangles_over_target': e.over, 'groups_left_out': e.trim}))
                elif e.outcome == world_lay.KEPT:
                    plans = laid.c.settled.contents.plans
                    failed = [plans[f.plan].name.decode() for f in laid.c.fronts[1:laid.c.front_count] if f.fault]
                    DIAG.rebuild(attempt, 'kept_with_failed_sites' if failed else 'kept',
                                 {'failed_sites': failed} if failed else None)
            sites = [e.name.decode() for e in events if e.outcome == world_lay.SITE_FRONT]
            if sites:
                DIAG.rebuild(attempt, 'sites_dropped', {'sites': sites})

    def failure(self, laid):
        last = laid.events[-1] if laid.events else None
        return {world_lay.BAD_INPUT: 'the world brief is refused', world_lay.NO_MEMORY: 'out of memory',
                world_lay.NO_HARBOUR: 'no village or marina fits at the start',
                world_lay.UNSOUND: last and water_mesh.fault_message(last.water_fault, last.shared),
                world_lay.BAD_START: laid.c.start.problem(),
                world_lay.OVERLAP: 'buildings or moored hulls overlap'}[laid.status]

    def draw_layout(self):
        """Draw a world with a layout in the order of the native world_draw_all, with Lofoten's own things among
        the rest."""
        laid = self.laid
        village = next((p for p in self.planner.plans if self.is_saltvik(p)), None)
        for dock in self.docks:
            if dock == lofoten_homestead.JETTY:
                saltvik.dock(self, *dock, None, finger=False)
            elif village and dock in village.docks:
                saltvik.dock(self, *dock, next((r for r in village.rows if dock == r['wharf']), None))
            else:
                laid.draw_dock(*dock)
        for n, plan in enumerate(self.planner.plans):
            if plan is village:
                saltvik.draw(self, plan)
            else:
                self.windows += laid.draw_buildings(n)
            laid.draw_yards(n)
        if self.recipe.homestead:
            lofoten_homestead.draw(self)
        laid.draw_boulders()

    def validate(self):
        """Check the water of the mesh and find its shore edges and bodies. The atlas may hold lakes
        the boat cannot reach."""
        self._water_map = None
        self.shore_edges, self.body, self.body_sizes = water_mesh.check(
            self.vertices, (ids for ids, _ in self.triangles[:self.water_count]))

    def water_map(self):
        """The queries below on the mesh that `validate` last checked."""
        if self._water_map is None:
            self._water_map = water_mesh.Map(
                self.vertices, (ids for ids, _ in self.triangles[:self.water_count]), self.body,
                self.shore_edges)
        return self._water_map

    def body_at(self, x, z):
        """Water body label containing the point, or -1 (on land)."""
        return self.water_map().body(x, z)

    def shore_distance(self, x, z, limit=64):
        """Metres to the nearest shore segment, at most LIMIT (64 or less)."""
        return self.water_map().shore(x, z, limit)

    def build(self, geography=False):
        self.geography = geography
        with DIAG.stage('meshing'):
            # The heights come first. Generate the uncut surface in the same pass.
            native_terrain.atlas_fields(self, mesh=True)
            self.uncut_terrain()
        with DIAG.stage('dressing'):
            return self.lay(geography)

    def settlement_records(self, berths):
        out = []
        for plan in self.planner.plans:
            mine = [b for b in berths if b['site'] == plan.name]
            entry = next((e for e in self.sites_report[plan.site['role']]
                          if e['rank'] == plan.site['rank']), {})
            out.append({
                "name": plan.name, "role": plan.role, "shore": [round(v, 1) for v in plan.centre],
                "approach": entry.get('approach'), "start": entry.get('start'),
                "heading_degrees": entry.get('heading_degrees'),
                "houses": len(plan.houses), "boathouses": len(plan.sheds), "docks": len(plan.docks),
                "footways": len(plan.paths), "props": len(plan.props),
                "max_plinth_m": round(max([h.get('plinth', 0) for h in plan.houses + plan.sheds] or [0]), 2),
                "free_visitor_berths": [b['id'] for b in mine if b['free']],
                "buildings": [{"kind": kind, "x": round(it['x'], 2), "z": round(it['z'], 2),
                               "width_m": round(it['width'] if kind == 'house' else it['length'], 2),
                               "depth_m": round(it['depth'] if kind == 'house' else it['width'], 2),
                               "angle_radians": round(it['angle'], 4),
                               "plinth_m": round(it.get('plinth', 0), 2)}
                              for kind, items in (('house', plan.houses), ('boathouse', plan.sheds))
                              for it in items],
                "berths": [{"id": b['id'], "recipe": b['recipe'], "free": b['free'],
                            "x": round(b['x'], 2), "z": round(b['z'], 2),
                            "heading_radians": round(b['heading'], 4), "mooring": b['mooring'],
                            "ties": [[round(v, 2) for v in t] for t in b['ties']],
                            "deck_m": b['deck']} for b in mine]})
        return out

    def site_discovery(self, berths):
        """G3a: what the coast could hold against the G0 targets, what was dropped and why, and
        which engine caps are used (BOAT_SCENE_BERTHS, the 3,072-part scene, the G0 budgets)."""
        P = self.planner
        roles = {r: [p for p in P.plans if p.role == r] for r in ('village', 'marina', 'fishing', 'boathouse')}
        near = sum(1 for w in self.windows if math.hypot(-w['position'][0] - self.spawn[0],
                                                          w['position'][2] - self.spawn[1]) <= 430)
        targets = {'village': [2, 4], 'marina': [3, 6], 'fishing': [1, 2], 'boathouse': [15, None]}
        found = {r: len(v) for r, v in roles.items()}
        return {
            "found": found, "g0_targets": targets,
            "met": {r: found[r] >= targets[r][0] for r in found},
            "available": {r: len(l) for r, l in self.atlas_sites.items()},
            "dropped": self.earlier_drops + P.dropped, "pruned_buildings": self.pruned,
            "front_checks": self.front_checks,
            "spawn_place": {"role": P.spawn['role'], "rank": P.spawn['rank'],
                            "docks_squeeze_route": P.spawn['blocks']},
            "wharf_cut": "ribbon" if self.ribbon else "rectangles",
            "curved_wharves": sum(1 for p in P.plans if p.wharf and p.wharf['curved_fit']),
            "frames": [dict(site=p.name, role=p.role, **p.wharf) for p in P.plans if p.wharf],
            "houses_per_village": {p.name: len(p.houses) for p in roles['village']},
            "caps": {"berths": {"used": len(berths), "cap": settle.BERTH_CAP,
                                "sites_without_berths": [p.name for p in P.plans if not p.berths]},
                     "scene_parts_near_spawn": {"windows_within_430_m": near, "parts": 3 * near,
                                                "cap": SCENE_PARTS},
                     "triangles": {"used": len(self.triangles), "budget": world_pack.TRIANGLES},
                     "note": "berths bind first: sites past the 32-hull scene definition keep "
                             "their quays and fingers but carry no moored boats"},
            "routes_checked": len(P.routes)}

    def berth_records(self):
        """Stable berth table: id, recipe, pose, mooring, ties, colours; visitors first per site."""
        out = []
        for plan in self.planner.plans:
            slug = plan.name.lower()
            visits = 0
            for n, b in enumerate(sorted(plan.berths, key=lambda b: (not b['visitor'], b['recipe'] != 'WORKBOAT'))):
                recipe = b['recipe']
                visits += bool(b['visitor'])
                hull, trim = b['paint']
                out.append(dict(id=(f"{slug}_visit" if visits == 1 else f"{slug}_dock") if b['visitor']
                                else f"{slug}_{n:02d}",
                                site=plan.name, recipe=recipe, x=b['x'], z=b['z'], heading=b['heading'],
                                free=b['visitor'], ties=b['ties'], deck=b['deck'], hull=hull, trim=trim,
                                mooring='QUAY' if plan.role == 'fishing' and recipe == 'WORKBOAT'
                                else 'PONTOON'))
        return out

    # --- shore distance on the emitted mesh -----------------------------------------------
    def to_sim(self, gx, gy):
        return -(gx - self.ox) * CELL, (self.oy - gy) * CELL

    def heading(self, frm, to):
        return round(math.degrees(math.atan2(to[0] - frm[0], -(to[1] - frm[1]))), 2)

    def place_sites(self):
        """Name the atlas role sites; approach points are water cells proven by the mesh."""
        out = {}
        for role, lst in self.atlas_sites.items():
            entries = []
            for n, site in enumerate(lst):
                ax, ay = site['approach'] % self.S, site['approach'] // self.S
                if not self.in_crop(ax, ay):
                    continue
                approach = self.to_sim(ax, ay)
                shore = self.to_sim(site['x'], site['y'])
                if shore == approach:
                    shore = self.nearest_land(approach)
                inside = self.body_at(*approach) == self.body_at(0, 0) >= 0
                clear = self.shore_distance(*approach)
                entries.append({'role': role, 'rank': n, 'score': site['score'],
                                'approach': [round(approach[0], 1), round(approach[1], 1)],
                                'shore': [round(shore[0], 1), round(shore[1], 1)],
                                'approach_in_spawn_water': inside, 'shore_clearance_m': round(clear, 1),
                                'start': [round(approach[0], 1), round(approach[1], 1)],
                                'heading_degrees': self.heading(approach, shore)})
            out[role] = entries
        return out

    def nearest_land(self, p, reach=200):
        """Closest land seen from P along 32 rays (a marina basin is a water cell)."""
        best = None
        for k in range(32):
            a = k * math.pi / 16
            for d in range(8, reach + 1, 8):
                q = (p[0] + d * math.sin(a), p[1] - d * math.cos(a))
                if self.field(*q)[0] > 0:
                    if best is None or d < best[0]:
                        best = (d, q)
                    break
        return best[1] if best else p

    def in_crop(self, x, y):
        g = self.grid
        return g.c0 <= x < g.c0 + g.C and g.c0 <= y < g.c0 + g.C

    def named_places(self):
        """(name, role, entry) for the planned places: the other villages, marinas and fishing
        harbours and the first two boathouse groups (G3a; they keep the names they are dressed as)."""
        chosen, groups = [], 0
        spawn = self.planner.plans[0]
        for plan in self.planner.plans:
            if plan is spawn:
                continue
            if plan.role == 'boathouse':
                groups += 1
                if groups > WANTED['boathouse']:
                    continue
            entry = next((e for e in self.sites_report[plan.site['role']]
                          if e['rank'] == plan.site['rank']), None)
            if entry and entry['approach_in_spawn_water'] and entry['shore_clearance_m'] >= CLEAR:
                chosen.append((plan.name, plan.role, entry))
        return chosen

    def find_spawn(self):
        """Set where the player starts: back out on the open water, facing the first village (world_check.c).
        The place itself stays at the origin."""
        start = self.laid.c.start
        if not start.found and not self.geography:
            raise BakeFailure('no spawn facing the village')
        self.spawn, self.spawn_heading, self.spawn_run = (start.at.x, start.at.z), start.heading, round(start.run)

    # --- output ----------------------------------------------------------------------------
    def ground_table(self):
        """(columns, rows, centimetres): the highest land within 16 m of every 32 m of the map."""
        native_terrain.atlas_fields(self)
        return self.geography_cache['ground_table']

    def write(self, output):
        with DIAG.stage('pack'):
            return self._write(output)

    def plan_voyages(self, berths):
        """Set the spawn, the voyages and their timetable; returns the scene lines and the gull flocks."""
        if self.geography:
            # G2b geography-only bake: the final mesh, dressing and sites, but no spawn proof,
            # voyages or gulls (the pilot's seed-5 specifics); the game spawns at the origin.
            self.find_spawn()
            self.voyage, self.timetable = None, []
            return [], []
        # G4b: every dressed seed gets generated voyages from its discovered sites.
        with DIAG.stage('sites'):
            self.find_spawn()
        with DIAG.stage('voyages'):
            began = time.time()
            self.voyage = fleet.plan_world(self, berths)
            kept, services, period, runs, least = fleet.schedule_fleet(
                self.voyage['crafts'], self.voyage['drops'])
            self.voyage['crafts'] = kept
            for key in ('fishers', 'leisure'):
                self.voyage[key] = [c for c in self.voyage[key] if c in kept]
            for plan in self.planner.plans:
                if self.is_saltvik(plan):
                    nearest = saltvik.fishing_run(plan, self.planner, berths, self.voyage,
                                                  services, period, runs)
                    if nearest[0] < least[0]:
                        least = nearest
            self.timetable = fleet.timetable(services)
            print(f'voyages planned in {time.time() - began:.0f} s', flush=True)
            self.services, self.period, self.runs, self.least = services, period, runs, least
            flocks = fleet.gull_flocks(self, self.voyage)
            scene = fleet.c_scene(services, fleet.vessels_of(self.voyage['crafts']), flocks)
            return scene, flocks

    def _write(self, output):
        output.mkdir(parents=True, exist_ok=True)
        # The mesh is final and the voyages wait for their workers, so the pack is written meanwhile.
        with fleet.beside(map_pack.write, output, "archipelago", "tools/generate_archipelago.py",
                          self.vertices, self.triangles, self.terrain_end,
                          f"enum {{ archipelago_navigation_triangles = {self.water_count} }};\n",
                          level=map_pack.ATLAS_LEVEL):
            places = self.named_places()
            cols, rows, values = self.ground_table()
            berths = self.berth_records()
            scene, flocks = self.plan_voyages(berths)
        blob = (output / "scenery.bin").read_bytes()
        if self.recipe is not None and self.recipe.native_range_v2:
            blob, values = native_terrain.bake_range(self, blob, (cols, rows, values))
            (output / "scenery.bin").write_bytes(blob)
        if self.recipe is not None and self.recipe.ocean:
            blob, cols, rows, values = world_ocean.extend(self, output, values)
        header = (output / "water.h").read_text().replace(
            "// Map data (c) OpenStreetMap contributors, ODbL 1.0; see manifest.json.",
            "// Synthetic geometry (coast atlas); no external sources. See manifest.json.")
        (output / "water.h").write_text(header, newline='\n')
        lines = ['// Generated by tools/generate_archipelago.py --coast-atlas-seed. Do not edit.',
                 'static const BoatArchipelagoPlace archipelago_places[] = {',
                 f'    {{ "{self.planner.plans[0].name}", {{ 0.0f, 0.0f }}, 65.0f }},']
        for name, role, entry in places:
            x, z = entry['approach']
            lines.append(f'    {{ "{name}", {{ {map_pack.c_float(x)}, {map_pack.c_float(z)} }}, '
                         f'{map_pack.c_float(ARRIVAL_M[role])} }},')
        (output / "places.h").write_text('\n'.join(lines + ['};', '']), newline='\n')
        x0, z0 = self.bounds[:2]
        f = map_pack.c_float
        life = ['// Generated by tools/generate_archipelago.py --coast-atlas-seed. Do not edit.',
                '// G1b-2: dressed settlements. Berths, mooring ties and residential windows are real;',
                '// G1b-3: voyages (traffic, vessels, services) and gulls; no residents or lanterns. The counts override',
                '// the sizeof counts of the shipped bake.',
                '#define ARCHIPELAGO_RESIDENT_COUNT 0u',
                f'#define ARCHIPELAGO_MOORING_COUNT {len(berths)}u',
                '#define ARCHIPELAGO_LANTERN_COUNT 0u',
                f'#define ARCHIPELAGO_WINDOW_COUNT {len(self.windows)}u',
                f'#define ARCHIPELAGO_GROUND_X0 {x0}',
                f'#define ARCHIPELAGO_GROUND_Z0 {z0}',
                '#define ARCHIPELAGO_GROUND_STEP 32',
                f'#define ARCHIPELAGO_SPAWN_X {f(self.spawn[0])}',
                f'#define ARCHIPELAGO_SPAWN_Z {f(self.spawn[1])}',
                f'#define ARCHIPELAGO_SPAWN_HEADING {f(self.spawn_heading)}',
                'static const BoatSceneDefinition archipelago_life = {',
                f'    .version = BOAT_SCENE_VERSION, .berths_present = true, .berth_count = {len(berths)},',
                '    .berths = {']
        for b in berths:
            c = ', '.join
            life.append(f'        {{ .id = "{b["id"]}", .recipe = BOAT_SCENE_BERTH_{b["recipe"]},')
            life.append(f'          .x = {f(b["x"])}, .z = {f(b["z"])}, .heading = {f(b["heading"])}, '
                        f'.mooring = BOAT_SCENE_MOORING_{b["mooring"]},')
            life.append(f'          .appearance = {{ .hull = {{ {c(map(str, b["hull"]))}, 255 }}, '
                        f'.trim = {{ {c(map(str, b["trim"]))}, 255 }} }}'
                        + (', .empty = true' if b['free'] else '') + ' },')
        life += ['    },'] + scene + ['};',
                 'static const BoatArchipelagoResident archipelago_residents[1] = { { { 0 } } };']
        life.append('static const Vector3 archipelago_moorings[][2] = {')
        if berths:
            for b in berths:
                ties = ', '.join('{ ' + f(-x) + ', ' + f(b['deck']) + ', ' + f(z) + ' }' for x, z in b['ties'])
                life.append('    { ' + ties + ' },')
        else:
            life.append('    { { 0 }, { 0 } },')
        life += ['};', 'static const BoatArchipelagoLantern archipelago_lanterns[1] = { { { 0 }, 0 } };',
                 'static const BoatArchipelagoWindow archipelago_windows[] = {']
        for w in self.windows or [dict(position=[0, 0, 0], normal=[0, 0, 0], width=0, height=0, seed=0)]:
            position = ', '.join(f(v) for v in w['position'])
            normal = ', '.join(f(v) for v in w['normal'])
            life.append(f"    {{ {{ {position} }}, {{ {normal} }}, {f(w['width'])}, {f(w['height'])}, "
                        f"{w['seed']}u }},")
        life += ['};',
                f'enum {{ archipelago_ground_columns = {cols}, archipelago_ground_rows = {rows} }};',
                'static const unsigned short archipelago_ground_cm[] = {']
        for i in range(0, len(values), 16):
            life.append('    ' + ', '.join(str(v) for v in values[i:i + 16]) + ',')
        (output / "life.h").write_text('\n'.join(life + ['};', '']), newline='\n')
        if not self.geography:
            home = (self.planner.plans[0].name, (0.0, 0.0), 65, None)
            pack = archipelago_pack.world_pack_of(
                self, blob, berths, [home] + [(name, entry['approach'], ARRIVAL_M[role], entry)
                                              for name, role, entry in places],
                (cols, rows, values), flocks)
            (output / world_pack.FILE).write_bytes(world_pack.write_bytes(pack))
        named = [{"name": self.planner.plans[0].name, "role": self.spawn_role, "position": [0.0, 0.0],
                  "arrival_radius_m": 65, "heading_degrees": 0.0}]
        for name, role, entry in places:
            named.append({"name": name, "role": role, "position": entry['approach'],
                          "arrival_radius_m": ARRIVAL_M[role],
                          "capture": {"start": entry['start'],
                                      "heading_degrees": entry['heading_degrees'],
                                      "target": entry['shore']}})
        counts = {"vertices": len(self.vertices), "triangles": len(self.triangles),
                  "water_triangles": self.water_count,
                  "land_triangles": self.terrain_end - self.water_count,
                  "shore_edges": len(self.shore_edges),
                  "water_lattice_points": sum(1 for e in self.elev if e <= 0),
                  "lattice_points_joined_to_spawn": len(self.reachable),
                  "water_bodies": len(self.body_sizes),
                  "water_body_triangles": sorted(self.body_sizes, reverse=True)[:6],
                  "filled_enclosed_lattice_points": self.filled_pockets,
                  "scenery_bytes": len(blob), "water_header_bytes": len(header.encode()),
                  "houses": sum(len(p.houses) for p in self.planner.plans),
                  "boathouses": sum(len(p.sheds) for p in self.planner.plans),
                  "docks": len(self.planner.docks), "berths": len(berths),
                  "residential_windows": len(self.windows),
                  "footways": sum(len(p.paths) for p in self.planner.plans),
                  "dropped_berths": self.dropped_berths,
                  "max_plinth_m": round(self.max_plinth, 2)}
        if hasattr(self, 'boulder_counts'):
            counts["boulders"] = self.boulder_counts
        voyage_doc = None if self.geography or self.voyage is None else fleet.manifest_block(
            self.voyage, self.services, self.period, self.runs, self.least, self.timetable)
        manifest = {
            "name": "Skerry Reach (coast atlas pilot)", "location": "archipelago",
            "recipe": f"{gen.RECIPE}-atlas", "generator": "tools/generate_archipelago.py",
            "sources": "Synthetic; tools/coast_atlas.py height field, no external geographic source",
            "coordinates": "Metres; simulation X/Z (x = -east, z = north); mesh X = -simulation X. "
                           "Spawn is the origin; heading 0 looks down -z.",
            "bounds_simulation_xz": list(self.bounds),
            "lattice_step_m": self.shore_step, "land_step_m": CELL, "open_water_step_m": 2 * CELL,
            "spawn": {"position": [round(self.spawn[0], 1), round(self.spawn[1], 1)],
                      "heading_radians": round(self.spawn_heading, 4),
                      "clear_run_m": self.spawn_run, "role": self.spawn_role,
                      "note": "faces the village; the place SALTVIK is the origin"},
            "voyages": voyage_doc,
            "scenery_sha256": hashlib.sha256(blob).hexdigest(),
            "water_header_sha256": hashlib.sha256(header.encode()).hexdigest(),
            "counts": counts, "places": named,
            "atlas": {"seed": self.seed, "candidate": self.index,
                      "quarter_turns_clockwise": self.rot, "cell_m": CELL,
                      "recipe": atlas.RECIPE, "gates": self.attempt['analysis']['gates'],
                      "capacity": self.attempt['analysis']['capacity']['counts'],
                      "journey": {k: v for k, v in self.attempt['analysis']['journey'].items()
                                  if k != 'path_cells'},
                      "sites": self.sites_report,
                      "note": "Site approach, shore and start are simulation X/Z; the atlas grid "
                              "was turned by quarter_turns_clockwise before the origin was set."},
            "settlements": self.settlement_records(berths),
            "site_discovery": self.site_discovery(berths),
            **({"world_recipe": {"name": self.recipe.name, "sha256": self.recipe.sha256}}
               if self.recipe is not None else {}),
            "relief": {"dome_m": DOME_M, "top_m": TOP_M, "shoulder_m": SHOULDER_M,
                       "keep_radius_m": RELIEF_KEEP,
                       "max_ground_m": round(max(self.heights), 1) if hasattr(self, 'heights') else 0},
            "limits": ["Dressed: houses, boathouses, wharves, piers, berths and footways, with "
                       "generated voyages (traffic, vessels, services) and gulls unless "
                       "geography_only; no residents or lanterns",
                       "Outside the rectangle is collision shore",
                       "Some water bodies are not joined to the spawn (see counts); no site is placed in them"],
        }
        if self.recipe is not None:
            if any(self.is_saltvik(plan) for plan in self.planner.plans):
                manifest["world_recipe"]["saltvik"] = True
            if self.recipe.homestead:
                manifest["world_recipe"]["homestead"] = True
            if self.recipe.ocean:
                manifest["world_recipe"]["ocean"] = True
            manifest["world_recipe"]["native_range_v2"] = bool(self.recipe.native_range_v2)
            if self.recipe.native_range_v2:
                manifest["relief"]["max_ground_m"] = round(max(values) / 100, 1)
            if hasattr(self, 'placed_range'):   # a recipe can take it over and change it by hand
                manifest["world_recipe"]["placed_range"] = range_place.spelled(self.placed_range)
        if self.geography:
            manifest["geography_only"] = {
                "note": "G2b exact-navigation bake: mesh, dressing and sites; no voyages, gulls or "
                        "spawn proof. The spawn is the origin and may be too close to shore.",
                "spawn_problem": self.spawn_problem,
                "sliver_triangles_dropped": getattr(self, 'sliver_triangles', 0)}
        # Diagnostics are for people: nothing above reads them, and no header or pack does.
        manifest["diagnostics"] = DIAG.block(
            dropped_sites=manifest["site_discovery"]["dropped"],
            voyage_drops=voyage_doc["drops"] if voyage_doc else [],
            result={"status": "ok", "geography_only": bool(self.geography),
                    "triangles": len(self.triangles), "berths": len(berths),
                    "scenery_sha256": manifest["scenery_sha256"],
                    "water_header_sha256": manifest["water_header_sha256"]})
        (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + '\n', newline='\n')
        return manifest


SCENE_PARTS = 3072                     # WaterfrontSceneFrame.scenery (1,536 until G3b)
TRIANGLE_TARGET = 690000               # the G0 budget is 700k; keep a margin for the sky and boats


def bake(seed, output, shore_step=CELL, geography=False, diag=None, recipe=None):
    """Bake one seed into OUTPUT and return its manifest; see _bake for the dressing rounds.

    The files are written to OUTPUT.partial and moved into OUTPUT with manifest.json last, so a
    directory with a manifest is a complete bake. A failure removes the partial directory, leaves
    OUTPUT as it was, writes OUTPUT.failure.json (stage, attempts, reasons) and raises SystemExit
    with a one-line reason. DIAG injects the clocks for a test."""
    global DIAG
    DIAG = diag or diagnostics.Diagnostics(seed, f"{gen.RECIPE}-atlas/{atlas.RECIPE}", geography)
    output = Path(output)
    staging = output.with_name(output.name + '.partial')
    failure = output.with_name(output.name + '.failure.json')
    shutil.rmtree(staging, ignore_errors=True)
    collecting = gc.isenabled()
    gc.disable()               # a bake keeps what it makes: looking for cycles only costs time
    try:
        manifest = _bake(seed, staging, shore_step, geography, recipe)
    except (Exception, SystemExit) as error:
        shutil.rmtree(staging, ignore_errors=True)
        reason = error.code if isinstance(error, SystemExit) and error.code else \
            f'{type(error).__name__}: {error}' if str(error) else type(error).__name__
        record = DIAG.failure_record(diagnostics.one_line(reason))
        diagnostics.write_failure(failure, record)
        raise SystemExit(diagnostics.failure_message(record) + f' [{failure}]') from None
    finally:
        if collecting:
            gc.enable()
    # A directory is complete when it has manifest.json: drop the old one first, add the new last.
    output.mkdir(parents=True, exist_ok=True)
    (output / "manifest.json").unlink(missing_ok=True)
    (output / world_pack.FILE).unlink(missing_ok=True)  # a geography-only bake writes none
    for name in sorted(staging.iterdir(), key=lambda f: f.name == "manifest.json"):
        shutil.move(str(name), str(output / name.name))
    staging.rmdir()
    failure.unlink(missing_ok=True)
    return manifest


def _bake(seed, output, shore_step, geography, recipe=None):
    return AtlasWorld(seed, shore_step, recipe).build(geography).write(output)
