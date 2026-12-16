#!/usr/bin/env python3
"""Capture comparable Lofoten views from a pack and its adjacent water_atlas.bin."""
import argparse
import hashlib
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
HOURS = {"noon": 12, "sunset": 18}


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
    with image.open("rb") as png:
        header = png.read(24)
    if (header[:8] != b"\x89PNG\r\n\x1a\n" or header[12:16] != b"IHDR"
            or header[16:] != struct.pack(">II", 320, 200)):
        raise ValueError(f"{image}: expected a 320x200 PNG")
    # Renderer X is reflected. Catch terrain shortening the normal 12 m arm before pairing.
    x, z, _ = report["boat_xzh"]
    ex, ey, ez = report["eye"]
    if abs(math.hypot(ex + x, ez - z) - 12) > .001 or ey != 6:
        raise ValueError(f"{image}: camera displaced, use a fixed pose before comparison")
    return report


def capture(game, pack, output, renderer):
    atlas = pack.with_name("water_atlas.bin")
    settings = ["--renderer", renderer, "--resolution", "low", "--hdr", "off",
                "--water-style", "classic", "--camera-distance", "12", "--camera-height", "6",
                "--time", "3"]
    command = [game, "--no-audio", "--verbose", "--world-pack", pack, *settings]
    shots = {}
    manifest = {"settings": settings, "shots": shots,
                "atlas_sha256": hashlib.sha256(atlas.read_bytes()).hexdigest(),
                "pack_sha256": hashlib.sha256(pack.read_bytes()).hexdigest()}
    output.mkdir(parents=True)  # A failed run leaves no manifest or stale pairs.
    for view, start in STARTS.items():
        for light, hour in HOURS.items():
            name = f"{view}-{light}"
            pose = take_shot([*command, "--start", start, "--lighting-hour", str(hour)],
                             output / f"{name}.png")
            world = pose.pop("world")
            if manifest.setdefault("world", world) != world:
                raise ValueError(f"{name}: world changed during capture")
            shots[name] = {"start": start, "hour": hour, "pose": pose}
    path = output / "manifest.json"
    path.write_text(json.dumps(manifest, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=Path("build/wake_velocity"))
    parser.add_argument("--pack", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True, help="new capture directory")
    parser.add_argument("--renderer", choices=("cpu", "gpu"), default="cpu")
    args = parser.parse_args()
    try:
        capture(args.game, args.pack, args.output, args.renderer)
    except (OSError, ValueError) as error:
        parser.exit(1, f"world review: {error}\n")


if __name__ == "__main__":
    main()
