#!/usr/bin/env python3
"""Per-world recipe files for the atlas bake (docs/THEMED_WORLDS_PLAN.md, TW1).

A recipe is a JSON object that belongs to one atlas seed, or without a seed to any. It holds inland relief added above the
generated land (never near the shore or the settlement shelves), placed stamps (peaks, ridges and
cliffs, some of them straight into the sea, see src/worldgen/terrain_atlas.c), the land palette as height bands and
shore bands (rock, wet rock and weed by height and distance from the shoreline) and boulders at the
waterline (src/worldgen/boulders.c). Parsing is strict: unknown keys, wrong types, non-finite numbers, peaks beyond the u16
centimetre ground limit and unsorted bands are errors with one line each. A Recipe is immutable
and is passed to every AtlasWorld the bake builds."""
import hashlib
import json
import math
from dataclasses import dataclass
from pathlib import Path

LAYOUTS = Path(__file__).resolve().parent / "recipes"
GROUND_LIMIT_M = 655.35   # u16 centimetres
TOP_M = 64.0              # the plain relief cap (archipelago_atlas_bake.TOP_M) the extra adds to
KEYS = {"name", "version", "seed", "relief", "stamps", "village_shelf_m", "palette", "shore",
        "boulders", "shore_rough", "native_mountain_v1", "native_range_v2", "saltvik", "homestead",
        "ocean", "layout", "dressed"}
RELIEF_KEYS = {"gain_m", "onset_m", "ramp_m", "base", "noise", "ridge", "noise_cells", "ridge_cells"}
STAMP_KEYS = {            # key -> required
    "peak": {"kind": True, "at": True, "height_m": True, "radius_m": True, "rough": False,
             "sharp": False},
    "ridge": {"kind": True, "points": True, "height_m": True, "radius_m": True, "rough": False,
              "sharp": False},
    "cliff": {"kind": True, "at": True, "radius_m": True, "slope": True},
    "sea_cliff": {"kind": True, "points": True, "height_m": True, "radius_m": True, "rough": False,
                  "rgb": False},
}
MAX_STAMPS, MAX_POINTS, MAP_M = 128, 16, 16000
BAND_KEYS = {"below_m", "rgb"}
SHORE_KEYS = {"below_m": True, "within_m": True, "rgb": True, "tone": False}   # key -> required
MAX_SHORE_BANDS, MAX_SHORE_M = 8, 48
BOULDER_KEYS = {"every_m": True, "size_m": True, "rgb": True, "tone": False}   # key -> required


class RecipeError(ValueError):
    pass


@dataclass(frozen=True)
class Relief:
    gain_m: float
    onset_m: float
    ramp_m: float
    base: float
    noise: float
    ridge: float
    noise_cells: float
    ridge_cells: float


@dataclass(frozen=True)
class Stamp:
    kind: str                 # 'peak', 'ridge', 'cliff' or 'sea_cliff'
    points: tuple             # ((x, z), ...) simulation metres; one for a peak or cliff
    radius_m: float
    height_m: float = 0.0     # peak, ridge: the summit above the sea; sea_cliff: the face's top
    rough: float = 0.5        # peak, ridge: 0 smooth .. 1 broken
    sharp: float = 1.3        # peak, ridge: below 1 a dome, above 1 a horn
    slope: float = 0.0        # cliff: metres of rise per metre from the shore
    rgb: tuple = None         # sea_cliff: colour of its steep triangles, None is the palette


@dataclass(frozen=True)
class Boulders:
    every_m: float            # mean shoreline metres between clusters
    size_m: tuple             # (smallest, largest) rock radius
    rgb: tuple
    tone: float = 0.0         # per-rock shift, up to half of it either way


@dataclass(frozen=True)
class ShoreRough:
    height_m: float           # the most the first ring of land from the shoreline rises
    jitter_m: float           # the most rings two and three move sideways


@dataclass(frozen=True)
class Ridge:
    axis: str
    negative: float
    positive: float
    knots: tuple              # (simulation X, Z, height), integer metres
    top_m: float = 0          # half width of a massif's plateau; 0 is a sharp crest
    round_m: float = 0        # half width of a whaleback; 0 for the other kinds


@dataclass(frozen=True)
class RangePlace:
    top_m: int                # the highest crest
    least_m: int              # land too narrow for a crest this high gets no ridge
    ridges: int               # at most this many
    steep: float              # crest height per metre to the nearest shore


