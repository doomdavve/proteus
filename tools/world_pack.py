#!/usr/bin/env python3
"""World packs: one generated world in one file (docs/PROCEDURAL_WORLD.md#world-pack-format).

Writer, reader and verifier of format version 1, with the standard library only. A world is a dict:
"seed", "recipe", "world" (the WRLD record), "scenery" (the bytes of a version 1 scenery.bin) and
one list of records per section of SECTIONS, which states every field. encode() writes whatever it
is given; write_bytes() refuses (PackError) what read_bytes() would. tools/archipelago_pack.py fills
the dict from a bake.

    python3 -I tools/world_pack.py PACK...      # verify and describe packs
"""
import array
import hashlib
import math
import struct
import sys
import zlib

MAGIC = b"PWLD\r\n\x1a\n"  # Any text-mode rewriting of the file breaks it.
VERSION = 1
FILE = "world.pack"  # beside the bake's other files
HEADER = struct.Struct("<8s2IQ2I3I20s32s")
ENTRY = struct.Struct("<4s2I2QI")
HASH_AT = HEADER.size - 32
ALIGN = 8
SEED_SET = 1

# Limits. Sources: docs/PROCEDURAL_WORLD.md#limits.
FILE_BYTES = 32 << 20
VERTICES = TRIANGLES = 800000
EXTENT = 20000.0
WATER_SPAN = 64.0
GROUND_SIDE = 1250
TICK_SECONDS = 1.0 / 120
TURN = 6.28318531
DURATION = 0xFFFFFFFF  # Ticks of one path piece or dwell.

BERTHS_PRESENT, TRAFFIC_PRESENT, FISHING_WORKBOATS, SERVICES_PRESENT, GULLS_PRESENT = 1, 2, 4, 8, 16
LIFE_FLAGS = 31
SCENE_VERSION = 3

# Enumerators, in the order of core/boat_scene_definition.h, waterfront_route.h, boat_route_path.h,
# boat_service.h and waterfront_flock.h.
BERTH_RECIPES = ("SKIFF", "RUNABOUT", "SAILBOAT", "CRUISER", "SPEEDBOAT", "SAILBOAT_7M", "WORKBOAT")
MOORINGS = ("NONE", "PONTOON", "QUAY")
CRAFT = ("RUNABOUT", "CRUISER", "SAILBOAT", "FERRY", "ALVSNABBEN", "FRIHAMNEN", "SCHOONER",
         "WORKBOAT")
SHAPES = ("DOCK_CIRCUIT", "ELLIPSE", "POINTS", "OPEN_LEG", "OPEN_PATH")
POINTS, OPEN_LEG, OPEN_PATH = 2, 3, 4
PIECES = ("LINE", "ARC")
SERVICES = ("RESIDENT", "VISITOR")
CUES = ("FEEDING", "ALARM")
PROPS = ("SMOKE", "FLAG", "WASHING")

LOOK = (("length", "f"), ("beam", "f"), ("mast_height", "f"), ("hull", "4B"), ("deck", "4B"),
        ("trim", "4B"), ("name", "20s"))
