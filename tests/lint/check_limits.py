#!/usr/bin/env python3
"""Hold the numbers of docs/LIMITS.md to the code.

Every table row there names a constant and its value. The constant must be defined once under src/,
with that value. Every whole number that core/boat_cast.h defines must be on the page, unless it is
listed here as something else than a limit.
"""

import argparse
import re
import sys
from pathlib import Path

ROW = re.compile(r"^\| [^|]+ \| `(\w+)` \| (\d+) \| (Ceiling|Reserved|Shape) \|", re.M)
DEFINE = re.compile(r"^#define (\w+) +(.+?)(?: *//.*)?$", re.M)
SUM = re.compile(r"[\d\s()*+<u]+")
NOT_LIMITS = {
    "BOAT_CAST_FLAG_COLORS",  # A flag always has three.
    "BOAT_CAST_WAKE",  # Points that are drawn behind a boat.
}


def value(name, defines):
    """The number that NAME stands for, by way of other names, or None."""
    text = defines.get(name)
    if text is None:
        return None
    if re.fullmatch(r"\w+", text) and text in defines:
        return value(text, defines)
    if not SUM.fullmatch(text):
        return None
    return eval(text.replace("u", ""), {"__builtins__": {}})  # Digits and operators only.


def problems(page, defines, cast):
    rows = ROW.findall(page)
    if not rows:
        yield "docs/LIMITS.md has no rows"
    for name, written, _ in rows:
        real = value(name, defines)
        if real is None:
            yield f"{name} is not a whole number that src/ defines"
        elif real != int(written):
            yield f"{name} is {real}, and docs/LIMITS.md says {written}"
    named = {name for name, _, _ in rows}
    for name, _ in DEFINE.findall(cast):
        if name not in named and name not in NOT_LIMITS and value(name, defines) is not None:
            yield f"{name} of core/boat_cast.h is not in docs/LIMITS.md"


def self_test():
    defines = {"A": "4", "B": "(2u << 3)", "C": "A", "D": ".5f"}
    page = "| a | `A` | 4 | Shape | |\n| b | `B` | 16 | Ceiling | |\n| c | `C` | 4 | Reserved | |\n"
    assert not list(problems(page, defines, "#define A 4 // Of them.\n#define D .5f\n"))
    assert len(list(problems(page.replace("16", "15"), defines, ""))) == 1
    assert len(list(problems(page, {"A": "4", "B": "16"}, ""))) == 1
    assert len(list(problems("| a | `A` | 4 | Shape | |\n", defines, "#define B (2u << 3)\n"))) == 1


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, required=True)
    root = parser.parse_args().root
    self_test()
    defines = {}
    for header in sorted((root / "src").rglob("*.h")):
        defines.update(DEFINE.findall(header.read_text(encoding="utf-8")))
    found = list(problems((root / "docs/LIMITS.md").read_text(encoding="utf-8"), defines,
                          (root / "src/core/boat_cast.h").read_text(encoding="utf-8")))
    for problem in found:
        print(problem, file=sys.stderr)
    if found:
        return 1
    print("limits=ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