@dataclass(frozen=True)
class NativeRange:
    summit: Stamp             # None with a place
    ridges: tuple
    place: RangePlace = None  # lay the ridges over the land instead (range_place.py)


@dataclass(frozen=True)
class Recipe:
    name: str
    seed: int                 # or None: any seed (generate_archipelago.py fills it in)
    relief: Relief            # or None
    bands: tuple              # ((below_m, (r, g, b)), ...) ascending; the last has below_m None
    sha256: str
    stamps: tuple = ()
    village_shelf_m: float = 0.0   # extra gentle ground round village sites, for relief and stamps
    shore: tuple = ()         # ((below_m, within_m, (r, g, b), tone), ...): the first that fits wins
    boulders: Boulders = None  # rocks at the waterline (src/worldgen/boulders.c), or None
    shore_rough: ShoreRough = None  # knobbly land near the shoreline, or None
    native_mountain_v1: Stamp = None  # experimental Lofoten overlay after the ordinary stamps
    native_range_v2: NativeRange = None  # a mountain range on the rounded mesh and ground grid
    saltvik: bool = False
    ocean: bool = False       # open sea round the map, with a perimeter (world_ocean.py)
    layout: str = None        # a file beside the recipes with fixed settlements, or None: planned
    homestead: bool = False   # the cabin and jetty at the foot of the Saltvik massif
    dressed: bool = False     # villages with looks of their own, and people (world_village.c)

    def color(self, y):
        for below, rgb in self.bands:
            if below is None or y < below:
                return rgb
        return self.bands[-1][1]


def _number(value, where, low=None, high=None):
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise RecipeError(f"{where} must be a number")
    if isinstance(value, float) and not math.isfinite(value):
        raise RecipeError(f"{where} must be finite")
    if low is not None and value < low or high is not None and value > high:
        raise RecipeError(f"{where} must be in {low}..{high}")
    return float(value)


def _object(value, where, keys):
    if not isinstance(value, dict):
        raise RecipeError(f"{where} must be an object")
    unknown = sorted(set(value) - keys)
    if unknown:
        raise RecipeError(f"{where} has unknown key {unknown[0]!r}")
    return value


def _point(value, where):
    if not isinstance(value, list) or len(value) != 2:
        raise RecipeError(f"{where} must be [x, z] in simulation metres")
    return tuple(_number(v, where, -MAP_M, MAP_M) for v in value)


def _rgb(value, where):
    if (not isinstance(value, list) or len(value) != 3 or any(
            isinstance(c, bool) or not isinstance(c, int) or not 0 <= c <= 255 for c in value)):
        raise RecipeError(f"{where} must be three integers 0..255")
    return tuple(value)


def _stamp(value, where):
    if not isinstance(value, dict):
        raise RecipeError(f"{where} must be an object")
    kind = value.get("kind")
    if not isinstance(kind, str) or kind not in STAMP_KEYS:
        raise RecipeError(f"{where}.kind must be one of {', '.join(sorted(STAMP_KEYS))}")
    keys = STAMP_KEYS[kind]
    _object(value, where, set(keys))
    missing = sorted(k for k, needed in keys.items() if needed and k not in value)
    if missing:
        raise RecipeError(f"{where} is missing {missing[0]!r}")
    if kind in ("ridge", "sea_cliff"):
        line = value["points"]
        if not isinstance(line, list) or not 2 <= len(line) <= MAX_POINTS:
            raise RecipeError(f"{where}.points must be a list of 2..{MAX_POINTS} points")
        points = tuple(_point(p, f"{where}.points[{n}]") for n, p in enumerate(line))
    else:
        points = (_point(value["at"], f"{where}.at"),)
    out = {"radius_m": _number(value["radius_m"], f"{where}.radius_m", 32, 3000)}
    if kind == "cliff":
        out["slope"] = _number(value["slope"], f"{where}.slope", 0.1, 8)
    else:
        out["height_m"] = _number(value["height_m"], f"{where}.height_m", 1, GROUND_LIMIT_M)
        for key, low, high in (("rough", 0, 1), ("sharp", 0.25, 4)):
            if key in value:
                out[key] = _number(value[key], f"{where}.{key}", low, high)
    if "rgb" in value:
        out["rgb"] = _rgb(value["rgb"], f"{where}.rgb")
    return Stamp(kind, points, **out)


def _range_point(x, z, where):
    if (type(x) is not int or type(z) is not int or x % 16 or z % 16
            or max(abs(x), abs(z)) > MAP_M):
        raise RecipeError(f"{where} needs integer X/Z on the 16 m grid")


