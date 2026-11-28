#!/usr/bin/env python3
"""G1a coast-and-capacity atlas: overhead prototype of the invented-coastline generator.

Implements Pipeline steps 1-4 of docs/PROCEDURAL_WORLD_PLAN.md at atlas level with the standard
library only: a deterministic integer-lattice height field around a halo, island/water analysis,
hull-clearance, fetch/shelter, through-passages, a journey proof, settlement capacity, bounded
retries and PNG/JSON output. The shipped archipelago bake (tools/generate_archipelago.py) is not
touched and stays the comparison baseline.

    python3 tools/coast_atlas.py --out build/coast_atlas
    python3 tools/coast_atlas.py --seeds 1,5,9-12 --out build/coast_atlas_custom

Determinism: noise uses integer hashing and fixed-point interpolation; floats are used only for
controls and low-resolution composition (IEEE +,-,*,/ and sqrt) and are quantized to integers
before any threshold or ordering. Timings are written to timings.json only.
"""
import argparse
import hashlib
import heapq
import json
import math
import struct
import sys
import time
import zlib
from collections import deque
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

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


def unit(seed, tag, k=0):
    """Deterministic float in [0, 1) from integer hash; only used for sampled controls."""
    return (hash32(seed, tag, k) & 0xFFFF) / 65536.0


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

    def cells(self, metres):
        return max(1, -(-metres // self.cell))

    def xy(self, i):
        return i % self.S, i // self.S


# ---------------------------------------------------------------------------------------------
# Step 1: regional height field
# ---------------------------------------------------------------------------------------------
def smooth(f):
    return f * f * (3072 - 2 * f) >> 20


def fp_noise(seed, ux, uy, lu, lv):
    """Value noise 0..65535 at fixed-point (1/1024 cell) coordinates, lattice lu x lv (same units)."""
    ix, jx = divmod(ux, lu)
    iy, jy = divmod(uy, lv)
    sx = smooth(jx * 1024 // lu)
    sy = smooth(jy * 1024 // lv)
    a = hash32(seed, ix, iy)
    b = hash32(seed, ix + 1, iy)
    c = hash32(seed, ix, iy + 1)
    d = hash32(seed, ix + 1, iy + 1)
    top = (a & 0xFFFF) * (1024 - sx) + (b & 0xFFFF) * sx >> 10
    bot = (c & 0xFFFF) * (1024 - sx) + (d & 0xFFFF) * sx >> 10
    return top * (1024 - sy) + bot * sy >> 10


def iso_layer(seed, n, spacing):
    """Isotropic value noise over an n x n field, lattice `spacing` cells, as nested row lists."""
    off = hash32(seed, 7, 7) % spacing
    offy = hash32(seed, 8, 8) % spacing
    nl = (n + off) // spacing + 2
    nly = (n + offy) // spacing + 2
    table = [[hash32(seed, ix, iy) & 0xFFFF for ix in range(nl)] for iy in range(nly)]
    xi = []
    xs = []
    for x in range(n):
        i, f = divmod(x + off, spacing)
        xi.append(i)
        xs.append(smooth(f * 1024 // spacing))
    rows = []
    for y in range(n):
        i, f = divmod(y + offy, spacing)
        sy = smooth(f * 1024 // spacing)
        r0 = table[i]
        r1 = table[i + 1]
        row = []
        for x in range(n):
            ix = xi[x]
            sx = xs[x]
            top = r0[ix] * (1024 - sx) + r0[ix + 1] * sx >> 10
            bot = r1[ix] * (1024 - sx) + r1[ix + 1] * sx >> 10
            row.append(top * (1024 - sy) + bot * sy >> 10)
        rows.append(row)
    return rows


def sample_controls(seed):
    """Continuous generative controls, all sampled from the (candidate) seed."""
    u = lambda tag: unit(seed, 0xC0, tag)
    controls = {
        'coverage': round(0.30 + 0.22 * u(1), 3),
        'cluster_count': 9 + int(u(2) * 9),
        'clustering': round(u(3), 3),
        'scale_exponent': round(1.0 + 1.8 * u(4), 3),
        'scale_max_m': int(800 + 700 * u(5)),
        'grain_deg': int(u(6) * 64) * 180 // 64,
        'grain_aspect': round(1.3 + 2.4 * u(7), 3),
        'ridge_strength': round(0.15 + 0.45 * u(8), 3),
        'inlet_reach': round(0.4 + 0.6 * u(9), 3),
        'exposure': round(u(10), 3),
        'exposure_deg': int(u(11) * 360),
        'detail': round(0.5 + 1.0 * u(12), 3),
        'grain_wave_m': int(260 + 300 * u(13)),
    }
    return controls


def trig_fp(deg):
    r = math.radians(deg)
    return int(round(math.cos(r) * 1024)), int(round(math.sin(r) * 1024))


def build_field(seed, grid, controls):
    """Return interior heights (list of N*N ints, row-major) before sea level."""
    n = grid.N
    cell = grid.cell
    st = 4
    gn = (n + st - 1) // st + 2
    cs, sn = trig_fp(controls['grain_deg'])
    aspect = controls['grain_aspect']
    wave = controls['grain_wave_m'] / cell
    # cluster envelope -------------------------------------------------------------------
    k = controls['cluster_count']
    supers = 1 + int(unit(seed, 0xA1) * 3)
    centres = []
    margin = n * 0.12
    for s in range(supers):
        centres.append((margin + unit(seed, 0xA2, s) * (n - 2 * margin),
                        margin + unit(seed, 0xA3, s) * (n - 2 * margin)))
    spread = (600 + 2400 * (1 - controls['clustering'])) / cell
    gcs = math.cos(math.radians(controls['grain_deg']))
    gsn = math.sin(math.radians(controls['grain_deg']))
    bumps = []
    for j in range(k):
        sx, sy = centres[hash32(seed, 0xA4, j) % supers]
        cx = sx + (unit(seed, 0xA5, j) + unit(seed, 0xA6, j) - 1.0) * spread
        cy = sy + (unit(seed, 0xA7, j) + unit(seed, 0xA8, j) - 1.0) * spread
        rmin = 160.0
        rmax = float(controls['scale_max_m'])
        r = rmin * (rmax / rmin) ** (unit(seed, 0xA9, j) ** controls['scale_exponent'])
        r /= cell
        amp = 0.65 + 0.5 * unit(seed, 0xAA, j)
        bumps.append((cx, cy, r, amp))
    ex = math.cos(math.radians(controls['exposure_deg']))
    ey = math.sin(math.radians(controls['exposure_deg']))
    ridge_w = controls['ridge_strength']
    inlet = controls['inlet_reach']
    taper_cells = DERIVED['halo_taper_m'] / cell
    coarse = []
    sa = hash32(seed, 0xB0, 1)
    sb = hash32(seed, 0xB0, 2)
    sc = hash32(seed, 0xB0, 3)
    sd = hash32(seed, 0xB0, 4)
    lv = int(wave * 1024)
    lu = int(wave * aspect * 1024)
    for gy in range(gn):
        row = []
        y = gy * st
        for gx in range(gn):
            x = gx * st
            env = 0.0
            for cx, cy, r, amp in bumps:
                dx = x - cx
                dy = y - cy
                u_ = (dx * gcs + dy * gsn) / (r * (0.9 + 0.35 * aspect))
                v_ = (-dx * gsn + dy * gcs) / (r * 0.8)
                q = 1.0 - (u_ * u_ + v_ * v_)
                if q > 0:
                    env += amp * q * q
            ux = x * cs + y * sn + (1 << 22)
            uy = -x * sn + y * cs + (1 << 22)
            g1 = fp_noise(sa, ux, uy, lu, lv) / 65536.0
            g2 = fp_noise(sb, ux, uy, lu // 2, lv // 2) / 65536.0
            g3 = fp_noise(sa ^ 0x55, ux, uy, lu * 3, lv * 3) / 65536.0
            rg = fp_noise(sc, ux, uy, int(lu * 0.8), int(lv * 0.8)) / 65536.0
            ridge = 1.0 - abs(2.0 * rg - 1.0)
            # saddles: across-grain noise, high values drown the land between ridges
            sdl = fp_noise(sd, uy, ux, int(lv * 1.1), int(lu * 0.75)) / 65536.0
            saddle = 1.0 - abs(2.0 * sdl - 1.0)
            expo = ((x - n / 2) * ex + (y - n / 2) * ey) / (n / 2)
            edge = min(x, y, n - 1 - x, n - 1 - y)
            taper = max(0.0, 1.0 - edge / taper_cells)
            h = (0.6 * env + 0.8 * (g1 - 0.5) + 0.5 * (g2 - 0.5) + 0.35 * (g3 - 0.5)
                 + ridge_w * (ridge - 0.45) - inlet * 1.0 * saddle ** 4
                 - controls['exposure'] * 0.28 * expo - 1.2 * taper * taper)
            row.append(int(round(h * 65536)))
        coarse.append(row)
    # bilinear upsample to full resolution (integers)
    xi = [(x // st, x % st) for x in range(n)]
    horiz = []
    for row in coarse:
        horiz.append([row[gx] * (st - fx) + row[gx + 1] * fx for gx, fx in xi])
    heights = []
    d1 = iso_layer(hash32(seed, 0xB1, 1), n, max(3, int(round(190 / cell))))
    d2 = iso_layer(hash32(seed, 0xB1, 2), n, max(2, int(round(90 / cell))))
    wd1 = int(controls['detail'] * 0.16 * 65536)
    wd2 = int(controls['detail'] * 0.1 * 65536)
    for y in range(n):
        gy, fy = divmod(y, st)
        r0 = horiz[gy]
        r1 = horiz[gy + 1]
        a1 = d1[y]
        a2 = d2[y]
        heights.extend([(p * (st - fy) + q * fy >> 4) + ((a - 32768) * wd1 >> 16)
                        + ((b - 32768) * wd2 >> 16) for p, q, a, b in zip(r0, r1, a1, a2)])
    return heights


def elevation_field(grid, heights, coverage):
    """Pad, pick the sea level for the sampled crop coverage and return (elev_mm, sea)."""
    S, N = grid.S, grid.N
    crop = []
    for y in range(grid.c0, grid.c1):
        row = (y - 1) * N
        crop.extend(heights[row + grid.c0 - 1:row + grid.c1 - 1])
    crop.sort()
    sea = crop[min(len(crop) - 1, int((1.0 - coverage) * len(crop)))]
    top = max(max(heights), sea + 1)
    relief = DERIVED['relief_max_m'] * 1000
    elev = [0] * grid.P
    for y in range(N):
        base = (y + 1) * S + 1
        row = heights[y * N:(y + 1) * N]
        elev[base:base + N] = [(h - sea) * relief // (top - sea) if h > sea
                               else (h - sea) * relief // (top - sea) for h in row]
    return elev, sea


def in_strait(land, i, S, reach):
    """True when land lies within `reach` cells on both sides along any of four axes."""
    for step in (1, S, S + 1, S - 1):
        a = any(land[i + k * step] for k in range(1, reach + 1))
        if a and any(land[i - k * step] for k in range(1, reach + 1)):
            return True
    return False


def add_shore_detail(grid, elev, seed, protect=None):
    """Indent the shoreline: three octaves at 32/64/128 m (the middle one ridged so coves end
    in points), weighted by closeness to the shoreline. Integer-lattice noise. Cells within
    `shore_protect_cells` of `protect` (passages, path, site fronts) keep their G1a shore."""
    fine = DERIVED['fine']
    S, N = grid.S, grid.N
    band = fine['shore_band_mm']
    keep = summed_area(protect, grid) if protect is not None else None
    sp = fine['shore_protect_cells']
    layers = [iso_layer(hash32(seed, 0xD0, k), N, sp)
              for k, sp in enumerate(fine['spacing_cells'])]
    out = list(elev)
    for y in range(N):
        base = (y + 1) * S + 1
        l0, l1, l2 = layers[0][y], layers[1][y], layers[2][y]
        a0, a1, a2 = fine['amp_mm']
        for x in range(N):
            i = base + x
            e = elev[i]
            w = band - (e if e > 0 else -e)
            if w <= 0:
                continue
            if keep is not None and sp < x < N - sp - 1 and sp < y < N - sp - 1 \
                    and box_sum(keep, x + 1, y + 1, sp):
                continue
            ridged = 65535 - abs(2 * l1[x] - 65535)
            d = ((l0[x] - 32768) * a0 + (ridged - 40000) * a1 + (l2[x] - 32768) * a2) >> 15
            out[i] = e + d * w // band
    return out


def protection_mask(grid, res):
    """Cells (padded lattice) skerries must stay clear of: passages, the journey path and the
    water in front of every site, from the analysis of the world before skerries."""
    a = res['arrays']
    mark = bytearray(grid.P)
    for p in a['passages']:
        for i in p['cells']:
            mark[i] = 1
    for i in a['journey']['path_cells']:
        mark[i] = 1
    for role in ('village', 'marina', 'fishing'):
        for site in a['sites'][role]:
            mark[site['approach']] = 1
    return mark


def add_skerries(grid, elev, seed, protect):
    """Scatter skerries over a jittered 64 m site lattice; returns (elev, stats).

    Probability rises over shoals (small depth), peaks where the 480 m neighbourhood is 10-35 %
    land (headlands and outer water), drops in enclosed basins (> 50 % land) and is zero in
    straits and within `protect_cells` of `protect` (passages, journey path, site fronts).
    """
    fine = DERIVED['fine']
    S, N, P = grid.S, grid.N, grid.P
    out = list(elev)
    keep = summed_area(protect, grid)
    pr = fine['protect_cells']
    # skerries ---------------------------------------------------------------------------------
    land = bytearray(1 if v > 0 else 0 for v in out)
    sat = summed_area(land, grid)
    r = fine['land_window_cells']
    area = (2 * r + 1) ** 2
    cluster = iso_layer(hash32(seed, 0xD1, 1), N, fine['cluster_cells'])
    blk = fine['skerry_block_cells']
    radii = fine['skerry_radius_cells']
    count = 0
    for by in range(0, N - blk, blk):
        for bx in range(0, N - blk, blk):
            h = hash32(seed, 0xD2 + bx, by)
            x = bx + (h & 0xFF) % blk
            y = by + ((h >> 8) & 0xFF) % blk
            if x <= r or y <= r or x >= N - r or y >= N - r:
                continue
            i = (y + 1) * S + x + 1
            e = out[i]
            if e > 0 or -e >= fine['skerry_depth_mm']:
                continue
            if box_sum(keep, x + 1, y + 1, pr):
                continue
            if in_strait(land, i, S, fine['strait_reach_cells']):
                continue                                              # keep channels clear
            shoal = 1000 - (-e) * 1000 // fine['skerry_depth_mm']
            frac = box_sum(sat, x + 1, y + 1, r) * 1000 // area       # land per mille
            if frac >= 500:
                site = 150                                            # enclosed basin
            else:
                tent = max(0, 1000 - abs(frac - 220) * 1000 // 280)
                site = 400 + 600 * tent // 1000
            clump = 300 + 1400 * cluster[y][x] // 65536
            if ((h >> 16) & 0xFFFF) * 10 ** 12 >= fine['skerry_p_permille'] * shoal * site * clump * 65536:
                continue
            k = (h >> 24) & 31
            rad = radii[3] if k == 0 else radii[2] if k < 6 else radii[1] if k < 16 else radii[0]
            peak = fine['skerry_peak_mm']
            lim = (rad * 2 + 1) ** 2 // 4 if rad else 0
            for dy in range(-rad, rad + 1):
                for dx in range(-rad, rad + 1):
                    d2 = dx * dx + dy * dy
                    if rad and d2 + hash32(seed, i + dy * S + dx, 0xD3) % 3 - 1 > lim:
                        continue                                      # ragged rock outline
                    j = i + dy * S + dx
                    v = peak * (lim + 1 - d2) // (lim + 1)
                    if v > out[j]:
                        out[j] = v
            count += 1
    return out, {'skerries': count}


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
# Steps 2-4: analysis
# ---------------------------------------------------------------------------------------------
INF = 1 << 40


def label_components(cls, grid, value, eight):
    S = grid.S
    nb = (1, -1, S, -S, S + 1, S - 1, -S + 1, -S - 1) if eight else (1, -1, S, -S)
    lab = [0] * grid.P
    sizes = [0]
    first = [0]
    n = 0
    for i in range(grid.P):
        if cls[i] == value and not lab[i]:
            n += 1
            lab[i] = n
            stack = [i]
            cnt = 0
            while stack:
                j = stack.pop()
                cnt += 1
                for o in nb:
                    k = j + o
                    if cls[k] == value and not lab[k]:
                        lab[k] = n
                        stack.append(k)
            sizes.append(cnt)
            first.append(i)
    order = sorted(range(1, n + 1), key=lambda c: (-sizes[c], first[c]))
    remap = [0] * (n + 1)
    for rank, c in enumerate(order, 1):
        remap[c] = rank
    lab = [remap[v] for v in lab]
    sizes = [0] + [sizes[c] for c in order]
    return lab, sizes


def edt_squared(source, grid):
    """Squared Euclidean distance (cells) to the nearest source cell; pad cells are never sources."""
    S, P = grid.S, grid.P
    g = [INF] * P
    for x in range(S):
        col = source[x::S]
        run = INF
        out = [INF] * S
        for y in range(S):
            run = 0 if col[y] else (run + 1 if run < INF else INF)
            out[y] = run
        run = INF
        for y in range(S - 1, -1, -1):
            run = 0 if col[y] else (run + 1 if run < INF else INF)
            if run < out[y]:
                out[y] = run
        g[x::S] = [v * v if v < INF else INF for v in out]
    result = [INF] * P
    for y in range(S):
        f = g[y * S:(y + 1) * S]
        v = [0] * S
        z = [0] * (S + 1)
        k = -1
        for q in range(S):
            fq = f[q]
            if fq >= INF:
                continue
            if k < 0:
                k = 0
                v[0] = q
                z[0] = -INF
                z[1] = INF
                continue
            while True:
                p = v[k]
                s = ((fq + q * q) - (f[p] + p * p)) // (2 * q - 2 * p)
                if s <= z[k]:
                    k -= 1
                else:
                    break
            k += 1
            v[k] = q
            z[k] = s
            z[k + 1] = INF
        if k < 0:
            continue
        k2 = 0
        row = result[y * S:(y + 1) * S]
        for q in range(S):
            while z[k2 + 1] < q:
                k2 += 1
            p = v[k2]
            row[q] = (q - p) * (q - p) + f[p]
        result[y * S:(y + 1) * S] = row
    return result


def metres_from_squared(sq, cell):
    cache = {}
    out = []
    half = cell // 2
    c2 = cell * cell
    for s in sq:
        m = cache.get(s)
        if m is None:
            m = 0 if s == 0 else (math.isqrt(s * c2) - half if s < INF else 99999)
            cache[s] = m
        out.append(m)
    return out


def fetch_field(cls, grid, cap, enclose_cells):
    """Free run (cells) to land over eight directions, capped; pad counts as open sea.

    Returns (mean run, longest run, directions blocked within `enclose_cells`) per cell.
    """
    S, P = grid.S, grid.P
    total = [0] * P
    longest = [0] * P
    blocked = [0] * P
    for off in (1, S, S + 1, S - 1):
        for sign in (1, -1):
            o = off * sign
            run = [cap] * P
            rng = range(P) if sign == 1 else range(P - 1, -1, -1)
            for i in rng:
                c = cls[i]
                if c == 1:
                    run[i] = 0
                elif c == 0:
                    j = i - o
                    if 0 <= j < P:
                        r = run[j] + 1
                        run[i] = r if r < cap else cap
            total = [a + b for a, b in zip(total, run)]
            longest = [a if a > b else b for a, b in zip(longest, run)]
            blocked = [a + (b <= enclose_cells) for a, b in zip(blocked, run)]
    return total, longest, blocked


def summed_area(values, grid):
    """Integral image over the padded array as a list of rows (S+1)x(S+1)."""
    S = grid.S
    sat = [[0] * (S + 1)]
    for y in range(S):
        acc = 0
        prev = sat[-1]
        row = [0]
        base = y * S
        for x in range(S):
            acc += values[base + x]
            row.append(prev[x + 1] + acc)
        sat.append(row)
    return sat


def box_sum(sat, x, y, r):
    return sat[y + r + 1][x + r + 1] - sat[y - r][x + r + 1] - sat[y + r + 1][x - r] + sat[y - r][x - r]


def ray_offsets(count, reach_cells):
    rays = []
    for r in range(count):
        a = 2 * math.pi * r / count
        c, s = round(math.cos(a) * 1024), round(math.sin(a) * 1024)
        rays.append([(((k * c) + 512) >> 10, ((k * s) + 512) >> 10) for k in range(1, reach_cells + 1)])
    return rays


def analyze_field(grid, elev, launch=None, options=None):
    """Run the geography analysis on an elevation field (mm above sea; <= 0 is water).

    Returns a dict with diagnostics (JSON-serialisable) under 'diag' and arrays under 'arrays'.
    `options` may override boundary_clear_m for fixtures.
    """
    opts = options or {}
    t0 = time.perf_counter()
    timing = {}
    cell = grid.cell
    S, P = grid.S, grid.P
    N = grid.N
    cls = bytearray([2]) * P
    for y in range(N):
        base = (y + 1) * S + 1
        cls[base:base + N] = bytes(1 if e > 0 else 0 for e in elev[base:base + N])

    def mark(name):
        nonlocal t0
        now = time.perf_counter()
        timing[name] = round(now - t0, 3)
        t0 = now

    land_lab, land_sizes = label_components(cls, grid, 1, True)
    water_lab, water_sizes = label_components(cls, grid, 0, False)
    mark('components')
    water_src = bytearray(1 if c == 1 else 0 for c in cls)
    sq_water = edt_squared(water_src, grid)          # distance of water cells to land
    land_src = bytearray(1 if c == 0 else 0 for c in cls)
    sq_land = edt_squared(land_src, grid)            # depth of land cells from water
    dm = metres_from_squared(sq_water, cell)         # hull clearance (water cells)
    depth = metres_from_squared(sq_land, cell)
    mark('distance')

    # --- islands (stable IDs from the halo) ----------------------------------------------
    ring = set()
    for t in range(1, N + 1):
        for a, b in ((t, 1), (t, N), (1, t), (N, t)):
            ring.add(b * S + a)
    touch = {}
    max_depth = {}
    crop_area = {}
    for i in range(P):
        lid = land_lab[i]
        if lid:
            d = depth[i]
            if d > max_depth.get(lid, 0):
                max_depth[lid] = d
            x, y = i % S, i // S
            if grid.c0 <= x < grid.c1 and grid.c0 <= y < grid.c1:
                crop_area[lid] = crop_area.get(lid, 0) + 1
    for i in ring:
        lid = land_lab[i]
        if lid:
            touch[lid] = True
    area_cells = -(-G0['island_area_m2'] // (cell * cell))
    islands = []
    substantial = set()
    for lid in range(1, len(land_sizes)):
        area_m2 = land_sizes[lid] * cell * cell
        if area_m2 < cell * cell * 40 and lid > 40:
            continue
        breadth = 2 * max_depth.get(lid, 0)
        ok = (land_sizes[lid] >= area_cells and breadth >= G0['island_breadth_m']
              and not touch.get(lid) and crop_area.get(lid, 0) >= area_cells)
        if ok:
            substantial.add(lid)
        islands.append({'id': lid, 'area_m2': area_m2, 'breadth_m': breadth,
                        'halo_unresolved': bool(touch.get(lid)),
                        'crop_area_m2': crop_area.get(lid, 0) * cell * cell,
                        'substantial': ok})
    mark('islands')

    # --- routing masks ---------------------------------------------------------------------
    clear = G0['shore_clearance_m']
    need6 = G0['hull_radius_player_m'] + clear
    need10 = G0['hull_radius_fishing_m'] + clear
    inset = grid.cells(opts.get('boundary_clear_m', G0['boundary_clear_m'])) if \
        opts.get('boundary_clear_m', G0['boundary_clear_m']) > 0 else 0
    lo, hi = grid.c0 + inset, grid.c1 - inset
    inside = bytearray(P)
    for y in range(lo, hi):
        inside[y * S + lo:y * S + hi] = b'\1' * (hi - lo)
    pass6 = bytearray(P)
    pass10 = bytearray(P)
    for i in range(P):
        if inside[i] and cls[i] == 0:
            if dm[i] >= need6:
                pass6[i] = 1
                if dm[i] >= need10:
                    pass10[i] = 1
    lab6, sizes6 = label_components(pass6_as_cls(pass6), grid, 1, True)
    lab10, sizes10 = label_components(pass6_as_cls(pass10), grid, 1, True)
    mark('routing')

    # --- fetch / shelter ----------------------------------------------------------------------
    fetch_cap = DERIVED['fetch_cap_m'] // cell
    fetch, fetch_max, enclosed = fetch_field(cls, grid, fetch_cap,
                                             DERIVED['enclose_radius_m'] // cell)
    crop_fetch = sorted(fetch[i] for i in range(P) if pass6[i])
    median_fetch = crop_fetch[len(crop_fetch) // 2] if crop_fetch else 0
    mark('fetch')

    # --- slope ------------------------------------------------------------------------------------
    slope = bytearray(P)       # slope * 100, capped at 255
    for y in range(grid.c0 - 1, grid.c1 + 1):
        for x in range(grid.c0 - 1, grid.c1 + 1):
            i = y * S + x
            if cls[i] == 1:
                gx = abs(elev[i + 1] - elev[i - 1])
                gy = abs(elev[i + S] - elev[i - S])
                g = (gx if gx > gy else gy) * 100 // (2 * cell * 1000)
                slope[i] = g if g < 255 else 255
    mark('slope')

    # --- through-passages ----------------------------------------------------------------------
    passages = find_passages(grid, cls, pass6, dm, land_lab, lab6, substantial, opts)
    mark('passages')

    # --- journey proof -------------------------------------------------------------------------------
    sites, site_stats = find_sites(grid, cls, dm, depth, slope, fetch_max, enclosed, pass6, lab6,
                                   sizes6, pass10, lab10, sizes10)
    mark('sites')
    journey = prove_journey(grid, passages, substantial, lab6, sizes6, sites, dm, pass6, launch)
    mark('journey')

    capacity = capacity_report(sites, site_stats)
    gates = {
        'islands': len(substantial) >= G0['island_min_count'],
        'journey': journey['ok'],
        'capacity': capacity['ok'],
        'diversity': not journey.get('grid_like', False),
    }
    water_comps = sum(1 for s in sizes6[1:] if s >= 50)
    diag = {
        'cell_m': cell, 'crop_cells': grid.C, 'halo_cells': grid.Hc,
        'land_components': len(land_sizes) - 1, 'water_components': len(water_sizes) - 1,
        'hull_clear_components_6m': water_comps,
        'hull_clear_cells_6m': sum(1 for v in pass6 if v), 'hull_clear_cells_10m': sum(1 for v in pass10 if v),
        'median_fetch_m': median_fetch * cell // 8,
        'islands': [isl for isl in islands if isl['substantial'] or isl['area_m2'] >= 20000][:60],
        'substantial_ids': sorted(substantial),
        'passages': [{k: v for k, v in p.items() if k != 'cells'} for p in passages],
        'journey': journey['report'],
        'capacity': capacity,
        'sites': {role: [dict(x=s['x'], y=s['y'], score=s['score']) for s in lst]
                  for role, lst in sites.items()},
        'gates': gates,
    }
    return {'diag': diag, 'timing': timing,
            'arrays': {'fetch_max': fetch_max, 'enclosed': enclosed, 'cls': cls, 'land_lab': land_lab, 'dm': dm, 'pass6': pass6, 'pass10': pass10,
                       'passages': passages, 'journey': journey, 'sites': sites,
                       'substantial': substantial, 'touch': touch, 'islands': islands}}


def pass6_as_cls(mask):
    """Adapter: 1 where passable else 0 (pad never matches because value is 1)."""
    return mask


def find_passages(grid, cls, passable, dm, land_lab, lab6, substantial, opts):
    cell = grid.cell
    S = grid.S
    wmin = G0['passage_width_min_m'] // 2
    wmax = G0['passage_width_max_m'] // 2
    bank_cells = -(-G0['passage_bank_m'] // cell)
    rays = ray_offsets(DERIVED['ray_count'], bank_cells)
    ray_idx = [[dy * S + dx for dx, dy in r] for r in rays]
    opp = DERIVED['bank_opposition_rays']
    nrays = len(rays)

    def banks(i):
        hits = []
        for r in range(nrays):
            for k, o in enumerate(ray_idx[r]):
                j = i + o
                if cls[j] == 1:
                    hits.append((r, k + 1, land_lab[j]))
                    break
                if cls[j] == 2:
                    break
            else:
                continue
        best = None
        for a in range(len(hits)):
            for b in range(a + 1, len(hits)):
                gap = abs(hits[a][0] - hits[b][0])
                gap = min(gap, nrays - gap)
                if gap >= opp:
                    score = hits[a][1] + hits[b][1]
                    if best is None or score < best[0]:
                        best = (score, hits[a][2], hits[b][2])
        return best

    # skeleton of the clearance field inside the routing mask
    pairs = ((1, -1), (S, -S), (S + 1, -S - 1), (S - 1, -S + 1))
    flagged = {}
    for i in range(grid.P):
        if passable[i]:
            d = dm[i]
            if wmin <= d <= wmax:
                for a, b in pairs:
                    da = dm[i + a]
                    db = dm[i + b]
                    if d >= da and d >= db and (d > da or d > db):
                        bk = banks(i)
                        if bk:
                            flagged[i] = bk
                        break
    nb = (1, -1, S, -S, S + 1, S - 1, -S + 1, -S - 1)
    seen = set()
    passages = []
    window = DERIVED['opening_search_m'] // cell
    length_min = G0['passage_length_m']
    for start in sorted(flagged):
        if start in seen:
            continue
        comp = [start]
        seen.add(start)
        stack = [start]
        while stack:
            j = stack.pop()
            for o in nb:
                k = j + o
                if k in flagged and k not in seen:
                    seen.add(k)
                    comp.append(k)
                    stack.append(k)
        if len(comp) < 3:
            continue
        compset = set(comp)

        def geodesic(src):
            dist = {src: 0}
            par = {src: None}
            heap = [(0, src)]
            while heap:
                dd, j = heapq.heappop(heap)
                if dd > dist[j]:
                    continue
                for o in nb:
                    k = j + o
                    if k in compset:
                        nd = dd + (14 if o in (S + 1, S - 1, -S + 1, -S - 1) else 10)
                        if nd < dist.get(k, 1 << 30):
                            dist[k] = nd
                            par[k] = j
                            heapq.heappush(heap, (nd, k))
            return dist, par
        d0, _ = geodesic(comp[0])
        e1 = max(d0, key=lambda k: (d0[k], -k))
        d1, par1 = geodesic(e1)
        e2 = max(d1, key=lambda k: (d1[k], -k))
        length_m = d1[e2] * cell // 10
        if length_m < length_min:
            continue
        path = []
        k = e2
        while k is not None:
            path.append(k)
            k = par1[k]
        ds = sorted(dm[k] for k in path)
        dref = ds[int(0.9 * (len(ds) - 1))]
        width = 2 * dref
        if width < G0['passage_width_min_m'] or width > G0['passage_width_max_m']:
            continue
        open_need = G0['passage_open_factor'] * dref
        opens = []
        for end, other in ((e1, e2), (e2, e1)):
            ex, ey = end % S, end // S
            ox, oy = other % S, other // S
            found = False
            q = deque([end])
            vis = {end}
            while q and not found:
                j = q.popleft()
                jx, jy = j % S, j // S
                if dm[j] >= open_need and (jx - ex) * (ex - ox) + (jy - ey) * (ey - oy) > 0:
                    found = True
                    break
                for o in nb:
                    k = j + o
                    if k not in vis and passable[k] and abs(k % S - ex) <= window \
                            and abs(k // S - ey) <= window:
                        vis.add(k)
                        q.append(k)
            opens.append(found)
        if not all(opens):
            continue
        votes = {}
        for frac in (0.25, 0.5, 0.75):
            bk = flagged[path[int(frac * (len(path) - 1))]]
            pair = tuple(sorted((bk[1], bk[2])))
            votes[pair] = votes.get(pair, 0) + 1
        pair = max(sorted(votes), key=lambda p: votes[p])
        mid = path[len(path) // 2]
        ax, ay = e1 % S, e1 // S
        bx, by = e2 % S, e2 // S
        straight = math.hypot(bx - ax, by - ay) * cell / max(1, length_m)
        angle = int(round(math.degrees(math.atan2(by - ay, bx - ax)))) % 180
        sep = (pair[0] != pair[1] and pair[0] in substantial and pair[1] in substantial)
        passages.append({
            'mid': [mid % S, mid // S], 'ends': [[ax, ay], [bx, by]], 'length_m': length_m,
            'width_m': width, 'angle_deg': angle, 'straightness': round(straight, 3),
            'banks': list(pair), 'separating': sep, 'component6': lab6[mid], 'cells': path,
        })
    passages.sort(key=lambda p: (p['mid'][1], p['mid'][0]))
    for n, p in enumerate(passages, 1):
        p['id'] = n
    return passages


def prove_journey(grid, passages, substantial, lab6, sizes6, sites, dm, pass6, launch):
    """Choose a launch (village or marina approach) and test the minimum journey proof."""
    S, cell = grid.S, grid.cell
    by_comp = {}
    for p in passages:
        if p['separating']:
            by_comp.setdefault(p['component6'], []).append(p)

    def proof(comp):
        ps = by_comp.get(comp, [])
        isl = {b for p in ps for b in p['banks']}
        return len(ps) >= G0['journey_min_passages'] and len(isl) >= G0['journey_min_islands']
    # launch candidates: village then marina approach cells, else largest component
    cands = []
    for role in ('village', 'marina'):
        for s in sites.get(role, []):
            if s.get('approach'):
                cands.append((role, s))
    best = None
    if launch is not None:
        li = launch[1] * S + launch[0]
        best = ('given', {'x': launch[0], 'y': launch[1], 'approach': li})
    else:
        for role, s in cands:
            comp = lab6[s['approach']]
            if comp and proof(comp):
                best = (role, s)
                break
        if best is None and cands:
            best = cands[0]
    report = {'ok': False, 'launch': None, 'reason': None, 'passages': [], 'islands': [],
              'path': []}
    path_cells = []
    grid_like = False
    if best is None:
        report['reason'] = 'no launch site (no village or marina candidate)'
    else:
        role, s = best
        li = s['approach']
        comp = lab6[li] if li is not None else 0
        report['launch'] = {'role': role, 'x': li % S, 'y': li // S, 'component6': comp}
        ps = by_comp.get(comp, [])
        isl = sorted({b for p in ps for b in p['banks']})
        report['passages'] = [p['id'] for p in ps]
        report['islands'] = isl
        if not comp:
            report['reason'] = 'launch is not in a hull-clear component'
        elif len(ps) < G0['journey_min_passages']:
            report['reason'] = 'launch component reaches %d separating passages' % len(ps)
        elif len(isl) < G0['journey_min_islands']:
            report['reason'] = 'passages separate only %d substantial islands' % len(isl)
        else:
            report['ok'] = True
            path_cells = journey_path(grid, li, ps, dm, pass6)
        # parallel-track diversity gate over all separating passages in the component
        if len(ps) >= DERIVED['parallel_min_passages']:
            angles = [p['angle_deg'] for p in ps]
            tol = DERIVED['parallel_angle_deg']
            share = max(sum(1 for b in angles if min(abs(a - b), 180 - abs(a - b)) <= tol)
                        for a in angles) / len(ps)
            widths = [p['width_m'] for p in ps]
            mean = sum(widths) / len(widths)
            cv = math.sqrt(sum((w - mean) ** 2 for w in widths) / len(widths)) / mean
            straight = sum(1 for p in ps if p['straightness'] >= DERIVED['parallel_straightness'])
            if (share >= DERIVED['parallel_share'] and cv <= DERIVED['parallel_width_cv']
                    and straight / len(ps) >= DERIVED['parallel_share']):
                grid_like = True
                report['reason'] = (report['reason'] or '') + ' grid-like parallel tracks'
        report['grid_like'] = grid_like
    report['path'] = len(path_cells)
    return {'ok': report['ok'] and not grid_like, 'report': report, 'path_cells': path_cells,
            'grid_like': grid_like, 'launch': report['launch']}


def journey_path(grid, start, passages, dm, pass6):
    """Centre-weighted Dijkstra from the launch to the nearest passages that complete the proof."""
    S = grid.S
    nb = ((1, 10), (-1, 10), (S, 10), (-S, 10), (S + 1, 14), (S - 1, 14), (-S + 1, 14), (-S - 1, 14))
    dist = {start: 0}
    par = {start: None}
    heap = [(0, start)]
    while heap:
        dd, j = heapq.heappop(heap)
        if dd > dist[j]:
            continue
        for o, w in nb:
            k = j + o
            if pass6[k]:
                nd = dd + w * (8 + 2400 // max(dm[k], 8))
                if nd < dist.get(k, 1 << 60):
                    dist[k] = nd
                    par[k] = j
                    heapq.heappush(heap, (nd, k))
    targets = []
    for p in passages:
        best = min(p['cells'], key=lambda c: (dist.get(c, 1 << 60), c))
        if best in dist:
            targets.append((dist[best], p['id'], best, p['banks']))
    targets.sort()
    chosen = []
    isl = set()
    for t in targets:
        chosen.append(t)
        isl.update(t[3])
        if len(chosen) >= G0['journey_min_passages'] and len(isl) >= G0['journey_min_islands']:
            break
    cells = []
    seen = set()
    for _, _, c, _ in chosen:
        while c is not None and c not in seen:
            seen.add(c)
            cells.append(c)
            c = par[c]
    return cells


def find_sites(grid, cls, dm, depth, slope, fetch_max, enclosed, pass6, lab6, sizes6, pass10,
               lab10, sizes10):
    """Pick role sites; returns (sites by role, per-role statistics).

    Shelter is absolute (DERIVED['shelter']), read at the hull-clear water in front of the site.
    Sites of one role keep their role spacing; sites of different roles keep `cross_role`
    (boathouses `boathouse_cross`), so no frontage is counted twice.
    """
    S, cell = grid.S, grid.cell
    c0, c1 = grid.c0, grid.c1
    # major hull-clear components (not ponds): at least 2,000 cells (about half a square km)
    major6 = {c for c in range(1, len(sizes6)) if sizes6[c] >= 2000}
    if not major6 and len(sizes6) > 1:
        major6 = {1}
    # open water for 10 m hulls: every hull-clear component that holds an exposed cell
    exposed_cells = DERIVED['exposed_fetch_m'] // cell
    open10 = {lab10[i] for i in range(grid.P) if pass10[i] and fetch_max[i] >= exposed_cells}
    nb4 = (1, -1, S, -S)
    shelter = {}
    for role, rule in DERIVED['shelter'].items():
        shelter[role] = (rule['fetch_m'] // cell, rule['enclosed'])

    def sheltered(role, j):
        limit, need = shelter[role]
        return fetch_max[j] <= limit and enclosed[j] >= need
    # approach cell near each coastal land cell: first major hull-clear cell in a 7x7 window
    win = [(dx, dy) for r in (1, 2, 3) for dy in range(-r, r + 1) for dx in range(-r, r + 1)
           if max(abs(dx), abs(dy)) == r]
    front = bytearray(grid.P)
    shel_front = bytearray(grid.P)       # village quay
    fish_front = bytearray(grid.P)       # sheltered quay with a 10 m approach to open sea
    pier_front = bytearray(grid.P)       # marina piers
    gentle_front = bytearray(grid.P)
    approach = {}
    for y in range(c0, c1):
        for x in range(c0, c1):
            i = y * S + x
            if cls[i] != 1:
                continue
            if not any(cls[i + o] == 0 for o in nb4):
                continue
            ap = None
            for dx, dy in win:
                j = i + dy * S + dx
                if pass6[j] and lab6[j] in major6:
                    ap = j
                    break
            if ap is None:
                continue
            approach[i] = ap
            front[i] = 1
            if sheltered('village', ap):
                shel_front[i] = 1
            if sheltered('marina', ap):
                pier_front[i] = 1
            if slope[i] <= int(DERIVED['gentle_slope'] * 100):
                gentle_front[i] = 1
            if open10 and sheltered('fishing', ap):
                for dx, dy in win:
                    j = i + dy * S + dx
                    if pass10[j] and lab10[j] in open10:
                        fish_front[i] = 1
                        break
    shelf = bytearray(grid.P)
    reach = G0['village_shelf_reach_m']
    slope_limit = int(SLOPE_MAX * 100)
    for y in range(c0, c1):
        for x in range(c0, c1):
            i = y * S + x
            if cls[i] == 1 and depth[i] <= reach and slope[i] <= slope_limit:
                shelf[i] = 1
    turn_need = G0['turn_radius_m'] + G0['hull_radius_player_m'] + G0['shore_clearance_m']
    turn = bytearray(grid.P)
    for i in range(grid.P):
        if pass6[i] and dm[i] >= turn_need and lab6[i] in major6:
            turn[i] = 1
    sat_sf = summed_area(shel_front, grid)
    sat_pf = summed_area(pier_front, grid)
    sat_sh = summed_area(shelf, grid)
    sat_tn = summed_area(turn, grid)
    sat_gf = summed_area(gentle_front, grid)
    sat_ff = summed_area(fish_front, grid)
    sat_fr = summed_area(front, grid)
    margin = grid.cells(G0['boundary_clear_m'])
    lo, hi = c0 + margin + 1, c1 - margin - 1
    taken = []   # (x, y, role)

    def far(x, y, role, own_sep, cross_sep, spaced):
        for tx, ty, trole in taken:
            if trole != role and max(abs(tx - x), abs(ty - y)) < cross_sep:
                return False
        return all(max(abs(tx - x), abs(ty - y)) >= own_sep for tx, ty in spaced)

    sep = DERIVED['separation_m']
    cs = lambda role: max(1, -(-sep[role] // cell))
    cross = -(-sep['cross_role'] // cell)
    cross_b = -(-sep['boathouse_cross'] // cell)
    r_front_v = -(-G0['village_frontage_m'] // cell) // 2 + 2
    need_front_v = -(-G0['village_frontage_m'] // cell)
    r_shelf = 16
    need_shelf = -(-G0['village_shelf_m2'] // (cell * cell))
    sites = {'village': [], 'marina': [], 'fishing': [], 'boathouse': []}
    stats = {role: {'candidate_cells': 0, 'separated': 0} for role in sites}
    cap = DERIVED['site_cap']

    def choose(role, cands, own_sep, cross_sep):
        """Greedy by score. Every site that keeps the role and cross spacing counts as
        `separated`; only the first `cap` become sites and block other roles."""
        cands.sort()
        stats[role]['candidate_cells'] = len(cands)
        spaced = []
        for negscore, i in cands:
            x, y = i % S, i // S
            if far(x, y, role, own_sep, cross_sep, spaced):
                spaced.append((x, y))
                if len(sites[role]) < cap[role]:
                    taken.append((x, y, role))
                    sites[role].append({'x': x, 'y': y, 'score': -negscore,
                                        'approach': approach.get(i, i)})
        stats[role]['separated'] = len(spaced)
    # villages: sheltered quay frontage plus rock shelf and a turning circle off the quay
    cands = []
    for i in approach:
        x, y = i % S, i // S
        if not (lo <= x < hi and lo <= y < hi):
            continue
        fcount = box_sum(sat_sf, x, y, r_front_v)
        if fcount < need_front_v:
            continue
        sh = box_sum(sat_sh, x, y, r_shelf)
        if sh < need_shelf:
            continue
        if box_sum(sat_tn, x, y, 10) < 1:
            continue
        cands.append((-(fcount * 4 + sh), i))
    choose('village', cands, cs('village'), cross)
    # fishing harbours: sheltered quay, 10 m approach to exposed water
    cands = []
    need_quay = -(-G0['fishing_quay_m'] // cell)
    for i in approach:
        x, y = i % S, i // S
        if not (lo <= x < hi and lo <= y < hi):
            continue
        q = box_sum(sat_ff, x, y, 3)
        if q < need_quay or box_sum(sat_tn, x, y, 8) < 1:
            continue
        cands.append((-(q * 4 + box_sum(sat_fr, x, y, 4)), i))
    choose('fishing', cands, cs('fishing'), cross)
    # marinas: sheltered basin with a turning circle and enough pier frontage
    cands = []
    need_pier = -(-G0['marina_pier_m'] // cell)
    for y in range(lo, hi):
        for x in range(lo, hi):
            i = y * S + x
            if turn[i] and sheltered('marina', i):
                pier = box_sum(sat_pf, x, y, 9)
                if pier >= need_pier:
                    cands.append((-(pier * 4 + min(dm[i], 120) // 8), i))
    choose('marina', cands, cs('marina'), cross)
    # boathouse groups: >= 30 m of gentle shore
    cands = []
    need_gentle = -(-G0['boathouse_shore_m'] // cell)
    for i in approach:
        x, y = i % S, i // S
        if not (lo <= x < hi and lo <= y < hi) or not gentle_front[i]:
            continue
        g = box_sum(sat_gf, x, y, 2)
        if g >= need_gentle:
            cands.append((-g, i))
    choose('boathouse', cands, cs('boathouse'), cross_b)
    return sites, stats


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
    cseed = derive_seed(seed, index)
    controls = sample_controls(cseed)
    elev, _ = elevation_field(grid, build_field(cseed, grid, controls), controls['coverage'])
    return add_shore_detail(grid, elev, cseed) if detail else elev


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
    cseed = derive_seed(seed, index)
    controls = sample_controls(cseed)
    grid = candidate_grid(cell_m, crop_m, halo_m)
    timing = {}
    t0 = time.perf_counter()
    heights = build_field(cseed, grid, controls)
    timing['field'] = round(time.perf_counter() - t0, 3)
    elev, sea = elevation_field(grid, heights, controls['coverage'])
    fine_stats = {}
    res = analyze_field(grid, elev)
    g = res['diag']['gates']
    if detail and all(g.values()):
        # The world the gates accepted keeps its layout: shore indentation and skerries stay
        # clear of its passages, journey path and site fronts, and the detailed world is
        # analysed again. Detail that still breaks a gate is re-rolled with another detail
        # seed; if every variant breaks one, the accepted world is kept without detail.
        protect = protection_mask(grid, res)
        base_elev, base_res = elev, res
        fine_stats = {'variants_tried': 0, 'withheld': True}
        for variant in range(DERIVED['fine']['variants']):
            dseed = cseed if variant == 0 else hash32(cseed, 0xDD, variant)
            t0 = time.perf_counter()
            elev = add_shore_detail(grid, base_elev, dseed, protect)
            elev, stats = add_skerries(grid, elev, dseed, protect)
            timing['detail'] = round(time.perf_counter() - t0, 3)
            res = analyze_field(grid, elev)
            fine_stats = dict(stats, variants_tried=variant + 1, withheld=False)
            if all(res['diag']['gates'].values()):
                break
        else:
            elev, res = base_elev, base_res
            fine_stats = {'variants_tried': DERIVED['fine']['variants'], 'withheld': True,
                          'skerries': 0}
    res['elev'] = elev
    res['timing'].update(timing)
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
    attempt = {'index': index, 'derived_seed': cseed, 'controls': controls, 'sea_level': sea, 'detail': fine_stats,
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
