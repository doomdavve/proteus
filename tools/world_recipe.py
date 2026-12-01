#!/usr/bin/env python3
"""Per-world recipe files for the atlas bake (docs/THEMED_WORLDS_PLAN.md, TW1).

A recipe is a JSON object that belongs to one atlas seed. It holds inland relief added above the
generated land (never near the shore or the settlement shelves) and the land palette as height
bands. Parsing is strict: unknown keys, wrong types, non-finite numbers, peaks beyond the u16
centimetre ground limit and unsorted bands are errors with one line each. A Recipe is immutable
and is passed to every AtlasWorld the bake builds."""
import hashlib
import json
import math
from dataclasses import dataclass
from pathlib import Path

GROUND_LIMIT_M = 655.35   # u16 centimetres
TOP_M = 64.0              # the plain relief cap (archipelago_atlas_bake.TOP_M) the extra adds to
KEYS = {"name", "version", "seed", "relief", "palette"}
RELIEF_KEYS = {"gain_m", "onset_m", "ramp_m", "base", "noise", "ridge", "noise_cells", "ridge_cells"}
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
class Recipe:
    name: str
    seed: int
    relief: Relief            # or None
    bands: tuple              # ((below_m, (r, g, b)), ...) ascending; the last has below_m None
    sha256: str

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
    bands = ()
    if "palette" in doc:
        palette = doc["palette"]
        if not isinstance(palette, list) or not palette:
            raise RecipeError("palette must be a non-empty list")
        out, last = [], -math.inf
        for i, band in enumerate(palette):
            where = f"palette[{i}]"
            _object(band, where, BAND_KEYS)
            rgb = band.get("rgb")
            if (not isinstance(rgb, list) or len(rgb) != 3 or any(
                    isinstance(c, bool) or not isinstance(c, int) or not 0 <= c <= 255 for c in rgb)):
                raise RecipeError(f"{where}.rgb must be three integers 0..255")
            if i == len(palette) - 1:
                if "below_m" in band:
                    raise RecipeError(f"{where} is the last band and must not have below_m")
                out.append((None, tuple(rgb)))
            else:
                if "below_m" not in band:
                    raise RecipeError(f"{where} needs below_m")
                below = _number(band["below_m"], f"{where}.below_m")
                if below <= last:
                    raise RecipeError(f"{where}.below_m must be above the previous band")
                last = below
                out.append((below, tuple(rgb)))
        bands = tuple(out)
    return Recipe(name, doc["seed"], relief, bands, digest)


def load(path):
    path = Path(path)
    try:
        data = path.read_bytes()
    except OSError as error:
        raise RecipeError(f"{path}: {error.strerror or error}") from None
    return parse(data, str(path))
