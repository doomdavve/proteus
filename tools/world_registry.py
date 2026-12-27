#!/usr/bin/env python3
"""The registered worlds of a package (docs/PROCEDURAL_WORLD.md#world-registry).

    python3 tools/world_registry.py --build BUILD --output PACKAGE/assets   copy them
    python3 tools/world_registry.py --build BUILD                           only check

Refuses a build configured with PROTEUS_ARCHIPELAGO_BAKE_DIR, whose compiled water does not belong to
the scenery pack packages copy from the source tree, and any registered pack that is missing or that
tools/world_pack.py refuses. The game leaves such an entry out; a package must not be made of it.
"""
import argparse
from pathlib import Path
import re
import shutil
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import world_pack  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
REGISTRY = "worlds/worlds.txt"
SIDECAR = "water_atlas.bin"  # Beside a pack; boat_world_pack_load reads it if present.
LIMIT = 8  # As WAKE_WORLDS, and the fields below as WakeWorld (wake_velocity_worlds.h).
FIELDS = (("id", 23, r"[a-z0-9][a-z0-9-]*"), ("name", 23, r"[A-Z0-9 '.-]+"),
          ("path", 95, r"[A-Za-z0-9_/.-]+"), ("description", 63, r"[A-Z0-9 '.,;:()-]+"),
          ("music", 63, r"plugins/[a-z0-9-]+"))    # optional

# The game's own places (reserved() in wake_velocity_worlds.c), which no entry may be called.
PLACES = {"basin", "outer", "archipelago", "river", "course", "pack", "basin trial",
          "gothenburg harbour", "skerry reach"}


class RegistryError(Exception):
    pass


def read(assets):
    """The (id, path) entries of ASSETS' registry; the file must exist."""
    path = assets / REGISTRY
    try:
        text = path.read_text(encoding="ascii")
    except (OSError, UnicodeError) as error:
        raise RegistryError(f"{path}: {error}")
    entries, names = [], set()
    for number, line in enumerate(text.split("\n"), 1):
        line = line.strip(" \t\r")
        if not line or line.startswith("#"):
            continue
        fields = [field.strip(" \t") for field in line.split("|")]
        fits = len(fields) in (len(FIELDS) - 1, len(FIELDS)) and all(
            len(field) <= most and re.fullmatch(pattern, field)
            for field, (_, most, pattern) in zip(fields, FIELDS))
        if not fits:
            raise RegistryError(f"{path}: line {number} is not id | name | path | description, "
                                "with an optional | music")
        name = fields[2]
        if len(fields) == len(FIELDS) and not (ROOT / fields[4] / "bank.json").is_file():
            raise RegistryError(f"{path}: line {number}: {fields[4]} is not a music package")
        if any(not part or part.startswith(".") or part.endswith(".") for part in name.split("/")):
            raise RegistryError(f"{path}: line {number}: the path leaves the assets directory")
        called = [fields[0], fields[1].lower()]
        if any(n in PLACES for n in called) or fields[0].startswith(("basin-", "outer-")):
            raise RegistryError(f"{path}: line {number} is a built-in place")
        if any(n in names for n in called) or len(entries) == LIMIT:
            raise RegistryError(f"{path}: line {number} repeats a world or is one too many")
        names.update(called)
        entries.append((fields[0], name))
    return entries


def check_pack(path):
    if not path.is_file():
        raise RegistryError(f"{path}: the registered pack is missing")
    if path.stat().st_size > world_pack.FILE_BYTES:
        raise RegistryError(f"{path}: the registered pack is too large")
    try:
        world_pack.read_bytes(path.read_bytes())
    except world_pack.PackError as error:
        raise RegistryError(f"{path}: the registered pack is refused: {error}")


def check_build(build):
    """BUILD compiles the shipped bake, which the packaged archipelago scenery belongs to."""
    cache = build / "CMakeCache.txt"
    try:
        text = cache.read_text(encoding="utf-8", errors="replace")
    except OSError as error:
        raise RegistryError(f"{cache}: {error}")
    bake = re.search(r"^PROTEUS_ARCHIPELAGO_BAKE_DIR:[A-Z]+=(.+)$", text, re.M)
    if bake and bake[1].strip():
        raise RegistryError(f"{build} compiles PROTEUS_ARCHIPELAGO_BAKE_DIR={bake[1].strip()}; its "
                            "water does not match the packaged scenery. Package a build without it.")


def install(build, output=None, assets=ROOT / "assets"):
    """Check everything, then copy the registry and its packs below OUTPUT. Returns the ids."""
    check_build(build)
    entries = read(assets)
    for _, name in entries:
        check_pack(assets / name)
    if output:
        # A pack's optional water atlas sidecar travels with it (themed worlds TW4a-4).
        sidecars = [str(Path(name).parent / SIDECAR) for _, name in entries
                    if (assets / name).parent.joinpath(SIDECAR).is_file()]
        for name in (REGISTRY, *(name for _, name in entries), *sidecars):
            (output / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(assets / name, output / name)
    return [identity for identity, _ in entries]


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, required=True, help="configured build directory")
    parser.add_argument("--assets", type=Path, default=ROOT / "assets", help="source assets")
    parser.add_argument("--output", type=Path, help="the package's assets directory")
    args = parser.parse_args()
    try:
        worlds = install(args.build, args.output, args.assets)
    except RegistryError as error:
        raise SystemExit(f"world_registry: {error}")
    print(f"world_registry: {len(worlds)} worlds {' '.join(worlds)}".rstrip())


if __name__ == "__main__":
    main()