# tag, key, fields (name, struct format), least and most records. Stored in this order. A section
# that may be empty is omitted when it is. The first record of "world" is the only one.
SECTIONS = (
    (b"WRLD", "world", (("coast_recipe", "24s"), ("life_version", "I"), ("life_flags", "I"),
                        ("spawn", "2f"), ("spawn_heading", "f"), ("navigation_triangles", "I"),
                        ("ground_columns", "I"), ("ground_rows", "I"), ("ground_x0", "f"),
                        ("ground_z0", "f"), ("ground_step", "f"), ("reserved", "I")), 1, 1),
    (b"SCEN", "scenery", (), 1, FILE_BYTES),
    (b"DECK", "deck_sea", (("a", "3f"), ("b", "3f"), ("c", "3f"), ("color", "4B")), 0, 1024),
    (b"GRND", "ground", (("cm", "H"),), 4, GROUND_SIDE * GROUND_SIDE),
    (b"PLAC", "places", (("name", "32s"), ("position", "2f"), ("radius", "f")), 1, 32),
    (b"STRT", "starts", (("name", "32s"), ("position", "2f"), ("heading", "f")), 0, 32),
    (b"BRTH", "berths", (("id", "24s"), ("recipe", "B"), ("mooring", "B"), ("empty", "B"),
                         ("reserved", "B"), ("x", "f"), ("z", "f"), ("heading", "f")) + LOOK, 0, 128),
    (b"MOOR", "moorings", (("first", "3f"), ("second", "3f")), 0, 128),
    (b"ROUT", "routes", (("id", "24s"), ("shape", "B"), ("recipe", "B"), ("retain", "B"),
                         ("loop", "B"), ("speed", "f"), ("accel", "f"), ("phase", "f"),
                         ("period", "d"), ("first", "I"), ("count", "I"), ("first_stop", "I"),
                         ("stop_count", "I")), 0, 8),
    (b"RPNT", "route_points", (("x", "f"), ("z", "f"), ("radius", "f")), 0, 256),
    (b"RSTP", "route_stops", (("id", "24s"), ("segment", "I"), ("dwell", "f")), 0, 64),
    (b"RPCE", "route_pieces", (("kind", "I"), ("reserved", "I"), ("shape", "5d"),
                               ("duration", "Q"), ("tick_seconds", "d"), ("max_speed", "d"),
                               ("max_acceleration", "d"), ("dwell", "Q")), 0, 768),
    (b"VESL", "vessels", (("id", "24s"), ("recipe", "B"), ("reserved", "3B")) + LOOK, 0, 6),
    (b"SERV", "services", (("id", "24s"), ("vessel", "24s"), ("berth", "24s"), ("route", "24s"),
                           ("kind", "I"), ("dock_piece", "I"), ("start_tick", "I"),
                           ("repeat_ticks", "I"), ("runs", "I"), ("later_count", "I"),
                           ("later_berth_1", "24s"), ("later_berth_2", "24s"),
                           ("later_berth_3", "24s"), ("later_pieces", "3I")), 0, 8),
    (b"FLOK", "flocks", (("id", "24s"), ("recipe", "B"), ("implicit_cues", "B"), ("reserved", "2B"),
                         ("x", "f"), ("z", "f"), ("count", "I"), ("seed", "I"), ("phase", "f"),
                         ("radius", "f"), ("height", "f"), ("rate", "f"), ("follow_actor", "i"),
                         ("first_cue", "I"), ("cue_count", "I")), 0, 4),
    (b"FCUE", "flock_cues", (("start_tick", "I"), ("end_tick", "I"), ("fade_ticks", "I"),
                             ("kind", "I"), ("amplitude", "f")), 0, 64),
    (b"WIND", "windows", (("position", "3f"), ("normal", "3f"), ("width", "f"), ("height", "f"),
                          ("seed", "I")), 0, 8192),
    (b"LANT", "lanterns", (("position", "3f"), ("width", "f")), 0, 64),
    (b"RESD", "residents", (("start", "3f"), ("end", "3f"), ("period", "f"), ("phase", "f"),
                            ("coat", "4B"), ("pause", "f"), ("carry", "I"), ("point_count", "I"),
                            ("points", "72f")), 0, 256),
    (b"PROP", "props", (("kind", "I"), ("position", "3f"), ("heading", "f"), ("size", "f"),
                        ("color", "4B"), ("second", "4B"), ("seed", "I")), 0, 512),
)
ORDER = {tag: i for i, (tag, *_) in enumerate(SECTIONS)}
STRUCT = {tag: struct.Struct("<" + "".join(f for _, f in fields) if fields else "<B")
          for tag, _, fields, _, _ in SECTIONS}


# Every rule a pack can break, as docs/PROCEDURAL_WORLD.md states them.
RULES = frozenset("""size magic version layout section_count reserved hash padding section_unknown
    section_order section_missing stride count section_size offset text finite range scenery
    scenery_counts scenery_size scenery_stream scenery_index scenery_water water_span navigation
    life_version ground deck_sea name unique present id enum color hulls moorings span tick period
    reference stops birds normal points""".split())


