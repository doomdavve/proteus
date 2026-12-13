"""Check the launch default against explicit styles on the same GPU."""

import subprocess
import sys
import tempfile
from pathlib import Path


def capture(directory, location, style=None):
    target = directory / f"{location}-{style}.png"
    command = [sys.argv[1], "--no-audio", "--location", location, "--time", "3"]
    if style:
        command.extend(["--water-style", style])
    subprocess.run([*command, "--screenshot", target], check=True)
    return target.read_bytes()


with tempfile.TemporaryDirectory() as output:
    directory = Path(output)
    for location in ("basin", "outer", "archipelago"):
        automatic = capture(directory, location)
        classic = capture(directory, location, "classic")
        if classic != capture(directory, location, "default"):
            raise SystemExit(f"{location}: legacy default must still select classic")
        if location == "archipelago":
            if automatic != classic:
                raise SystemExit("archipelago must keep classic water")
        elif automatic == classic or automatic != capture(directory, location, "nordic"):
            raise SystemExit(f"{location}: expected Nordic water by default")
