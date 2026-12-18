#!/usr/bin/env python3
"""Capture Lofoten views or compare two completed captures."""
import argparse
import base64
import hashlib
from html import escape
import json
import math
from pathlib import Path
import struct
import subprocess


# Simulation X, Z, heading in degrees. At three seconds the chase camera has settled.
STARTS = {
    "skyline": "816,-2208,167",
    "village": "35.4,-35.4,-135",  # Saltvik
    "cliff": "880,768,86",
}
SALTVIK = {
    "village": STARTS["village"],
    "six-cabins": "22,54,-110",
    "five-cabins": "-8,-85,-75",
    "hillside": "12,0,-88",
}
HOURS = {"noon": 12, "sunset": 18}


def read_png(image):
    data = image.read_bytes()
    header = data[:24]
    if (header[:8] != b"\x89PNG\r\n\x1a\n" or header[12:16] != b"IHDR"
            or header[16:] != struct.pack(">II", 320, 200)):
        raise ValueError(f"{image}: expected a 320x200 PNG")
    return data


def take_shot(command, image):
    run = subprocess.run([*command, "--screenshot", image], capture_output=True, text=True)
    prefix = "World shot: "
    reports = [line[len(prefix):] for line in run.stderr.splitlines() if line.startswith(prefix)]
    if run.returncode or len(reports) != 1:
        raise ValueError(f"{image}: capture failed or missing pose. Check the game build.\n"
                         f"{run.stderr.strip()}")
    report = json.loads(reports[0])
    if not report.pop("atlas_loaded"):
        raise ValueError(f"{image}: game did not load a matching water atlas")
    read_png(image)
    # Renderer X is reflected. Catch terrain shortening the normal 12 m arm before pairing.
    x, z, _ = report["boat_xzh"]
    ex, ey, ez = report["eye"]
    if abs(math.hypot(ex + x, ez - z) - 12) > .001 or ey != 6:
        raise ValueError(f"{image}: camera displaced, use a fixed pose before comparison")
    return report


def capture_settings(renderer):
    return ["--renderer", renderer, "--resolution", "low", "--hdr", "off",
            "--water-style", "classic", "--camera-distance", "12", "--camera-height", "6",
            "--time", "3"]