class PackError(ValueError):
    """A pack the format refuses: the RULE of docs/PROCEDURAL_WORLD.md it breaks, and where."""

    def __init__(self, rule, text):
        assert rule in RULES, rule
        super().__init__(f"{rule}: {text}")
        self.rule = rule


def require(test, rule, text):
    if not test:
        raise PackError(rule, text)


def align(n):
    return (n + ALIGN - 1) // ALIGN * ALIGN


# --- encoding --------------------------------------------------------------------------------
def _arity(fmt):
    """Values FMT takes in a tuple, or 0 for one plain value ("24s" is one string)."""
    return 0 if fmt.endswith("s") or not fmt[:-1] else int(fmt[:-1])


def _pack(tag, fields, record):
    values = []
    for name, fmt in fields:
        value = record[name]
        if fmt.endswith("s"):
            raw = value if isinstance(value, bytes) else value.encode("utf-8")
            require(len(raw) < int(fmt[:-1]) or isinstance(value, bytes), "text",
                    f"{tag.decode()}.{name} {value!r} is longer than {int(fmt[:-1]) - 1} bytes")
            values.append(raw)
        elif _arity(fmt):
            values += value
        else:
            values.append(value)
    return STRUCT[tag].pack(*values)


def _section_bytes(world, tag, key, fields):
    """(bytes, count) of one section."""
    if key == "scenery":
        return world[key], len(world[key])
    records = [world[key]] if key == "world" else world.get(key, [])
    if key == "ground":
        return struct.pack(f"<{len(records)}H", *records), len(records)
    return b"".join(_pack(tag, fields, r) for r in records), len(records)


def encode(world):
    """The pack's bytes, unchecked apart from what a field can hold."""
    parts = []
    for tag, key, fields, _, _ in SECTIONS:
        raw, count = _section_bytes(world, tag, key, fields)
        if count:
            parts.append((tag, raw, count))
    at = HEADER.size + ENTRY.size * len(parts)  # A multiple of ALIGN.
    table, body = b"", b""
    for tag, raw, count in parts:
        table += ENTRY.pack(tag, 0, STRUCT[tag].size, at + len(body), len(raw), count)
        body += raw + bytes(align(len(raw)) - len(raw))
    head = HEADER.pack(MAGIC, VERSION, HEADER.size, at + len(body), len(parts), ENTRY.size,
                       SEED_SET if world["seed"] is not None else 0, world["seed"] or 0,
                       world["recipe"], bytes(20), bytes(32))
    return seal(head + table + body)


def content_hash(blob):
    """SHA-256 of every byte of the file, with the header's 32 hash bytes taken as zero."""
    digest = hashlib.sha256(blob[:HASH_AT])
    digest.update(bytes(32))
    digest.update(memoryview(blob)[HEADER.size:])
    return digest.digest()


def seal(blob):
    """BLOB with its content hash filled in."""
    return blob[:HASH_AT] + content_hash(blob) + blob[HEADER.size:]


def write_bytes(world):
    """encode(), refused (PackError) unless the result reads back."""
    blob = encode(world)
    read_bytes(blob)
    return blob


# --- decoding --------------------------------------------------------------------------------
def _text(raw, where, letters=False):
    """Printable ASCII, and with LETTERS those of Latin-1 in UTF-8 too (core/boat_text.h)."""
    text = raw.rstrip(b"\0")
    require(len(text) < len(raw), "text", f"{where} has no terminator")
    try:
        decoded = text.decode("utf-8")
    except UnicodeDecodeError:
        decoded = "\0"
    require(all(" " <= c <= "~" or letters and "\xc0" <= c <= "\xff" for c in decoded), "text",
            f"{where} {text!r} is not printable text padded with zeros")
    return decoded


def _unpack(tag, fields, raw, n):
    values = STRUCT[tag].unpack_from(raw, n * STRUCT[tag].size)
    record, k = {}, 0
    for name, fmt in fields:
        where = f"{tag.decode()}[{n}].{name}"
        size = _arity(fmt)
        value = values[k:k + size] if size else values[k]
        k += size or 1
        if fmt.endswith("s"):
            value = _text(value, where, fmt == "32s")
        elif fmt[-1] in "fd":
            require(all(math.isfinite(v) for v in (value if size else (value,))), "finite",
                    f"{where} is not finite")
        record[name] = value
    return record


