#!/usr/bin/env python3
"""Per-world recipe files for the atlas bake (docs/THEMED_WORLDS_PLAN.md, TW1).

A recipe is a JSON object that belongs to one atlas seed. It holds inland relief added above the
generated land (never near the shore or the settlement shelves), placed stamps (peaks, ridges and
cliffs, some of them straight into the sea, see world_stamps.py) and the land palette as height bands. Parsing is strict: unknown keys, wrong types, non-finite numbers, peaks beyond the u16
centimetre ground limit and unsorted bands are errors with one line each. A Recipe is immutable
and is passed to every AtlasWorld the bake builds."""
import hashlib
import json
import math
from dataclasses import dataclass
from pathlib import Path

GROUND_LIMIT_M = 655.35   # u16 centimetres
TOP_M = 64.0              # the plain relief cap (archipelago_atlas_bake.TOP_M) the extra adds to
KEYS = {"name", "version", "seed", "relief", "stamps", "village_shelf_m", "palette"}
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
class Recipe:
    name: str
    seed: int
    relief: Relief            # or None
    bands: tuple              # ((below_m, (r, g, b)), ...) ascending; the last has below_m None
    sha256: str
    stamps: tuple = ()
    village_shelf_m: float = 0.0   # extra gentle ground round village sites, for relief and stamps

    def color(self, y):
        for below, rgb in self.bands:
            if below is None or y < below:
                return rgb
        return self.bands[-1][1]


def _number(value, where, low=None, high=None):
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise RecipeError(f"{where} must be a number")
    if not math.isfinite(value):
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
    for key in ("name", "version", "seed"):
        if key not in doc:
            raise RecipeError(f"missing key {key!r}")
    name = doc["name"]
    if not isinstance(name, str) or not name or not all(c.isalnum() or c in "-_" for c in name):
        raise RecipeError("name must be letters, digits, - or _")
    if doc["version"] != 1 or isinstance(doc["version"], bool):
        raise RecipeError("version must be 1")
    if isinstance(doc["seed"], bool) or not isinstance(doc["seed"], int) or doc["seed"] < 0:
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
    return Recipe(name, doc["seed"], relief, bands, digest, stamps, shelf)


def load(path):
    path = Path(path)
    try:
        data = path.read_bytes()
    except OSError as error:
        raise RecipeError(f"{path}: {error.strerror or error}") from None
    return parse(data, str(path))
