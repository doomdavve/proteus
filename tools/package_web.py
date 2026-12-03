#!/usr/bin/env python3
"""Package the Emscripten output with content-addressed URLs; no extra dependencies."""
import argparse
import hashlib
import html
import json
from pathlib import Path
import re
import shutil
import subprocess

from check_web_wasm import assert_no_lua

BUNDLE_MAX = 524288
ASSET_MAX = 8192
ASSET_FORMAT = "proteus.synth-bank.v1"
ASSET_PATH_RE = re.compile(r"^[a-z][a-z0-9_-]{0,30}\.json\Z")
RESERVED_STEMS = frozenset({
    "con", "prn", "aux", "nul",
    *(f"com{i}" for i in range(1, 10)),
    *(f"lpt{i}" for i in range(1, 10)),
})


def build_plugin_bundle(package_dir):
    """Build a version 2 (no assets) or version 3 (bounded UTF-8 assets) plugin bundle JSON."""
    package_dir = Path(package_dir)
    manifest_path = package_dir / "plugin.json"
    source_path = package_dir / "main.lua"
    if manifest_path.is_symlink() or source_path.is_symlink():
        raise ValueError("Package files must not be symlinks")
    manifest_text = manifest_path.read_text(encoding="utf-8")
    source_text = source_path.read_text(encoding="utf-8")
    manifest = json.loads(manifest_text)
    modules = {}
    for name in manifest.get("modules", []):
        rel = Path("modules") / Path(*name.split(".")).with_suffix(".lua")
        mod_path = package_dir / rel
        if mod_path.is_symlink():
            raise ValueError(f"{rel} must not be a symlink")
        modules[name] = mod_path.read_text(encoding="utf-8")
    declared_assets = manifest.get("assets")
    if declared_assets:
        if not isinstance(declared_assets, list) or len(declared_assets) != 1:
            raise ValueError("v1 packages support exactly 1 asset when assets is present")
        decl = declared_assets[0]
        rel = decl["path"]
        if rel == "plugin.json" or not ASSET_PATH_RE.match(rel) or rel[:-5] in RESERVED_STEMS:
            raise ValueError(f"Unsafe asset path: {rel}")
        if decl.get("format") != ASSET_FORMAT:
            raise ValueError(f"Unsupported asset format: {decl.get('format')}")
        asset_path = package_dir / rel
        if asset_path.is_symlink() or not asset_path.is_file():
            raise ValueError(f"Asset {rel} must be a regular file")
        raw = asset_path.read_bytes()
        if len(raw) < 1 or len(raw) > ASSET_MAX or len(raw) != decl["bytes"]:
            raise ValueError(f"Asset {rel} size {len(raw)} does not match manifest {decl['bytes']}")
        if hashlib.sha256(raw).hexdigest() != decl["sha256"]:
            raise ValueError(f"Asset {rel} SHA-256 does not match manifest")
        bundle = {
            "format": "wake-velocity-plugin",
            "version": 3,
            "manifest": manifest_text,
            "source": source_text,
            "modules": modules,
            "assets": [{"id": decl["id"], "encoding": "utf8", "text": raw.decode("utf-8")}],
        }
    else:
        bundle = {
            "format": "wake-velocity-plugin",
            "version": 2,
            "manifest": manifest_text,
            "source": source_text,
            "modules": modules,
        }
    encoded = json.dumps(bundle, sort_keys=True).encode("utf-8")
    if len(encoded) > BUNDLE_MAX:
        raise ValueError(f"Bundle exceeds {BUNDLE_MAX} byte ceiling")
    return encoded