def decode(blob):
    """The world dict of BLOB, whose container, text, finite numbers and hash are checked."""
    require(HEADER.size <= len(blob) <= FILE_BYTES, "size", f"{len(blob)} bytes")
    magic, version, header, size, count, entry, flags, seed, recipe, zero, digest = \
        HEADER.unpack_from(blob)
    require(magic == MAGIC, "magic", repr(magic))
    require(version == VERSION, "version", f"{version}, this reader knows {VERSION}")
    require(header == HEADER.size and entry == ENTRY.size, "layout",
            f"header {header}, entries {entry}")
    require(size == len(blob), "size", f"the header says {size}, the file has {len(blob)}")
    require(1 <= count <= len(SECTIONS), "section_count", str(count))
    require(not flags & ~SEED_SET and zero == bytes(20) and (seed == 0 or flags & SEED_SET),
            "reserved", "header flags or reserved bytes")
    at = HEADER.size + ENTRY.size * count
    require(at <= size, "size", "the section table leaves the file")
    require(content_hash(blob) == digest, "hash", "the contents do not match the content hash")
    world = {"seed": seed if flags & SEED_SET else None, "recipe": recipe, "sha256": digest.hex()}
    for _, key, *_ in SECTIONS:
        world.setdefault(key, [])
    last = -1
    for i in range(count):
        tag, bits, stride, offset, length, records = ENTRY.unpack_from(
            blob, HEADER.size + ENTRY.size * i)
        require(tag in ORDER, "section_unknown", repr(tag))
        require(ORDER[tag] > last, "section_order", f"{tag.decode()} repeated or out of order")
        last = ORDER[tag]
        _, key, fields, least, most = SECTIONS[last]
        name = tag.decode()
        require(bits == 0, "reserved", f"{name} flags {bits}")
        require(stride == STRUCT[tag].size, "stride", f"{name} records of {stride} bytes")
        require(max(least, 1) <= records <= most, "count", f"{name} has {records} records")
        require(length == stride * records, "section_size", f"{name} is {length} bytes")
        require(offset == at and length <= size - at, "offset", f"{name} at {offset}, not {at}")
        end = align(at + length)
        require(end <= size, "offset", f"{name} leaves the file")
        require(blob[at + length:end] == bytes(end - at - length), "padding", f"after {name}")
        raw = blob[at:at + length]
        at = end
        if key == "scenery":
            world[key] = raw
        elif key == "ground":
            world[key] = list(struct.unpack(f"<{records}H", raw))
        else:
            world[key] = [_unpack(tag, fields, raw, n) for n in range(records)]
    require(at == size, "size", f"{size - at} bytes after the last section")
    for tag, key, _, least, _ in SECTIONS:
        require(not least or world[key], "section_missing", tag.decode())
    world["world"] = world["world"][0]
    return world


def read_bytes(blob):
    """The checked world dict of BLOB, plus "mesh": decode_scenery()'s result."""
    world = decode(bytes(blob))
    world["mesh"] = decode_scenery(world["scenery"])
    validate(world)
    return world


# --- contents --------------------------------------------------------------------------------
SCENERY_HEADER = struct.Struct("<8I")
SCENERY_MAGIC = 0x4E435350  # "PSCN", tools/map_pack.py


