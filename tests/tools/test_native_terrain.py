"""Lofoten promotion, v1 and v2 replay and the local terrain_bake stream."""
from dataclasses import replace
import hashlib
from itertools import zip_longest
import json
import math
import os
import re
import shutil
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import archipelago_atlas_bake as bake
import archipelago_settlements as settle
import compare_terrain
import compile_terrain_range
import map_pack
import native_terrain as native
import plain_terrain
import lofoten_homestead
import saltvik
import world_pack
import world_recipe

RECIPES = ROOT / 'tools/recipes'
SHIPPED = ROOT / 'assets/worlds/lofoten/world.pack'
BASE = ROOT / 'tests/worldgen/lofoten-base/world.pack'


def check_terrain_mesh(test, left, right):
    # All faces before the first structure share the same indices, colours and vertices.
    for key in ('water', 'bridge_first'):
        test.assertEqual(left[key], right[key])
    end = left['bridge_first'] * 4
    faces = left['triangles'][:end]
    test.assertTrue(faces == right['triangles'][:end])
    size = 3 * (1 + max(max(faces[i::4]) for i in range(3)))
    test.assertTrue(left['vertices'][:size].tobytes() == right['vertices'][:size].tobytes())
    return end


def check_inner_terrain(test, control, expanded):
    # The collar appends vertices, water and land to their respective sections.
    a, b = control['water']*4, control['bridge_first']*4
    c = expanded['water']*4
    words = expanded['triangles']
    inner = dict(expanded, triangles=words[:a] + words[c:c+b-a], water=a//4, bridge_first=b//4)
    check_terrain_mesh(test, control, inner)


def check_inner_land(test, control, expanded):
    # The homestead's jetty cuts the water and renumbers vertices. Compare the land's corners.
    def faces(mesh):
        points, words = mesh['vertices'], mesh['triangles']
        first = mesh['water'] * 4
        for i in range(first, first + (control['bridge_first'] - control['water']) * 4, 4):
            yield words[i + 3], [tuple(points[3*j:3*j+3]) for j in words[i:i + 3]]

    test.assertTrue(all(a == b for a, b in zip(faces(control), faces(expanded), strict=True)))


def check_inner_ground(test, original, expanded):
    test.assertEqual(len(expanded), 232**2)
    inner = [expanded[j*232+i] for j in range(22, 210) for i in range(22, 210)]
    test.assertEqual(list(original), inner)


class NativeTerrain(unittest.TestCase):
    def stream(self, data, valid=False):
        result = subprocess.run([native.TOOL], input=data, capture_output=True)
        self.assertEqual(result.returncode == 0, valid, result.stderr)
        if not valid:
            self.assertEqual(result.stdout, b'')
        return result.stdout

    def test_stream(self):
        for bad in (b'', b'BAD!'):
            self.stream(bad)

        faces = struct.pack('=4sI9f', b'RGB1', 1, 0, 0, 0, 1, 0, 0, 0, 0, 1)
        self.assertEqual(self.stream(faces, True), bytes((101, 128, 69)))
        for bad in (faces[:-1], faces + b'0', faces[:8] + bytes(36),
                    struct.pack('=4sI', b'RGB1', 0), struct.pack('=4sI', b'RGB1', 2**32-1)):
            self.stream(bad)

        # ATL1 preserves a one-cell halo at both corners and rounds cm ties to even.
        header = native.ATLAS.pack(b'ATL1', 22, 432, 301, 0, 0, 0, 0, 0, *([0] * 13))
        elev = bytearray(565**2 * 4)
        struct.pack_into('=i', elev, 4 * (470 * 565 + 470), 625)
        struct.pack_into('=i', elev, 4 * (94 * 565 + 94), 875)
        data = header + elev
        out = self.stream(data, True)
        ground = struct.unpack_from(f'={188**2}H', out, 565**2 * 8 + 375**2)
        self.assertEqual((ground[0], ground[-1], sum(ground)), (62, 88, 150))
        for bad in (data[:-1], data + b'!', data[:8] + struct.pack('=i', 565) + data[12:],
                    data[:16] + struct.pack('=i', 257) + data[20:],
                    data[:36] + struct.pack('=d', math.nan) + data[44:]):
            self.stream(bad)

        # One small island in otherwise open water. Shore bands precede the
        # palette, and a height exactly on a palette boundary goes to the next band.
        island = bytearray(565**2 * 4)
        for j in range(280, 285):
            for i in range(280, 285):
                struct.pack_into('=i', island, 4 * (j * 565 + i), 500)
        base = b'MSH1' + header[4:] + island
        bands = b''.join(struct.pack('=3d3B', *b) for b in (
            (1, 8, 0, 1, 2, 3), (0.5, 0, 0, 4, 5, 6), (0, 0, 0, 7, 8, 9)))
        data = (base + struct.pack('=3i2d', 8, 1, 2, 0, 0)
                + struct.pack('=H', 56) * 565**2 + bands)
        mesh = self.stream(data, True)
        wet, dry, filled = struct.unpack_from('=3I', mesh, len(out))
        self.assertEqual(filled, 0)
        self.assertGreater(wet, 187**2 * 2)
        colors = mesh[len(out) + 12 + (wet + dry) * 72:]
        self.assertEqual(len(colors), 3 * dry)
        self.assertEqual(set(struct.iter_unpack('3B', colors)), {(1, 2, 3), (7, 8, 9)})
        for bad in (data[:-1], data + b'!',
                    base + struct.pack('=3i', 8, 9, 0) + data[len(base)+12:],
                    base + struct.pack('=i', 12) + data[len(base)+4:],
                    base + struct.pack('=3i', 8, 0, -1) + data[len(base)+12:],
                    data[:-11] + struct.pack('=d', math.nan) + data[-3:]):
            self.stream(bad)

        # One triangle at the summit exercises mesh and ground byte order.
        mask = bytearray(375**2)
        mask[205 * 375 + 129] = 1
        mesh = struct.pack('<9f3I4B', -1472, 1, 592, -1456, 2, 592, -1472, 2, 576,
                           0, 1, 2, 1, 2, 3, 4)
        config = world_recipe.load(RECIPES / 'lofoten.json').native_range_v2
        start = struct.pack('=4s5I2i', b'RNG2', 22, 3, 1, 0, 1, -592, -2688)
        header = start + native.range_shape(config)
        data = header + mask + mesh + bytes(188**2 * 2)
        out = self.stream(data, True)
        self.assertEqual(struct.unpack_from('<f', out, 4), (590,))
        self.assertEqual(out[8:48], mesh[8:48])
        self.assertNotEqual(out[48:51], mesh[48:51])
        self.assertEqual(out[51], 4)
        self.assertEqual(struct.unpack_from('<H', out, 52 + 2 * (102 * 188 + 64)), (59000,))
        for bad in (data[:-1], data + b'!', data[:8] + bytes(4) + data[12:],
                    data[:24] + struct.pack('=i', -584) + data[28:],      # off the 16 m grid
                    data[:44] + bytes(4) + data[48:],                     # no ridges
                    data[:44] + struct.pack('=i', 129) + data[48:],
                    data[:52] + struct.pack('=i', 2) + data[56:],         # neither axis
                    data[:56] + struct.pack('=d', math.nan) + data[64:],
                    header + b'\x02' + data[len(header) + 1:]):
            self.stream(bad)

    def test_protection(self):
        # Place the v1 summit just beyond a boathouse shelf fade and a marina
        # roughness exclusion. Protected heights retain their double precision.
        mountain = native.ATLAS.pack(b'ATL1', 22, 432, 301, 2, 0, 1472, 592, 400,
                                     0, 0, 0, 0, 590, *([0] * 8))
        sites = struct.pack('=6i', native.SITES.index('boathouse'), 329, 264,
                            native.SITES.index('marina'), 340, 252)
        centre = 264 * 565 + 340
        elev = bytearray(struct.pack('=i', 990) * 565**2)
        struct.pack_into('=i', elev, 4 * (centre + 8), 0)
        plane = struct.Struct(f'={565**2}d')
        heights = plane.unpack_from(self.stream(mountain + sites + elev, True))
        self.assertEqual(heights[centre], 590)
        self.assertEqual(heights[centre - 2], 0.99)
        self.assertEqual(heights[centre - 565], 0.99)
        self.assertGreater(heights[centre + 4], 0.99)
        self.assertEqual(heights[centre + 5:centre + 12], (0.99,) * 3 + (0.5,) + (0.99,) * 3)
        for bad in (0, 655351):  # Protected summit or ground overflow.
            struct.pack_into('=i', elev, 4 * centre, bad)
            self.stream(mountain + sites + elev)

    def test_paint(self):
        a, b, c = (-16, 120, 0), (0, 120, 0), (0, 120, 16)
        d, e = (-16, 280, 16), (16, 120, 16)
        faces = [(a, b, c, True), (c, d, a, True), (b, e, c, True), (a, a, a, False)]
        base = (1, 2, 3)
        land = [(face, base) for face in faces]
        native.paint(land, {(-16, 0)})
        self.assertEqual([tri for tri, _ in land], faces)
        self.assertEqual([rgb for _, rgb in land],
                         [(101, 128, 69), (109, 112, 121), base, base])

    def test_recipe(self):
        candidate = json.loads((RECIPES / 'lofoten-native.json').read_bytes())
        peak = candidate.pop('native_mountain_v1')
        default = json.loads((RECIPES / 'lofoten.json').read_bytes())
        config = default['native_range_v2']
        self.assertEqual(config['summit'], peak)
        self.assertEqual(dict(candidate, native_range_v2=config, saltvik=True, homestead=True,
                              ocean=True), default)
        for bad in (dict(default, saltvik=1), dict(candidate, saltvik=True)):
            with self.assertRaisesRegex(world_recipe.RecipeError, 'saltvik'):
                world_recipe.parse(json.dumps(bad).encode())
        with self.assertRaisesRegex(world_recipe.RecipeError, 'ocean'):
            world_recipe.parse(json.dumps(dict(default, ocean=1)).encode())
        for bad in (dict(default, homestead=1), dict(candidate, homestead=True)):
            with self.assertRaisesRegex(world_recipe.RecipeError, 'homestead'):
                world_recipe.parse(json.dumps(bad).encode())
        other = dict(candidate, seed=24, native_range_v2=config)
        self.assertEqual(world_recipe.parse(json.dumps(other).encode()).seed, 24)
        for key in ('saltvik', 'homestead'):
            with self.assertRaisesRegex(world_recipe.RecipeError, f'{key} .*seed 22'):
                world_recipe.parse(json.dumps(dict(other, **{key: True})).encode())
        for bad in (dict(default, native_mountain_v1=peak),
                    dict(default, native_range_v2=True), dict(default, native_range_v2=False)):
            with self.assertRaisesRegex(world_recipe.RecipeError, 'native_range_v2'):
                world_recipe.parse(json.dumps(bad).encode())
        for bad in (None, {}, dict(peak, at=[1, 2]), dict(peak, radius_m=800), dict(peak, noise=1)):
            with self.assertRaises(world_recipe.RecipeError):
                world_recipe.parse(json.dumps(dict(candidate, native_mountain_v1=bad)).encode())

    def test_place(self):
        place = dict(top_m=600, least_m=90, ridges=24, steep=1.7)
        doc = dict(name='any', version=1, native_range_v2=dict(place=place))
        recipe = world_recipe.parse(json.dumps(doc).encode())
        self.assertIsNone(recipe.seed)
        self.assertEqual(recipe.native_range_v2.place.top_m, 600)
        for bad in (dict(place, top_m=656), dict(place, least_m=601), dict(place, ridges=0),
                    dict(place, steep=5), dict(place, steep=True), dict(place, more=1), dict(top_m=600)):
            with self.assertRaisesRegex(world_recipe.RecipeError, 'place'):
                world_recipe.parse(json.dumps(dict(doc, native_range_v2=dict(place=bad))).encode())
        with self.assertRaisesRegex(world_recipe.RecipeError, 'not both'):
            world_recipe.parse(json.dumps(dict(doc, native_range_v2=dict(place=place, ridges=[]))).encode())
        with self.assertRaisesRegex(world_recipe.RecipeError, 'seed'):
            world_recipe.parse(json.dumps(dict(doc, seed=None)).encode())

    def test_ridges(self):
        default = json.loads((RECIPES / 'lofoten.json').read_bytes())
        config = default['native_range_v2']
        summit = config['summit']
        ridge = config['ridges'][0]

        def parse(value):
            recipe = dict(default, native_range_v2=value)
            return world_recipe.parse(json.dumps(recipe).encode()).native_range_v2

        original = parse(config)
        self.assertEqual(len(original.ridges), 24)
        self.assertEqual(original.ridges[0].knots[0], (1824, -2192, 0))
        changed = parse(dict(config, ridges=[dict(ridge, negative=2.5)]))
        header = compile_terrain_range.header(changed)
        self.assertNotEqual(header, compile_terrain_range.header(original))
        self.assertIn('{ true, 2.5, 1.25,', header)
        self.assertIn('{ -2192, 1824, 0 }', header)
        self.assertEqual(header, compile_terrain_range.header(changed))
        massif = parse(dict(config, ridges=[dict(ridge, top_m=72)]))
        sharp = parse(dict(config, ridges=[ridge]))
        self.assertEqual((massif.ridges[0].top_m, sharp.ridges[0].top_m), (72, 0))
        whaleback = parse(dict(config, ridges=[dict(ridge, round_m=300)]))
        self.assertEqual((whaleback.ridges[0].round_m, sharp.ridges[0].round_m), (300, 0))
        self.assertIn('}, 0, 300.0 },', compile_terrain_range.header(whaleback))
        for encode in (compile_terrain_range.header, native.range_shape):
            self.assertEqual(len({encode(r) for r in (massif, sharp, whaleback)}), 3)
        self.assertEqual(len(native.range_shape(original)), 20 + 24 * 156)

        # Only a world's bounds tell whether a point is on its map. The zero ends may lie outside.
        def check(value, bounds=(-592, -2688, 5392, 3296)):
            recipe = world_recipe.parse(json.dumps(dict(default, native_range_v2=value)).encode())
            world_recipe.check_stamps(SimpleNamespace(
                recipe=replace(recipe, stamps=()), bounds=bounds))

        check(config)
        check(dict(config, ridges=[ridge]), (-592, -1904, 5392, 3296))
        for bounds, name in (((1500, -2688, 5392, 3296), 'summit'),
                             ((-592, -1900, 5392, 3296), r'ridges\[0\].knots\[1\]')):
            with self.assertRaisesRegex(SystemExit, f'native_range_v2.{name}.* outside the map'):
                check(dict(config, ridges=[ridge]), bounds)

        invalid = [None, {}, dict(config, extra=True), dict(config, ridges=[]),
                   dict(config, ridges=[ridge] * 129)]
        for bad in (dict(summit, at=[0, 1]), dict(summit, radius_m=400.5),
                    dict(summit, height_m=656)):
            invalid.append(dict(config, summit=bad))
        bad_ridges = [dict(ridge, axis='y'), dict(ridge, positive=0), dict(ridge, negative=-1),
                      dict(ridge, positive=True), dict(ridge, extra=True), dict(ridge, knots=[]),
                      dict(ridge, knots=ridge['knots'] * 2), dict(ridge, top_m=15),
                      dict(ridge, top_m=201), dict(ridge, top_m=True),
                      dict(ridge, round_m=63), dict(ridge, round_m=481),
                      dict(ridge, round_m=300, top_m=72)]
        for knot in ([0], [0, -2192, 2], [0, -2240, 2], [0, -1920, 0], [0, -1920, 656],
                     [0, -1920, True], [0, -1920, 1.5], [1, -1920, 2]):
            bad_ridges.append(dict(ridge, knots=[ridge['knots'][0], knot, ridge['knots'][-1]]))
        bad_ridges.append(dict(ridge, knots=ridge['knots'][:-1]))
        invalid.extend(dict(config, ridges=[r]) for r in bad_ridges)
        for value in invalid:
            with self.assertRaisesRegex(world_recipe.RecipeError, 'native_range_v2'):
                parse(value)

    def test_changed_ferry_calls(self):
        control = world_pack.read_bytes(SHIPPED.read_bytes())
        candidate = dict(control, services=[dict(s) for s in control['services']])
        compare_terrain.compare_records(control, candidate)
        ferry = next(s for s in candidate['services'] if s['id'] == 'ferry_tour')
        # Both berths still exist and the call count and times are unchanged.
        ferry['later_berth_1'], ferry['later_berth_2'] = ferry['later_berth_2'], ferry['later_berth_1']
        world_pack.validate(candidate)
        with self.assertRaisesRegex(ValueError, 'services'):
            compare_terrain.compare_records(control, candidate)

    def test_shared_water_vertex(self):
        control = dict(water=1, bridge_first=2, triangles=[0, 1, 2, 0, 2, 1, 3, 0],
                       vertices=[0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 3, 1])
        points = control['vertices'].copy()
        candidate = dict(control, vertices=points)
        points[10] += 1
        self.assertEqual(compare_terrain.compare_mesh(control, candidate), (1, 1, 0))
        points[7] += 1
        with self.assertRaisesRegex(ValueError, 'water'):
            compare_terrain.compare_mesh(control, candidate)

    def check_stale(self, path):
        # Even a v1 patch re-sealed for the new pack must fail before replay.
        digest = world_pack.content_hash(SHIPPED.read_bytes()).hex().encode('ascii')
        data = path.read_bytes()
        payload = data[:28] + digest + data[92:-32]
        rebound = path.with_suffix('.rebound')
        rebound.write_bytes(payload + hashlib.sha256(payload).digest())
        subprocess.run([VALIDATOR, '--stale', SHIPPED, path, rebound], check=True)

    def check_sidecars(self, world):
        with self.assertRaisesRegex(ValueError, 'original Lofoten'):
            native.sidecar(world, SHIPPED)
        data = native.sidecar(world, self.base)
        header, mask = data[:28], data[92:-32]
        self.assertEqual(struct.unpack('<4sIIiiif', header), (b'TRP1', 1, 22, 1472, 592, 400, 590))
        self.assertEqual(mask, world.geography_cache['native_mask'])
        self.assertEqual(len(data), 2933)

        def changed(offset, replacement):
            # Re-seal so that each bad field reaches its own validation.
            payload = data[:offset] + replacement + data[offset + len(replacement):-32]
            return payload + hashlib.sha256(payload).digest()

        cases = [b'', data[:-1], data + b'!', data + bytes(1 << 20),
                 data[:-1] + bytes([data[-1] ^ 1]), changed(0, b'BAD!'),
                 changed(4, b'\x02'), changed(8, b'\x17'), changed(28, b'0' * 64),
                 changed(12, b'\x01'), changed(16, struct.pack('<i', -30000)),
                 changed(20, struct.pack('<i', 800)), changed(92 + len(mask) // 2, b'\0'),
                 changed(92 + len(mask) - 1, b'\x02')]
        for height in (0, 656, float('inf'), float('nan')):
            cases.append(changed(24, struct.pack('<f', height)))
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            valid = directory / 'valid'
            valid.write_bytes(data)
            self.check_stale(valid)
            bad = [directory / 'missing', directory]
            for i, contents in enumerate(cases):
                path = directory / str(i)
                path.write_bytes(contents)
                bad.append(path)
            outside = directory / 'outside'
            outside.write_bytes(changed(12, struct.pack('<i', 20000)))
            subprocess.run([VALIDATOR, '--sidecars', self.base, valid, outside, *bad], check=True)

            damaged = bytearray(self.base.read_bytes())
            damaged[-1] ^= 1
            baseline = directory / 'world.pack'
            baseline.write_bytes(damaged)
            with self.assertRaisesRegex(world_pack.PackError, 'hash'):
                native.sidecar(world, baseline)
            # Change the generator revision, retaining the same seed and a valid digest.
            damaged[-1] ^= 1
            damaged[40] ^= 1
            baseline.write_bytes(world_pack.seal(damaged))
            with self.assertRaisesRegex(ValueError, 'original Lofoten'):
                native.sidecar(world, baseline)

    def check_range(self, world):
        with self.assertRaisesRegex(ValueError, 'original Lofoten'):
            native.range_sidecar(world, SHIPPED)
        data = native.range_sidecar(world, self.base)
        header, mask = data[:28], data[92:-32]
        self.assertEqual(struct.unpack('<4sIIiiII', header), (b'TRP2', 2, 22, -592, -2688, 16, 375))
        self.assertEqual(len(mask), 375**2)
        self.assertEqual(sum(mask), 35567)
        self.assertEqual(hashlib.sha256(data[:-32]).digest(), data[-32:])

        # Verify the reversed atlas axes against every mesh sample, including the perimeter.
        control = world_pack.read_bytes(self.base.read_bytes())
        self.assertEqual(world.ground_table(), (188, 188, control['ground']))
        mesh = control['mesh']
        selected = {(592 - i % 375 * 16, -2688 + i // 375 * 16)
                    for i, bit in enumerate(mask) if bit}
        points, words = mesh['vertices'], mesh['triangles']
        ids = {i // 3 for i in range(0, len(points), 3) if (points[i], points[i + 2]) in selected}
        self.assertEqual({(points[i * 3], points[i * 3 + 2]) for i in ids}, selected)
        self.assertEqual(len(ids), len(selected))
        for first, last in ((0, mesh['water']), (mesh['bridge_first'], len(words) // 4)):
            for corner in range(3):
                self.assertTrue(ids.isdisjoint(words[first * 4 + corner:last * 4:4]))

        def changed(offset):
            payload = bytearray(data[:-32])
            payload[offset] ^= 1
            return payload + hashlib.sha256(payload).digest()

        cases = [data[:-1], data + b'!', data[:-32] + bytes(32)]
        # Re-seal header edits and a protected sample changed to writable.
        cases.extend(changed(i) for i in (0, 4, 8, 12, 16, 20, 24, 28, 92 + mask.index(0)))
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            valid = directory / 'range.terrain'
            valid.write_bytes(data)
            self.check_stale(valid)
            bad = [directory / 'missing', directory]
            for i, contents in enumerate(cases):
                path = directory / str(i)
                path.write_bytes(contents)
                bad.append(path)
            subprocess.run([VALIDATOR, '--ranges', self.base, valid, *bad], check=True)

        # Exercise the offline adapter on the same input without rebuilding the whole world.
        shipped = world_pack.read_bytes(SHIPPED.read_bytes())
        self.assertEqual(shipped['sha256'],
                         '90ee7be03b66b29cc654553a74d0876612c06cc8a199f87e77fcdc1254069fa5')
        scenery, ground = native.bake_range(world, control['scenery'], (188, 188, control['ground']))
        check_inner_land(self, world_pack.decode_scenery(scenery), shipped['mesh'])
        check_inner_ground(self, ground, shipped['ground'])

    def test_uncut_surface(self):
        world = bake.AtlasWorld(22, 8, recipe=world_recipe.load(RECIPES / 'lofoten.json'))
        native.atlas_fields(world, mesh=True)
        with patch.object(native, 'surface_request', side_effect=AssertionError('second bake')):
            terrain = world.uncut_terrain()
            self.assertIs(world.uncut_terrain(), terrain)
        self.assertEqual((terrain.filled_pockets, len(terrain.water) // 9, len(terrain.colours)),
                         (2054, 134199, 171911))
        self.assertEqual(len(world.geography_cache['shore_segments']), 26631)
        vertices, _, land, _, _ = terrain.cut([])
        self.assertEqual(len(terrain.colours) - len(land), 13)      # flat after rounding
        # Jittered shore ring and a steep sea-cliff face in emission order.
        x, y, z = terrain.land[9 * 12000:9 * 12000 + 3]
        self.assertEqual((round(-x, 4), round(y, 4), round(z, 4)), (-2591.9561, 8.5979, -2032.4552))
        self.assertEqual(terrain.colours[16210], (128, 124, 117))

    def test_ocean(self):
        subprocess.run([VALIDATOR, '--ocean', SHIPPED], check=True)

    def test_lofoten(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.base = Path(directory.name) / 'world.pack'
        shutil.copyfile(BASE, self.base)
        shutil.copy(BASE.with_name('water_atlas.bin'), directory.name)
        legacy = bake.AtlasWorld(22, 8, recipe=world_recipe.load(RECIPES / 'lofoten.json'))
        before = legacy.shaped_heights()
        self.check_range(legacy)
        preview = replace(legacy.recipe, native_range_v2=None, saltvik=False, homestead=False,
                          ocean=False)
        self.assertEqual(before, bake.AtlasWorld(22, 8, recipe=preview).shaped_heights())
        world = bake.AtlasWorld(22, 8, recipe=world_recipe.load(RECIPES / 'lofoten-native.json'))
        after = world.shaped_heights()
        self.check_sidecars(world)
        self.assertEqual(world.elev, legacy.elev)
        self.assertEqual(after[264 * world.S + 340], 590)
        for k, (old, new) in enumerate(zip(before, after)):
            if old == new:
                continue
            i, j = k % world.S, k // world.S
            self.assertLess(old, new)
            self.assertLess(math.hypot(i - 340, j - 264), 25)
            for role, sites in world.atlas_sites.items():
                shelf = bake.RELIEF_KEEP[role] + (90 if role == 'village' else 0)
                for site in sites:
                    distance = 16 * math.hypot(i - site['x'], j - site['y'])
                    self.assertGreaterEqual(distance, max(shelf + 100, plain_terrain.ROUGH_KEEP[role]))
            for row in range(j - 3, j + 4):
                first = row * world.S + i - 3
                self.assertGreater(min(world.elev[first:first + 7]), 0)


def take_limits(pack, other):
    """Give the route pieces of PACK the acceleration limits of OTHER where only their rounding differs.

    The stored packs are older than the native traffic, and one of their limits is a last bit off."""
    for a, b in zip(pack['route_pieces'], other['route_pieces']):
        if math.isclose(a['max_acceleration'], b['max_acceleration'], rel_tol=1e-15):
            a['max_acceleration'] = b['max_acceleration']


class BakeCase(unittest.TestCase):
    """Run the authoring commands, including dressing, route planning and packaging."""

    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)

    def generate(self, recipe, *options, seed=22):
        output = self.root / 'bake'
        subprocess.run([sys.executable, ROOT / 'tools/generate_archipelago.py',
                        '--coast-atlas-seed', str(seed), '--shore-step', '8',
                        '--recipe', RECIPES / recipe, '--output', output, *options],
                       env=dict(os.environ, PROTEUS_TERRAIN_BAKE=str(native.TOOL)), check=True)
        return output / 'world.pack'

    def check_pack(self, generated, fixture):
        actual, expected = generated.read_bytes(), fixture.read_bytes()
        if actual == expected:
            return
        # One limit of a route is rounded differently now (take_limits), and a different zlib can encode the same raw mesh differently. Recompress
        # only the fixture's SCEN, keeping every float bit (including signed zero).
        pack = world_pack.decode(expected)
        take_limits(pack, world_pack.decode(actual))
        scenery = pack['scenery']
        header = map_pack.HEADER.unpack_from(scenery)
        payload = zlib.decompress(scenery[map_pack.HEADER.size:], -15)
        pack['scenery'] = map_pack.compress_mesh(payload, *header[1:6], map_pack.ATLAS_LEVEL)
        self.assertEqual(hashlib.sha256(actual).hexdigest(),
                         hashlib.sha256(world_pack.encode(pack)).hexdigest(), str(fixture))


class LofotenShipped(BakeCase):
    def test_shipped(self):
        self.check_pack(self.generate('lofoten.json'), SHIPPED)


class LofotenBake(BakeCase):
    def test_range(self):
        # Replay changes terrain only. Compare the full result with the original dressing.
        control = self.generate('lofoten.json', '--no-saltvik')
        before, a = compare_terrain.read_bake(control.parent)
        self.check_replay(control, 'lofoten.json', native.range_sidecar)
        # The second command replaces the control files.
        promoted = self.generate('lofoten.json', '--no-homestead')
        after, b = compare_terrain.read_bake(promoted.parent)
        self.assertEqual(after['world_recipe'], dict(before['world_recipe'], saltvik=True, ocean=True))
        self.check_fishing_run(before, after, b)
        self.assertNotEqual(before['water_header_sha256'], after['water_header_sha256'])
        for key in ('atlas', 'places', 'spawn', 'voyages', 'relief'):
            self.assertEqual(before[key], after[key], key)
        for manifest in (before, after):
            caps = manifest['site_discovery'].pop('caps')
            self.assertLessEqual(caps['triangles']['used'], caps['triangles']['budget'])
            parts = caps['scene_parts_near_spawn']
            self.assertLessEqual(parts['parts'], parts['cap'])
        self.assertEqual(before['site_discovery'], after['site_discovery'])
        self.assertEqual(before['settlements'][1:], after['settlements'][1:])
        old, village = before['settlements'][0], after['settlements'][0]
        self.assertEqual((village['name'], village['houses'], village['footways']), ('SALTVIK', 56, 67))
        # Keep every boathouse parcel and berth, including both tie points.
        for key in old.keys() - {'buildings', 'footways', 'max_plinth_m'}:
            self.assertEqual(old[key], village[key], key)
        self.assertEqual(old['buildings'][56:], village['buildings'][56:])

        self.check_saltvik_mesh(a['mesh'], b['mesh'])
        # Only the first village's panes and flock centre can change outside the scenery.
        for world, site, count in ((a, old, 548), (b, village, 620)):
            homes = site['buildings'][:56]
            flock = next(f for f in world['flocks'] if f['id'] == 'saltvik_gulls')
            for axis in ('x', 'z'):
                mean = sum(h[axis] for h in homes) / len(homes)
                self.assertAlmostEqual(flock[axis], mean, delta=.005)  # manifest rounds to cm
                flock[axis] = 0
            windows = world['windows']
            self.check_saltvik_windows(homes, windows[:count])
            del windows[:count]
            world['scenery'] = b''
        check_inner_ground(self, a['ground'], b['ground'])
        self.assertEqual(b['world'], dict(a['world'], navigation_triangles=b['mesh']['water'],
                                         ground_x0=-1296, ground_z0=-3392,
                                         ground_columns=232, ground_rows=232))
        b['world'], b['ground'] = a['world'], a['ground']
        self.assertEqual(a['deck_sea'], [])
        self.assertTrue(b['deck_sea'])
        b['deck_sea'] = []  # test_saltvik_layout checks its shape
        self.assertTrue(world_pack.encode(a) == world_pack.encode(b))

    def check_fishing_run(self, before, after, pack):
        # Remove only the new resident and its berth before comparing all prior records.
        site = after['settlements'][0]
        berth = site['berths'].pop()
        self.assertEqual(berth, dict(id='saltvik_landing', recipe='SKIFF', free=True,
                                    x=-51.66, z=-109.29, heading_radians=2.41, mooring='PONTOON',
                                    ties=[[-54.63, -108.70], [-52.56, -106.40]], deck_m=1.6))
        self.assertEqual(site['free_visitor_berths'].pop(), berth['id'])
        caps = after['site_discovery']['caps']['berths']
        self.assertEqual(caps['used'], len(pack['berths']))
        self.assertLessEqual(caps['used'], caps['cap'])
        self.assertEqual(caps, dict(before['site_discovery']['caps']['berths'],
                                    used=before['counts']['berths'] + 1))

        voyages = after['voyages']
        boat = voyages['craft'].pop()
        self.assertEqual(boat, dict(id='saltvik_fishing', kind='fisher', vessel='saltvik_skiff',
                                   berth=berth['id'], service='resident', home='SALTVIK', pieces=2,
                                   start_s=48, period_s=120, runs=120, path_s=60.1, length_m=138,
                                   ground=[-19, -139], exact=dict(hull_swept=True, min_arc_radius_m=22)))
        events = voyages['timetable_first_run']
        self.assertEqual(events[-3:], [
            dict(craft=boat['id'], event=event, where=where, from_s=start, to_s=end)
            for event, where, start, end in [('leaves', berth['id'], 48, 48),
                                              ('at its turn', '', 71, 85),
                                              ('back at', berth['id'], 108.1, 0)]])
        del events[-3:]
        self.assertEqual(voyages['min_separation_m'], 134)
        self.assertEqual(voyages['min_separation_pair'], ['ferry_tour', boat['id']])
        for key in ('min_separation_m', 'min_separation_pair'):
            voyages[key] = before['voyages'][key]

        slot, ties = pack['berths'].pop(), pack['moorings'].pop()
        self.assertEqual((slot['id'], slot['empty']), (berth['id'], 1))
        for key, tie in zip(('first', 'second'), berth['ties']):
            x, y, z = ties[key]
            self.assertEqual([round(-x, 2), round(z, 2)], tie)
            self.assertAlmostEqual(y, berth['deck_m'])
        vessel, service, route = (pack[key].pop() for key in ('vessels', 'services', 'routes'))
        self.assertEqual(vessel['recipe'], slot['recipe'])
        self.assertEqual(world_pack.BERTH_RECIPES[vessel['recipe']], 'SKIFF')
        self.assertEqual((service['id'], service['vessel'], service['berth'], service['route']),
                         (boat['id'], vessel['id'], slot['id'], route['id']))
        self.assertEqual((service['start_tick'], service['repeat_ticks'], service['runs']),
                         (5760, 14400, 120))
        pieces = pack['route_pieces']
        self.assertEqual((route['first'], route['count']), (len(pieces) - 2, 2))
        for piece, dwell in zip(pieces[-2:], (1680, 0)):
            self.assertEqual(world_pack.PIECES[piece['kind']], 'ARC')
            self.assertEqual((piece['duration'], piece['dwell']), (2765, dwell))
            self.assertEqual((piece['shape'][2], piece['shape'][4]), (22, -math.pi))
        del pieces[-2:]

    def check_saltvik_mesh(self, left, right):
        check_inner_terrain(self, left, right)
        # Added geometry renumbers vertices. Compare actual corners outside Saltvik.
        def distant_faces(mesh):
            points, words = mesh['vertices'], mesh['triangles']
            for i in range(mesh['bridge_first']*4, len(words), 4):
                a, b, c, colour = words[i:i + 4]
                if any(math.hypot(points[3*j], points[3*j+2]) > 300 for j in (a, b, c)):
                    yield colour, tuple(points[3*j:3*j+3] for j in (a, b, c))

        for pair in zip_longest(distant_faces(left), distant_faces(right)):
            self.assertEqual(*pair)

    def check_saltvik_windows(self, homes, windows):
        # Reflect mesh X back to simulation space, then test each pane against the
        # house walls. Glass sits 14 cm outside the wall, facing away from the centre.
        seen = set()
        for window in windows:
            x, _, z = window['position']
            nx, _, nz = window['normal']
            for i, h in enumerate(homes):
                frame = settle.Frame(0, 0, -h['angle_radians'])
                u, v = frame.vector(-x - h['x'], z - h['z'])
                du, dv = frame.vector(-nx, nz)
                width, depth = h['width_m']/2, h['depth_m']/2
                if abs(dv) > .999:
                    u, v, du, width, depth = v, u, dv, depth, width
                if (abs(du) > .999 and abs(u * du - width - .14) < .02
                        and abs(v) + window['width']/2 < depth):
                    seen.add(i)
                    break
            else:
                self.fail(f'pane off wall: {window}')
        self.assertEqual(len(seen), len(homes))

    def check_home_walk(self, world, site):
        # Read the actual renderer path. Project dressed horizontal and front
        # faces back into the berth frame so a moved cabin or missing plank fails.
        header = (ROOT / 'src/render/saltvik_home.h').read_text()
        vectors = re.findall(r'\{ ([-.\d]+)f, ([-.\d]+)f, ([-.\d]+)f \}', header)
        *walk, window = [tuple(map(float, v)) for v in vectors]
        berth = saltvik.fishing_berth(site)
        c, s = math.cos(berth['heading']), math.sin(berth['heading'])

        def local(point):
            x, y, z = point
            x, z = world.frame_xz(x, z)
            dx, dz = x - berth['x'], z - berth['z']
            return (round(dx*c + dz*s, 4), round(y - berth['deck'], 4),
                    round(-dx*s + dz*c, 4))

        floors, walls, ends = [], [], []

        def face(a, b, d, e, colour):
            (x, X), (y, Y), (z, Z) = [(min(axis), max(axis))
                                       for axis in zip(*map(local, (a, b, d, e)))]
            if y == Y and y >= 0:
                floors.append((x, X, z, Z, y))
            if x == X and Y > y:
                walls.append((x, y, Y, z, Z))
            if z == Z and Y > y:
                ends.append((z, y, Y, x, X))

        row, home = saltvik.fisher_home(site)
        finger = next(d for d in site.docks if math.dist(d[0], (berth['x'], berth['z'])) < 3)
        with patch.object(world, 'quad', face):
            saltvik.dock(world, *finger, None)
            saltvik.dock(world, *row['wharf'], row)
            with world.framed(world, home['x'], home['z'], home['angle']):
                saltvik.cabin(world, home, site.sheds.index(home))

        self.assertEqual(walk[0], (2.6, 0, .85))
        u, y, v = walk[-1]
        self.assertIn((u, y, y+2.5, round(v-.61, 4), round(v+.61, 4)), walls)
        u, y, v = window
        self.assertIn((u, round(y-.635, 4), round(y+.635, 4), round(v-.54, 4),
                       round(v+.54, 4)), walls)

        for path in (walk, walk[::-1]):
            for a, b in zip(path, path[1:]):
                self.assertLessEqual(abs(a[1]-b[1]), .201)
                count = math.ceil(math.dist(a, b) / .05)
                for i in range(count+1):
                    u, h, v = (p+(q-p)*i/count for p, q in zip(a, b))
                    top = max((y for x, X, z, Z, y in floors
                               if x-.001 <= u <= X+.001 and z-.001 <= v <= Z+.001
                               and y <= h+1.9), default=-1)
                    self.assertLessEqual(abs(top-h), .201, (u, h, v, top))
                    # The door itself is the endpoint. Allow the risers underfoot.
                    self.assertFalse(any(abs(x-u) < .03 and z <= v <= Z
                                         and y < h+1.9 and Y > h+.21 and x < walk[-1][0]
                                         for x, y, Y, z, Z in walls), (u, h, v))
                    self.assertFalse(any(abs(z-v) < .03 and x <= u <= X
                                         and y < h+1.9 and Y > h+.21
                                         for z, y, Y, x, X in ends), (u, h, v))

    def test_saltvik_layout(self):
        recipe = world_recipe.load(RECIPES / 'lofoten.json')
        world = bake.AtlasWorld(22, 8, recipe=recipe)
        native.atlas_fields(world, mesh=True)
        planner = world.lay().planner
        built = [r for p in planner.plans for r in [it['rect'] for it in p.houses + p.sheds + p.platforms]
                 + [settle.dock_rect(*d) for d in p.docks]]
        site = next(p for p in planner.plans if world.is_saltvik(p))
        self.assertEqual([len(r['sheds']) for r in site.rows], [6, 5])
        self.assertEqual(sum(s['open_bay'] for s in site.sheds), 4)
        self.check_home_walk(world, site)
        # The first 11 segments join the wharves. Every spur ends at one front step.
        self.assertEqual({h['door'] for h in site.houses}, {b for _, b in site.paths[11:]})
        for a, b in site.paths:
            strip = settle.make_rect((a[0]+b[0])/2, (a[1]+b[1])/2, math.dist(a, b), 1.8,
                                     math.atan2(b[1]-a[1], b[0]-a[0]))
            for rect in built:
                self.assertFalse(settle.rect_overlap(strip, rect), (a, b, rect))

        # Drawn sea fills the water cut below each open dock, the homestead's too, and no other.
        # The pack loader checks that it is flat, clear of navigation water and below a deck.
        docks = world.open_docks()
        self.assertEqual(set(docks), {*site.docks, lofoten_homestead.JETTY})
        reached = set()
        for triangle in world.deck_sea():
            hits = {d for d in docks if all(settle.point_in_rect(settle.dock_rect(*d), -x, z, .02)
                                            for x, _, z in triangle)}
            self.assertTrue(hits, triangle)
            reached |= hits
        self.assertEqual(reached, set(docks))

        # Piles, braces and racks must stay inside the existing rectangular water cuts.
        for dock in site.docks:
            row = next((r for r in site.rows if r['wharf'] == dock), None)
            drawn = []
            with patch.object(world.laid, 'add', lambda points, colour: drawn.extend(points)):
                saltvik.dock(world, *dock, row)
            cut = settle.dock_rect(*dock)
            for x, _, z in drawn:
                self.assertTrue(settle.point_in_rect(cut, x, z, .0001), (dock, x, z))

    def test_other_seed(self):
        # A range is recipe data: the same helper raises it on another coast, with no rebuild.
        recipe = json.loads((RECIPES / 'lofoten.json').read_bytes())
        crest = [[64, -576, 0], [256, -576, 220], [384, -576, 380], [512, -560, 260], [704, -576, 0]]
        recipe = dict(name='other', version=1, seed=24, palette=recipe['palette'], native_range_v2=dict(
            summit=dict(at=[-1200, -4704], radius_m=400, height_m=450),
            ridges=[dict(axis='x', negative=1.5, positive=2, knots=crest)]))
        path = self.root / 'other.json'
        path.write_text(json.dumps(recipe))
        pack = world_pack.read_bytes(self.generate(path, seed=24).read_bytes())
        self.assertEqual((pack['seed'], pack['mesh']['water'] > 0), (24, True))
        points, words = pack['mesh']['vertices'], pack['mesh']['triangles']
        top = {(-points[i], points[i + 2]): points[i + 1] for i in range(0, len(points), 3)}
        for x, z, height in crest[1:-1] + [[-1200, -4704, 450]]:
            self.assertEqual(top[x, z], height)
        water = {i for n in range(3) for i in words[n:pack['mesh']['water'] * 4:4]}
        self.assertEqual({points[3 * i + 1] for i in water}, {0})
        self.assertEqual(max(pack['ground']), 45000)

    def test_style(self):
        # A recipe without a seed lays its own range and opens the sea round any coast.
        pack = self.generate('lofoten-style.json', seed=24)
        world = world_pack.read_bytes(pack.read_bytes())
        manifest = json.loads((pack.parent / 'manifest.json').read_text())
        self.assertEqual((world['seed'], len(world['ground'])), (24, 232 * 232))
        placed = manifest['world_recipe']['placed_range']
        # The placed range is a recipe in its own right.
        recipe = world_recipe.parse(json.dumps(dict(
            name='kept', version=1, seed=24, native_range_v2=placed)).encode())
        self.assertGreater(len(recipe.native_range_v2.ridges), 3)
        self.assertGreater(max(world['ground']), 25000)
        points, words = world['mesh']['vertices'], world['mesh']['triangles']
        water = {i for n in range(3) for i in words[n:world['mesh']['water'] * 4:4]}
        self.assertEqual({points[3 * i + 1] for i in water}, {0})
        self.check_native_world(world)

    def check_native_world(self, world):
        # The program that makes worlds without Python gives the same one.
        subprocess.run([os.environ['PROTEUS_WORLD_MAKE'], '--quiet', '--output', self.root, str(world['seed'])],
                       check=True, stdout=subprocess.DEVNULL)
        made = world_pack.read_bytes((self.root / f'{world["seed"]}.pack').read_bytes())
        self.assertEqual(made.keys(), world.keys())
        for key in made.keys() - {'sha256', 'scenery'}:     # those differ with the compressor
            self.assert_close(made[key], world[key], key)

    def assert_close(self, a, b, where):
        # Python writes some positions with nine digits, which can round to the next 32-bit float.
        if a == b:
            return
        self.assertEqual(type(a), type(b), where)
        if isinstance(a, float):
            self.assertLessEqual(abs(a - b), 1.2e-7 * abs(a), where)
        elif isinstance(a, dict):
            self.assertEqual(a.keys(), b.keys(), where)
            for key in a:
                self.assert_close(a[key], b[key], f'{where}.{key}')
        else:
            self.assertIsInstance(a, (list, tuple), where)
            self.assertEqual(len(a), len(b), where)
            for n, pair in enumerate(zip(a, b)):
                self.assert_close(*pair, f'{where}[{n}]')

    def test_preview_base(self):
        self.check_pack(self.generate('lofoten.json', '--legacy-terrain'), BASE)

    def test_trial(self):
        trial = self.generate('lofoten-native.json')
        self.check_replay(trial, 'lofoten-native.json', native.sidecar)

    def check_replay(self, trial, recipe, export):
        base, baked = (world_pack.decode(p.read_bytes()) for p in (BASE, trial))
        take_limits(baked, base)
        compare_terrain.compare_records(base, baked)
        # Replay needs the original pack digest, even when local compression differs.
        control = self.root / 'world.pack'
        shutil.copyfile(BASE, control)
        trial.write_bytes(world_pack.encode(baked))
        for directory in (control.parent, trial.parent):
            shutil.copy(BASE.with_name('water_atlas.bin'), directory)
        world = bake.AtlasWorld(22, 8, recipe=world_recipe.load(RECIPES / recipe))
        world.shaped_heights()
        sidecar = self.root / 'trial.terrain'
        sidecar.write_bytes(export(world, control))
        subprocess.run([VALIDATOR, control, trial, sidecar], check=True)


if __name__ == '__main__':
    native.TOOL = Path(sys.argv.pop(1)).resolve()
    VALIDATOR = Path(sys.argv.pop(1)).resolve()
    unittest.main()
