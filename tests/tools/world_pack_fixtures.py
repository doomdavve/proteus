#!/usr/bin/env python3
"""G5h2: packs for tests/scenery/validate_boat_world_pack.c, with the verdict of tools/world_pack.py.

    python3 tests/tools/world_pack_fixtures.py OUT [--mutations N | --budget]

OUT/cases.bin holds every pack test_world_pack.py refuses (with its rule) and accepts; loads.bin,
packs the format accepts with the C loader's verdict "stage:rule"; a.pack and b.pack are two small
worlds that can be opened; tiny.pack is test_world_pack.tiny(). --mutations writes only
OUT/mutations.bin: N seeded random changes of a.pack and tiny.pack, sealed again, with the rule the
Python reader gives. --budget writes only OUT/budget.bin: packs crafted to cost the loader as much
as the format allows, with the step that must refuse them ("budget:STEP") or the millions of work
units they are accepted with ("accepted:FROM-TO"). A list is (u32 length, verdict, u32 length, pack) to the end of the file.
"""
import argparse
import copy
import math
from pathlib import Path
import random
import struct
import sys
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_world_pack as tests  # noqa: E402
from test_world_pack import map_pack, pack, piece, route, tiny  # noqa: E402

WATER, LAND, TIMBER = (45, 79, 104), (90, 100, 80), (120, 90, 60)


def sea(land_height):
    """Ten by ten water cells of 32 m around the origin but for a corner one, which a deck covers,
    and a strip of land beyond one side."""
    n = 10
    at = lambda i, j: j * (n + 1) + i  # noqa: E731
    vertices = [((i - 5) * 32.0, 0.0, (j - 5) * 32.0) for j in range(n + 1) for i in range(n + 1)]
    cell = lambda i, j: [((at(i, j), at(i, j + 1), at(i + 1, j)), WATER),  # noqa: E731
                         ((at(i + 1, j), at(i, j + 1), at(i + 1, j + 1)), WATER)]
    triangles = [t for j in range(n) for i in range(n) if (i, j) != (9, 9) for t in cell(i, j)]

    def quad(x0, z0, x1, z1, y, color):
        k = len(vertices)
        vertices.extend([(x0, y, z0), (x0, y, z1), (x1, y, z0), (x1, y, z1)])
        triangles.extend([((k, k + 1, k + 2), color), ((k + 2, k + 1, k + 3), color)])
    quad(160.0, -160.0, 192.0, 128.0, land_height, LAND)
    bridge = len(triangles)
    quad(126.0, 126.0, 162.0, 162.0, 1.5, TIMBER)
    return map_pack.pack_bytes(vertices, triangles, bridge), bridge - 2


def playable(kind=0):
    """A world that opens, with a record in every section: kind 1 has other land, names and life."""
    world = tiny()
    scenery, water = sea(5.0 + 4 * kind)
    look = dict(tests.LOOK)
    berth = dict(look, recipe=6, mooring=1, reserved=0, heading=math.pi / 2, empty=1)
    world.update(
        seed=24 + kind, scenery=scenery,
        world=dict(world["world"], coast_recipe=f"coast-{kind}", spawn=(-125.0 * kind, -60.0),
                   spawn_heading=math.pi, navigation_triangles=water),
        deck_sea=[dict(a=(x0, 0.0, 128.0 + 32 * a), b=(128.0, 0.0, 160.0),
                       c=(160.0, 0.0, 128.0 + 32 * c), color=(45, 79, 104, 255))
                  for x0, a, c in ((128.0, 0, 0), (160.0, 0, 1))],
        places=[dict(name=("HOME", "PORT")[kind], position=(0.0, -60.0), radius=65.0),
                dict(name="FAR", position=(90.0, 40.0), radius=70.0)],
        starts=[dict(name="FAR", position=(90.0, 40.0), heading=-1.5)],
        berths=[dict(berth, id="quay_00", x=-120.0 + 10 * kind, z=-120.0, heading=0.5, empty=0),
                dict(berth, id="quay_01", x=-30.0, z=60.0), dict(berth, id="quay_02", x=30.0, z=60.0)],
        moorings=[dict(first=(120.0 - 10 * kind, 1.0, -118.0), second=(118.0, 1.0, -122.0))],
        routes=[route("tour", pack.OPEN_PATH, 0, 4, 100.0),
                dict(route("round", pack.POINTS, 0, 4, 200.0, (0, 1)), phase=0.0),
                route("leg", pack.OPEN_LEG, 4, 1, 30.0, (1, 0))],
        route_points=[dict(x=float(x), z=float(z), radius=10.0)
                      for x, z in ((-100, -100), (80, -100), (80, -30), (-100, -30))],
        route_pieces=[piece(0, (-90, 60, -30, 60, 0), 2400, 600),
                      piece(0, (-30, 60, 30, 60, 0), 2400, 600),
                      piece(1, (30, 20, 40, math.pi / 2, -math.pi / 2), 3000),
                      piece(0, (70, 20, 70, -60, 0), 3000),
                      piece(0, (-60, 100, 20, 100, 0), 3600)],
        services=[dict(world["services"][0], dock_piece=0, later_pieces=(1, 0, 0),
                       repeat_ticks=12000, runs=9)],
        flocks=[dict(world["flocks"][0], count=3 + kind)],
        windows=[dict(world["windows"][0], seed=kind)])
    return world


