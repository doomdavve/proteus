#!/usr/bin/env python3
"""G5h1: the world pack format over a tiny synthetic world (no bake, well under a second).

Round trip of every section, determinism, the content hash, and one refusal per rule of
docs/PROCEDURAL_WORLD.md. With a bake directory it checks a real pack against the bake's own files:

    python3 tests/tools/test_world_pack.py --bake build/g5h1/s24
"""
import copy
import json
import math
from pathlib import Path
import re
import struct
import sys
import types
import unittest
from unittest import mock
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import archipelago_pack  # noqa: E402
import bake_diagnostics  # noqa: E402
import map_pack  # noqa: E402
import world_pack as pack  # noqa: E402
import world_lay

LOOK = dict(length=0.0, beam=0.0, mast_height=0.0, hull=(1, 2, 3, 255), deck=(0, 0, 0, 0),
            trim=(4, 5, 6, 255), name="")


def scenery(vertices=None, triangles=None, bridge=3):
    """Two water triangles, one of land and one structure, as map_pack writes them."""
    vertices = vertices or [(0, 0, 0), (32, 0, 0), (0, 0, 32), (32, 0, 32), (64, 5, 0), (64, 5, 32)]
    triangles = triangles or [((0, 2, 1), (45, 79, 104)), ((1, 2, 3), (45, 79, 104)),
                              ((1, 3, 4), (90, 100, 80)), ((4, 3, 5), (120, 90, 60))]
    return map_pack.pack_bytes([tuple(map(float, v)) for v in vertices], triangles, bridge)


def piece(kind, shape, duration, dwell=0):
    return dict(kind=kind, reserved=0, shape=tuple(map(float, shape)), duration=duration,
                tick_seconds=pack.TICK_SECONDS, max_speed=9.0, max_acceleration=3.0, dwell=dwell)


def route(ident, shape, first, count, period, stops=(0, 0)):
    return dict(id=ident, shape=shape, recipe=7, retain=0xFF, loop=0, speed=5.0, accel=1.0, phase=0.0,
                period=period, first=first, count=count, first_stop=stops[0], stop_count=stops[1])


def tiny():
    """A world with at least one record in every section."""
    berth = dict(LOOK, id="quay_00", recipe=6, mooring=2, empty=0, reserved=0, x=1.5, z=-2.25,
                 heading=0.5)
    service = dict(vessel="ferry", berth="quay_01", route="tour", kind=1, dock_piece=0, start_tick=0,
                   repeat_ticks=4000, runs=9, later_count=1, later_berth_1="quay_02",
                   later_berth_2="", later_berth_3="", later_pieces=(1, 0, 0), id="tour")
    return dict(
        seed=0, recipe=7, scenery=scenery(), ground=[0, 100, 200, 65535, 1, 2],
        world=dict(coast_recipe="coast-test", life_version=3, life_flags=31, spawn=(-0.0, -150.0),
                   spawn_heading=3.0, navigation_triangles=2, ground_columns=3, ground_rows=2,
                   ground_x0=-32.0, ground_z0=-16.0, ground_step=32.0, reserved=0),
        deck_sea=[dict(a=(64.0, 0.0, 0.0), b=(64.0, 0.0, 8.0), c=(72.0, 0.0, 0.0),
                       color=(45, 79, 104, 255))],
        places=[dict(name="HOME", position=(0.0, 0.0), radius=65.0),
                dict(name="FAR", position=(5.0, 6.0), radius=70.0)],
        starts=[dict(name="FAR", position=(5.0, 6.0), heading=-1.5)],
        berths=[berth, dict(berth, id="quay_01", empty=1), dict(berth, id="quay_02", empty=1)],
        moorings=[dict(first=(1.0, 1.0, 2.0), second=(3.0, 1.0, 4.0))],
        routes=[route("tour", pack.OPEN_PATH, 0, 2, 20.0),
                route("round", pack.POINTS, 0, 3, 100.0, (0, 1)),
                route("leg", pack.OPEN_LEG, 2, 1, 10.0, (1, 0))],
        route_points=[dict(x=float(x), z=float(z), radius=2.0) for x, z in ((0, 0), (9, 0), (9, 9))],
        route_stops=[dict(id="landing", segment=1, dwell=-1.0)],
        route_pieces=[piece(0, (0, 0, 30, 0, 0), 1000, 200), piece(1, (30, 20, 20, -1.5, 1), 1000, 200),
                      piece(0, (0, 0, 0, 30, 0), 1200)],
        vessels=[dict(LOOK, id="ferry", recipe=6, reserved=(0, 0, 0))],
        services=[service],
        flocks=[dict(id="gulls", recipe=0, implicit_cues=0, reserved=(0, 0), x=1.0, z=2.0, count=5,
                     seed=51011, phase=0.0, radius=24.0, height=9.0, rate=0.25, follow_actor=2,
                     first_cue=0, cue_count=1)],
        flock_cues=[dict(start_tick=0, end_tick=120, fade_ticks=12, kind=1, amplitude=0.5)],
        windows=[dict(position=(1.0, 2.0, 3.0), normal=(0.0, 0.0, 1.0), width=1.0, height=1.5,
                      seed=0xFFFFFFFF)],
        lanterns=[dict(position=(1.0, 20.0, 3.0), width=2.0)],
        residents=[dict(start=(0.0, 1.0, 0.0), end=(1.0, 1.0, 1.0), period=60.0, phase=0.5,
                        coat=(9, 8, 7, 255), pause=3.0, carry=1, point_count=1,
                        points=(1.0, 1.0, 1.0) + (0.0,) * 69)],
        props=[dict(kind=1, position=(1.0, 9.0, 3.0), heading=0.5, size=2.5, color=(1, 2, 3, 255),
                    second=(4, 5, 6, 255), seed=7)])


def strip(world):
    return {k: v for k, v in world.items() if k not in ("sha256", "mesh")}


def nested(world, path):
    for key in path:
        world = world[key]
    return world


