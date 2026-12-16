"""Experimental Lofoten v1 overlay. Only the local terrain_bake process sees these bytes."""
from pathlib import Path
import struct
import subprocess

from world_recipe import GROUND_LIMIT_M

TOOL = Path(__file__).resolve().parents[1] / 'build' / 'terrain_bake'
SIDE = 53  # 400 m radius at 16 m plus a border for incident faces
HEADER = struct.Struct('=4s4I7if')
PLANE = struct.Struct(f'={SIDE * SIDE}f')


def apply(world, heights, keep, rough_keep, cell, rings):
    """Raise unprotected inland samples in place, retaining every untouched Python float."""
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
    for k, old, new in zip(indices, before, after):
        if new > old:
            heights[k] = new