def loads():
    """(verdict, pack): what the format accepts and the loader judges further."""
    yield "accepted:", pack.write_bytes(playable(0))
    yield "accepted:", pack.write_bytes(playable(1))
    bare = dict(playable(), **{key: [] for _, key, _, least, _ in pack.SECTIONS if not least})
    bare["world"] = dict(bare["world"], life_flags=0)
    yield "accepted:", pack.write_bytes(bare)
    yield "accepted:", pack.write_bytes(dict(playable(), seed=None))

    def change(verdict, *path_and_value):
        *path, value = path_and_value
        world = playable()
        tests.nested(world, path[:-1])[path[-1]] = value
        return verdict, pack.write_bytes(world)
    yield "life:routes", pack.write_bytes(tiny())  # Its path jumps.
    yield change("life:routes", "route_pieces", 1, "shape", (-29.0, 60.0, 30.0, 60.0, 0.0))
    yield change("life:routes", "route_pieces", 0, "max_speed", 1.0)
    yield change("life:routes", "route_points", 1, "x", -100.0)
    yield change("life:routes", "route_points", 0, "radius", 5000.0)
    yield change("life:routes", "routes", 2, "id", "leg-1")  # The core's ids have no hyphen.
    yield change("life:flocks", "flocks", 0, "id", "gulls-1")
    yield change("life:services", "services", 0, "runs", 257)
    yield change("life:services", "services", 0, "repeat_ticks", 11999)
    yield change("life:services", "berths", 1, "x", -29.0)
    yield change("life:services", "berths", 2, "heading", 1.0)
    yield change("life:services", "vessels", 0, "length", 60.0)
    yield change("life:services", "services", 0, "later_pieces", (2, 0, 0))
    yield change("check:spawn_water", "world", "spawn", (0.0, -158.0))
    yield change("check:start", "starts", 0, "position", (500.0, 0.0))
    yield change("check:place_water", "places", 1, "position", (-159.0, 0.0))
    yield change("check:berth_hull", "berths", 0, "x", -160.0)
    yield change("check:mooring", "moorings", 0, "first", (0.0, 1.0, 0.0))
    yield change("check:window", "windows", 0, "position", (1000.0, 0.0, 0.0))
    yield change("check:lantern", "lanterns", 0, "position", (0.0, 1.0, 1000.0))
    yield change("check:resident", "residents", 0, "end", (1000.0, 1.0, 0.0))
    yield change("check:prop", "props", 0, "position", (1000.0, 1.0, 0.0))
    yield change("check:deck_sea_water", "deck_sea", 0, "a", (120.0, 0.0, 120.0))
    yield change("check:deck_sea_flat", "deck_sea", 0, "b", (192.0, 0.0, 128.0))
    yield change("check:traffic_hull", "route_points", 0, "x", -190.0)


