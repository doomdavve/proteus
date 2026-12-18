"""Lofoten terrain bake and experimental replay sidecars."""
import argparse
import hashlib
from pathlib import Path
import struct
import subprocess
import zlib

import map_pack
import world_pack
import world_recipe
from world_recipe import GROUND_LIMIT_M

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / 'build' / 'terrain_bake'
BASE_DIGEST = '135ffc8d05d58ef9195f617fd1860061368b74929647abf44725873b64ec1887'
PATCH = struct.Struct('<4sIIiiif64s')
RANGE = struct.Struct('<4sIIiiII64s')
SIDE = 53  # 400 m radius at 16 m plus a border for incident faces
HEADER = struct.Struct('=4s4I7if')
PLANE = struct.Struct(f'={SIDE * SIDE}f')


def eligibility(world, keep, rough_keep, indices, rings):
    size = world.S
    # A shore triangle lies in a mixed cell. Each subsequent rough ring can reach
    # at most one more cell on either axis. This also covers the toe and T-junctions.
    neighbours = [j * size + i for j in range(-rings, rings + 1) for i in range(-rings, rings + 1)]
    # Preserve the full settlement shelf fade and the larger roughness exclusion
    # radii. The separate roughness fade only affects the already frozen shore rings.
    return bytes(keep[k] == 1 and rough_keep[k] > 0
                 and all(world.elev[k + d] > 0 for d in neighbours) for k in indices)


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
    mask = eligibility(world, keep, rough_keep, indices, rings)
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


def baseline_digest(world, baseline):
    """Only the seed 22 control is eligible. A different recipe can have the same seed."""
    with baseline.open('rb') as source:
        blob = source.read(world_pack.FILE_BYTES + 1)
    control = world_pack.read_bytes(blob)
    if control['seed'] != world.seed or control['sha256'] != BASE_DIGEST:
        raise ValueError('expected the original Lofoten pack')
    return control['sha256'].encode('ascii')


ATLAS = struct.Struct('=4s8i13d')
SITES = ('village', 'marina', 'fishing', 'boathouse')
STAMPS = ('peak', 'ridge', 'cliff', 'sea_cliff')


def atlas_request(world):
    """Send only the rotated atlas, site locations and recipe inputs to the native base pass."""
    import archipelago_atlas_bake as bake

    if (world.seed != 22 or world.shore_step != 8 or bake.CELL != 16 or world.S != 565
            or world.bounds != (-592, -2688, 5392, 3296) or world.grid.C != 375
            or world.grid.c0 != 95):
        raise ValueError('expected the Lofoten range grid')
    recipe = world.recipe
    world_recipe.check_stamps(world)
    sites = [(SITES.index(role), s['x'], s['y'])
             for role, records in world.atlas_sites.items() for s in records]
    controls = world.attempt['controls']
    peak, r = recipe.native_mountain_v1, recipe.relief
    x, z = map(int, peak.points[0]) if peak else (0, 0)
    relief = ((r.gain_m, r.onset_m, r.ramp_m, r.base, r.noise, r.ridge, r.noise_cells, r.ridge_cells)
              if r else (0,) * 8)
    data = bytearray(ATLAS.pack(
        b'ATL1', world.seed, world.ox, world.oy, len(sites), len(recipe.stamps),
        x, z, int(peak.radius_m) if peak else 0, controls['grain_deg'] + 90 * world.rot,
        controls['grain_wave_m'], controls['exposure_deg'], recipe.village_shelf_m,
        peak.height_m if peak else 0, *relief))
    for site in sites:
        data.extend(struct.pack('=3i', *site))
    for s in recipe.stamps:
        data.extend(struct.pack('=2i5d', STAMPS.index(s.kind), len(s.points), s.radius_m,
                                s.height_m, s.rough, s.sharp, s.slope))
        for point in s.points:
            data.extend(struct.pack('=2d', *point))
    data.extend(struct.pack(f'={world.S**2}i', *world.elev))
    return data


