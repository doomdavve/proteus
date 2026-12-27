"""The native terrain of the atlas bakes (src/worldgen/terrain_*.h), and the Lofoten range and its
experimental replay sidecars."""
import argparse
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import zlib

import map_pack
import range_place
import water_mesh
import world_pack
import world_recipe

ROOT = Path(__file__).resolve().parents[1]
TOOL = Path(os.environ.get('PROTEUS_TERRAIN_BAKE', ROOT / 'build' / 'terrain_bake'))
BASE_DIGEST = 'aa13ddafd15f0ad727bb4246ecc86cd8bc1f7648a4a7cc9e624135738cc2fdae'
PATCH = struct.Struct('<4sIIiiif64s')
RANGE = struct.Struct('<4sIIiiII64s')
KNOTS = 10  # TERRAIN_KNOTS in terrain_field.h
SIDE = 53  # 400 m radius at 16 m plus a border for incident faces


def run(request):
    result = subprocess.run([TOOL], input=request, capture_output=True)
    if result.returncode:
        raise ValueError(result.stderr.decode(errors='replace').strip() or 'terrain_bake failed')
    return result.stdout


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
    result = run(request)
    if len(result) != 3 * len(faces):
        raise ValueError('invalid native mountain colours')
    for i, rgb in zip(faces, struct.iter_unpack('3B', result)):
        land[i] = land[i][0], rgb


def baseline_digest(world, baseline):
    """Only the seed 22 control is eligible. A different recipe can have the same seed."""
    with baseline.open('rb') as source:
        blob = source.read(world_pack.FILE_BYTES + 1)
    control = world_pack.read_bytes(blob)
    if control['seed'] != world.seed or control['sha256'] != BASE_DIGEST:
        raise ValueError('expected the original Lofoten pack')
    return control['sha256'].encode('ascii')


PLAIN = world_recipe.Recipe(name='', seed=0, relief=None, bands=(), sha256='')   # a bake without a recipe
ATLAS = struct.Struct('=4s8i13d')
SITES = ('village', 'marina', 'fishing', 'boathouse')
STAMPS = ('peak', 'ridge', 'cliff', 'sea_cliff')


def atlas_request(world):
    """Send only the rotated atlas, site locations and recipe inputs to the native base pass."""
    if (world.grid.cell, world.S, world.grid.C, world.grid.c0) != (16, 565, 375, 95):
        raise ValueError('not the grid of terrain_atlas.h')
    recipe = world.recipe or PLAIN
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
    result = run(request)
    peak = world.recipe and world.recipe.native_mountain_v1
    plane = struct.Struct(f'={world.S**2}d')
    grid = struct.Struct(f'={188**2}H')
    mask_start = plane.size
    ground_start = mask_start + world.grid.C**2
    patch_start = ground_start + grid.size
    end = patch_start + (2 * SIDE**2 if peak else 0)
    if len(result) < end + (12 if mesh else 0) or (not mesh and len(result) != end):
        raise ValueError('invalid native atlas fields')
    if mesh:
        cache['surface_data'] = result[end:]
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
    recipe = world.recipe or PLAIN
    data = atlas_request(world)
    data[:4] = b'MSH1'
    rough = recipe.shore_rough
    data.extend(struct.pack('=3i2d', world.shore_step, len(recipe.shore), len(recipe.bands),
                            rough.height_m if rough else 0, rough.jitter_m if rough else 0))
    data.extend(struct.pack(f'={world.S**2}H', *world.dm))
    for stamp in recipe.stamps:
        data.extend(bytes((int(stamp.rgb is not None), *(stamp.rgb or (0, 0, 0)))))
    for below, within, rgb, tone in recipe.shore:
        data.extend(struct.pack('=3d3B', below, within, tone, *rgb))
    for below, rgb in recipe.bands:
        data.extend(struct.pack('=3d3B', below or 0, 0, 0, *rgb))
    return data


def shore_segments(land):
    """The shoreline of the LAND triangles: each edge at height 0 with the third corner, in order."""
    return [(a, b, c) for p in land for a, b, c in (p, p[1:] + p[:1], p[2:] + p[:2])
            if a[1] == 0 and b[1] == 0]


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
    split = 12 + water_count * face.size
    water, land = water_mesh.doubles(()), water_mesh.doubles(())
    water.frombytes(result[12:split])
    land.frombytes(result[split:colors])
    colours = list(struct.iter_unpack('3B', result[colors:]))
    recipe = world.recipe or PLAIN
    if recipe.boulders or recipe.native_mountain_v1:
        triangles = [(p[:3], p[3:6], p[6:]) for p in face.iter_unpack(land)]
    if recipe.boulders:
        world.geography_cache['shore_segments'] = shore_segments(triangles)
    if recipe.native_mountain_v1:
        colored = [(gen.mesh_triangle(t), rgb) for t, rgb in zip(triangles, colours)]
        paint(colored, world.geography_cache['raised'])
        colours = [rgb for _, rgb in colored]
    return water_mesh.Terrain(water, land, colours, filled)


def range_mask(world):
    """TRP2 covers the complete crop, in increasing simulation X and Z like ground."""
    atlas_fields(world)
    return world.geography_cache['range_mask']


def range_shape(config):
    """The summit and ridges of a recipe, for the C (read_shape in terrain_bake.c)."""
    summit = config.summit
    x, z = map(int, summit.points[0])
    data = struct.pack('=4if', x, z, int(summit.radius_m), len(config.ridges), summit.height_m)
    for r in config.ridges:
        knots = [(z, x, y) if r.axis == 'z' else (x, z, y) for x, z, y in r.knots]
        knots += [(0, 0, 0)] * (KNOTS - len(knots))
        data += struct.pack(f'=i4d{3 * KNOTS}i', r.axis == 'z', r.negative, r.positive, r.top_m,
                            r.round_m, *(v for knot in knots for v in knot))
    return data


def bake_range(world, scenery, ground):
    """Apply v2 once to the finished mesh, after dressing, rounding and route planning."""
    magic, version, nv, nt, water, bridge, size, packed = map_pack.HEADER.unpack_from(scenery)
    cols, rows, values = ground
    if (magic != map_pack.MAGIC or version != map_pack.VERSION_1
            or packed != len(scenery) - map_pack.HEADER.size or (cols, rows) != (188, 188)):
        raise ValueError('expected an atlas scenery mesh and ground grid')
    grid = struct.Struct(f'<{cols * rows}H')
    mesh = zlib.decompress(scenery[map_pack.HEADER.size:], -15)
    request = struct.pack('=4s5I2i', b'RNG2', world.seed, nv, nt, water, bridge, *world.bounds[:2])
    config, mask = world.recipe.native_range_v2, range_mask(world)
    if config.place:
        config = range_place.placed(config, mask, *world.bounds[:2], world.seed)
        world.placed_range = config
    data = request + range_shape(config) + mask + mesh + grid.pack(*values)
    result = run(data)
    if len(result) != size + grid.size:
        raise ValueError('invalid native range output')
    return (map_pack.compress_mesh(result[:size], version, nv, nt, water, bridge,
                                   map_pack.ATLAS_LEVEL),
            grid.unpack_from(result, size))


def range_sidecar(world, baseline):
    if world.seed != 22 or world.bounds != (-592, -2688, 5392, 3296):
        raise ValueError('expected the Lofoten range grid')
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
    import archipelago_atlas_bake as bake      # which imports this module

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