# --- packs that cost much work -------------------------------------------------------------------
def crowded(vertices, records, kind="water", prefix=b"", base=None):
    """playable() whose scenery has more VERTICES and triangles: RECORDS is [((a, b, c), copies)] into
    them, before all other water, or the last of the land or structures by KIND. PREFIX goes before
    the DEFLATE stream."""
    world = base or playable()
    scenery, water = sea(5.0)
    head = map_pack.HEADER.unpack(scenery[:32])
    count, bridge = head[2], head[5]
    payload = zlib.decompress(scenery[32:], -15)
    corners, triangles = payload[:12 * count], payload[12 * count:]
    corners += b"".join(struct.pack("<3f", *v) for v in vertices)
    color = dict(water=WATER, land=LAND, structure=TIMBER)[kind]
    extra = b"".join(map_pack.TRIANGLE.pack(*(count + i for i in ids), *color, 255) * copies
                     for ids, copies in records)
    at = dict(water=0, land=16 * bridge, structure=16 * bridge)[kind]
    triangles = triangles[:at] + extra + triangles[at:]
    n = len(extra) // 16
    water += n if kind == "water" else 0
    bridge += n if kind != "structure" else 0
    deflate = zlib.compressobj(1, zlib.DEFLATED, -15)
    stream = prefix + deflate.compress(corners + triangles) + deflate.flush()
    world["scenery"] = map_pack.HEADER.pack(
        head[0], head[1], count + len(vertices), len(triangles) // 16, water, bridge,
        len(corners) + len(triangles), len(stream)) + stream
    world["world"] = dict(world["world"], navigation_triangles=water)
    return world


def waiting(world, seconds):
    """WORLD's tour waits SECONDS longer at its first call, at (-30, 60)."""
    world["route_pieces"][0]["dwell"] += seconds * 120
    world["routes"][0]["period"] += seconds
    world["services"][0]["repeat_ticks"] += seconds * 120
    return world


def blind_water(copies, base=None):
    """COPIES of one water sliver of 64 m beside the tour's first call that covers no hull sample."""
    return crowded([(0.0, 0.0, 56.1), (0.0, 0.0, 56.11), (64.0, 0.0, 56.1)], [((0, 1, 2), copies)],
                   base=base)


