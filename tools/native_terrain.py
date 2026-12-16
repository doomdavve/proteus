"""Experimental Lofoten v1 overlay. Local terrain_bake streams and replay sidecar."""
import argparse
import hashlib
from pathlib import Path
import struct
import subprocess

import world_pack
import world_recipe
from world_recipe import GROUND_LIMIT_M

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / 'build' / 'terrain_bake'
LOFOTEN = ROOT / 'assets/worlds/lofoten/world.pack'
PATCH = struct.Struct('<4sIIiiif64s')
SIDE = 53  # 400 m radius at 16 m plus a border for incident faces
HEADER = struct.Struct('=4s4I7if')
PLANE = struct.Struct(f'={SIDE * SIDE}f')


def apply(world, heights, keep, rough_keep, cell, rings):
    """Raise inland samples in place and return the raised mesh points and eligibility mask."""
    peak = world.recipe.native_mountain_v1
    x, z = map(int, peak.points[0])
    offset = SIDE // 2 * cell
    x0, z0, x1, z1 = world.bounds
    if (world.shore_step != 8 or world.seed != 22 or cell != 16
            or not (x0 + offset <= x <= x1 - offset and z0 + offset <= z <= z1 - offset)):
        raise ValueError('native mountain needs seed 22, shore step 8 and an in-bounds grid')
    left, top = world.ox - (x + offset) // cell, world.oy - (z + offset) // cell
    size = world.S
    indices = [(top + j) * size + left + i for j in range(SIDE) for i in range(SIDE)]
    # A shore triangle lies in a mixed cell. Each subsequent rough ring can reach
    # at most one more cell on either axis. This also covers the toe and T-junctions.
    neighbours = [j * size + i for j in range(-rings, rings + 1) for i in range(-rings, rings + 1)]
    # Preserve the full settlement shelf fade and the larger roughness exclusion
    # radii. The separate roughness fade only affects the already frozen shore rings.
    mask = bytes(keep[k] == 1 and rough_keep[k] > 0
                 and all(world.elev[k + d] > 0 for d in neighbours) for k in indices)
    if not mask[len(mask) // 2]:
        raise ValueError('native mountain summit is protected')
    if any(not 0 <= heights[k] <= GROUND_LIMIT_M for k in indices):
        raise ValueError('invalid native mountain baseline')
    header = HEADER.pack(b'TRN1', 1, world.seed, SIDE, SIDE, x + offset, z + offset, -cell, -cell,
                         x, z, int(peak.radius_m), peak.height_m)
    baseline = PLANE.pack(*(heights[k] for k in indices))
    result = subprocess.run([TOOL], input=header + baseline + mask, stdout=subprocess.PIPE,
                            check=True)
    before, after = PLANE.unpack(baseline), PLANE.unpack(result.stdout)
    for old, new, writable in zip(before, after, mask):
        if not old <= new <= GROUND_LIMIT_M or (not writable and old != new):
            raise ValueError('invalid native mountain output')
    raised = set()
    for k, old, new in zip(indices, before, after):
        if new > old:
            heights[k] = new
            # Mesh X is reflected from simulation X.
            raised.add(((k % size - world.ox) * cell, (world.oy - k // size) * cell))
    return raised, mask


def paint(land, raised):
    """Batch just the solid faces incident to raised mesh vertices, after rounding."""
    faces = [i for i, (tri, _) in enumerate(land)
             if tri[3] and any((x, z) in raised for x, _, z in tri[:3])]
    if not faces:
        return
    request = bytearray(struct.pack('=4sI', b'RGB1', len(faces)))
    for i in faces:
        a, b, c, _ = land[i][0]
        request.extend(struct.pack('=9f', *a, *b, *c))
    result = subprocess.run([TOOL], input=request, stdout=subprocess.PIPE, check=True)
    if len(result.stdout) != 3 * len(faces):
        raise ValueError('invalid native mountain colours')
    for i, rgb in zip(faces, struct.iter_unpack('3B', result.stdout)):
        land[i] = land[i][0], rgb


def sidecar(world, baseline):
    """Only the seed 22 control is eligible. A different recipe can have the same seed."""
    with baseline.open('rb') as source:
        blob = source.read(world_pack.FILE_BYTES + 1)
    control = world_pack.read_bytes(blob)
    if control['seed'] != world.seed or blob != LOFOTEN.read_bytes():
        raise ValueError('expected the original Lofoten pack')
    peak = world.recipe.native_mountain_v1
    x, z = map(int, peak.points[0])
    header = PATCH.pack(b'TRP1', 1, world.seed, x, z, int(peak.radius_m), peak.height_m,
                        control['sha256'].encode('ascii'))
    mask = world.geography_cache['native_mask']
    if len(mask) != SIDE * SIDE or not mask[len(mask) // 2] or max(mask) > 1:
        raise ValueError('invalid native mountain mask')
    payload = header + mask
    return payload + hashlib.sha256(payload).digest()


def main():
    import archipelago_atlas_bake as bake

    parser = argparse.ArgumentParser(description='Export the Lofoten v1 terrain replay sidecar.')
    parser.add_argument('--baseline', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    try:
        recipe = world_recipe.load(ROOT / 'tools/recipes/lofoten-native.json')
        world = bake.AtlasWorld(22, 8, recipe=recipe)
        world.shaped_heights()
        data = sidecar(world, args.baseline)
        if args.output.exists() and args.output.samefile(args.baseline):
            raise ValueError('refusing to overwrite the baseline pack')
        args.output.write_bytes(data)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
