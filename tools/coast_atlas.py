#!/usr/bin/env python3
"""G1a coast-and-capacity atlas: overhead prototype of the invented-coastline generator.

Runs the native generator (src/worldgen/coast.h), which implements Pipeline steps 1-4 of
docs/PROCEDURAL_WORLD_PLAN.md: a height field around a halo, islands, hull clearance, shelter,
through-passages, a journey proof and settlement capacity. This tool adds the bounded retries,
fixtures and PNG/JSON output. tests/tools/plain_coast.py holds the plain definitions it is tested with. The shipped archipelago bake (tools/generate_archipelago.py) is not
touched and stays the comparison baseline.

    python3 tools/coast_atlas.py --out build/coast_atlas
    python3 tools/coast_atlas.py --seeds 1,5,9-12 --out build/coast_atlas_custom

Determinism: noise uses integer hashing and fixed-point interpolation; floats are used only for
controls and low-resolution composition (IEEE +,-,*,/ and sqrt) and are quantized to integers
before any threshold or ordering. Timings are written to timings.json only.
"""
import argparse
import ctypes
import functools
import hashlib
import json
import math
import struct
import sys
import time
import zlib
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from worldgen import bind

RECIPE = 'coast-atlas-1'
M32 = 0xFFFFFFFF

# ---------------------------------------------------------------------------------------------
# The single constants block. G0 mirrors docs/PROCEDURAL_WORLD_PLAN.md "G0 quality contract";
# DERIVED holds the G1 interpretations that G0 leaves open (reported as open questions).
# ---------------------------------------------------------------------------------------------
G0 = {
    'crop_m': 6000, 'halo_m': 1000,
    'hull_radius_player_m': 6, 'hull_radius_fishing_m': 10, 'shore_clearance_m': 12,
    'turn_radius_m': 30,
    'island_area_m2': 250000, 'island_breadth_m': 300, 'island_min_count': 3,
    'passage_width_min_m': 40, 'passage_width_max_m': 250, 'passage_bank_m': 300,
    'passage_length_m': 400, 'passage_open_factor': 2,
    'journey_min_passages': 2, 'journey_min_islands': 3, 'boundary_clear_m': 50,
    'village_count': (2, 4), 'village_frontage_m': 150, 'village_shelf_m2': 20000,
    'village_shelf_reach_m': 150,
    'marina_count': (3, 6), 'marina_pier_m': 120,
    'fishing_count': (1, 2), 'fishing_quay_m': 80,
    'boathouse_min': 15, 'boathouse_shore_m': 30,
    'building_plinth_m': 4,
    'discovery_seeds': 16, 'heldout_seeds': 16,
}
DERIVED = {
    # G1c fine detail, applied to the elevation field after sea level so the large-scale layout
    # stays put: shoreline indentation at 30-150 m (lattice spacings in cells) fading with
    # |elevation|, and a skerry scatter (spacing = jittered site block in cells).
    'fine': {'shore_band_mm': 3000, 'amp_mm': (1800, 2800, 2400), 'spacing_cells': (3, 5, 9),
             'skerry_block_cells': 4, 'skerry_p_permille': 700, 'strait_reach_cells': 20, 'protect_cells': 18, 'variants': 3,
             'shore_protect_cells': 10, 'skerry_depth_mm': 5500,
             'skerry_peak_mm': 1400, 'skerry_radius_cells': (0, 1, 2, 3), 'land_window_cells': 30,
             'cluster_cells': 14},
    'enclose_radius_m': 400,       # a direction is "enclosed" if land lies within this reach
    # Absolute, role-aware shelter, read at the hull-clear water in front of a site: longest
    # free fetch over eight directions at most `fetch_m`, and at least `enclosed` of the eight
    # directions blocked by land within enclose_radius_m. Replaces G1a's median-fetch proxy.
    'shelter': {'village': {'fetch_m': 600, 'enclosed': 6},
                'marina': {'fetch_m': 500, 'enclosed': 6},
                'fishing': {'fetch_m': 800, 'enclosed': 5}},
    'exposed_fetch_m': 2000,       # open water a fishing approach must reach (10 m hull)
    'cell_m': 16,                  # coarse lattice
    'relief_max_m': 35,            # scale for slope: highest land cell stands this far above sea
    'building_footprint_m': 12,    # slope limit = plinth / footprint
    'gentle_slope': 0.2,           # boathouse shore
    'ray_count': 16, 'bank_opposition_rays': 6,   # banks: hits >= 6/16 turns apart (135 deg)
    'fetch_cap_m': 3000,
    'skeleton_gap_cells': 0,
    'retry_limit': 6,
    'halo_m': 1500,                # generated halo (G0 minimum 1000 m)
    'halo_taper_m': 450,           # land fades to sea over the outermost ring of the halo
    'opening_search_m': 400,
    'parallel_min_passages': 4, 'parallel_share': 0.85, 'parallel_angle_deg': 10,
    'parallel_straightness': 0.97, 'parallel_width_cv': 0.25,
    'site_cap': {'village': 8, 'marina': 12, 'fishing': 4, 'boathouse': 30},
    # Chebyshev spacing between sites of one role, and between sites of different roles (so a
    # frontage is never counted twice); villages stay at least 400 m apart.
    'separation_m': {'village': 450, 'marina': 256, 'fishing': 256, 'boathouse': 96,
                     'cross_role': 192, 'boathouse_cross': 64},
    'island_min_crop_fraction': 1.0,   # area inside the crop must itself reach the area floor
}
DISCOVERY_SEEDS = tuple(range(1, 17))
HELDOUT_SEEDS = tuple(range(101, 117))
SLOPE_MAX = G0['building_plinth_m'] / DERIVED['building_footprint_m']