def _ridge(value, where):
    ridge = _object(value, where, {"axis", "negative", "positive", "knots", "top_m", "round_m"})
    axis = ridge.get("axis")
    if axis not in ("x", "z"):
        raise RecipeError(f"{where}.axis must be x or z")
    along = 0 if axis == "x" else 1
    line = ridge.get("knots")
    if not isinstance(line, list) or not 3 <= len(line) <= 10:
        raise RecipeError(f"{where}.knots must be a list of 3..10 knots")
    for i, point in enumerate(line):
        here = f"{where}.knots[{i}]"
        if not isinstance(point, list) or len(point) != 3:
            raise RecipeError(f"{here} must be [x, z, height]")
        x, z, height = point
        end = i in (0, len(line) - 1)
        _range_point(x, z, here)
        if type(height) is not int or not (height == 0 if end else 1 <= height <= GROUND_LIMIT_M):
            raise RecipeError(f"{here} needs integer height 1..655 m inside and 0 at each end")
        if i and point[along] <= line[i - 1][along]:
            raise RecipeError(f"{here} must advance along {axis}")
    # Fall must cover the maximum drift in terrain_range.c to bound height by the crest.
    slopes = [_number(ridge.get(k), f"{where}.{k}", 42 / 128, 8) for k in ("negative", "positive")]
    top = _number(ridge["top_m"], f"{where}.top_m", 16, 200) if "top_m" in ridge else 0
    half = _number(ridge["round_m"], f"{where}.round_m", 64, 480) if "round_m" in ridge else 0
    if top and half:
        raise RecipeError(f"{where} takes top_m or round_m, not both")
    return Ridge(axis, *slopes, tuple(map(tuple, line)), top, half)


def _native_range(value):
    where = "native_range_v2"
    config = _object(value, where, {"summit", "ridges", "place"})
    if "place" in config:
        if len(config) > 1:
            raise RecipeError(f"{where} takes a place, or a summit and ridges, not both")
        where += ".place"
        p = _object(config["place"], where, {"top_m", "least_m", "ridges", "steep"})
        for key, low, high in (("top_m", 64, 655), ("least_m", 16, 655), ("ridges", 1, MAX_STAMPS)):
            if type(p.get(key)) is not int or not low <= p[key] <= high:
                raise RecipeError(f"{where}.{key} must be an integer in {low}..{high}")
        if p["least_m"] > p["top_m"]:
            raise RecipeError(f"{where}.least_m must not be above top_m")
        steep = _number(p.get("steep"), f"{where}.steep", 0.5, 4)
        return NativeRange(None, (), RangePlace(p["top_m"], p["least_m"], p["ridges"], steep))
    s = _object(config.get("summit"), where + ".summit", {"at", "radius_m", "height_m"})
    summit = _stamp(dict(s, kind="peak"), where + ".summit")
    _range_point(*s["at"], where + ".summit")
    if type(s["radius_m"]) is not int:
        raise RecipeError(f"{where}.summit.radius_m must be integer metres")
    ridges = config.get("ridges")
    if not isinstance(ridges, list) or not 1 <= len(ridges) <= MAX_STAMPS:
        raise RecipeError(f"{where}.ridges must be a list of 1..{MAX_STAMPS} ridges")
    return NativeRange(summit, tuple(_ridge(r, f"{where}.ridges[{i}]") for i, r in enumerate(ridges)))


def parse(data, source="recipe"):
    """Validate recipe bytes and return a Recipe."""
    try:
        doc = json.loads(data, parse_constant=lambda c: (_ for _ in ()).throw(
            RecipeError(f"{source}: {c} is not allowed")))
    except RecipeError:
        raise
    except ValueError as error:
        raise RecipeError(f"{source}: not valid JSON ({error})") from None
    try:
        return _build(doc, hashlib.sha256(data).hexdigest())
    except RecipeError as error:
        raise RecipeError(f"{source}: {error}") from None