def decode_scenery(blob):
    """{"vertices": array f, "triangles": array I (a, b, c, colour each), "water", "bridge_first"}
    of an embedded scenery.bin, every count bounded before anything is inflated."""
    require(len(blob) >= SCENERY_HEADER.size, "scenery", "no header")
    magic, version, vertices, triangles, water, bridge, size, packed = \
        SCENERY_HEADER.unpack_from(blob)
    require(magic == SCENERY_MAGIC and version == 1, "scenery", "not a version 1 scenery pack")
    require(3 <= vertices <= VERTICES and 1 <= triangles <= TRIANGLES
            and 1 <= water <= bridge <= triangles, "scenery_counts",
            f"{vertices} vertices, {triangles} triangles, {water} water, {bridge} before structures")
    require(size == vertices * 12 + triangles * 16 and packed == len(blob) - SCENERY_HEADER.size,
            "scenery_size", f"payload {size}, stream {packed}")
    inflate = zlib.decompressobj(-15)
    try:
        payload = inflate.decompress(blob[SCENERY_HEADER.size:], size + 1)
    except zlib.error as error:
        raise PackError("scenery_stream", str(error)) from None
    require(len(payload) == size and inflate.eof and not inflate.unused_data, "scenery_stream",
            "the stream does not hold exactly the payload")
    points, words = array.array("f"), array.array("I")
    assert points.itemsize == words.itemsize == 4
    points.frombytes(payload[:vertices * 12])
    words.frombytes(payload[vertices * 12:])
    if sys.byteorder != "little":
        points.byteswap()
        words.byteswap()
    require(all(map(math.isfinite, points)), "finite", "a scenery vertex")
    require(max(points) <= EXTENT and min(points) >= -EXTENT, "range", "a scenery vertex")
    for k in range(3):
        require(max(words[k::4]) < vertices, "scenery_index", "a triangle names a missing vertex")
    leading = 0
    for t in range(triangles):
        ids = words[t * 4:t * 4 + 3]
        if any(points[i * 3 + 1] != 0 for i in ids):
            break
        leading += 1
        for k in (0, 2):
            c = [points[i * 3 + k] for i in ids]
            require(max(c) - min(c) <= WATER_SPAN, "water_span", f"water triangle {t}")
    require(leading == water, "scenery_water", f"{leading} leading water triangles, not {water}")
    return {"vertices": points, "triangles": words, "water": water, "bridge_first": bridge}


def _identifier(text):
    return text[:1].isalpha() and all(c in "abcdefghijklmnopqrstuvwxyz0123456789_-" for c in text)


def _unique(names, rule, what):
    require(len(set(names)) == len(names), rule, f"{what} repeats")


def _near(values, where):
    require(all(abs(v) <= EXTENT for v in values), "range", f"{where} is beyond {EXTENT:g} m")


def _within(value, low, high, where):
    require(low <= value <= high, "range", f"{where} {value!r} is not {low:g}..{high:g}")


def _enum(value, names, where):
    require(value < len(names), "enum", f"{where} {value}")


def _flag(value, where):
    require(value in (0, 1), "enum", f"{where} {value}")


def _look(record, where):
    _within(record["length"], 0, 60, f"{where} length")
    _within(record["beam"], 0, 20, f"{where} beam")
    _within(record["mast_height"], 0, 30, f"{where} mast")
    for name in ("hull", "deck", "trim"):
        require(record[name][3] == 255 or record[name] == (0, 0, 0, 0), "color", f"{where} {name}")
    name = record["name"]
    require(len(name) <= 16 and all(c.isupper() or c.isdigit() or c in " .-'" for c in name)
            and (not name or any(c.isalnum() for c in name)), "name", f"{where} {name!r}")


def _span(records, first, count, pool, where):
    """Records[first .. first + count) of POOL, with no arithmetic that could wrap in C."""
    require(first <= len(pool) and count <= len(pool) - first, "span", where)
    return pool[first:first + count]


