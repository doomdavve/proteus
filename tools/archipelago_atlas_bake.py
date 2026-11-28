"""Bake a coast_atlas height field as Skerry Reach geography (G1b-1 pilot).

`python3 tools/generate_archipelago.py --coast-atlas-seed N --output DIR` calls bake() here.
The accepted atlas candidate's 16 m elevation field replaces the fixed island skeleton and is
meshed with the existing marching-triangle machinery (World.terrain). The geography is
undressed: no buildings, berths, traffic or residents yet. Part 2/3 hooks:
manifest["atlas"]["sites"] (role sites with approach points and starts), places.h and life.h
(counts of zero until dressed). All coordinates are simulation X/Z: x = -east, z = north, with
the spawn at (0, 0) and heading 0 looking down -z, as for the shipped bake.
"""
import hashlib
import json
import math
from pathlib import Path
import sys

import coast_atlas as atlas
import map_pack
import generate_archipelago as gen

CELL = atlas.DERIVED['cell_m']        # the atlas lattice; shore refinement subdivides it
CLEAR = atlas.G0['hull_radius_player_m'] + atlas.G0['shore_clearance_m']   # 18 m
COARSE_CLEAR = 56                      # a 32 m open-water cell needs this much room all round
SPAWN_RUN_M = 160                      # clear run required along the spawn heading
NAMES = {
    'village': ['SALTVIK', 'HAMNHOLM', 'KYRKVIK', 'NORDVAG', 'GRYTHOLM', 'SKARVIK'],
    'marina': ['GASTHAMN', 'BATVIK', 'SEGELHAMN', 'LUGNVIK'],
    'fishing': ['FISKELAGE', 'SILLVIK', 'LANGHAMN'],
    'boathouse': ['BADHUS', 'NOTHUS', 'STRANDHUS', 'BOTVIK'],
}
ARRIVAL_M = {'village': 75, 'marina': 70, 'fishing': 70, 'boathouse': 60}
WANTED = {'village': 3, 'marina': 2, 'fishing': 2, 'boathouse': 2}


def accepted(seed):
    """First accepted candidate of the seed, exactly as the atlas run would pick it."""
    for index in range(atlas.DERIVED['retry_limit'] + 1):
        attempt, res, grid = atlas.run_candidate(seed, index, CELL)
        if attempt['accepted']:
            return index, attempt, res, grid
    raise SystemExit(f'coast atlas seed {seed} has no accepted candidate')


def rotate(array, S):
    """Clockwise quarter turn of an S x S row-major array (the crop maps onto itself)."""
    return [array[(S - 1 - x) * S + y] for y in range(S) for x in range(S)]


def rotate_cell(x, y, S):
    return S - 1 - y, x


def run_length(dm, S, i, step, limit):
    n = 0
    while n < limit and dm[i + (n + 1) * step] >= CLEAR:
        n += 1
    return n


