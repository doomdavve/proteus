#!/usr/bin/env python3
"""Runs every catalogue example marked `test`, exactly as `./studio run NAME N` would.

Nothing is built here: C tools come from the normal build of --build-dir, so this never starts a
second build beside other tests. Outputs go under build/ (the studio test checks the paths).
"""

import argparse
import importlib.machinery
import importlib.util
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEADLINE_SECONDS = 120  # a failure deadline for a hung tool, not a timing assertion

loader = importlib.machinery.SourceFileLoader("studio", str(ROOT / "studio"))
spec = importlib.util.spec_from_loader("studio", loader)
studio = importlib.util.module_from_spec(spec)
loader.exec_module(studio)


def run(argv, cwd=None, stdout=None, stderr=None):
    try:
        result = subprocess.run(argv, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                timeout=DEADLINE_SECONDS)
    except subprocess.TimeoutExpired:
        print("no exit within %d s" % DEADLINE_SECONDS, file=sys.stderr)
        return 1
    if result.returncode != 0:
        print("\n".join(result.stdout.decode(errors="replace").splitlines()[-20:]), file=sys.stderr)
    return result.returncode


class Built(studio.Studio):
    def build(self, entry):
        target = entry.get("target")
        if target and self.binary(target) is None:
            studio.say("%s is not built; run 'cmake --build %s' first." % (target, self.build_dir))
            return 1
        return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", default="build", type=Path)
    args = parser.parse_args()
    tool = Built(build_dir=args.build_dir.resolve(), run=run)
    total, failed = 0, []
    for entry in tool.entries:
        for number, example in enumerate(entry.get("examples", []), 1):
            if not example.get("test"):
                continue
            total += 1
            code = tool.run_tool(entry["name"], [str(number)])
            if code != 0:
                failed.append("%s %d (exit %d)" % (entry["name"], number, code))
    print("%d examples run, %d failed%s" % (total, len(failed), ": " * bool(failed)
                                            + ", ".join(failed)), flush=True)
    return 1 if failed or not total else 0


if __name__ == "__main__":
    sys.exit(main())