def validate(world):
    """Every rule that needs more than one field or the decoded scenery."""
    w = world["world"]
    mesh = world["mesh"]
    require(w["life_version"] == SCENE_VERSION, "life_version", str(w["life_version"]))
    require(not w["life_flags"] & ~LIFE_FLAGS and w["reserved"] == 0, "reserved", "world record")
    require(w["navigation_triangles"] == mesh["water"], "navigation",
            f"{w['navigation_triangles']} navigation triangles, {mesh['water']} leading water")
    _near(w["spawn"], "spawn")
    _within(w["spawn_heading"], -TURN, TURN, "spawn heading")
    require(2 <= w["ground_columns"] <= GROUND_SIDE and 2 <= w["ground_rows"] <= GROUND_SIDE
            and w["ground_columns"] * w["ground_rows"] == len(world["ground"]), "ground",
            f"{w['ground_columns']} x {w['ground_rows']} for {len(world['ground'])} samples")
    _near((w["ground_x0"], w["ground_z0"]), "ground origin")
    _within(w["ground_step"], 1, 1000, "ground step")
    for n, t in enumerate(world["deck_sea"]):
        for corner in (t["a"], t["b"], t["c"]):
            _near(corner, f"deck sea {n}")
            require(corner[1] == 0, "deck_sea", f"{n} is not at sea level")
        for k in (0, 2):
            c = [corner[k] for corner in (t["a"], t["b"], t["c"])]
            require(max(c) - min(c) <= WATER_SPAN, "water_span", f"deck sea {n}")
    for key in ("places", "starts"):
        for n, p in enumerate(world[key]):
            where = f"{key}[{n}]"
            require(p["name"].strip() and "," not in p["name"], "name", where)
            _near(p["position"], where)
            if key == "places":
                _within(p["radius"], 1, 1000, f"{where} radius")
            else:
                _within(p["heading"], -TURN, TURN, f"{where} heading")
        _unique([p["name"].lower() for p in world[key]], "unique", key)
    _life(world, w["life_flags"])
    _drawn(world)


def _life(world, flags):
    for bit, keys in ((BERTHS_PRESENT, ("berths",)), (TRAFFIC_PRESENT, ("routes",)),
                      (SERVICES_PRESENT, ("vessels", "services")), (GULLS_PRESENT, ("flocks",))):
        require(flags & bit or not any(world[k] for k in keys), "present",
                f"{keys[0]} are listed but their life flag is clear")
    require(flags & TRAFFIC_PRESENT or not flags & FISHING_WORKBOATS, "present", "fishing workboats")
    for key in ("berths", "routes", "route_stops", "vessels", "services", "flocks"):
        for n, r in enumerate(world[key]):
            require(_identifier(r["id"]), "id", f"{key}[{n}] {r['id']!r}")
    _unique([r["id"] for k in ("berths", "vessels") for r in world[k]], "unique", "berth/vessel id")
    for key in ("routes", "services", "flocks"):
        _unique([r["id"] for r in world[key]], "unique", f"{key} id")
    for n, b in enumerate(world["berths"]):
        _enum(b["recipe"], BERTH_RECIPES, f"berth {n} recipe")
        _enum(b["mooring"], MOORINGS, f"berth {n} mooring")
        _flag(b["empty"], f"berth {n} empty")
        require(b["reserved"] == 0, "reserved", f"berth {n}")
        _near((b["x"], b["z"]), f"berth {n}")
        _within(b["heading"], -TURN, TURN, f"berth {n} heading")
        _look(b, f"berth {n}")
    for n, v in enumerate(world["vessels"]):
        _enum(v["recipe"], BERTH_RECIPES, f"vessel {n} recipe")
        require(v["reserved"] == (0, 0, 0), "reserved", f"vessel {n}")
        _look(v, f"vessel {n}")
    require(len(world["vessels"]) + sum(not b["empty"] for b in world["berths"]) <= 128, "hulls",
            "more than 128 moored and travelling hulls")
    require(len(world["moorings"]) <= len(world["berths"]), "moorings", "more than the berths")
    for n, m in enumerate(world["moorings"]):
        _near(m["first"] + m["second"], f"mooring {n}")
    _routes(world)
    _services(world)
    next_cue = 0
    require(sum(f["count"] for f in world["flocks"]) <= 32, "birds", "more than 32")
    for n, f in enumerate(world["flocks"]):
        where = f"flock {n}"
        require(f["recipe"] == 0, "enum", f"{where} recipe")
        _flag(f["implicit_cues"], f"{where} cues")
        require(f["reserved"] == (0, 0), "reserved", where)
        _near((f["x"], f["z"]), where)
        _within(f["count"], 1, 8, f"{where} count")
        _within(f["phase"], -86400, 86400, f"{where} phase")
        _within(f["radius"], .5, 200, f"{where} radius")
        _within(f["height"], .5, 200, f"{where} height")
        _within(f["rate"], -5, 5, f"{where} rate")
        require(f["rate"] != 0, "range", f"{where} rate is 0")
        require(-1 <= f["follow_actor"] < len(world["routes"]), "reference", f"{where} follows")
        require(f["first_cue"] == next_cue and f["cue_count"] <= 16, "span", f"{where} cues")
        _span(world, next_cue, f["cue_count"], world["flock_cues"], f"{where} cues")
        next_cue += f["cue_count"]
    require(next_cue == len(world["flock_cues"]), "span", "cues without a flock")
    for n, c in enumerate(world["flock_cues"]):
        _enum(c["kind"], CUES, f"cue {n}")
        require(c["start_tick"] < c["end_tick"]
                and c["fade_ticks"] <= c["end_tick"] - c["start_tick"], "range", f"cue {n}")
        _within(c["amplitude"], 0, 1, f"cue {n} amplitude")