def _build(doc, digest):
    _object(doc, "recipe", KEYS)
    for key in ("name", "version"):
        if key not in doc:
            raise RecipeError(f"missing key {key!r}")
    name = doc["name"]
    if not isinstance(name, str) or not name or not all(c.isalnum() or c in "-_" for c in name):
        raise RecipeError("name must be letters, digits, - or _")
    if doc["version"] != 1 or isinstance(doc["version"], bool):
        raise RecipeError("version must be 1")
    seed = doc.get("seed")
    if "seed" in doc and (isinstance(seed, bool) or not isinstance(seed, int) or seed < 0):
        raise RecipeError("seed must be a non-negative integer")
    relief = None
    if "relief" in doc:
        r = _object(doc["relief"], "relief", RELIEF_KEYS)
        missing = sorted(RELIEF_KEYS - set(r))
        if missing:
            raise RecipeError(f"relief is missing {missing[0]!r}")
        relief = Relief(
            gain_m=_number(r["gain_m"], "relief.gain_m", 0, GROUND_LIMIT_M),
            onset_m=_number(r["onset_m"], "relief.onset_m", 0, 1000),
            ramp_m=_number(r["ramp_m"], "relief.ramp_m", 0.5, 1000),
            base=_number(r["base"], "relief.base", 0, 4),
            noise=_number(r["noise"], "relief.noise", 0, 4),
            ridge=_number(r["ridge"], "relief.ridge", 0, 4),
            noise_cells=_number(r["noise_cells"], "relief.noise_cells", 1, 1000),
            ridge_cells=_number(r["ridge_cells"], "relief.ridge_cells", 1, 1000))
        peak = TOP_M + relief.gain_m * (relief.base + relief.noise + relief.ridge)
        if peak > GROUND_LIMIT_M:
            raise RecipeError(f"relief could reach {peak:.0f} m, above the {GROUND_LIMIT_M} m ground limit")
    shelf = (_number(doc["village_shelf_m"], "village_shelf_m", 0, 400)
             if "village_shelf_m" in doc else 0.0)
    stamps = ()
    if "stamps" in doc:
        listed = doc["stamps"]
        if not isinstance(listed, list) or len(listed) > MAX_STAMPS:
            raise RecipeError(f"stamps must be a list of at most {MAX_STAMPS}")
        stamps = tuple(_stamp(s, f"stamps[{i}]") for i, s in enumerate(listed))
    bands = ()
    if "palette" in doc:
        palette = doc["palette"]
        if not isinstance(palette, list) or not palette:
            raise RecipeError("palette must be a non-empty list")
        out, last = [], -math.inf
        for i, band in enumerate(palette):
            where = f"palette[{i}]"
            _object(band, where, BAND_KEYS)
            rgb = _rgb(band.get("rgb"), f"{where}.rgb")
            if i == len(palette) - 1:
                if "below_m" in band:
                    raise RecipeError(f"{where} is the last band and must not have below_m")
                out.append((None, rgb))
            else:
                if "below_m" not in band:
                    raise RecipeError(f"{where} needs below_m")
                below = _number(band["below_m"], f"{where}.below_m")
                if below <= last:
                    raise RecipeError(f"{where}.below_m must be above the previous band")
                last = below
                out.append((below, rgb))
        bands = tuple(out)
    shore = ()
    if "shore" in doc:
        listed = doc["shore"]
        if not isinstance(listed, list) or not 1 <= len(listed) <= MAX_SHORE_BANDS:
            raise RecipeError(f"shore must be a list of 1..{MAX_SHORE_BANDS} bands")
        out = []
        for i, band in enumerate(listed):
            where = f"shore[{i}]"
            _object(band, where, set(SHORE_KEYS))
            missing = sorted(k for k, needed in SHORE_KEYS.items() if needed and k not in band)
            if missing:
                raise RecipeError(f"{where} is missing {missing[0]!r}")
            out.append((_number(band["below_m"], f"{where}.below_m", 0, GROUND_LIMIT_M),
                        _number(band["within_m"], f"{where}.within_m", 0, MAX_SHORE_M),
                        _rgb(band["rgb"], f"{where}.rgb"),
                        _number(band.get("tone", 0), f"{where}.tone", 0, 64)))
        shore = tuple(out)
    boulders = None
    if "boulders" in doc:
        b = _object(doc["boulders"], "boulders", set(BOULDER_KEYS))
        missing = sorted(k for k, needed in BOULDER_KEYS.items() if needed and k not in b)
        if missing:
            raise RecipeError(f"boulders is missing {missing[0]!r}")
        size = b["size_m"]
        if not isinstance(size, list) or len(size) != 2:
            raise RecipeError("boulders.size_m must be [smallest, largest] radius in metres")
        size = tuple(_number(v, "boulders.size_m", 0.2, 6) for v in size)
        if size[0] > size[1]:
            raise RecipeError("boulders.size_m must be [smallest, largest] radius in metres")
        boulders = Boulders(_number(b["every_m"], "boulders.every_m", 2, 1000), size,
                            _rgb(b["rgb"], "boulders.rgb"),
                            _number(b.get("tone", 0), "boulders.tone", 0, 64))
    shore_rough = None
    if "shore_rough" in doc:
        r = _object(doc["shore_rough"], "shore_rough", {"height_m", "jitter_m"})
        if "height_m" not in r:
            raise RecipeError("shore_rough is missing 'height_m'")
        shore_rough = ShoreRough(_number(r["height_m"], "shore_rough.height_m", 0.1, 12),
                                 _number(r.get("jitter_m", 0), "shore_rough.jitter_m", 0, 3))
    mountain = None
    if "native_mountain_v1" in doc:
        where = "native_mountain_v1"
        m = _object(doc[where], where, {"at", "radius_m", "height_m"})
        mountain = _stamp(dict(m, kind="peak"), where)
        if (seed != 22 or mountain.radius_m != 400
                or any(c % 16 for c in mountain.points[0])):
            raise RecipeError(f"{where} needs seed 22, a 400 m radius and a 16 m grid point")
    native_range = None
    if "native_range_v2" in doc:
        if mountain:
            raise RecipeError("native_range_v2 cannot be combined with native_mountain_v1")
        native_range = _native_range(doc["native_range_v2"])
    # The village and the cabin stand at fixed places of seed 22.
    lofoten = native_range and seed == 22
    saltvik = doc.get("saltvik", False)
    if not isinstance(saltvik, bool) or (saltvik and not lofoten):
        raise RecipeError("saltvik must be a boolean and requires seed 22 and native_range_v2 when enabled")
    homestead = doc.get("homestead", False)
    if not isinstance(homestead, bool) or (homestead and not lofoten):
        raise RecipeError("homestead must be a boolean and requires seed 22 and native_range_v2 when enabled")
    layout = doc.get("layout")
    if "layout" in doc and (seed is None or not isinstance(layout, str) or not (LAYOUTS / layout).is_file()
                            or Path(layout).name != layout):
        raise RecipeError("layout must name a file in tools/recipes and requires a seed")
    if (saltvik or homestead) and not layout:
        raise RecipeError("saltvik and homestead need a layout")
    ocean = doc.get("ocean", False)
    if not isinstance(ocean, bool):
        raise RecipeError("ocean must be a boolean")
    dressed = doc.get("dressed", saltvik)
    if not isinstance(dressed, bool) or (saltvik and not dressed):
        raise RecipeError("dressed must be a boolean, and a recipe with saltvik is always dressed")
    return Recipe(name, seed, relief, bands, digest, stamps, shelf, shore, boulders,
                  shore_rough, mountain, native_range, saltvik=saltvik, layout=layout, homestead=homestead,
                  ocean=ocean, dressed=dressed)