class Format(unittest.TestCase):
    def test_round_trip_of_every_section(self):
        world = tiny()
        blob = pack.write_bytes(world)
        back = pack.read_bytes(blob)
        self.assertEqual(strip(back), world)
        for _, key, *_ in pack.SECTIONS:
            self.assertTrue(back[key], key)
        self.assertEqual(math.copysign(1, back["world"]["spawn"][0]), -1)
        self.assertEqual(back["sha256"], blob[64:96].hex())
        mesh = back["mesh"]
        self.assertEqual((mesh["water"], mesh["bridge_first"], len(mesh["triangles"])), (2, 3, 16))
        # The scenery pack is embedded byte for byte: today's loader can read it in place.
        self.assertIn(world["scenery"], blob)

    def test_layout_is_the_one_the_spec_states(self):
        """Read by hand, without the module's own structs."""
        blob = pack.write_bytes(tiny())
        self.assertEqual(blob[:8], b"PWLD\r\n\x1a\n")
        self.assertEqual(struct.unpack_from("<IIQIIIII", blob, 8), (1, 96, len(blob), 20, 32, 1, 0, 7))
        at = 96 + 20 * 32
        strides = dict(WRLD=72, SCEN=1, DECK=40, GRND=2, PLAC=44, STRT=44, BRTH=84, MOOR=24, ROUT=64,
                       RPNT=12, RSTP=32, RPCE=88, VESL=72, SERV=204, FLOK=72, FCUE=20, WIND=36,
                       LANT=16, RESD=336, PROP=36)
        for i, (tag, stride) in enumerate(strides.items()):
            entry = struct.unpack_from("<4sIIQQI", blob, 96 + 32 * i)
            self.assertEqual(entry[:4], (tag.encode(), 0, stride, at))
            self.assertEqual(entry[4], stride * entry[5])
            at = (at + entry[4] + 7) // 8 * 8
        self.assertEqual(at, len(blob))

    def test_the_writer_is_deterministic_and_knows_no_clock(self):
        blob = pack.write_bytes(tiny())
        with mock.patch("time.time", side_effect=AssertionError), \
                mock.patch("time.perf_counter", side_effect=AssertionError):
            self.assertEqual(pack.write_bytes(tiny()), blob)
        # Extra facts about a bake (dates, paths, timings) have no place to go.
        world = dict(tiny(), output="/tmp/a", diagnostics={"seconds": 1.5}, date="2026-11-30")
        self.assertEqual(pack.write_bytes(world), blob)

    def test_the_hash_follows_every_section_and_the_identity(self):
        base = pack.write_bytes(tiny())
        seen = {pack.content_hash(base)}
        change = dict(
            world=lambda w: w["world"].update(spawn=(1.0, 2.0)),
            scenery=lambda w: w.update(scenery=scenery(bridge=4)),
            ground=lambda w: w["ground"].__setitem__(0, 7),
            deck_sea=lambda w: w["deck_sea"][0].update(color=(1, 1, 1, 255)),
            berths=lambda w: w["berths"][0].update(x=9.0),
            moorings=lambda w: w["moorings"][0].update(first=(1.0, 1.0, 9.0)),
            routes=lambda w: w["routes"][0].update(speed=4.0),
            route_points=lambda w: w["route_points"][0].update(radius=3.0),
            route_stops=lambda w: w["route_stops"][0].update(dwell=4.0),
            route_pieces=lambda w: w["route_pieces"][0].update(max_speed=8.0),
            vessels=lambda w: w["vessels"][0].update(name="AN-NA 2"),
            services=lambda w: w["services"][0].update(start_tick=1),
            flocks=lambda w: w["flocks"][0].update(seed=1),
            flock_cues=lambda w: w["flock_cues"][0].update(amplitude=0.25),
            windows=lambda w: w["windows"][0].update(seed=1),
            lanterns=lambda w: w["lanterns"][0].update(width=1.0),
            residents=lambda w: w["residents"][0].update(carry=0),
            props=lambda w: w["props"][0].update(seed=8),
            places=lambda w: w["places"][1].update(name="NEAR"),
            starts=lambda w: w["starts"][0].update(heading=1.0))
        self.assertEqual(set(change), {key for _, key, *_ in pack.SECTIONS})
        change["seed"] = lambda w: w.update(seed=1)
        change["no seed"] = lambda w: w.update(seed=None)
        change["recipe"] = lambda w: w.update(recipe=8)
        for name, edit in change.items():
            world = tiny()
            edit(world)
            digest = pack.read_bytes(pack.write_bytes(world))["sha256"]
            self.assertNotIn(digest, seen, name)
            seen.add(digest)

    def test_optional_sections_are_omitted_when_empty(self):
        world = dict(tiny(), deck_sea=[], starts=[], berths=[], moorings=[], routes=[],
                     route_points=[], route_stops=[], route_pieces=[], vessels=[], services=[],
                     flocks=[], flock_cues=[], windows=[], lanterns=[], residents=[],
                     props=[])
        world["world"] = dict(world["world"], life_flags=0)
        blob = pack.write_bytes(world)
        self.assertEqual(struct.unpack_from("<I", blob, 24), (4,))
        self.assertEqual(strip(pack.read_bytes(blob)), world)