def _routes(world):
    next_item = {"route_points": 0, "route_pieces": 0}
    next_stop = 0
    for n, r in enumerate(world["routes"]):
        where = f"route {n}"
        require(r["shape"] in (POINTS, OPEN_LEG, OPEN_PATH), "enum", f"{where} shape")
        _enum(r["recipe"], CRAFT, f"{where} recipe")
        require(r["retain"] == 0xFF, "enum", f"{where} is not independent")
        _flag(r["loop"], f"{where} loop")
        _within(r["speed"], 0, 40, f"{where} speed")
        _within(r["accel"], 0, 120, f"{where} acceleration")
        _within(r["phase"], -86400, 86400, f"{where} phase")
        _within(r["period"], 5, 86400, f"{where} period")
        key = "route_points" if r["shape"] == POINTS else "route_pieces"
        low, high = {POINTS: (3, 32), OPEN_LEG: (1, 1), OPEN_PATH: (1, 96)}[r["shape"]]
        require(low <= r["count"] <= high and r["first"] == next_item[key], "span", where)
        items = _span(world, r["first"], r["count"], world[key], where)
        next_item[key] += r["count"]
        require(r["first_stop"] == next_stop and r["stop_count"] <= 8, "span", f"{where} stops")
        stops = _span(world, next_stop, r["stop_count"], world["route_stops"], f"{where} stops")
        next_stop += r["stop_count"]
        if r["shape"] == POINTS:
            require(not r["loop"], "enum", f"{where} loop")
            for p in items:
                _near((p["x"], p["z"]), where)
                _within(p["radius"], 0, 5000, f"{where} corner")
            _unique([s["id"] for s in stops], "unique", f"{where} stop id")
            for a, s in enumerate(stops):
                require(s["segment"] < r["count"]
                        and (not a or s["segment"] > stops[a - 1]["segment"]), "reference",
                        f"{where} stop {a}")
                _within(s["dwell"], -1, 86400, f"{where} stop {a} dwell")
            continue
        require(not stops and r["phase"] == 0 and (r["shape"] == OPEN_PATH or not r["loop"]),
                "enum", f"{where} stops, phase or loop")
        total = 0
        for k, p in enumerate(items):
            at = f"{where} piece {k}"
            _enum(p["kind"], PIECES, at)
            require(p["reserved"] == 0, "reserved", at)
            require(p["tick_seconds"] == TICK_SECONDS, "tick", at)
            s = p["shape"]
            _near(s[:2], at)
            if p["kind"] == 0:
                _near(s[2:4], at)
                require(s[4] == 0, "reserved", at)
            else:
                _within(s[2], 1e-6, EXTENT, f"{at} radius")
                _within(s[3], -TURN, TURN, f"{at} start angle")
                require(0 < abs(s[4]) <= math.pi, "range", f"{at} sweep")
            require(1 <= p["duration"] <= DURATION and p["dwell"] <= DURATION, "range",
                    f"{at} ticks")
            require(p["max_speed"] > 0 and p["max_acceleration"] > 0, "range", at)
            total += p["duration"] + p["dwell"]
        require(r["shape"] == OPEN_PATH or items[0]["kind"] == 0 and items[0]["dwell"] == 0, "enum",
                f"{where} leg")
        require(abs(r["period"] - total * TICK_SECONDS) <= 1e-6 * r["period"], "period",
                f"{where} {r['period']!r} s for {total} ticks")
    for key, used in next_item.items():
        require(used == len(world[key]), "span", f"{key} without a route")
    require(next_stop == len(world["route_stops"]), "span", "stops without a route")