def capture(game, pack, output, renderer, terrain=None, saltvik=False):
    atlas = pack.with_name("water_atlas.bin")
    settings = capture_settings(renderer)
    command = [game, "--no-audio", "--verbose", "--world-pack", pack, *settings]
    shots = {}
    manifest = {"settings": settings, "shots": shots,
                "atlas_sha256": hashlib.sha256(atlas.read_bytes()).hexdigest(),
                "pack_sha256": hashlib.sha256(pack.read_bytes()).hexdigest()}
    if terrain:
        command.extend(["--terrain-patch", terrain])
        manifest["terrain_sha256"] = hashlib.sha256(terrain.read_bytes()).hexdigest()
    if saltvik:
        manifest["views"] = "saltvik"
    starts = SALTVIK if saltvik else STARTS
    output.mkdir(parents=True)  # A failed run leaves no manifest or stale pairs.
    for view, start in starts.items():
        for light, hour in HOURS.items():
            name = f"{view}-{light}"
            pose = take_shot([*command, "--start", start, "--lighting-hour", str(hour)],
                             output / f"{name}.png")
            world = pose.pop("world")
            if bool(terrain) != bool(world.get("terrain_version")):
                raise ValueError(f"{name}: unexpected or missing terrain overlay")
            if manifest.setdefault("world", world) != world:
                raise ValueError(f"{name}: world changed during capture")
            shots[name] = {"start": start, "hour": hour, "pose": pose}
    path = output / "manifest.json"
    path.write_text(json.dumps(manifest, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(path)


def load_capture(directory):
    manifest = json.loads((directory / "manifest.json").read_text(encoding="utf-8"))
    shots = manifest["shots"]
    starts = {None: STARTS, "saltvik": SALTVIK}[manifest.get("views")]
    expected = {f"{view}-{light}" for view in starts for light in HOURS}
    if set(shots) != expected:
        raise ValueError(f"{directory}: unexpected or missing views {sorted(expected ^ set(shots))}")
    if manifest["settings"] not in (capture_settings("cpu"), capture_settings("gpu")):
        raise ValueError(f"{directory}: unknown capture settings")
    for view, start in starts.items():
        for light, hour in HOURS.items():
            name = f"{view}-{light}"
            shot = shots[name]
            pose = shot["pose"]
            if (shot["start"] != start or shot["hour"] != hour or pose["time"] != 3
                    or not pose["vertical_fov"]
                    or any(len(pose[key]) != 3 for key in ("boat_xzh", "eye", "target"))):
                raise ValueError(f"{directory}: invalid {name} shot")
    return manifest


def compare(control, candidate, output):
    left, right = load_capture(control), load_capture(candidate)
    if left.get("views") != right.get("views"):
        raise ValueError("view set mismatch")
    for key in ("settings", "atlas_sha256"):
        if left[key] != right[key]:
            raise ValueError(f"{key} mismatch")
    page = ["""<!doctype html><meta charset="utf-8"><title>Lofoten comparison</title>
<style>
body { background:#12212a; color:white; font:16px system-ui; margin:2em auto; width:fit-content }
section { display:grid; grid-template-columns:repeat(2, 320px); gap:1em; overflow-wrap:anywhere }
code { font-size:12px }
@media (min-width:1320px) {
    section { grid-template-columns:repeat(2, 640px) }
    img { width:640px; image-rendering:pixelated }
}
</style><h1>Lofoten comparison</h1>""",
            f"<p>{' '.join(left['settings'])}</p><section>"]
    for label, directory, manifest in (("Control", control, left), ("Candidate", candidate, right)):
        world = escape(json.dumps(manifest["world"], sort_keys=True))
        digest = escape(manifest["pack_sha256"])
        if manifest.get("terrain_sha256"):
            digest += "<br>Terrain patch SHA-256 " + escape(manifest["terrain_sha256"])
        page.append(f"<div><h2>{label} · {escape(str(directory))}</h2>"
                    f"<code>{world}<br>Pack SHA-256 {digest}</code></div>")
    page.append("</section>")
    for name, shot in left["shots"].items():
        if shot != right["shots"][name]:
            raise ValueError(f"{name}: shot or pose mismatch")
        page.append(f"<h2>{name}</h2><section>")
        for directory in (control, candidate):
            data = read_png(directory / f"{name}.png")
            encoded = base64.b64encode(data).decode("ascii")
            page.append(f'<img alt="{name}" src="data:image/png;base64,{encoded}">')
        page.append("</section>")
    with output.open("x", encoding="utf-8") as file:
        file.write("\n".join(page))
    print(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=Path("build/wake_velocity"))
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--pack", type=Path)
    mode.add_argument("--compare", nargs=2, type=Path, metavar=("CONTROL", "CANDIDATE"))
    parser.add_argument("--output", type=Path, required=True, help="new capture directory or comparison HTML file")
    parser.add_argument("--renderer", choices=("cpu", "gpu"), default="cpu")
    parser.add_argument("--saltvik", action="store_true", help="capture the Saltvik village views")
    parser.add_argument("--terrain-patch", type=Path, help="apply an experimental terrain overlay to --pack")
    args = parser.parse_args()
    if args.compare and (args.terrain_patch or args.saltvik):
        parser.error("--terrain-patch and --saltvik require --pack")
    try:
        if args.compare:
            compare(*args.compare, args.output)
        else:
            capture(args.game, args.pack, args.output, args.renderer, args.terrain_patch, args.saltvik)
    except (OSError, ValueError, KeyError, TypeError) as error:
        parser.exit(1, f"world review: {error}\n")


if __name__ == "__main__":
    main()
