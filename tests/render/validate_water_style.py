"""Check the launch default against explicit styles on the same GPU."""

import subprocess
import sys
import tempfile
from pathlib import Path


def capture(directory, location, style=None, options=()):
    target = directory / f"{location}-{style}.png"
    command = [sys.argv[1], "--no-audio", "--location", location, "--time", "3"]
    if style:
        command.extend(["--water-style", style])
    subprocess.run([*command, *options, "--screenshot", target], check=True)
    return target.read_bytes()


with tempfile.TemporaryDirectory() as output:
    directory = Path(output)
    for location in ("basin", "outer", "archipelago"):
        automatic = capture(directory, location)
        classic = capture(directory, location, "classic")
        tweaks = ["--nordic-reflections", "half", "--nordic-ripples", "strong",
                  "--nordic-glints", "off", "--nordic-colour", "blue", "--nordic-stepping", "smooth"]
        if classic != capture(directory, location, "default", tweaks):
            raise SystemExit(f"{location}: legacy default must still select classic")
        if location == "archipelago":
            if automatic != classic or automatic != capture(directory, location, options=tweaks):
                raise SystemExit("archipelago must keep classic water")
        elif automatic == classic or automatic != capture(directory, location, "nordic"):
            raise SystemExit(f"{location}: expected Nordic water by default")
        elif automatic == capture(directory, location, options=tweaks):
            raise SystemExit(f"{location}: Nordic adjustments had no effect")

    overrides = (["--resolution", "2x"], ["--resolution", "high"], ["--hdr", "on"])
    for index, option in enumerate(overrides):
        command = [sys.argv[1], "--no-audio", "--title-start", "outer", *tweaks, "--time", "0",
                   "--screenshot", directory / f"title-{index}.png"]
        subprocess.run([*command, *option], check=True)
        for conflict in (["--gpu-aa", *option], [*option, "--gpu-aa"]):
            result = subprocess.run([*command, *conflict], capture_output=True)
            if result.returncode != 1 or b"--gpu-aa." not in result.stderr:
                raise SystemExit(f"title should reject explicit {conflict}")