def hash32(seed, a, b):
    h = (seed * 0x9E3779B1 + a * 0x85EBCA77 + b * 0xC2B2AE3D) & M32
    h ^= h >> 15
    h = (h * 0x2C1B3C6D) & M32
    h ^= h >> 12
    h = (h * 0x297A2D39) & M32
    h ^= h >> 15
    return h


def derive_seed(seed, index):
    return hash32(seed & M32, 0x51ED, index)


class Grid:
    """Padded square lattice: interior x,y in 1..N, border ring (class 2) around it."""

    def __init__(self, crop_cells, halo_cells, cell_m=16):
        self.C = crop_cells
        self.Hc = halo_cells
        self.N = crop_cells + 2 * halo_cells
        self.S = self.N + 2
        self.P = self.S * self.S
        self.c0 = 1 + halo_cells
        self.c1 = self.c0 + crop_cells
        self.cell = cell_m
        self.c = CGrid(crop_cells, halo_cells, cell_m)

    def cells(self, metres):
        return max(1, -(-metres // self.cell))

    def xy(self, i):
        return i % self.S, i // self.S


# ---------------------------------------------------------------------------------------------
# Image helpers (palette PNG, 3x5 font)
# ---------------------------------------------------------------------------------------------
PALETTE = [
    (20, 28, 40),      # 0 background / text shadow
    (44, 86, 118),     # 1 water, not hull-clear for the 6 m craft
    (72, 134, 170),    # 2 water, hull-clear for 6 m
    (104, 168, 196),   # 3 water, hull-clear for 10 m
    (150, 142, 118),   # 4 land: skerry / small
    (96, 82, 70),      # 5 land: touches halo perimeter (unresolved)
    (118, 160, 92), (178, 150, 84), (150, 110, 150), (96, 170, 150),
    (190, 120, 100), (130, 140, 190), (200, 180, 110), (110, 120, 80),   # 6..13 island hues
    (255, 226, 70),    # 14 passage corridor
    (235, 50, 50),     # 15 journey path
    (255, 255, 255),   # 16 village
    (0, 235, 235),     # 17 marina
    (255, 140, 0),     # 18 fishing harbour
    (255, 0, 255),     # 19 boathouse group
    (245, 245, 245),   # 20 text
    (70, 70, 74),      # 21 grid / frame
    (30, 200, 80),     # 22 accept
    (230, 70, 70),     # 23 reject
    (90, 40, 40),      # 24 halo shade (unused in crop render)
]
ROLE_COLOUR = {'village': 16, 'marina': 17, 'fishing': 18, 'boathouse': 19}

FONT = {
    '0': '111101101101111', '1': '010110010010111', '2': '111001111100111',
    '3': '111001111001111', '4': '101101111001001', '5': '111100111001111',
    '6': '111100111101111', '7': '111001001001001', '8': '111101111101111',
    '9': '111101111001111', 'A': '010101111101101', 'B': '110101110101110',
    'C': '011100100100011', 'D': '110101101101110', 'E': '111100110100111',
    'F': '111100110100100', 'G': '011100101101011', 'H': '101101111101101',
    'I': '111010010010111', 'J': '001001001101010', 'K': '101101110101101',
    'L': '100100100100111', 'M': '101111111101101', 'N': '110101101101101',
    'O': '010101101101010', 'P': '110101110100100', 'Q': '010101101111011',
    'R': '110101110101101', 'S': '011100010001110', 'T': '111010010010010',
    'U': '101101101101111', 'V': '101101101101010', 'W': '101101111111101',
    'X': '101101010101101', 'Y': '101101010010010', 'Z': '111001010100111',
    '-': '000000111000000', ':': '000010000010000', '.': '000000000000010',
    '/': '001001010100100', ' ': '000000000000000', '+': '000010111010000',
}


class Canvas:
    def __init__(self, w, h, fill=0):
        self.w = w
        self.h = h
        self.px = bytearray([fill]) * (w * h)

    def rect(self, x, y, w, h, c):
        for yy in range(max(0, y), min(self.h, y + h)):
            lo = max(0, x)
            hi = min(self.w, x + w)
            if hi > lo:
                self.px[yy * self.w + lo:yy * self.w + hi] = bytes([c]) * (hi - lo)

    def text(self, x, y, s, c=20, scale=1):
        for ch in s.upper():
            bits = FONT.get(ch, FONT[' '])
            for r in range(5):
                for q in range(3):
                    if bits[r * 3 + q] == '1':
                        self.rect(x + q * scale, y + r * scale, scale, scale, c)
            x += 4 * scale

    def blit(self, other, x, y):
        for r in range(other.h):
            if 0 <= y + r < self.h:
                lo = max(0, x)
                hi = min(self.w, x + other.w)
                if hi > lo:
                    s = r * other.w + (lo - x)
                    self.px[(y + r) * self.w + lo:(y + r) * self.w + hi] = other.px[s:s + hi - lo]

    def crop(self, x, y, w, h):
        out = Canvas(w, h)
        for r in range(h):
            s = (y + r) * self.w + x
            out.px[r * w:(r + 1) * w] = self.px[s:s + w]
        return out

    def png(self):
        def chunk(kind, data):
            return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
        raw = b''.join(b'\0' + bytes(self.px[r * self.w:(r + 1) * self.w]) for r in range(self.h))
        plte = b''.join(bytes(c) for c in PALETTE)
        return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', self.w, self.h, 8, 3, 0, 0, 0))
                + chunk(b'PLTE', plte) + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


# ---------------------------------------------------------------------------------------------
# The native generator (src/worldgen/coast.h), which holds the same numbers as G0 and DERIVED
# ---------------------------------------------------------------------------------------------
I32, U8, NUMBER, FLAG = ctypes.c_int32, ctypes.c_uint8, ctypes.c_double, ctypes.c_bool
INTS, BYTES = ctypes.POINTER(I32), ctypes.POINTER(U8)
ROLES = ('village', 'marina', 'fishing', 'boathouse')
CONTROLS = (('coverage', 'clustering', 'scale_exponent', 'grain_aspect', 'ridge_strength', 'inlet_reach',
             'exposure', 'detail'),
            ('cluster_count', 'scale_max_m', 'grain_deg', 'exposure_deg', 'grain_wave_m'))


class CGrid(ctypes.Structure):
    _fields_ = [(k, I32) for k in ('crop', 'halo', 'cell')]


class CControls(ctypes.Structure):
    _fields_ = [(k, NUMBER) for k in CONTROLS[0]] + [(k, I32) for k in CONTROLS[1]]


class CSite(ctypes.Structure):
    _fields_ = [(k, I32) for k in ('x', 'y', 'score', 'approach')]


class CSites(ctypes.Structure):
    _fields_ = [('sites', CSite * 30)] + [(k, I32) for k in ('count', 'candidates', 'separated')]


class CIsland(ctypes.Structure):
    _fields_ = [(k, I32) for k in ('cells', 'crop_cells', 'breadth_m')] + [('halo', FLAG), ('substantial', FLAG)]


class CPassage(ctypes.Structure):
    _fields_ = [('mid', I32), ('ends', I32 * 2), ('length_m', I32), ('width_m', I32), ('angle_deg', I32),
                ('banks', I32 * 2), ('component', I32), ('first', I32), ('count', I32),
                ('straightness', NUMBER), ('separating', FLAG)]


class CJourney(ctypes.Structure):
    _fields_ = [(k, I32) for k in ('fault', 'role', 'launch', 'component', 'passages', 'islands')] + [
        ('grid_like', FLAG)]


class Coast(ctypes.Structure):
    _fields_ = [('grid', CGrid), ('side', I32), ('cells', I32), ('height', INTS), ('kind', BYTES),
                ('land', INTS), ('clear_m', INTS), ('pass6', BYTES), ('pass10', BYTES), ('open', INTS),
                ('fetch', INTS), ('enclosed', BYTES), ('islands', ctypes.POINTER(CIsland)),
                ('passages', ctypes.POINTER(CPassage)), ('passage_cells', INTS), ('path', INTS)] + [
                    (k, I32) for k in ('island_count', 'passage_count', 'path_count', 'water_bodies',
                                       'open_bodies', 'median_fetch')] + [
        ('roles', CSites * 4), ('journey', CJourney), ('islands_ok', FLAG), ('journey_ok', FLAG),
        ('capacity_ok', FLAG), ('controls', CControls), ('seed', ctypes.c_uint32)] + [
            (k, I32) for k in ('sea_level', 'variants', 'skerries')] + [('detail_withheld', FLAG)]


@functools.cache
def library():
    seed, coast = ctypes.c_uint32, ctypes.POINTER(Coast)
    return bind((
        ('coast_candidate', I32, [CGrid, seed, I32, FLAG, coast]),
        ('coast_analyse', I32, [CGrid, INTS, I32, I32, coast]),
        ('coast_free', None, [coast]),
        ('coast_heights', I32, [CGrid, seed, INTS, INTS]),
        ('coast_fine_shore', I32, [CGrid, seed, ctypes.c_char_p, INTS, INTS]),
        ('coast_skerries', I32, [CGrid, seed, ctypes.c_char_p, INTS, INTS]),
        ('coast_distance', I32, [CGrid, ctypes.c_char_p, ctypes.POINTER(ctypes.c_int64)])))


def checked(status):
    if status == 1:
        raise ValueError('the coast generator refuses this grid or launch')
    if status:
        raise MemoryError('coast generator')


def edt_squared(source, grid):
    """Squared distance in cells to the nearest marked cell."""
    out = (ctypes.c_int64 * grid.P)()
    checked(library().coast_distance(grid.c, bytes(source), out))
    return list(out)


def add_shore_detail(grid, elev, seed, protect=None):
    """ELEV with small coves and points, except near the marked cells of PROTECT."""
    out = (I32 * grid.P)()
    checked(library().coast_fine_shore(grid.c, seed, None if protect is None else bytes(protect),
                                       (I32 * grid.P)(*elev), out))
    return list(out)


def add_skerries(grid, elev, seed, protect):
    """(ELEV with skerries, statistics); none stands near the marked cells of PROTECT."""
    out, count = (I32 * grid.P)(*elev), I32()
    checked(library().coast_skerries(grid.c, seed, bytes(protect), out, count))
    return list(out), {'skerries': count.value}


def analyze_field(grid, elev, launch=None, options=None):
    """The geography of a height field (mm above sea; <= 0 is water): see `described`.

    LAUNCH is a padded (x, y). `options` may override boundary_clear_m for fixtures."""
    coast, t0 = Coast(), time.perf_counter()
    cell = -1 if launch is None else launch[1] * grid.S + launch[0]
    checked(library().coast_analyse(grid.c, (I32 * grid.P)(*elev), cell,
                                    (options or {}).get('boundary_clear_m', G0['boundary_clear_m']), coast))
    try:
        return described(grid, coast, time.perf_counter() - t0)
    finally:
        library().coast_free(coast)


def described(grid, coast, seconds):
    """COAST as {'diag': JSON diagnostics, 'arrays': lists for the bake, 'elev', 'timing'}."""
    S, P, cell = grid.S, grid.P, grid.cell
    # A tiny islet far down the order is not worth a line.
    islands = [{'id': n, 'area_m2': i.cells * cell * cell, 'breadth_m': i.breadth_m, 'halo_unresolved': i.halo,
                'crop_area_m2': i.crop_cells * cell * cell, 'substantial': i.substantial}
               for n, i in enumerate(coast.islands[:coast.island_count], 1) if i.cells >= 40 or n <= 40]
    substantial = {i['id'] for i in islands if i['substantial']}
    passages = [{
        'id': n, 'mid': [p.mid % S, p.mid // S], 'ends': [[e % S, e // S] for e in p.ends],
        'length_m': p.length_m, 'width_m': p.width_m, 'angle_deg': p.angle_deg,
        'straightness': round(p.straightness, 3), 'banks': list(p.banks), 'separating': p.separating,
        'component6': p.component, 'cells': coast.passage_cells[p.first:p.first + p.count]}
        for n, p in enumerate(coast.passages[:coast.passage_count], 1)]
    sites = site_lists(coast.roles)
    stats = {role: {'candidate_cells': r.candidates, 'separated': r.separated}
             for role, r in zip(ROLES, coast.roles)}
    path = coast.path[:coast.path_count]
    journey = {'ok': coast.journey_ok, 'report': journey_report(coast.journey, passages, S, len(path)),
               'path_cells': path, 'grid_like': coast.journey.grid_like}
    journey['launch'] = journey['report']['launch']
    pass6, pass10 = (bytearray(ctypes.string_at(m, P)) for m in (coast.pass6, coast.pass10))
    diag = {
        'cell_m': cell, 'crop_cells': grid.C, 'halo_cells': grid.Hc,
        'land_components': coast.island_count, 'water_components': coast.water_bodies,
        'hull_clear_components_6m': coast.open_bodies,
        'hull_clear_cells_6m': sum(pass6), 'hull_clear_cells_10m': sum(pass10),
        'median_fetch_m': coast.median_fetch * cell // 8,
        'islands': [isl for isl in islands if isl['substantial'] or isl['area_m2'] >= 20000][:60],
        'substantial_ids': sorted(substantial),
        'passages': [{k: v for k, v in p.items() if k != 'cells'} for p in passages],
        'journey': journey['report'],
        'capacity': capacity_report(sites, stats),
        'sites': {role: [dict(x=s['x'], y=s['y'], score=s['score']) for s in lst]
                  for role, lst in sites.items()},
        'gates': {'islands': coast.islands_ok, 'journey': coast.journey_ok, 'capacity': coast.capacity_ok,
                  'diversity': not coast.journey.grid_like},
    }
    return {'diag': diag, 'elev': coast.height[:P], 'timing': {'coast': round(seconds, 3)},
            'arrays': {'fetch_max': coast.fetch[:P], 'enclosed': list(coast.enclosed[:P]),
                       'cls': bytearray(ctypes.string_at(coast.kind, P)), 'land_lab': coast.land[:P],
                       'dm': coast.clear_m[:P], 'pass6': pass6, 'pass10': pass10, 'passages': passages,
                       'journey': journey, 'sites': sites, 'substantial': substantial,
                       'touch': {n: True for n, i in enumerate(coast.islands[:coast.island_count], 1) if i.halo},
                       'islands': islands}}


def site_lists(roles):
    return {role: [dict(x=s.x, y=s.y, score=s.score, approach=s.approach) for s in r.sites[:r.count]]
            for role, r in zip(ROLES, roles)}


def site_table(sites):
    """The native form of {role: [site]}."""
    table = (CSites * 4)()
    for r, role in zip(table, ROLES):
        r.count = len(sites.get(role, ()))
        if r.count > len(r.sites):
            raise ValueError(f'more than {len(r.sites)} {role} sites')
        for n, s in enumerate(sites.get(role, ())):
            r.sites[n] = CSite(s['x'], s['y'], s['score'], s['approach'])
    return table


def packed(grid, arrays, elev=None):
    """The native form of `described`'s arrays, as far as coast_place and coast_routes read it."""
    P, launch = grid.P, arrays['journey'].get('launch')
    coast = Coast(grid=grid.c, side=grid.S, cells=P, roles=site_table(arrays['sites']))
    coast.journey.launch = launch['y'] * grid.S + launch['x'] if launch else -1
    # Each of these assignments keeps the array alive with the structure.
    if elev is not None:
        coast.height = (I32 * P)(*elev)
    coast.clear_m, coast.fetch = (I32 * P)(*arrays['dm']), (I32 * P)(*arrays['fetch_max'])
    coast.kind, coast.pass6, coast.pass10 = ((U8 * P).from_buffer_copy(arrays[k])
                                             for k in ('cls', 'pass6', 'pass10'))
    passages, cells = [], []
    for p in arrays['passages']:
        passages.append(CPassage(banks=(I32 * 2)(*p['banks']), separating=p['separating'], first=len(cells),
                                 count=len(p['cells'])))
        cells += p['cells']
    coast.passages, coast.passage_count = (CPassage * len(passages))(*passages), len(passages)
    coast.passage_cells = (I32 * len(cells))(*cells)
    return coast


def journey_report(j, passages, S, path):
    ps = [p for p in passages if p['separating'] and p['component6'] == j.component] if j.launch >= 0 else []
    reason = (None, 'no launch site (no village or marina candidate)',
              'launch is not in a hull-clear component',
              'launch component reaches %d separating passages' % j.passages,
              'passages separate only %d substantial islands' % j.islands)[j.fault]
    report = {'ok': j.fault == 0, 'launch': None, 'passages': [p['id'] for p in ps],
              'islands': sorted({b for p in ps for b in p['banks']}), 'path': path,
              'reason': (reason or '') + ' grid-like parallel tracks' if j.grid_like else reason}
    if j.launch >= 0:
        report['launch'] = {'role': 'given' if j.role < 0 else ROLES[j.role], 'x': j.launch % S,
                            'y': j.launch // S, 'component6': j.component}
        report['grid_like'] = j.grid_like
    return report


def capacity_report(sites, stats):
    counts = {role: len(v) for role, v in sites.items()}
    targets = {'village': G0['village_count'], 'marina': G0['marina_count'],
               'fishing': G0['fishing_count'], 'boathouse': (G0['boathouse_min'], None)}
    # a role is short when its spaced sites (before the cap) miss the G0 minimum
    separated = {role: stats[role]['separated'] for role in sites}
    short = [r for r, t in targets.items() if separated[r] < t[0]]
    return {'counts': counts, 'separated': separated,
            'candidate_cells': {r: stats[r]['candidate_cells'] for r in sites},
            'minimum': {r: t[0] for r, t in targets.items()},
            'target': {r: list(t) for r, t in targets.items()},
            'short': short, 'ok': not short}


# ---------------------------------------------------------------------------------------------
# Adversarial fixtures: synthetic fields through the same analysis
# ---------------------------------------------------------------------------------------------
FIXTURE_CROP = 160
FIXTURE_HALO = 63


class Painter:
    """Paint land on the halo lattice using zero-based interior coordinates."""

    def __init__(self):
        self.grid = Grid(FIXTURE_CROP, FIXTURE_HALO, 16)
        self.mask = bytearray(self.grid.P)

    def rect(self, x0, y0, x1, y1, value=1):
        S = self.grid.S
        for y in range(y0, y1):
            base = (y + 1) * S + 1
            self.mask[base + x0:base + x1] = bytes([value]) * (x1 - x0)

    def disc(self, cx, cy, r):
        S = self.grid.S
        for y in range(cy - r, cy + r + 1):
            for x in range(cx - r, cx + r + 1):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                    self.mask[(y + 1) * S + x + 1] = 1

    def pad(self, x, y):
        """Padded-lattice (x, y) of a zero-based interior coordinate."""
        return (x + 1, y + 1)

    def finish(self):
        grid = self.grid
        for i in range(grid.P):
            x, y = grid.xy(i)
            if x < 1 or y < 1 or x > grid.N or y > grid.N:
                self.mask[i] = 2
        water = bytearray(1 if v == 0 else 0 for v in self.mask)
        sq = edt_squared(water, grid)
        elev = [0] * grid.P
        for i, v in enumerate(self.mask):
            if v == 1:
                elev[i] = min(sq[i], 60) * 500
            else:
                elev[i] = -1000
        return grid, elev


def _row_triple(p, y0=90, y1=150, gap=6):
    p.rect(70, y0, 110, y1)
    p.rect(110 + gap, y0, 150 + gap, y1)
    p.rect(150 + 2 * gap, y0, 190 + 2 * gap, y1)


def fixture_triple():
    """Positive control: three islands separated by two hull-clear through-passages."""
    p = Painter()
    _row_triple(p)
    grid, elev = p.finish()
    return grid, elev, p.pad(100, 74), {}


def fixture_open_sea():
    """Bare open-sea archipelago: three exposed blocks and scattered rocks, no sheltered water."""
    p = Painter()
    _row_triple(p)
    for n in range(10):
        x = 20 + hash32(11, n, 1) % 200
        y = 20 + hash32(11, n, 2) % 60
        p.rect(x, y, x + 3, y + 3)       # rocks well north of the islands and the launch
    grid, elev = p.finish()
    return grid, elev, p.pad(100, 74), {}


def fixture_blob():
    p = Painter()
    p.disc(143, 143, 40)
    for n in range(24):
        x = 40 + hash32(7, n, 1) % 200
        y = 40 + hash32(7, n, 2) % 200
        if (x - 143) ** 2 + (y - 143) ** 2 > 60 ** 2:
            p.rect(x, y, x + 2 + n % 3, y + 2 + n % 2)
    grid, elev = p.finish()
    return grid, elev, p.pad(80, 80), {}


def fixture_pond():
    p = Painter()
    _row_triple(p)
    p.rect(84, 112, 96, 124, 0)          # enclosed lake inside the first island
    grid, elev = p.finish()
    return grid, elev, p.pad(90, 118), {}


def fixture_pinch():
    p = Painter()
    p.rect(70, 90, 110, 150)
    p.rect(112, 90, 152, 150)            # two-cell (32 m) channel: below the 6 m envelope
    p.rect(154, 90, 194, 150)
    grid, elev = p.finish()
    return grid, elev, p.pad(100, 74), {}


def fixture_cropped():
    p = Painter()
    _row_triple(p)
    # ribbons outside the crop join the outer two blocks into one halo component, so the crop
    # shows three islands while the halo has two
    p.rect(30, 100, 70, 104)
    p.rect(30, 30, 34, 104)
    p.rect(30, 30, 255, 34)
    p.rect(251, 30, 255, 120)
    p.rect(202, 116, 255, 120)
    grid, elev = p.finish()
    return grid, elev, p.pad(100, 74), {}


def fixture_boundary():
    p = Painter()
    _row_triple(p, 80, 140)
    p.rect(20, 170, 219, 176)            # wall with its only gap inside the 50 m boundary strip
    grid, elev = p.finish()
    return grid, elev, p.pad(100, 200), {}


def fixture_parallel():
    p = Painter()
    x = 70
    for _ in range(5):
        p.rect(x, 90, x + 20, 170)
        x += 26
    grid, elev = p.finish()
    return grid, elev, p.pad(100, 74), {}


FIXTURES = {
    'triple': (fixture_triple, None),
    'open_sea_archipelago': (fixture_open_sea, 'capacity'),
    'dominant_blob': (fixture_blob, 'islands'),
    'enclosed_pond': (fixture_pond, 'journey'),
    'pinched_channel': (fixture_pinch, 'journey'),
    'cropped_land': (fixture_cropped, 'islands'),
    'boundary_shortcut': (fixture_boundary, 'journey'),
    'parallel_tracks': (fixture_parallel, 'diversity'),
}


def run_fixture(name, options=None):
    builder, _ = FIXTURES[name]
    grid, elev, launch, opts = builder()
    opts = dict(opts, **(options or {}))
    res = analyze_field(grid, elev, launch, opts)
    return res['diag'], res, grid


# ---------------------------------------------------------------------------------------------
# Candidate loop and drawing
# ---------------------------------------------------------------------------------------------
def crop_hash(grid, cls):
    h = hashlib.sha256()
    for y in range(grid.c0, grid.c1):
        h.update(bytes(cls[y * grid.S + grid.c0:y * grid.S + grid.c1]))
    return h.hexdigest()


def render_map(grid, res, scale=1, label=None):
    """Draw the crop as a Canvas (palette indices), overlays at `scale` pixels per cell."""
    a = res['arrays']
    cls, lab, dm = a['cls'], a['land_lab'], a['dm']
    S = grid.S
    n = grid.C * scale
    cv = Canvas(n, n)
    sub = a['substantial']
    for y in range(grid.C):
        yy = grid.c0 + y
        row = bytearray()
        for x in range(grid.C):
            i = yy * S + grid.c0 + x
            if cls[i] == 1:
                lid = lab[i]
                if lid in sub:
                    c = 6 + (lid - 1) % 8
                elif a['touch'].get(lid):
                    c = 5
                else:
                    c = 4
            elif a['pass10'][i]:
                c = 3
            elif a['pass6'][i]:
                c = 2
            else:
                c = 1
            row.extend(bytes([c]) * scale)
        for r in range(scale):
            cv.px[(y * scale + r) * n:(y * scale + r + 1) * n] = row

    def put(i, c, size=1):
        x = (i % S - grid.c0) * scale
        y = (i // S - grid.c0) * scale
        cv.rect(x - (size - 1) // 2 * scale // 1, y - (size - 1) // 2 * scale // 1, size * scale, size * scale, c)
    for p in a['passages']:
        for i in p['cells']:
            put(i, 14)
    for i in a['journey']['path_cells']:
        put(i, 15)
    for role in ('boathouse', 'fishing', 'marina', 'village'):
        size = 2 if role == 'boathouse' else 4
        for s in a['sites'][role]:
            i = s['y'] * S + s['x']
            put(i, 0, size + 2)
            put(i, ROLE_COLOUR[role], size)
    launch = a['journey'].get('launch')
    if launch:
        x = (launch['x'] - grid.c0) * scale
        y = (launch['y'] - grid.c0) * scale
        cv.rect(x - 3, y - 3, 7, 7, 15)
        cv.rect(x - 1, y - 1, 3, 3, 20)
    # island ids at centroids of substantial islands (crop part)
    sums = {}
    for y in range(grid.C):
        for x in range(grid.C):
            lid = lab[(grid.c0 + y) * S + grid.c0 + x]
            if lid in sub:
                s = sums.setdefault(lid, [0, 0, 0])
                s[0] += x
                s[1] += y
                s[2] += 1
    for lid, (sx, sy, cnt) in sorted(sums.items()):
        cv.text(sx * scale // cnt - 2, sy * scale // cnt - 3, str(lid), 20, 1 if scale < 2 else 2)
    if label:
        cv.rect(0, 0, 4 * len(label) * (1 if scale < 2 else 2) + 3, 9 if scale < 2 else 14, 0)
        cv.text(2, 2, label, 20, 1 if scale < 2 else 2)
    return cv


def legend_canvas(width):
    cv = Canvas(width, 44, 0)
    items = [(2, 'WATER 6M CLEAR'), (3, 'WATER 10M CLEAR'), (1, 'WATER OTHER'), (4, 'SKERRY'),
             (5, 'HALO EDGE LAND'), (6, 'ISLAND ID'), (14, 'PASSAGE'), (15, 'JOURNEY'),
             (16, 'VILLAGE'), (17, 'MARINA'), (18, 'FISHING'), (19, 'BOATHOUSE')]
    x = 4
    y = 4
    for c, name in items:
        w = 12 + 4 * len(name) + 8
        if x + w > width:
            x = 4
            y += 12
        cv.rect(x, y, 8, 6, c)
        cv.text(x + 11, y + 1, name, 20)
        x += w
    return cv


def candidate_grid(cell_m, crop_m=None, halo_m=None):
    crop = (crop_m or G0['crop_m']) // cell_m
    halo = -(-(halo_m or DERIVED['halo_m']) // cell_m)
    return Grid(crop, halo, cell_m)


def candidate_elevation(seed, index, grid, detail=True):
    """Elevation field of candidate `index` of `seed`, before skerries (shore detail optional)."""
    cseed, elev = derive_seed(seed, index), (I32 * grid.P)()
    checked(library().coast_heights(grid.c, cseed, elev, I32()))
    return add_shore_detail(grid, elev, cseed) if detail else list(elev)


def land_blocks(grid, elev, block_m=128):
    """Crop land mask downsampled to block_m cells: a block is land when at least half is."""
    b = max(1, block_m // grid.cell)
    S = grid.S
    out = []
    for by in range(grid.C // b):
        for bx in range(grid.C // b):
            n = 0
            for y in range(grid.c0 + by * b, grid.c0 + (by + 1) * b):
                row = y * S + grid.c0 + bx * b
                n += sum(1 for v in elev[row:row + b] if v > 0)
            out.append(2 * n >= b * b)
    return out


def mask_iou(a, b):
    both = sum(1 for x, y in zip(a, b) if x and y)
    either = sum(1 for x, y in zip(a, b) if x or y)
    return both / either if either else 1.0


def run_candidate(seed, index, cell_m, crop_m=None, halo_m=None, detail=True):
    """(attempt for the diagnostics, what `described` returns, grid) of one candidate."""
    grid, coast, t0 = candidate_grid(cell_m, crop_m, halo_m), Coast(), time.perf_counter()
    checked(library().coast_candidate(grid.c, seed & M32, index, detail, coast))
    try:
        res = described(grid, coast, time.perf_counter() - t0)
        controls = {k: getattr(coast.controls, k) for group in CONTROLS for k in group}
        fine = {}
        if coast.variants:
            fine = {'variants_tried': coast.variants, 'withheld': coast.detail_withheld, 'skerries': coast.skerries}
        cseed, sea = coast.seed, coast.sea_level
    finally:
        library().coast_free(coast)
    diag = res['diag']
    reasons = []
    g = diag['gates']
    if not g['islands']:
        reasons.append('islands: %d substantial (need %d)' % (len(diag['substantial_ids']),
                                                              G0['island_min_count']))
    if not diag['journey']['ok'] or not g['diversity']:
        reasons.append('journey: ' + (diag['journey']['reason'] or 'failed'))
    if not g['capacity']:
        reasons.append('capacity: short of ' + ','.join(diag['capacity']['short']))
    attempt = {'index': index, 'derived_seed': cseed, 'controls': controls, 'sea_level': sea, 'detail': fine,
               'crop_hash': crop_hash(grid, res['arrays']['cls']), 'accepted': not reasons,
               'reasons': reasons, 'analysis': diag}
    return attempt, res, grid


def process_seed(args):
    seed, cell_m, retries, out_dir = args[:4]
    detail = args[4] if len(args) > 4 else True
    attempts = []
    tiles = {}
    timings = []
    accepted = None
    first_tile = final_tile = None
    for index in range(retries + 1):
        attempt, res, grid = run_candidate(seed, index, cell_m, detail=detail)
        timings.append({'index': index, **res['timing']})
        label = 'S%d A%d %s' % (seed, index, 'OK' if attempt['accepted'] else 'FAIL')
        tile = render_map(grid, res, 1, label)
        tiles[index] = bytes(tile.px)
        attempts.append(attempt)
        if index == 0:
            first_tile = (tile.w, bytes(tile.px))
        if attempt['accepted'] or index == retries:
            accepted = index if attempt['accepted'] else None
            final_index = index
            full = render_map(grid, res, 2, label)
            break
    final_tile = (grid.C, tiles[final_index])
    iou = None
    if detail:
        base = candidate_elevation(seed, final_index, grid, False)
        iou = round(mask_iou(land_blocks(grid, base), land_blocks(grid, res['elev'])), 4)
    doc = {'recipe': RECIPE, 'seed': seed, 'cell_m': cell_m, 'retry_limit': retries,
           'thresholds': {'g0': G0, 'derived': DERIVED},
           'accepted_candidate': accepted, 'final_candidate': final_index, 'detail_iou_128m': iou,
           'attempts': attempts}
    canonical = json.dumps(doc, sort_keys=True, default=list)
    doc['output_hash'] = hashlib.sha256(canonical.encode()).hexdigest()
    out = Path(out_dir)
    (out / 'seeds').mkdir(parents=True, exist_ok=True)
    (out / 'seeds' / ('seed-%03d.json' % seed)).write_text(json.dumps(doc, indent=1, sort_keys=True,
                                                                      default=list) + '\n')
    sheet = Canvas(full.w, full.h + 44)
    sheet.blit(full, 0, 0)
    sheet.blit(legend_canvas(full.w), 0, full.h)
    (out / 'seeds' / ('seed-%03d.png' % seed)).write_bytes(sheet.png())
    return {'seed': seed, 'doc': doc, 'first_tile': first_tile, 'final_tile': final_tile,
            'timings': timings}


def compose_sheet(entries, key, title, side=4):
    """Contact sheet of `side` x `side` scale-1 tiles. key is 'first_tile' or 'final_tile'."""
    if not entries:
        return None
    tw = entries[0][key][0]
    gap = 6
    head = 12
    w = side * tw + (side + 1) * gap
    rows = -(-len(entries) // side)
    h = head + rows * (tw + gap) + gap
    cv = Canvas(w, h, 21)
    cv.text(gap, 4, title, 20)
    for n, e in enumerate(entries):
        x = gap + (n % side) * (tw + gap)
        y = head + gap + (n // side) * (tw + gap)
        tile = Canvas(tw, tw)
        tile.px[:] = e[key][1]
        cv.blit(tile, x, y)
    return cv


def compare_sheet(seeds, scale=4, window_m=1500):
    """Side-by-side crops (before | after G1c detail) of the accepted world of each seed.

    The window is the 1.5 km square where the detail changed the most land."""
    cells = window_m // DERIVED['cell_m']
    rows = []
    for seed in seeds:
        for index in range(DERIVED['retry_limit'] + 1):
            attempt, res, grid = run_candidate(seed, index, DERIVED['cell_m'])
            if attempt['accepted']:
                break
        base = analyze_field(grid, candidate_elevation(seed, index, grid, False))
        after = res['elev']
        before = candidate_elevation(seed, index, grid, False)
        S = grid.S
        step = 8
        scored = []
        for y in range(0, grid.C - cells, step):
            for x in range(0, grid.C - cells, step):
                diff = 0
                for yy in range(y, y + cells, 2):
                    r = (grid.c0 + yy) * S + grid.c0 + x
                    diff += sum(1 for u, v in zip(before[r:r + cells:2], after[r:r + cells:2])
                                if (u > 0) != (v > 0))
                scored.append((diff, x, y))
        scored.sort()
        _, wx, wy = scored[len(scored) * 3 // 4]
        pair = []
        for k, (r, label) in enumerate(((base, 'S%d G1A' % seed), (res, 'S%d G1C' % seed))):
            cv = render_map(grid, r, scale).crop(wx * scale, wy * scale, cells * scale,
                                                 cells * scale)
            cv.rect(0, 0, 4 * len(label) * 2 + 3, 14, 0)
            cv.text(2, 2, label, 20, 2)
            pair.append(cv)
        rows.append(pair)
    gap = 6
    w = 2 * cells * scale + 3 * gap
    h = len(rows) * (cells * scale + gap) + gap
    sheet = Canvas(w, h, 21)
    for n, (left, right) in enumerate(rows):
        y = gap + n * (cells * scale + gap)
        sheet.blit(left, gap, y)
        sheet.blit(right, 2 * gap + cells * scale, y)
    return sheet


def parse_seeds(text):
    seeds = []
    for part in text.split(','):
        if '-' in part:
            a, b = part.split('-')
            seeds.extend(range(int(a), int(b) + 1))
        elif part:
            seeds.append(int(part))
    return seeds


def summarize(name, results):
    n = len(results)
    first_ok = sum(1 for r in results if r['doc']['attempts'][0]['accepted'])
    acc = sum(1 for r in results if r['doc']['accepted_candidate'] is not None)
    tried = sum(len(r['doc']['attempts']) for r in results)

    def gate_count(gate, only_final=True):
        c = 0
        for r in results:
            a = r['doc']['attempts'][-1]['analysis']
            c += 1 if a['gates'][gate] else 0
        return c
    cap_attempts = [a['analysis']['capacity'] for r in results for a in r['doc']['attempts']]
    short_by_role = {role: sum(1 for c in cap_attempts if role in c['short'])
                     for role in ('village', 'marina', 'fishing', 'boathouse')}
    return {'set': name, 'seeds': [r['seed'] for r in results], 'count': n,
            'capacity_fail_attempts': sum(1 for c in cap_attempts if not c['ok']),
            'capacity_short_by_role': short_by_role,
            'first_attempt_accepted': first_ok, 'accepted_within_limit': acc,
            'attempts_total': tried,
            'journey_ok_final': gate_count('journey'), 'islands_ok_final': gate_count('islands'),
            'capacity_ok_final': gate_count('capacity'),
            'journey_ok_first': sum(1 for r in results
                                    if r['doc']['attempts'][0]['analysis']['gates']['journey']),
            'capacity_ok_first': sum(1 for r in results
                                     if r['doc']['attempts'][0]['analysis']['gates']['capacity']),
            'per_seed': [{'seed': r['seed'], 'accepted_candidate': r['doc']['accepted_candidate'],
                          'attempts': len(r['doc']['attempts']),
                          'detail_iou_128m': r['doc']['detail_iou_128m'],
                          'capacity': {k: r['doc']['attempts'][-1]['analysis']['capacity'][k]
                                       for k in ('counts', 'separated', 'target')},
                          'reasons': [a['reasons'] for a in r['doc']['attempts']],
                          'hash': r['doc']['output_hash']} for r in results]}


def run_set(name, seeds, args, out):
    work = [(s, args.cell, args.retries, str(out), not args.no_detail) for s in seeds]
    if args.jobs > 1:
        with ProcessPoolExecutor(max_workers=args.jobs) as pool:
            results = list(pool.map(process_seed, work))
    else:
        results = [process_seed(w) for w in work]
    return results


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--seeds', help='comma list/ranges; default runs the discovery and held-out sets')
    ap.add_argument('--out', default='build/coast_atlas')
    ap.add_argument('--cell', type=int, default=DERIVED['cell_m'])
    ap.add_argument('--retries', type=int, default=DERIVED['retry_limit'])
    ap.add_argument('--compare', help='write a before/after crop sheet for these seeds and exit')
    ap.add_argument('--no-detail', action='store_true',
                    help='G1a baseline: skip G1c shoreline detail and skerries')
    ap.add_argument('--jobs', type=int, default=0)
    args = ap.parse_args(argv)
    if args.jobs <= 0:
        import os
        args.jobs = max(1, min(8, os.cpu_count() or 1))
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    if args.compare:
        (out / 'compare-g1a-g1c.png').write_bytes(compare_sheet(parse_seeds(args.compare)).png())
        return 0
    sets = [('custom', parse_seeds(args.seeds))] if args.seeds else \
        [('discovery', list(DISCOVERY_SEEDS)), ('heldout', list(HELDOUT_SEEDS))]
    summaries = []
    all_timings = {}
    for name, seeds in sets:
        results = run_set(name, seeds, args, out)
        summaries.append(summarize(name, results))
        for r in results:
            all_timings[str(r['seed'])] = r['timings']
        for key, label in (('first_tile', 'FIRST ATTEMPTS'), ('final_tile', 'FINAL')):
            sheet = compose_sheet(results, key, '%s %s SEEDS %s' % (name, label,
                                                                   ','.join(str(s) for s in seeds[:1])
                                                                   + '-' + str(seeds[-1])))
            (out / ('atlas-%s-%s.png' % (name, 'first' if key == 'first_tile' else 'final'))
             ).write_bytes(sheet.png())
    (out / 'summary.json').write_text(json.dumps(summaries, indent=1, sort_keys=True) + '\n')
    (out / 'timings.json').write_text(json.dumps(all_timings, indent=1, sort_keys=True) + '\n')
    for s in summaries:
        print('%s: %d seeds, first attempt accepted %d, accepted within limit %d, journey(final) %d, '
              'capacity(final) %d, attempts %d, capacity-failing attempts %d %s'
              % (s['set'], s['count'], s['first_attempt_accepted'], s['accepted_within_limit'],
                 s['journey_ok_final'], s['capacity_ok_final'], s['attempts_total'],
                 s['capacity_fail_attempts'], s['capacity_short_by_role']))
    return 0


if __name__ == '__main__':
    sys.exit(main())