class Refusals(unittest.TestCase):
    """Every rule, by its name."""
    used = set()
    blobs = []  # (rule, pack) of every refusal: world_pack_fixtures.py gives them to the C loader.

    def refuse(self, rule, blob):
        Refusals.blobs.append((rule, blob))
        with self.assertRaises(pack.PackError) as caught:
            pack.read_bytes(blob)
        self.assertEqual(caught.exception.rule, rule, str(caught.exception))
        Refusals.used.add(rule)

    def edit(self, rule, at, value, fmt="<I"):
        """The tiny pack with VALUE at byte AT, sealed again so that only the rule can refuse it."""
        blob = bytearray(self.blob)
        struct.pack_into(fmt, blob, at, value)
        self.refuse(rule, pack.seal(bytes(blob)))

    def world(self, rule, *path_and_value):
        """The tiny world with the value at a key path replaced, encoded unchecked."""
        *path, value = path_and_value
        world = tiny()
        nested(world, path[:-1])[path[-1]] = value
        self.refuse(rule, pack.encode(world))
        with self.assertRaises(pack.PackError):
            pack.write_bytes(world)

    def setUp(self):
        self.blob = pack.write_bytes(tiny())

    def test_container(self):
        blob = self.blob
        self.refuse("size", b"")
        self.refuse("size", blob[:95])
        self.refuse("size", blob[:-8])
        self.refuse("size", blob + bytes(8))
        self.edit("magic", 0, 0)
        self.edit("version", 8, 2)
        self.edit("version", 8, 0)
        self.edit("layout", 12, 128)
        self.edit("layout", 28, 40)
        self.edit("size", 16, len(blob) + 8, "<Q")
        self.edit("size", 16, 2**64 - 1, "<Q")
        self.edit("section_count", 24, 0)
        self.edit("section_count", 24, 21)
        self.edit("section_count", 24, 2**32 - 1)
        self.edit("reserved", 32, 2)
        self.edit("reserved", 32, 3)
        self.edit("reserved", 44, 1)
        flipped = bytearray(blob)
        flipped[-1] ^= 1
        self.refuse("hash", bytes(flipped))
        for at in (64, 200, len(blob) // 2):  # The hash, the table, the contents.
            flipped = bytearray(blob)
            flipped[at] ^= 0x10
            self.refuse("hash", bytes(flipped))

    def test_truncation_anywhere_is_refused(self):
        for n in range(0, len(self.blob), 37):
            self.refuse("size", self.blob[:n])

    def test_section_table(self):
        first, second = 96, 96 + 32
        self.edit("section_unknown", first, b"WHAT", "<4s")
        self.edit("section_order", second, b"WRLD", "<4s")
        blob = bytearray(self.blob)  # PLAC and STRT have equal records.
        struct.pack_into("<4s", blob, 96 + 32 * 4, b"STRT")
        struct.pack_into("<4s", blob, 96 + 32 * 5, b"PLAC")
        self.refuse("section_order", pack.seal(bytes(blob)))
        self.edit("reserved", first + 4, 1)
        self.edit("stride", first + 8, 76)
        self.edit("offset", first + 12, 0, "<Q")
        self.edit("offset", first + 12, 2**64 - 8, "<Q")
        self.edit("section_size", first + 20, 2**64 - 72, "<Q")
        self.edit("section_size", first + 20, 144, "<Q")
        self.edit("count", first + 28, 0)
        self.edit("count", first + 28, 2)
        self.edit("count", first + 28, 2**32 - 1)
        # Consistent size and count, but past the end of the file.
        blob = bytearray(self.blob)
        entry = 96 + 32 * 18
        count = 256
        struct.pack_into("<QI", blob, entry + 20, 336 * count, count)
        self.refuse("offset", pack.seal(bytes(blob)))
        at, size = struct.unpack_from("<QQ", self.blob, 96 + 32 * 3 + 12)  # GRND: 12 bytes.
        self.assertEqual(size % 8, 4)
        self.edit("padding", at + size, 1, "<B")
        self.edit("padding", at + size + 3, 1, "<B")
        blob = bytearray(self.blob)  # One section fewer leaves the last one unclaimed.
        struct.pack_into("<I", blob, 24, 18)
        self.refuse("offset", pack.seal(bytes(blob)))

    def test_missing_and_trailing_sections(self):
        for key, rule in (("places", "section_missing"), ("ground", "section_missing")):
            world = tiny()
            world[key] = []
            self.refuse(rule, pack.encode(world))
        # A file longer than its sections, its size and hash adjusted.
        blob = bytearray(self.blob + bytes(8))
        struct.pack_into("<Q", blob, 16, len(blob))
        self.refuse("size", pack.seal(bytes(blob)))

    def test_every_count_is_bounded(self):
        for tag, key, _, _, most in pack.SECTIONS:
            if key in ("world", "scenery", "ground"):
                continue
            world = tiny()
            world[key] = [copy.deepcopy(world[key][0]) for _ in range(most + 1)]
            self.refuse("count", pack.encode(world))

    def test_text(self):
        good = b"HOME".ljust(32, b"\0")
        for bad in (b"H" * 32, b"HO\0E".ljust(32, b"\0"), b"HO\nE".ljust(32, b"\0"),
                    "HÖME".encode("latin-1").ljust(32, b"\0")):
            self.assertEqual(len(bad), len(good))
            world = tiny()
            world["places"][0]["name"] = bad
            self.refuse("text", pack.encode(world))
        world = tiny()
        world["places"][0]["name"] = "NORDVÅG"
        self.assertEqual(pack.read_bytes(pack.write_bytes(world))["places"][0]["name"], "NORDVÅG")
        world = tiny()
        world["places"][0]["name"] = "H" * 32
        with self.assertRaises(pack.PackError):
            pack.encode(world)

    def test_every_float_must_be_finite(self):
        tested = 0
        for _, key, fields, _, _ in pack.SECTIONS:
            for name, fmt in fields:
                if fmt[-1] not in "fd":
                    continue
                for bad in (math.nan, math.inf, -math.inf):
                    world = tiny()
                    record = world[key] if key == "world" else world[key][0]
                    size = pack._arity(fmt)
                    record[name] = (bad,) + record[name][1:] if size else bad
                    self.refuse("finite", pack.encode(world))
                    tested += 1
        self.assertGreater(tested, 150)
        self.world("finite", "scenery", scenery(vertices=[
            (0, 0, 0), (32, 0, 0), (0, 0, 32), (32, 0, 32), (64, math.nan, 0), (64, 5, 32)]))

    def stream(self, payload, head=None, tail=b"", water=2, bridge=3, vertices=6, triangles=4,
               raw=None):
        deflate = zlib.compressobj(9, zlib.DEFLATED, -15)
        data = (deflate.compress(payload) + deflate.flush() if raw is None else raw) + tail
        fields = head or (pack.SCENERY_MAGIC, 1, vertices, triangles, water, bridge, 12 * 6 + 16 * 4,
                          len(data))
        return struct.pack("<8I", *fields) + data

    def test_scenery(self):
        good = tiny()["scenery"]
        payload = zlib.decompress(good[32:], -15)
        check = lambda rule, blob: self.world(rule, "scenery", blob)  # noqa: E731
        check("scenery", b"PSCN")
        for version in (0, 2, 3, 4):
            check("scenery", good[:4] + struct.pack("<I", version) + good[8:])
        check("scenery_counts", self.stream(payload, vertices=800001))
        check("scenery_counts", self.stream(payload, triangles=800001))
        check("scenery_counts", self.stream(payload, water=0))
        check("scenery_counts", self.stream(payload, water=4))
        check("scenery_counts", self.stream(payload, bridge=5))
        check("scenery_size", self.stream(payload, vertices=7))
        check("scenery_size", self.stream(payload, head=(pack.SCENERY_MAGIC, 1, 6, 4, 2, 3, 136, 9)))
        check("scenery_stream", self.stream(payload + b"\0"))
        check("scenery_stream", self.stream(payload[:-1]))
        check("scenery_stream", self.stream(payload, tail=b"\0"))
        check("scenery_stream", self.stream(payload, raw=b"\xff\xff\xff"))
        check("scenery_stream", self.stream(payload + bytes(1 << 24)))  # A bomb stops at its size.
        check("scenery_index", self.stream(payload[:72] + struct.pack("<I", 6) + payload[76:]))
        check("scenery_water", self.stream(payload, water=1))
        check("scenery_water", self.stream(payload, water=3))
        check("range", scenery(vertices=[(0, 0, 0), (32, 0, 0), (0, 0, 32), (32, 0, 32),
                                         (20001, 5, 0), (64, 5, 32)]))
        check("water_span", scenery(vertices=[(0, 0, 0), (65, 0, 0), (0, 0, 32), (32, 0, 32),
                                              (64, 5, 0), (64, 5, 32)]))
        self.world("navigation", "world", "navigation_triangles", 1)

    def test_world_record(self):
        self.world("life_version", "world", "life_version", 2)
        self.world("reserved", "world", "life_flags", 63)
        self.world("reserved", "world", "reserved", 1)
        self.world("range", "world", "spawn", (20001.0, 0.0))
        self.world("range", "world", "spawn_heading", 7.0)
        self.world("ground", "world", "ground_columns", 4)
        self.world("ground", "world", "ground_rows", 2**31)  # 3 x 2^31 must not wrap.
        self.world("ground", "world", "ground_columns", 0)
        self.world("range", "world", "ground_x0", 1e9)
        self.world("range", "world", "ground_step", 0.0)
        self.world("deck_sea", "deck_sea", 0, "a", (64.0, 1.0, 0.0))
        self.world("range", "deck_sea", 0, "a", (64.0, 0.0, 30000.0))
        self.world("water_span", "deck_sea", 0, "a", (200.0, 0.0, 0.0))

    def test_places_and_starts(self):
        for key in ("places", "starts"):
            for name in ("", "  ", "A,B"):
                self.world("name", key, 0, "name", name)
            self.world("range", key, 0, "position", (0.0, -20001.0))
        self.world("range", "places", 0, "radius", 0.0)
        self.world("range", "starts", 0, "heading", 7.0)
        self.world("unique", "places", 1, "name", "home")
        world = tiny()
        world["starts"].append(dict(world["starts"][0], name="far"))
        self.refuse("unique", pack.encode(world))

    def test_life(self):
        for bit in (1, 2, 4 + 2, 8, 16):
            self.world("present", "world", "life_flags", 31 & ~bit)
        for key in ("berths", "routes", "route_stops", "vessels", "services", "flocks"):
            for bad in ("", "Quay", "1quay", "quay 1", "_quay"):
                self.world("id", key, 0, "id", bad)
        for key in ("berths", "vessels"):
            self.world("enum", key, 0, "recipe", 7)
            self.world("color", key, 0, "hull", (1, 2, 3, 0))
            self.world("name", key, 0, "name", "lower")
            self.world("name", key, 0, "name", "A" * 17)
            self.world("range", key, 0, "length", -1.0)
            self.world("range", key, 0, "beam", 21.0)
            self.world("range", key, 0, "mast_height", 31.0)
        self.world("unique", "berths", 1, "id", "quay_00")
        self.world("unique", "vessels", 0, "id", "quay_00")
        self.world("unique", "routes", 1, "id", "tour")
        self.world("enum", "berths", 0, "mooring", 3)
        self.world("enum", "berths", 0, "empty", 2)
        self.world("reserved", "berths", 0, "reserved", 1)
        self.world("reserved", "vessels", 0, "reserved", (0, 0, 1))
        self.world("range", "berths", 0, "x", 20001.0)
        self.world("range", "berths", 0, "heading", 7.0)
        self.world("range", "moorings", 0, "second", (0.0, 0.0, 20001.0))
        world = tiny()
        world["moorings"] *= 4
        self.refuse("moorings", pack.encode(world))
        world = tiny()
        world["berths"] += [dict(world["berths"][0], id=f"b{i}") for i in range(125)]
        world["vessels"] += [dict(world["vessels"][0], id=f"v{i}") for i in range(3)]
        self.refuse("hulls", pack.encode(world))

    def test_routes(self):
        for shape in (0, 1, 5, 255):
            self.world("enum", "routes", 0, "shape", shape)
        self.world("enum", "routes", 0, "recipe", 8)
        self.world("enum", "routes", 0, "retain", 1)
        self.world("enum", "routes", 0, "loop", 2)
        self.world("enum", "routes", 0, "phase", 1.0)
        self.world("enum", "routes", 1, "loop", 1)
        self.world("enum", "routes", 2, "loop", 1)
        for field, bad in (("speed", 41.0), ("accel", -1.0), ("phase", 1e6), ("period", 1.0)):
            self.world("range", "routes", 0, field, bad)
        self.world("period", "routes", 0, "period", 21.0)
        for field, bad in (("first", 1), ("first", 2**32 - 1), ("count", 0), ("count", 97),
                           ("count", 4), ("first_stop", 1), ("stop_count", 9)):
            self.world("span", "routes", 0, field, bad)
        self.world("span", "routes", 1, "count", 2)
        self.world("span", "routes", 1, "count", 33)
        self.world("span", "routes", 1, "stop_count", 2)
        self.world("span", "routes", 2, "count", 2)
        for key in ("route_points", "route_pieces", "route_stops"):  # An item no route owns.
            world = tiny()
            world[key].append(dict(world[key][0], **({"id": "other"} if key == "route_stops" else {})))
            self.refuse("span", pack.encode(world))
        self.world("range", "route_points", 0, "x", 20001.0)
        self.world("range", "route_points", 0, "radius", -1.0)
        self.world("reference", "route_stops", 0, "segment", 3)
        self.world("range", "route_stops", 0, "dwell", -2.0)
        world = tiny()
        world["route_stops"].append(dict(world["route_stops"][0], segment=2))
        world["routes"][1]["stop_count"] = 2
        self.refuse("unique", pack.encode(world))
        world["route_stops"][1].update(id="other", segment=1)
        self.refuse("reference", pack.encode(world))
        self.world("enum", "route_pieces", 0, "kind", 2)
        self.world("reserved", "route_pieces", 0, "reserved", 1)
        self.world("tick", "route_pieces", 0, "tick_seconds", 1 / 60)
        self.world("range", "route_pieces", 0, "shape", (0.0, 0.0, 1e300, 0.0, 0.0))
        self.world("reserved", "route_pieces", 0, "shape", (0.0, 0.0, 30.0, 0.0, 1.0))
        self.world("range", "route_pieces", 1, "shape", (30.0, 20.0, 0.0, 0.0, 1.0))
        self.world("range", "route_pieces", 1, "shape", (30.0, 20.0, 20.0, 7.0, 1.0))
        self.world("range", "route_pieces", 1, "shape", (30.0, 20.0, 20.0, 0.0, 0.0))
        self.world("range", "route_pieces", 1, "shape", (30.0, 20.0, 20.0, 0.0, 3.5))
        for field, bad in (("duration", 0), ("duration", 2**64 - 1), ("dwell", 2**32),
                           ("max_speed", 0.0), ("max_acceleration", -1.0)):
            self.world("range", "route_pieces", 0, field, bad)
        world = tiny()
        world["route_pieces"][2].update(dwell=120)
        self.refuse("enum", pack.encode(world))

    def test_services(self):
        change = lambda rule, **kw: [self.world(rule, "services", 0, k, v)  # noqa: E731
                                     for k, v in kw.items()]
        change("enum", kind=2)
        change("reference", route="missing", vessel="missing", berth="missing", dock_piece=2)
        change("reference", route="round")
        change("reference", berth="quay_00", later_berth_1="quay_00")  # They hold a static hull.
        change("reference", later_pieces=(0, 0, 0))
        change("stops", later_count=4, kind=0, later_berth_2="quay_02")
        change("stops", later_count=2**32 - 1)
        change("stops", later_pieces=(1, 1, 0))
        change("range", repeat_ticks=0)
        world = tiny()
        world["services"].append(dict(world["services"][0], id="again"))
        self.refuse("reference", pack.encode(world))
        world["services"][1].update(id="tour")
        self.refuse("unique", pack.encode(world))
        world = tiny()
        world["routes"][0]["loop"] = 1
        self.refuse("reference", pack.encode(world))

    def test_gulls(self):
        change = lambda rule, **kw: [self.world(rule, "flocks", 0, k, v)  # noqa: E731
                                     for k, v in kw.items()]
        change("enum", recipe=1, implicit_cues=2)
        change("reserved", reserved=(0, 1))
        change("range", x=20001.0, count=0, phase=1e6, radius=0.0, height=201.0, rate=0.0)
        change("range", rate=6.0)
        change("range", count=9)
        change("birds", count=2**32 - 1)
        change("reference", follow_actor=3)
        change("reference", follow_actor=-2)
        change("span", first_cue=1, cue_count=17)
        change("span", cue_count=2)
        change("span", cue_count=0)
        self.world("enum", "flock_cues", 0, "kind", 2)
        self.world("range", "flock_cues", 0, "end_tick", 0)
        self.world("range", "flock_cues", 0, "fade_ticks", 121)
        self.world("range", "flock_cues", 0, "amplitude", 1.5)

    def test_windows_lanterns_residents(self):
        self.world("range", "windows", 0, "position", (20001.0, 0.0, 0.0))
        self.world("normal", "windows", 0, "normal", (0.0, 0.5, 0.0))
        self.world("range", "windows", 0, "width", 0.0)
        self.world("range", "windows", 0, "height", 101.0)
        self.world("range", "lanterns", 0, "position", (0.0, 20001.0, 0.0))
        self.world("range", "lanterns", 0, "width", -1.0)
        change = lambda rule, **kw: [self.world(rule, "residents", 0, k, v)  # noqa: E731
                                     for k, v in kw.items()]
        change("points", point_count=25, points=(0.0,) * 3 + (1.0,) + (0.0,) * 68)
        change("points", point_count=0)
        change("points", point_count=2**32 - 1)
        change("range", start=(20001.0, 0.0, 0.0), end=(0.0, 0.0, -20001.0), period=0.0, phase=1e6)
        change("range", pause=-1.0)
        change("range", points=(20001.0,) + (0.0,) * 71)
        change("enum", carry=2)

    def test_props(self):
        self.world("enum", "props", 0, "kind", 3)
        self.world("range", "props", 0, "position", (0.0, 0.0, 20001.0))
        self.world("range", "props", 0, "heading", 7.0)
        self.world("range", "props", 0, "size", 0.0)
        self.world("range", "props", 0, "size", 101.0)

    @classmethod
    def tearDownClass(cls):
        spec = (ROOT / "docs/PROCEDURAL_WORLD.md").read_text()
        assert cls.used == pack.RULES, f"rules without a refused pack: {pack.RULES - cls.used}"
        missing = {r for r in pack.RULES if f"`{r}`" not in spec}
        assert not missing, f"rules the spec does not name: {missing}"


class FromBake(unittest.TestCase):
    """archipelago_pack over a stub bake: what it fills, and that timings do not reach it."""

    def life(self):
        life = world_lay.Life(prop_count=1, resident_count=1, lantern_count=1)
        colours = [world_lay.Colour(*rgb) for rgb in ((1, 2, 3), (4, 5, 6))]
        life.props[0] = world_lay.Prop(0, (-1.5, 6.1, 2), .5, 1, *colours, 9)
        r = life.residents[0]
        r.points[0], r.points[1], r.points[2] = (1, 2, 3), (4, 2, 3), (4, 2, 9)
        r.count, r.period, r.pause, r.coat = 3, 60, 4, colours[1]
        life.lanterns[0] = world_lay.Lantern((5, 14, 6), 2)
        return life

    def build(self, diag):
        fleet = archipelago_pack.fleet
        piece = fleet.Piece(0, dwell_ticks=200)
        piece.shape.line = fleet.Line(0, 0, 30.1, 0, 1000, 1 / fleet.TICKS, 5.8, 2.8)
        craft = types.SimpleNamespace(
            id="trip", vessel="ferry", berth="a_visit", ferry=True, dock_piece=0, start=0, repeat=2400, runs=9,
            calls=[("a_visit", 0)], pieces=[piece], total=1200, look=("WORKBOAT", (1, 2, 3), (4, 5, 6), (7, 8, 9)))
        gulls = dict(id="gulls", x=14.181683826627701, z=1.0, count=3, seed=1, radius=24, height=9, follow=-1)
        world = types.SimpleNamespace(
            seed=24, spawn=(-0.0, -150.00001), spawn_heading=math.pi, water_count=2,
            bounds=(-32, -16, 64, 48), diag=diag,
            traffic=types.SimpleNamespace(crafts=[craft], flocks=[gulls]),
            windows=[dict(position=[.1, 2, 3], normal=[0, 0, 1], width=1.1, height=1.5, seed=3)],
            laid=types.SimpleNamespace(
                deck_sea=lambda: [((0.0, 0, 0.0), (0.0, 0, 8.0), (8.0, 0, 0.0))], life=self.life()))
        berths = [dict(id="a_visit", recipe="WORKBOAT", mooring="PONTOON", free=True, x=.1, z=.2,
                       heading=.3, hull=(1, 2, 3), trim=(4, 5, 6), deck=.9, ties=[(1, 2), (3, 4)])]
        entry = dict(start=[4.0, 5.0], heading_degrees=-90.0)
        made = archipelago_pack.world_pack_of(
            world, scenery(), berths, [("HOME", (0.0, 0.0), 65, None), ("FAR", [4.0, 5.0], 70, entry)],
            (3, 2, [0, 1, 2, 3, 4, 5]))
        return pack.write_bytes(made)

    def test_it_states_the_headers_values(self):
        blob = self.build(None)
        world = pack.read_bytes(blob)
        self.assertEqual((world["seed"], world["recipe"]), (24, archipelago_pack.gen.RECIPE))
        self.assertEqual(world["flocks"][0]["x"], map_pack.f32("14.181683826627701"))
        self.assertEqual(world["berths"][0]["deck"], (0, 0, 0, 0))
        self.assertEqual(world["moorings"], [dict(first=(-1.0, map_pack.f32("0.9"), 2.0),
                                                  second=(-3.0, map_pack.f32("0.9"), 4.0))])
        self.assertEqual(world["deck_sea"], [dict(a=(0.0, 0.0, 0.0), b=(0.0, 0.0, 8.0),
                                                  c=(8.0, 0.0, 0.0),
                                                  color=(*archipelago_pack.gen.WATER, 255))])
        self.assertEqual(world["props"], [dict(kind=0, position=(-1.5, map_pack.f32("6.1"), 2.0), heading=0.5,
                                               size=1.0, color=(1, 2, 3, 255), second=(4, 5, 6, 255), seed=9)])
        self.assertEqual(world["lanterns"], [dict(position=(5.0, 14.0, 6.0), width=2.0)])
        walker = world["residents"][0]
        self.assertEqual((walker["start"], walker["end"], walker["point_count"], walker["coat"]),
                         ((1, 2, 3), (4, 2, 9), 3, (4, 5, 6, 255)))
        self.assertEqual(walker["points"], (1, 2, 3, 4, 2, 3, 4, 2, 9) + (0,) * 63)
        self.assertEqual([s["name"] for s in world["starts"]], ["FAR"])
        self.assertAlmostEqual(world["starts"][0]["heading"], -math.pi / 2, 6)
        self.assertEqual(world["route_pieces"][0]["shape"], (0.0, 0.0, 30.1, 0.0, 0.0))
        self.assertEqual(world["vessels"][0]["trim"], (7, 8, 9, 255))
        self.assertEqual((world["services"][0]["berth"], world["services"][0]["later_count"]), ("a_visit", 0))

    def test_timings_do_not_reach_the_pack(self):
        ticks = iter(range(10**6))
        slow = bake_diagnostics.Diagnostics(24, "r", False, clock=lambda: next(ticks) * 7.0,
                                            cpu=lambda: 1.0, children=lambda: 2.0)
        with slow.stage("pack"):
            timed = self.build(slow)
        self.assertEqual(timed, self.build(bake_diagnostics.Diagnostics(24, "r")))


# --- a real pack against the bake's own files --------------------------------------------------
TOKEN = re.compile(r'"[^"]*"|[{},=]|[^\s{},="]+')


def c_value(text, start):
    """The initialiser of declaration START in TEXT: lists for positions, dicts for designators."""
    tokens = iter(TOKEN.findall(re.sub(r"//.*", "", text[text.index("{", text.index(start)):])))

    def braces():
        items, fields, key = [], {}, None
        for token in tokens:
            if token == "}":
                return fields or items
            if token == ",":
                continue
            if token.startswith(".") and not token[1:2].isdigit():
                key = token[1:]
                assert next(tokens) == "=", token
                continue
            value = braces() if token == "{" else token.strip('"') if token[0] == '"' else token
            if key is None:
                items.append(value)
            else:
                fields[key], key = value, None
    assert next(tokens) == "{"
    return braces()


def number(token):
    """The value the C compiler gives a float literal or an int that initialises a float."""
    token = token if isinstance(token, str) else "0"
    return map_pack.f32(token[:-1] if token.endswith("f") else token)


def floats(tokens, n):
    return tuple(map(number, tokens + ["0"] * (n - len(tokens))))


def verify(directory):
    directory = Path(directory)
    blob = (directory / pack.FILE).read_bytes()
    world = pack.read_bytes(blob)
    life = (directory / "life.h").read_text()
    define = dict(re.findall(r"#define (ARCHIPELAGO_\w+) (\S+)", life))
    manifest = json.loads((directory / "manifest.json").read_text())
    total = 0

    def same(got, want, what):
        nonlocal total
        assert repr(got) == repr(want), (what, got, want)  # repr keeps the sign of zero.
        total += 1

    def look(got, v, what):
        a = v.get("appearance", {})
        for name in ("hull", "deck", "trim"):
            same(got[name], tuple(map(int, a.get(name, ["0"] * 4))), (what, name))
        for name in ("length", "beam", "mast_height"):
            same(got[name], number(a.get(name)), (what, name))
        same(got["name"], a.get("name", ""), (what, "name"))

    w = world["world"]
    same(world["seed"], manifest["atlas"]["seed"], "seed")
    same(w["coast_recipe"], manifest["atlas"]["recipe"], "coast recipe")
    same(f"{world['recipe']}-atlas", manifest["recipe"], "recipe")
    same(w["spawn"], (number(define["ARCHIPELAGO_SPAWN_X"]), number(define["ARCHIPELAGO_SPAWN_Z"])),
         "spawn")
    same(w["spawn_heading"], number(define["ARCHIPELAGO_SPAWN_HEADING"]), "spawn heading")
    for axis in ("X0", "Z0", "STEP"):
        same(w[f"ground_{axis.lower()}"], number(define[f"ARCHIPELAGO_GROUND_{axis}"]), axis)
    same((w["ground_columns"], w["ground_rows"]), tuple(map(int, re.search(
        r"columns = (\d+), archipelago_ground_rows = (\d+)", life).groups())), "ground size")
    same(world["ground"], list(map(int, c_value(life, "archipelago_ground_cm[]"))), "ground")
    scene = c_value(life, "BoatSceneDefinition archipelago_life")
    known = {"version", "berths_present", "berth_count", "berths", "traffic_present", "traffic",
             "services_present", "vessel_count", "vessels", "service_count", "services",
             "gulls_present", "gulls"}
    assert set(scene) == known, set(scene) ^ known  # A new field must get a place in the format.
    same(scene["version"], "BOAT_SCENE_VERSION", "life version")
    flags = [scene[k] == "true" for k in ("berths_present", "traffic_present", "services_present",
                                          "gulls_present")]
    same(w["life_flags"], flags[0] | flags[1] << 1 | 1 << 2 | flags[2] << 3 | flags[3] << 4, "flags")

    def check(v, allowed, what):
        assert set(v) <= allowed, (what, set(v) - allowed)
    same(len(world["berths"]), int(scene["berth_count"]), "berths")
    same(len(world["berths"]), len(scene["berths"]), "berths")
    for got, v in zip(world["berths"], scene["berths"]):
        check(v, {"id", "recipe", "x", "z", "heading", "mooring", "appearance", "empty"}, "berth")
        same(got["id"], v["id"], "berth")
        same("BOAT_SCENE_BERTH_" + pack.BERTH_RECIPES[got["recipe"]], v["recipe"], got["id"])
        same("BOAT_SCENE_MOORING_" + pack.MOORINGS[got["mooring"]], v["mooring"], got["id"])
        same(bool(got["empty"]), v.get("empty") == "true", got["id"])
        for name in ("x", "z", "heading"):
            same(got[name], number(v[name]), (got["id"], name))
        look(got, v, got["id"])
    actors = scene["traffic"]["actors"]
    same(len(world["routes"]), len(actors), "routes")
    for got, v in zip(world["routes"], actors):
        check(v, {"id", "shape", "recipe", "retain", "speed", "accel", "period", "open_path"}, "route")
        same((got["id"], got["shape"], pack.CRAFT[got["recipe"]], got["retain"], got["loop"]),
             (v["id"], pack.OPEN_PATH, v["recipe"].removeprefix("WATERFRONT_CRAFT_"),
              int(v["retain"], 16), 0), "route")
        assert v["shape"] == "WATERFRONT_ROUTE_OPEN_PATH", v["shape"]
        same((got["speed"], got["accel"], got["phase"], got["period"]),
             (number(v["speed"]), number(v["accel"]), 0.0, float(v["period"])), got["id"])
        pieces = v["open_path"]["pieces"]
        same(got["count"], int(v["open_path"]["count"]), got["id"])
        same(got["count"], len(pieces), got["id"])
        for p, c in zip(world["route_pieces"][got["first"]:], pieces):
            kind = c["kind"].removeprefix("BOAT_ROUTE_PATH_")
            same(pack.PIECES[p["kind"]], kind, got["id"])
            values = c["shape." + kind.lower()]
            same(len(values), 8 if kind == "LINE" else 9, got["id"])
            *shape, ticks, tick, speed, accel = values
            same(p["shape"][:len(shape)], tuple(map(float, shape)), got["id"])
            same((p["duration"], p["max_speed"], p["max_acceleration"], p["dwell"], tick),
                 (int(ticks), float(speed), float(accel), int(c["dwell_ticks"]),
                  "BOAT_TICK_SECONDS"), got["id"])
    for got, v in zip(world["vessels"], scene["vessels"], strict=True):
        check(v, {"id", "recipe", "appearance"}, "vessel")
        same((got["id"], "BOAT_SCENE_BERTH_" + pack.BERTH_RECIPES[got["recipe"]]),
             (v["id"], v["recipe"]), "vessel")
        look(got, v, got["id"])
    for got, v in zip(world["services"], scene["services"], strict=True):
        check(v, {"id", "vessel", "berth", "route", "kind", "dock_piece", "start_tick",
                  "repeat_ticks", "runs", "later_count", "later"}, "service")
        for name in ("id", "vessel", "berth", "route"):
            same(got[name], v[name], "service")
        same("BOAT_SERVICE_" + pack.SERVICES[got["kind"]], v["kind"], got["id"])
        for name in ("dock_piece", "start_tick", "repeat_ticks", "runs", "later_count"):
            same(got[name], int(v.get(name, "0")), (got["id"], name))
        later = v.get("later", [])
        same(len(later), got["later_count"], got["id"])
        for k in range(3):
            stop = later[k] if k < len(later) else {"berth": "", "dock_piece": "0"}
            same((got[f"later_berth_{k + 1}"], got["later_pieces"][k]),
                 (stop["berth"], int(stop["dock_piece"])), got["id"])
    for got, v in zip(world["flocks"], scene["gulls"]["flocks"], strict=True):
        check(v, {"id", "x", "z", "count", "seed", "radius", "height", "rate", "follow_actor",
                  "implicit_cues"}, "flock")
        same((got["id"], got["implicit_cues"], got["cue_count"], got["phase"], got["recipe"]),
             (v["id"], int(v["implicit_cues"] == "true"), 0, 0.0, 0), "flock")
        for name in ("x", "z", "radius", "height", "rate"):
            same(got[name], number(v[name]), (got["id"], name))
        for name in ("count", "seed", "follow_actor"):
            same(got[name], int(v[name]), (got["id"], name))
    ties = c_value(life, "archipelago_moorings[]")
    same(len(ties), int(define["ARCHIPELAGO_MOORING_COUNT"][:-1]), "moorings")
    for got, v in zip(world["moorings"], ties, strict=True):
        same((got["first"], got["second"]), (floats(v[0], 3), floats(v[1], 3)), "mooring")
    panes = c_value(life, "archipelago_windows[]")
    same(len(panes), int(define["ARCHIPELAGO_WINDOW_COUNT"][:-1]), "windows")
    for got, v in zip(world["windows"], panes, strict=True):
        same((got["position"], got["normal"], got["width"], got["height"], got["seed"]),
             (floats(v[0], 3), floats(v[1], 3), number(v[2]), number(v[3]), int(v[4][:-1])), "window")
    same((define["ARCHIPELAGO_LANTERN_COUNT"], define["ARCHIPELAGO_RESIDENT_COUNT"]), ("0u", "0u"),
         "lanterns and residents")
    # The headers have no room for a dressed world's life.
    dressed = manifest.get("world_recipe", {}).get("dressed", False)
    for key in ("residents", "props", "deck_sea"):
        same(bool(world[key]), dressed, key)
    places = c_value((directory / "places.h").read_text(), "archipelago_places[]")
    for got, v in zip(world["places"], places, strict=True):
        same((got["name"], got["position"], got["radius"]), (v[0], floats(v[1], 2), number(v[2])),
             "place")
    starts = [(p["name"], p["capture"]) for p in manifest["places"] if "capture" in p]
    for got, (name, c) in zip(world["starts"], starts, strict=True):
        same((got["name"], got["position"]), (name, tuple(map(number, map(repr, c["start"])))), "start")
        assert abs(got["heading"] - math.radians(c["heading_degrees"])) < 1e-6, name
    # Water and scenery: the embedded pack is scenery.bin, and its leading water is water.h.
    same(world["scenery"] == (directory / "scenery.bin").read_bytes(), True, "scenery.bin")
    header = (directory / "water.h").read_text()
    head, body = header.split("archipelago_water_triangles[]", 1)
    vertices = [tuple(map(map_pack.f32, m))
                for m in re.findall(r"\{ (\S+)f, (\S+)f, (\S+)f \},", head)]
    triangles = re.findall(r"\{ \{ (\d+), (\d+), (\d+) \}, \{ (\d+), (\d+), (\d+), (\d+) \} \},", body)
    mesh = world["mesh"]
    same(len(triangles), mesh["water"], "water triangles")
    same(w["navigation_triangles"], int(re.search(r"navigation_triangles = (\d+)", body).group(1)),
         "navigation")
    for t, values in enumerate(triangles):
        for k in range(3):
            i = mesh["triangles"][t * 4 + k]
            assert tuple(mesh["vertices"][i * 3:i * 3 + 3]) == vertices[int(values[k])], t
        color = mesh["triangles"][t * 4 + 3].to_bytes(4, "little")
        assert tuple(color) == tuple(map(int, values[3:])), t
    total += 4 * len(triangles)
    again = pack.write_bytes(strip(world))
    same(again == blob, True, "second write")
    print(f"{directory}: {len(blob)} bytes, sha256 {world['sha256']}, {total} values equal")
    print(pack.describe(world))


if __name__ == "__main__":
    if sys.argv[1:2] == ["--bake"]:
        for directory in sys.argv[2:]:
            verify(directory)
    else:
        unittest.main()