def _services(world):
    berths = {b["id"]: b for b in world["berths"]}
    vessels = {v["id"] for v in world["vessels"]}
    routes = {r["id"]: r for r in world["routes"]}
    used = set()
    for n, s in enumerate(world["services"]):
        where = f"service {n}"
        _enum(s["kind"], SERVICES, f"{where} kind")
        route = routes.get(s["route"])
        require(route and route["shape"] == OPEN_PATH and not route["loop"]
                and s["route"] not in used, "reference", f"{where} route {s['route']!r}")
        used.add(s["route"])
        require(s["vessel"] in vessels, "reference", f"{where} vessel {s['vessel']!r}")
        later = s["later_count"]
        require(later <= (3 if s["kind"] == 1 else 0), "stops", f"{where} {later} later stops")
        calls = [(s["berth"], s["dock_piece"])]
        for k in range(3):
            stop = (s[f"later_berth_{k + 1}"], s["later_pieces"][k])
            require(k < later or stop == ("", 0), "stops", f"{where} unused stop {k}")
            if k < later:
                calls.append(stop)
        for k, (berth, piece) in enumerate(calls):
            require(berth in berths and berths[berth]["empty"], "reference",
                    f"{where} berth {berth!r} is missing or holds a hull")
            require(piece < route["count"] and (not k or piece > calls[k - 1][1]), "reference",
                    f"{where} dock piece {piece}")
        require(s["runs"] < 2 or s["repeat_ticks"] > 0, "range", f"{where} repeat")


def _drawn(world):
    for n, p in enumerate(world["windows"]):
        _near(p["position"], f"window {n}")
        require(abs(math.hypot(*p["normal"]) - 1) <= .01, "normal", f"window {n}")
        require(0 < p["width"] <= 100 and 0 < p["height"] <= 100, "range", f"window {n} size")
    for n, p in enumerate(world["lanterns"]):
        _near(p["position"], f"lantern {n}")
        require(0 < p["width"] <= 100, "range", f"lantern {n} width")
    for n, r in enumerate(world["residents"]):
        where = f"resident {n}"
        _near(r["start"] + r["end"], where)
        _near(r["points"], where)
        _flag(r["carry"], f"{where} carry")
        require(r["point_count"] <= 24 and not any(r["points"][3 * min(r["point_count"], 24):]),
                "points", where)
        _within(r["period"], .001, 86400, f"{where} period")
        _within(r["phase"], -86400, 86400, f"{where} phase")
        _within(r["pause"], 0, 86400, f"{where} pause")
    for n, p in enumerate(world["props"]):
        require(p["kind"] < len(PROPS), "enum", f"prop {n} kind")
        _near(p["position"], f"prop {n}")
        _within(p["heading"], -TURN, TURN, f"prop {n} heading")
        require(0 < p["size"] <= 100, "range", f"prop {n} size")


def describe(world):
    counts = " ".join(f"{key}={len(world[key])}" for _, key, *_ in SECTIONS
                      if key not in ("world", "scenery", "ground"))
    return (f"version {VERSION} seed {world['seed']} recipe {world['recipe']} "
            f"({world['world']['coast_recipe']}) water={world['mesh']['water']} "
            f"triangles={len(world['mesh']['triangles']) // 4} {counts} sha256={world['sha256']}")


def main(paths):
    for path in paths:
        with open(path, "rb") as f:
            blob = f.read(FILE_BYTES + 1)
        try:
            print(f"{path}: {len(blob)} bytes, {describe(read_bytes(blob))}")
        except PackError as error:
            raise SystemExit(f"{path}: refused: {error}")


if __name__ == "__main__":
    main(sys.argv[1:])
