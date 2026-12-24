"""Check the launch default against explicit styles on the same GPU."""

import subprocess
import sys
import tempfile
from pathlib import Path


def capture(directory, place, style=None, options=()):
    flag, name = place
    target = directory / f"{name}-{style}.png"
    command = [sys.argv[1], "--no-audio", flag, name, "--time", "3"]
    if style:
        command.extend(["--water-style", style])
    subprocess.run([*command, *options, "--screenshot", target], check=True)
    return target.read_bytes()


with tempfile.TemporaryDirectory() as output:
    directory = Path(output)
    places = (("--location", "basin"), ("--location", "outer"),
              ("--location", "archipelago"), ("--world", "lofoten"))
    for place in places:
        _, name = place
        automatic = capture(directory, place)
        classic = capture(directory, place, "classic")
        tweaks = ["--nordic-reflections", "half", "--nordic-ripples", "strong",
                  "--nordic-glints", "off", "--nordic-colour", "blue", "--nordic-stepping", "smooth"]
        if classic != capture(directory, place, "default", tweaks):
            raise SystemExit(f"{name}: legacy default must still select classic")
        if name == "archipelago":
            if automatic != classic or automatic != capture(directory, place, options=tweaks):
                raise SystemExit("archipelago must keep classic water")
        elif automatic == classic or automatic != capture(directory, place, "nordic"):
            raise SystemExit(f"{name}: expected Nordic water by default")
        elif automatic == capture(directory, place, options=tweaks):
            raise SystemExit(f"{name}: Nordic adjustments had no effect")

    overrides = (["--resolution", "2x"], ["--resolution", "high"], ["--hdr", "on"])
    for index, option in enumerate(overrides):
        command = [sys.argv[1], "--no-audio", "--title-start", "outer", *tweaks, "--time", "0",
                   "--screenshot", directory / f"title-{index}.png"]
        subprocess.run([*command, *option], check=True)
        for conflict in (["--gpu-aa", *option], [*option, "--gpu-aa"]):
            result = subprocess.run([*command, *conflict], capture_output=True)
            if result.returncode != 1 or b"--gpu-aa." not in result.stderr:
                raise SystemExit(f"title should reject explicit {conflict}")