def check_stamps(world):
    """Check placement once the rotated atlas and map bounds are known."""
    recipe = world.recipe
    x0, z0, x1, z1 = world.bounds
    for n, stamp in enumerate(recipe.stamps if recipe else ()):
        where = f'recipe {recipe.name}: stamps[{n}]'
        for x, z in stamp.points:
            if not (x0 <= x <= x1 and z0 <= z <= z1):
                raise SystemExit(f'{where} at {x:g},{z:g} is outside the map {world.bounds}')
        if stamp.kind == 'peak' and world.field(*stamp.points[0])[0] <= 0:
            raise SystemExit(f'{where}: the peak at {stamp.points[0]} is on water')
    # Only the zero-height ends of a ridge may continue beyond the map.
    if recipe and recipe.native_range_v2 and not recipe.native_range_v2.place:
        where = f'recipe {recipe.name}: native_range_v2'
        places = [(where + '.summit', *recipe.native_range_v2.summit.points[0])]
        places += [(f'{where}.ridges[{n}].knots[{i}]', x, z)
                   for n, ridge in enumerate(recipe.native_range_v2.ridges)
                   for i, (x, z, height) in enumerate(ridge.knots) if height]
        for name, x, z in places:
            if not (x0 <= x <= x1 and z0 <= z <= z1):
                raise SystemExit(f'{name} at {x:g},{z:g} is outside the map {world.bounds}')


def load(path):
    path = Path(path)
    try:
        data = path.read_bytes()
    except OSError as error:
        raise RecipeError(f"{path}: {error.strerror or error}") from None
    return parse(data, str(path))