class AtlasWorld(gen.World):
    def __init__(self, seed, shore_step=CELL):
        if shore_step not in (8, 16):
            raise ValueError('shore step is 8 or 16 m')
        gen.World.__init__(self, seed)
        # The fixed skeleton's nodes, islands and routes do not apply to atlas geography.
        self.nodes, self.routes, self.corridors, self.islands, self.places = {}, [], [], [], []
        self.structures, self.tree_count = [], 0
        self.index, self.attempt, res, self.grid = accepted(seed)
        g, a = self.grid, res['arrays']
        S = self.S = g.S
        launch = a['journey']['launch']
        sites = {role: [dict(s) for s in lst] for role, lst in a['sites'].items()}
        base = (res['elev'], a['dm'], sites)
        turns = [base]
        for _ in range(3):
            e, d, st = turns[-1]
            turns.append((rotate(e, S), rotate(d, S), {
                role: [self.turn_site(s) for s in lst] for role, lst in st.items()}))
        # Spawn candidates: the journey's launch village first, then other villages, marinas.
        order = [(role, n) for role in ('village', 'marina') for n in range(len(sites[role]))]
        order.sort(key=lambda t: sites[t[0]][t[1]]['approach'] != launch['y'] * S + launch['x'])
        want = SPAWN_RUN_M // CELL
        best = None
        for role, n in order:
            for rot in range(4):
                e, d, st = turns[rot]
                ap = st[role][n]['approach']
                if d[ap] < CLEAR:
                    continue
                # Heading 0 looks down -z, which is +y in the (north-up) grid.
                run = run_length(d, S, ap, S, 60)
                if run >= want and (best is None or run > best[0]):
                    best = (run, rot, role, ap)
            if best:
                break
        if best is None:
            raise SystemExit('no village or marina approach has a clear spawn run')
        run, self.rot, self.spawn_role, ap = best
        self.elev, self.dm, self.atlas_sites = turns[self.rot]
        self.ox, self.oy = ap % S, ap // S
        self.spawn_run_m = run * CELL
        c0, C = g.c0, g.C
        # Crop vertices c0 .. c0+C-1 (5,984 m, a whole number of 32 m open-water cells).
        self.bounds = (-(c0 + C - 1 - self.ox) * CELL, (self.oy - c0 - C + 1) * CELL,
                       -(c0 - self.ox) * CELL, (self.oy - c0) * CELL)
        self.step = shore_step
        self.water_step = 2 * CELL
        self.shore_step = shore_step
        self.reachable = self.reachable_water()

    def turn_site(self, s):
        S = self.S
        x, y = rotate_cell(s['x'], s['y'], S)
        ax, ay = rotate_cell(s['approach'] % S, s['approach'] // S, S)
        return dict(s, x=x, y=y, approach=ay * S + ax)

    def reachable_water(self):
        """Lattice points joined to the spawn by water, as the emitted triangulation sees them."""
        S, elev = self.S, self.elev
        g = self.grid
        lo, hi = g.c0, g.c0 + g.C - 1
        start = self.oy * S + self.ox
        seen = {start}
        pending = [start]
        offsets = (1, -1, S, -S, S + 1, -S - 1)
        while pending:
            i = pending.pop()
            for o in offsets:
                j = i + o
                x, y = j % S, j // S
                if lo <= x <= hi and lo <= y <= hi and elev[j] <= 0 and j not in seen:
                    seen.add(j)
                    pending.append(j)
        return seen

    # --- terrain interface used by World.terrain --------------------------------------------
    def grid_position(self, x, z):
        return self.ox - x / CELL, self.oy - z / CELL

    def sample(self, array, x, z):
        u, v = self.grid_position(x, z)
        iu, iv = math.floor(u), math.floor(v)
        iu, iv = min(max(iu, 0), self.S - 2), min(max(iv, 0), self.S - 2)
        tu, tv = u - iu, v - iv
        a = array[iv * self.S + iu]
        b = array[iv * self.S + iu + 1]
        c = array[(iv + 1) * self.S + iu]
        d = array[(iv + 1) * self.S + iu + 1]
        return (a * (1 - tu) + b * tu) * (1 - tv) + (c * (1 - tu) + d * tu) * tv

    def field(self, x, z):
        # Half a millimetre below the integer field keeps a zero sample off the contour.
        return (self.sample(self.elev, x, z) - 0.5) / 1000.0, 0

    def ground(self, x, z):
        # Bilinear in the clamped 16 m heights, so an 8 m vertex on a 16 m edge lies exactly on
        # that edge and neighbouring cells of different size leave no crack.
        if not hasattr(self, 'heights'):
            self.heights = [max(0.5, e / 1000.0) for e in self.elev]
        return self.sample(self.heights, x, z)

    def clearance(self, x, z):
        iu, iv = (round(t) for t in self.grid_position(x, z))
        return self.dm[iv * self.S + iu]

    def mesh_cells(self, field):
        x0, z0, x1, z1 = self.bounds
        cells = []
        fine = self.shore_step < CELL
        for z in range(z0, z1, 2 * CELL):
            for x in range(x0, x1, 2 * CELL):
                samples = [(xx, zz) for xx in range(x, x + 2 * CELL + 1, CELL)
                           for zz in range(z, z + 2 * CELL + 1, CELL)]
                if all(field[p] < 0 and self.clearance(*p) >= COARSE_CLEAR for p in samples):
                    cells.append((x, z, 2 * CELL))
                    continue
                for zz in range(z, z + 2 * CELL, CELL):
                    for xx in range(x, x + 2 * CELL, CELL):
                        corners = [(xx, zz), (xx + CELL, zz), (xx + CELL, zz + CELL),
                                   (xx, zz + CELL)]
                        wet = [field[p] <= 0 for p in corners]
                        if fine and any(wet) and not all(wet):
                            half = CELL // 2
                            cells.extend((xx + i * half, zz + j * half, half)
                                         for j in range(2) for i in range(2))
                        else:
                            cells.append((xx, zz, CELL))
        return cells

    def land_color(self, cx, cz, y):
        tone = int(5 * math.sin(cx / 180 + cz / 137))
        if y < 3:
            return (115 + tone, 116 + tone, 111 + tone)
        if y > 22:
            return (102 + tone, 114 + tone, 88 + tone)
        return (87 + tone, 108 + tone, 72 + tone)

    def plan_dressing(self):
        pass

    def dressing(self):
        pass

    def validate(self):
        edges = gen.Counter(tuple(sorted((a, b))) for (ids, _) in self.triangles[:self.water_count]
                            for a, b in zip(ids, ids[1:] + ids[:1]))
        assert max(edges.values()) == 2
        self.shore_edges = [edge for edge, count in edges.items() if count == 1]
        degree = gen.Counter(i for edge in self.shore_edges for i in edge)
        assert set(degree.values()) == {2}, 'Unstitched shoreline'
        for ids, _ in self.triangles[:self.water_count]:
            a, b, c = [self.vertices[i] for i in ids]
            assert (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]) > 1e-7
        # Water bodies of the emitted mesh. The atlas may hold lakes the boat cannot reach;
        # they stay water, no place is put in them, and the spawn body must be the largest.
        owners = {}
        for n, (ids, _) in enumerate(self.triangles[:self.water_count]):
            for a, b in zip(ids, ids[1:] + ids[:1]):
                owners.setdefault(tuple(sorted((a, b))), []).append(n)
        adjacent = {}
        for pair in owners.values():
            if len(pair) == 2:
                adjacent.setdefault(pair[0], []).append(pair[1])
                adjacent.setdefault(pair[1], []).append(pair[0])
        self.body = [-1] * self.water_count
        self.body_sizes = []
        for first in range(self.water_count):
            if self.body[first] >= 0:
                continue
            label = len(self.body_sizes)
            self.body[first] = label
            pending, size = [first], 0
            while pending:
                n = pending.pop()
                size += 1
                for m in adjacent.get(n, ()):
                    if self.body[m] < 0:
                        self.body[m] = label
                        pending.append(m)
            self.body_sizes.append(size)

    def body_at(self, x, z):
        """Water body label containing the point, or -1 (on land)."""
        if not hasattr(self, '_triangle_cells'):
            self._triangle_cells = {}
            for n, (ids, _) in enumerate(self.triangles[:self.water_count]):
                pts = [(-self.vertices[i][0], self.vertices[i][2]) for i in ids]
                for cx in range(math.floor(min(p[0] for p in pts) / 64),
                                math.floor(max(p[0] for p in pts) / 64) + 1):
                    for cz in range(math.floor(min(p[1] for p in pts) / 64),
                                    math.floor(max(p[1] for p in pts) / 64) + 1):
                        self._triangle_cells.setdefault((cx, cz), []).append((n, pts))
        for n, pts in self._triangle_cells.get((math.floor(x / 64), math.floor(z / 64)), ()):
            cross = [(b[0] - a[0]) * (z - a[1]) - (b[1] - a[1]) * (x - a[0])
                     for a, b in zip(pts, pts[1:] + pts[:1])]
            if min(cross) >= -1e-6 or max(cross) <= 1e-6:
                return self.body[n]
        return -1

    def build(self):
        self.terrain()
        self.validate()
        self.sites_report = self.place_sites()
        self.check_spawn()
        return self

    # --- shore distance on the emitted mesh -----------------------------------------------
    def shore_segments(self):
        if not hasattr(self, '_segments'):
            self._segments = {}
            for a, b in self.shore_edges:
                p, q = self.vertices[a], self.vertices[b]
                p, q = (-p[0], p[2]), (-q[0], q[2])
                for cx in range(math.floor(min(p[0], q[0]) / 64) - 1,
                                math.floor(max(p[0], q[0]) / 64) + 2):
                    for cz in range(math.floor(min(p[1], q[1]) / 64) - 1,
                                    math.floor(max(p[1], q[1]) / 64) + 2):
                        self._segments.setdefault((cx, cz), []).append((p, q))
        return self._segments

    def shore_distance(self, x, z, limit=64):
        cx, cz = math.floor(x / 64), math.floor(z / 64)
        best = limit
        for p, q in self.shore_segments().get((cx, cz), ()):
            best = min(best, gen.segment_distance((x, z), p, q))
        return best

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
        """(name, role, entry) for the sites that become places: water approach, clear mesh."""
        chosen = []
        for role, count in WANTED.items():
            usable = [e for e in self.sites_report[role]
                      if e['approach_in_spawn_water'] and e['shore_clearance_m'] >= CLEAR
                      and abs(e['approach'][0]) + abs(e['approach'][1]) > 1]
            taken = 1 if role == self.spawn_role else 0   # the spawn place uses the first name
            for n, entry in enumerate(usable[:count - taken]):
                chosen.append((NAMES[role][(n + taken) % len(NAMES[role])], role, entry))
        return chosen

    def check_spawn(self):
        assert self.body_at(0, 0) >= 0, 'spawn is not water'
        assert self.body_sizes[self.body_at(0, 0)] == max(self.body_sizes), 'spawn body is small'
        clear = self.shore_distance(0, 0)
        assert clear >= CLEAR, f'spawn is {clear:.1f} m from shore'
        run = 0
        while run < 600 and self.field(0, -(run + 8))[0] <= 0 \
                and self.shore_distance(0, -(run + 8)) >= CLEAR:
            run += 8
        assert run >= 60, f'spawn run is {run} m'
        self.spawn_clear_run_m = run

    # --- output ----------------------------------------------------------------------------
    def ground_table(self):
        x0, z0, x1, z1 = self.bounds
        cols, rows = (x1 - x0) // 32 + 1, (z1 - z0) // 32 + 1
        values = []
        for j in range(rows):
            for i in range(cols):
                x, z = x0 + i * 32, z0 + j * 32
                top = max(max(0.0, self.field(x + dx, z + dz)[0])
                          for dx in (-16, 0, 16) for dz in (-16, 0, 16))
                values.append(min(65535, int(round(top * 100))))
        return cols, rows, values

    def write(self, output):
        output.mkdir(parents=True, exist_ok=True)
        blob = map_pack.write(output, "archipelago", "tools/generate_archipelago.py",
                              self.vertices, self.triangles, self.terrain_end,
                              f"enum {{ archipelago_navigation_triangles = {self.water_count} }};\n")
        header = (output / "water.h").read_text().replace(
            "// Map data (c) OpenStreetMap contributors, ODbL 1.0; see manifest.json.",
            "// Synthetic geometry (coast atlas); no external sources. See manifest.json.")
        (output / "water.h").write_text(header, newline='\n')
        places = self.named_places()
        lines = ['// Generated by tools/generate_archipelago.py --coast-atlas-seed. Do not edit.',
                 'static const BoatArchipelagoPlace archipelago_places[] = {',
                 f'    {{ "{NAMES[self.spawn_role][0]}", {{ 0.0f, 0.0f }}, 65.0f }},']
        for name, role, entry in places:
            x, z = entry['approach']
            lines.append(f'    {{ "{name}", {{ {map_pack.c_float(x)}, {map_pack.c_float(z)} }}, '
                         f'{map_pack.c_float(ARRIVAL_M[role])} }},')
        (output / "places.h").write_text('\n'.join(lines + ['};', '']), newline='\n')
        cols, rows, values = self.ground_table()
        x0, z0 = self.bounds[:2]
        life = ['// Generated by tools/generate_archipelago.py --coast-atlas-seed. Do not edit.',
                '// G1b-1: geography only. No berths, craft, residents, lanterns or windows yet;',
                '// the counts below override the sizeof counts of the shipped bake.',
                '#define ARCHIPELAGO_RESIDENT_COUNT 0u',
                '#define ARCHIPELAGO_MOORING_COUNT 0u',
                '#define ARCHIPELAGO_LANTERN_COUNT 0u',
                '#define ARCHIPELAGO_WINDOW_COUNT 0u',
                f'#define ARCHIPELAGO_GROUND_X0 {x0}',
                f'#define ARCHIPELAGO_GROUND_Z0 {z0}',
                '#define ARCHIPELAGO_GROUND_STEP 32',
                'static const BoatSceneDefinition archipelago_life = {',
                '    .version = BOAT_SCENE_VERSION, .berths_present = true, .berth_count = 0,',
                '};',
                'static const BoatArchipelagoResident archipelago_residents[1] = { { { 0 } } };',
                'static const Vector3 archipelago_moorings[1][2] = { { { 0 }, { 0 } } };',
                'static const BoatArchipelagoLantern archipelago_lanterns[1] = { { { 0 }, 0 } };',
                'static const BoatArchipelagoWindow archipelago_windows[1] = { { { 0 }, { 0 }, 0, 0, 0 } };',
                f'enum {{ archipelago_ground_columns = {cols}, archipelago_ground_rows = {rows} }};',
                'static const unsigned short archipelago_ground_cm[] = {']
        for i in range(0, len(values), 16):
            life.append('    ' + ', '.join(str(v) for v in values[i:i + 16]) + ',')
        (output / "life.h").write_text('\n'.join(life + ['};', '']), newline='\n')
        named = [{"name": NAMES[self.spawn_role][0], "role": self.spawn_role, "position": [0.0, 0.0],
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
                  "scenery_bytes": len(blob), "water_header_bytes": len(header.encode())}
        manifest = {
            "name": "Skerry Reach (coast atlas pilot)", "location": "archipelago",
            "recipe": f"{gen.RECIPE}-atlas", "generator": "tools/generate_archipelago.py",
            "sources": "Synthetic; tools/coast_atlas.py height field, no external geographic source",
            "coordinates": "Metres; simulation X/Z (x = -east, z = north); mesh X = -simulation X. "
                           "Spawn is the origin; heading 0 looks down -z.",
            "bounds_simulation_xz": list(self.bounds),
            "lattice_step_m": self.shore_step, "land_step_m": CELL, "open_water_step_m": 2 * CELL,
            "spawn": {"position": [0, 0], "heading_radians": 0,
                      "clear_run_m": self.spawn_clear_run_m, "role": self.spawn_role},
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
            "limits": ["Geography only: no buildings, berths, craft, residents or lights",
                       "Outside the rectangle is collision shore",
                       "Some water bodies are not joined to the spawn (see counts); no site is placed in them"],
        }
        (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + '\n', newline='\n')
        return manifest


def bake(seed, output, shore_step=CELL):
    world = AtlasWorld(seed, shore_step).build()
    return world.write(output)