def atlas_fields(world, mesh=False):
    """Share a full bake across dock rebuilds. Preview exports need only the fields."""
    cache = world.geography_cache
    if 'atlas_fields' in cache and (not mesh or 'surface_data' in cache or 'terrain' in cache):
        return cache['atlas_fields']
    request = surface_request(world) if mesh else atlas_request(world)
    result = subprocess.run([TOOL], input=request, stdout=subprocess.PIPE, check=True).stdout
    peak = world.recipe.native_mountain_v1
    plane = struct.Struct(f'={world.S**2}d')
    grid = struct.Struct(f'={188**2}H')
    mask_start = 2 * plane.size
    ground_start = mask_start + world.grid.C**2
    patch_start = ground_start + grid.size
    end = patch_start + (2 * SIDE**2 if peak else 0)
    if len(result) < end + (12 if mesh else 0) or (not mesh and len(result) != end):
        raise ValueError('invalid native atlas fields')
    if mesh:
        cache['surface_data'] = result[end:]
    cache['rough_keep'] = plane.unpack_from(result, plane.size)
    cache['range_mask'] = result[mask_start:ground_start]
    cache['ground_table'] = (188, 188, list(grid.unpack_from(result, ground_start)))
    if peak:
        cache['native_mask'] = result[patch_start:patch_start + SIDE**2]
        x, z = map(int, peak.points[0])
        # Mesh X reflects simulation X. Patch rows run towards negative Z.
        cache['raised'] = {(-x + (k % SIDE - SIDE // 2) * 16, z - (k // SIDE - SIDE // 2) * 16)
                           for k, raised in enumerate(result[end - SIDE**2:end]) if raised}
    cache['atlas_fields'] = list(plane.unpack_from(result))
    return cache['atlas_fields']


def surface_request(world):
    recipe = world.recipe
    data = atlas_request(world)
    data[:4] = b'MSH1'
    rough = recipe.shore_rough
    data.extend(struct.pack('=2i2d', len(recipe.shore), len(recipe.bands),
                            rough.height_m if rough else 0, rough.jitter_m if rough else 0))
    data.extend(struct.pack(f'={world.S**2}H', *world.dm))
    for stamp in recipe.stamps:
        data.extend(bytes((int(stamp.rgb is not None), *(stamp.rgb or (0, 0, 0)))))
    for below, within, rgb, tone in recipe.shore:
        data.extend(struct.pack('=3d3B', below, within, tone, *rgb))
    for below, rgb in recipe.bands:
        data.extend(struct.pack('=3d3B', below or 0, 0, 0, *rgb))
    return data


def surface(world):
    """Keep simulation XYZ doubles through dock cutting and the shared rounding step."""
    import generate_archipelago as gen

    world.heights = atlas_fields(world, mesh=True)
    result = world.geography_cache.pop('surface_data')
    water_count, land_count, filled = struct.unpack_from('=3I', result)
    face = struct.Struct('=9d')
    colors = 12 + (water_count + land_count) * face.size
    if len(result) != colors + land_count * 3:
        raise ValueError('invalid native terrain mesh')
    points = face.iter_unpack(memoryview(result)[12:colors])

    def triangles(count):
        for _ in range(count):
            p = next(points)
            yield p[:3], p[3:6], p[6:]

    water = list(triangles(water_count))
    land = list(triangles(land_count))
    world.land_shoreline(land)
    colored = [(gen.mesh_triangle(t), rgb)
               for t, rgb in zip(land, struct.iter_unpack('3B', result[colors:]))]
    del land
    if world.recipe.native_mountain_v1:
        paint(colored, world.geography_cache['raised'])
    return gen.UncutTerrain(water, colored, filled)


def range_mask(world):
    """TRP2 covers the complete crop, in increasing simulation X and Z like ground."""
    atlas_fields(world)
    return world.geography_cache['range_mask']


def bake_range(world, scenery, ground):
    """Apply v2 once to the finished mesh, after dressing, rounding and route planning."""
    magic, version, nv, nt, water, bridge, size, packed = map_pack.HEADER.unpack_from(scenery)
    cols, rows, values = ground
    if (magic != map_pack.MAGIC or version != map_pack.VERSION_1
            or packed != len(scenery) - map_pack.HEADER.size or (cols, rows) != (188, 188)):
        raise ValueError('expected a Lofoten scenery mesh and ground grid')
    grid = struct.Struct(f'<{cols * rows}H')
    mesh = zlib.decompress(scenery[map_pack.HEADER.size:], -15)
    request = struct.pack('<4s5I', b'RNG2', world.seed, nv, nt, water, bridge)
    digest = world.recipe.native_range_v2.digest().encode('ascii')
    data = request + digest + range_mask(world) + mesh + grid.pack(*values)
    result = subprocess.run([TOOL], input=data, stdout=subprocess.PIPE, check=True).stdout
    if len(result) != size + grid.size:
        raise ValueError('invalid native range output')
    return (map_pack.compress_mesh(result[:size], version, nv, nt, water, bridge),
            grid.unpack_from(result, size))


def range_sidecar(world, baseline):
    digest = baseline_digest(world, baseline)
    mask = range_mask(world)
    x0, z0 = world.bounds[:2]
    cell, side = 16, world.grid.C
    header = RANGE.pack(b'TRP2', 2, world.seed, x0, z0, cell, side, digest)
    payload = header + mask
    return payload + hashlib.sha256(payload).digest()


def sidecar(world, baseline):
    digest = baseline_digest(world, baseline)
    peak = world.recipe.native_mountain_v1
    x, z = map(int, peak.points[0])
    header = PATCH.pack(b'TRP1', 1, world.seed, x, z, int(peak.radius_m), peak.height_m,
                        digest)
    mask = world.geography_cache['native_mask']
    if len(mask) != SIDE * SIDE or not mask[len(mask) // 2] or max(mask) > 1:
        raise ValueError('invalid native mountain mask')
    payload = header + mask
    return payload + hashlib.sha256(payload).digest()


def main():
    import archipelago_atlas_bake as bake

    parser = argparse.ArgumentParser(description='Export a Lofoten terrain replay sidecar.')
    parser.add_argument('--baseline', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--range', action='store_true', help='export full-range v2 eligibility')
    args = parser.parse_args()
    try:
        name = 'lofoten.json' if args.range else 'lofoten-native.json'
        recipe = world_recipe.load(ROOT / 'tools/recipes' / name)
        world = bake.AtlasWorld(22, 8, recipe=recipe)
        if args.range:
            data = range_sidecar(world, args.baseline)
        else:
            world.shaped_heights()
            data = sidecar(world, args.baseline)
        if args.output.exists() and args.output.samefile(args.baseline):
            raise ValueError('refusing to overwrite the baseline pack')
        args.output.write_bytes(data)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