def empty_blocks(count):
    """COUNT fixed blocks of DEFLATE that hold nothing, ten bits each."""
    bits = "0100000000" * 4
    return bytes(int(bits[i:i + 8][::-1], 2) for i in range(0, 40, 8)) * (count // 4)


def fleet(services, seconds, around=0):
    """SERVICES visitors of six vessels that sail 96 arcs round a circle, with four calls each and
    SECONDS more of waiting, and then a closed route with a period of AROUND."""
    world = playable()
    base, closed = world["services"][0], world["routes"][1]
    empty = world["berths"][1]
    world.update(berths=world["berths"][:1], moorings=[], routes=[], route_pieces=[], services=[],
                 vessels=[dict(tests.LOOK, id=f"v{i}", recipe=6, reserved=(0, 0, 0)) for i in range(6)])
    calls = (23, 47, 71, 94)
    for n in range(services):
        x, radius, step = -60.0 + 15 * n, 30.0, 2 * math.pi / 96
        pieces = [piece(1, (x, 0, radius, (math.pi * 1.5 - i * step) % (2 * math.pi) - math.pi, -step),
                        600, 1 if i in calls else seconds * 120 if i == 40 else 0) for i in range(96)]
        ticks = sum(p["duration"] + p["dwell"] for p in pieces)
        for k, i in enumerate(calls):
            angle = math.pi / 2 - (i + 1) * step
            world["berths"].append(dict(
                empty, id=f"b{n}{k}", x=x + radius * math.cos(angle), z=radius * math.sin(angle),
                heading=math.atan2(math.sin(angle), math.cos(angle))))
        world["routes"].append(route(f"r{n}", pack.OPEN_PATH, 96 * n, 96, ticks / 120))
        world["route_pieces"] += pieces
        world["services"].append(dict(
            base, id=f"s{n}", vessel=f"v{n % 6}", berth=f"b{n}0", route=f"r{n}", dock_piece=calls[0],
            start_tick=0 if n < 6 else ticks + 10, repeat_ticks=0, runs=1, later_count=3,
            later_berth_1=f"b{n}1", later_berth_2=f"b{n}2", later_berth_3=f"b{n}3",
            later_pieces=calls[1:]))
    if around:
        world["routes"].append(dict(closed, period=float(around)))
    else:
        world.update(route_points=[], route_stops=[])
    return world


def names():
    """Every list of names at its limit, each name equal to the others until its last characters."""
    world = playable()
    world["starts"] = [dict(world["starts"][0], name="S" * 29 + f"{i:02d}") for i in range(32)]
    world["places"] = [dict(world["places"][1], name="P" * 29 + f"{i:02d}") for i in range(32)]
    first = world["berths"][0]
    world["berths"] += [dict(first, id="a" * 20 + f"{i:03d}", x=-120.0 + i % 20 * 2,
                             z=-120.0 + i // 20 * 6) for i in range(124)]
    return world


def budget():
    """(verdict, pack) at BOAT_WORLD_PACK_WORK."""
    yield "accepted:1-2", pack.encode(names())
    yield "budget:inflate", pack.encode(crowded([], [], prefix=empty_blocks(2000000)))
    # The index: 690,000 triangles over the same 5 x 5 cells, then again with every edge a shore's.
    corner = [(91.0, 0.0, -14.0), (91.0, 0.0, -13.99), (153.0, 0.0, 46.0)]  # No hull comes near.
    yield "accepted:250-300", pack.encode(crowded(corner, [((0, 1, 2), 690000)]))
    ends = [(i / 32768 + 63 * k, 0.0, 63.0 * k) for k in range(2) for i in range(20000)]
    edges = [((i % 20000, 20000 + (i * 7 + i // 20000) % 20000, (i * 3 + i // 20000 * 11 + 1) % 20000), 1)
             for i in range(650000)]
    yield "budget:index", pack.encode(crowded(ends, edges))
    far = [(x, 0.0, z) for k in (-1, 1) for x, z in ((k * 19990.0, k * 19990.0), (k * 19999.0, k * 19990.0),
                                                     (k * 19990.0, k * 19999.0))]
    yield "accepted:40-60", pack.encode(crowded(far, [((0, 1, 2), 1), ((3, 4, 5), 1)]))  # 40 km.
    # Deck sea against far water, and against land whose bounds it meets.
    world = crowded([(0.0, 0.0, -140.0), (0.0, 0.0, -139.0), (1.0, 0.0, -140.0)], [((0, 1, 2), 690000)])
    yield "accepted:79-82", pack.encode(dict(world, deck_sea=world["deck_sea"] * 512))  # One look.
    world = crowded([(161.0, 9.0, 128.5), (161.0, 9.0, 161.0), (128.5, 9.0, 161.0)],
                    [((0, 1, 2), 690000)], "land")
    yield "accepted:27-30", pack.encode(dict(world, deck_sea=world["deck_sea"][:1]))
    yield "budget:deck_sea", pack.encode(dict(world, deck_sea=world["deck_sea"][:1] * 1024))
    # Water that every query looks through: at starts and places, at berths, on a voyage.
    world = crowded([(-122.0, 0.0, 33.0), (-122.0, 0.0, 33.01), (-58.0, 0.0, 33.0)],
                    [((0, 1, 2), 400000)])
    world["starts"] = names()["starts"]
    yield "accepted:100-800", pack.encode(world)
    world = blind_water(400000)
    world["berths"] += [dict(world["berths"][1], id=f"more_{i:03d}") for i in range(125)]
    yield "budget:berths", pack.encode(world)
    yield "budget:voyages", pack.encode(blind_water(690000, waiting(playable(), 100)))  # Dense.
    yield "accepted:30-200", pack.encode(waiting(playable(), 86000))  # Long.
    yield "budget:voyages", pack.encode(blind_water(20000, waiting(playable(), 10000)))  # Both.
    yield "accepted:780-800", pack.encode(blind_water(20000, waiting(playable(), 295)))
    # Shore beside it: edges rather than triangles.
    shore = [(30.0 + i * 1e-4 + x, 0.0, 52.5 + z) for i in range(20000)
             for x, z in ((0.0, 0.0), (0.0, 0.4), (0.4, 0.2))]
    yield "budget:voyages", pack.encode(crowded(
        shore, [((3 * i, 3 * i + 1, 3 * i + 2), 1) for i in range(20000)],
        base=waiting(playable(), 10000)))
    # Many long paths: their own pieces, and a closed route's contacts with all of them.
    yield "accepted:121-124", pack.encode(fleet(8, 0))
    yield "budget:voyages", pack.encode(fleet(8, 80000))
    yield "budget:traffic", pack.encode(fleet(7, 0, 86400))


def write_list(path, entries):
    with open(path, "wb") as f:
        for verdict, blob in entries:
            verdict = verdict.encode()
            f.write(struct.pack("<I", len(verdict)) + verdict + struct.pack("<I", len(blob)) + blob)


def verdict_of(blob):
    try:
        pack.read_bytes(blob)
        return "ok"
    except pack.PackError as error:
        return error.rule


def cases():
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(tests.Refusals)
    result = unittest.TestResult()
    suite.run(result)
    if not result.wasSuccessful():
        raise SystemExit(result.failures + result.errors)
    yield from dict.fromkeys(tests.Refusals.blobs)
    for world in (tiny(), dict(tiny(), seed=None), playable(0), playable(1)):
        yield "ok", pack.write_bytes(world)
    # The stream rules zlib states, by hand: each is a SCEN whose payload would be right.
    payload = zlib.decompress(tiny()["scenery"][32:], -15)
    for level in (0, 1, 9):
        for strategy in (zlib.Z_DEFAULT_STRATEGY, zlib.Z_FIXED, zlib.Z_HUFFMAN_ONLY, zlib.Z_RLE):
            for flush in (zlib.Z_NO_FLUSH, zlib.Z_SYNC_FLUSH):  # A sync flush is an empty block.
                deflate = zlib.compressobj(level, zlib.DEFLATED, -15, 9, strategy)
                data = deflate.compress(payload[:70]) + deflate.flush(flush) if flush else b""
                data += deflate.compress(payload[70 if flush else 0:]) + deflate.flush()
                world = dict(tiny(), scenery=tiny()["scenery"][:28] + struct.pack("<I", len(data)) + data)
                yield verdict_of(pack.encode(world)), pack.encode(world)
    # Bombs: streams that would give 64 MiB, and blocks that run on past the payload.
    for size in (len(payload) + 1, 1 << 16, 1 << 26):
        deflate = zlib.compressobj(9, zlib.DEFLATED, -15)
        data = deflate.compress(payload + bytes(size - len(payload))) + deflate.flush()
        world = dict(tiny(), scenery=tiny()["scenery"][:28] + struct.pack("<I", len(data)) + data)
        yield "scenery_stream", pack.encode(world)
    stored = b"".join(struct.pack("<BHH", 0, 65535, 0) + bytes(65535) for _ in range(40))
    world = dict(tiny(), scenery=tiny()["scenery"][:28] + struct.pack("<I", len(stored)) + stored)
    yield "scenery_stream", pack.encode(world)


def mutate(rng, blob):
    """BLOB with one to four changes, mostly in contents, sealed unless the header is left wrong."""
    out = bytearray(blob)
    for _ in range(rng.randrange(1, 5)):
        at = rng.randrange(len(out)) if rng.random() < .8 else rng.randrange(96 + 19 * 32)
        kind = rng.randrange(6)
        if kind == 0:
            out[at] ^= 1 << rng.randrange(8)
        elif kind == 1:
            out[at] = rng.randrange(256)
        elif kind == 2 and at + 4 <= len(out):
            struct.pack_into("<I", out, at & ~3, rng.choice(
                (0, 1, 2, 2**31, 2**31 - 1, 2**32 - 1, 2**32 - 2, 0x7FC00000, 0x7F800000)))
        elif kind == 3 and at + 8 <= len(out) and at & ~3 <= len(out) - 8:
            struct.pack_into("<Q", out, at & ~3, rng.choice((0, 1, 2**63, 2**64 - 1, 2**32)))
        elif kind == 4:
            end = min(len(out), at + rng.randrange(1, 64))
            start = rng.randrange(len(out))
            out[at:end] = (out[start:start + end - at] + bytes(64))[:end - at]
        elif kind == 5 and rng.random() < .1 and len(out) > 200:
            del out[rng.randrange(96, len(out)):]
            struct.pack_into("<Q", out, 16, len(out))
    return pack.seal(bytes(out)) if len(out) >= 96 else bytes(out)


def mutations(count):
    rng = random.Random(20261130)
    sources = [pack.write_bytes(playable()), pack.write_bytes(tiny())]
    for n in range(count):
        blob = mutate(rng, sources[n % 2])
        yield verdict_of(blob), blob


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("out", type=Path)
    parser.add_argument("--mutations", type=int, default=0)
    parser.add_argument("--budget", action="store_true")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    if args.mutations:
        write_list(args.out / "mutations.bin", mutations(args.mutations))
        return
    if args.budget:
        write_list(args.out / "budget.bin", budget())
        return
    write_list(args.out / "cases.bin", cases())
    write_list(args.out / "loads.bin", loads())
    for name, world in (("a", playable(0)), ("b", playable(1)), ("tiny", tiny())):
        (args.out / f"{name}.pack").write_bytes(pack.write_bytes(world))


if __name__ == "__main__":
    main()
