#!/usr/bin/env python3
"""Check that two Lofoten bakes differ only in terrain and report the geometry cost."""
import argparse
import hashlib
import json
from pathlib import Path

import world_pack


def read_bake(directory):
    manifest = json.loads((directory / 'manifest.json').read_bytes())
    pack = world_pack.read_bytes((directory / 'world.pack').read_bytes())
    if hashlib.sha256(pack['scenery']).hexdigest() != manifest['scenery_sha256']:
        raise ValueError(f'{directory}: scenery does not match manifest')
    return manifest, pack


def compare_records(control, candidate):
    for key in ('seed', 'recipe'):
        if control[key] != candidate[key]:
            raise ValueError(f'{key} changed')
    for _, key, *_ in world_pack.SECTIONS:
        if key not in ('scenery', 'ground') and control[key] != candidate[key]:
            raise ValueError(f'pack {key} changed')


def compare_mesh(control, candidate):
    # With identical indices and X/Z, each change to water or buildings would
    # touch a non-terrain face, including via a shared vertex on the boundary.
    first, end = control['water'], control['bridge_first']
    if (first, end) != (candidate['water'], candidate['bridge_first']):
        raise ValueError('mesh section boundaries changed')
    a, b = control['vertices'], candidate['vertices']
    u, v = control['triangles'], candidate['triangles']
    if a[::3] != b[::3] or a[2::3] != b[2::3]:
        raise ValueError('vertex X/Z changed')
    if any(u[k::4] != v[k::4] for k in range(3)):
        raise ValueError('triangle indices changed')
    moved = {k // 3 for k in range(1, len(a), 3) if a[k] != b[k]}
    incident = painted = 0
    for k in range(0, len(u), 4):
        touched = not moved.isdisjoint(u[k:k + 3])
        recoloured = u[k + 3] != v[k + 3]
        if (touched or recoloured) and not first <= k // 4 < end:
            raise ValueError(f'water or structure face {k // 4} changed')
        incident += touched
        painted += recoloured
    return len(moved), incident, painted


def compare(control, candidate):
    left, a = read_bake(control)
    right, b = read_bake(candidate)
    for key in ('water_header_sha256', 'settlements', 'site_discovery', 'places', 'spawn', 'voyages'):
        if left[key] != right[key]:
            raise ValueError(f'manifest {key} changed')
    compare_records(a, b)
    moved, incident, painted = compare_mesh(a['mesh'], b['mesh'])
    ground = sum(x != y for x, y in zip(a['ground'], b['ground']))
    print(f"{a['sha256'][:12]} -> {b['sha256'][:12]}: navigation and settlements match")
    print(f"{len(a['mesh']['vertices']) // 3} vertices, {len(a['mesh']['triangles']) // 4} faces, "
          f"{a['mesh']['water']} water")
    print(f'{moved} moved vertices, {incident} incident faces, {painted} changed colours, '
          f'{ground} changed ground samples')
    sizes = [(d / 'world.pack').stat().st_size for d in (control, candidate)]
    print(f'Pack bytes {sizes[0]} -> {sizes[1]} ({sizes[1] - sizes[0]:+d})')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('control', type=Path)
    parser.add_argument('candidate', type=Path)
    args = parser.parse_args()
    try:
        compare(args.control, args.candidate)
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f'terrain comparison: {error}\n')