def build_version(root):
    try:
        return subprocess.check_output(
            ["git", "-C", str(root), "describe", "--tags", "--match", "v[0-9]*",
             "--always", "--dirty"],
            text=True, stderr=subprocess.DEVNULL,
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return "unknown"


SUNVOX_JS_FILES = ("sunvox.js", "sunvox.wasm", "sunvox_lib_loader.js")
SUNVOX_LICENSE_FILES = ("LICENSE.txt", "libflac.txt", "sundog.txt", "tremor.txt")


def stage_sunvox_sdk(sdk_dir, site, files):
    """Copy pinned SunVox JS/Wasm files and license notices into the packaged web site."""
    sdk_dir = Path(sdk_dir)
    js_dir = sdk_dir / "js/lib"
    license_dir = sdk_dir / "docs/license"
    sunvox_out = site / "sunvox"
    licenses_out = site / "licenses/sunvox"
    sunvox_out.mkdir(parents=True, exist_ok=True)
    licenses_out.mkdir(parents=True, exist_ok=True)
    for name in SUNVOX_JS_FILES:
        src = js_dir / name
        if not src.is_file():
            raise ValueError(f"Missing SunVox SDK web file: {src}")
        shutil.copyfile(src, sunvox_out / name)
        files[name] = f"sunvox/{name}"
    for name in SUNVOX_LICENSE_FILES:
        src = license_dir / name
        if not src.is_file():
            raise ValueError(f"Missing SunVox license notice: {src}")
        shutil.copyfile(src, licenses_out / name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--raylib-license", type=Path, required=True)
    parser.add_argument("--lua-license", type=Path)
    parser.add_argument("--sunvox-sdk", type=Path,
                        help="SunVox SDK override (default: configured build SDK)")
    parser.add_argument("--version", help="Override the Git build version (e.g. source archives)")
    args = parser.parse_args()
    if args.sunvox_sdk is None:
        sdk_path = args.build_dir / "sunvox-sdk-path.txt"
        if not sdk_path.is_file():
            parser.error("SunVox SDK is required; configure the build first or pass --sunvox-sdk DIR")
        args.sunvox_sdk = Path(sdk_path.read_text(encoding="utf-8").strip())
    root = Path(__file__).resolve().parent.parent
    # PD4: the game links the plugin runtime but must not carry Lua's parser or VM. Check the
    # linked outputs; the worker is the positive control.
    assert_no_lua(args.build_dir / "wake_velocity.wasm", args.build_dir / "plugin_stage.wasm")
    site = args.build_dir / "site"
    site.mkdir(parents=True, exist_ok=True)
    files = {}
    for suffix in ("js", "wasm", "data"):
        original = f"wake_velocity.{suffix}"
        content = (args.build_dir / original).read_bytes()
        digest = hashlib.sha256(content).hexdigest()[:16]
        name = f"wake_velocity-{digest}.{suffix}"
        (site / name).write_bytes(content)
        files[original] = name
    # Plugin compiler/evaluator is lazy and runs only in isolated Web Workers.
    for original in ("plugin_stage.js", "plugin_stage.wasm"):
        content = (args.build_dir / original).read_bytes()
        stem, suffix = original.rsplit(".", 1)
        name = f"{stem}-{hashlib.sha256(content).hexdigest()[:16]}.{suffix}"
        (site / name).write_bytes(content)
        files[original] = name
    worker = (root / "web/plugin_worker.js").read_bytes()
    worker_name = f"plugin_worker-{hashlib.sha256(worker).hexdigest()[:16]}.js"
    (site / worker_name).write_bytes(worker)
    files["plugin_worker.js"] = worker_name
    bridge = (root / "web/music_bridge.js").read_bytes()
    bridge_name = f"music_bridge-{hashlib.sha256(bridge).hexdigest()[:16]}.js"
    (site / bridge_name).write_bytes(bridge)
    files["music_bridge.js"] = bridge_name
    stage_sunvox_sdk(args.sunvox_sdk, site, files)
    example = build_plugin_bundle(root / "plugins/langedrag")
    example_name = f"plugin_example-{hashlib.sha256(example).hexdigest()[:16]}.json"
    (site / example_name).write_bytes(example)
    files["plugin_example.json"] = example_name
    # Packs the page fetches on demand, by their asset path (web/scenery_loader.js).
    lazy = args.build_dir / "web-lazy"
    for path in sorted(lazy.glob("geometry/*/*.bin")):
        content = path.read_bytes()
        digest = hashlib.sha256(content).hexdigest()[:16]
        name = f"{path.stem.replace('_', '-')}-{path.parent.name}-{digest}.bin"
        (site / name).write_bytes(content)
        files[path.relative_to(lazy).as_posix()] = name
    template = (root / "web/index.html").read_text()
    version = args.version if args.version is not None else build_version(root)
    page = template.replace("@WEB_FILES@", json.dumps(files))
    page = page.replace("@WEB_VERSION@", html.escape(version))
    (site / "index.html").write_text(page)
    shutil.copyfile(root / "web/river.png", site / "river.png")
    shutil.copyfile(root / "web/servers.json", site / "servers.json")
    for name in ("manifest.webmanifest", "icon.svg", "apple-touch-icon.png", "icon-192.png", "icon-512.png"):
        shutil.copyfile(root / "web" / name, site / name)
    (site / ".nojekyll").touch()
    shutil.copyfile(args.raylib_license, site / "raylib-LICENSE.txt")
    shutil.copyfile(args.lua_license or args.build_dir / "lua-LICENSE.txt", site / "lua-LICENSE.txt")
    # Remove outputs from earlier builds only, never unrelated files.
    for pattern in ("wake_velocity-*.js", "wake_velocity-*.wasm", "wake_velocity-*.data",
                    "scenery-*.bin", "water-atlas-*.bin", "ambient-*.bin", "plugin_stage-*.js",
                    "plugin_stage-*.wasm", "plugin_worker-*.js", "music_bridge-*.js",
                    "plugin_example-*.json"):
        for path in site.glob(pattern):
            if path.name not in files.values():
                path.unlink()
    initial = sum((site / name).stat().st_size for key, name in files.items()
                  if key.startswith("wake_velocity."))
    later = sum((site / name).stat().st_size for key, name in files.items()
                if not key.startswith("wake_velocity."))
    print(f"Web build: {site} / {version} ({initial:,} bytes before HTTP compression, "
          f"{later:,} more fetched on demand)")


if __name__ == "__main__":
    main()
