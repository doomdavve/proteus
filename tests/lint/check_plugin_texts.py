#!/usr/bin/env python3
"""Every line that a package's Lua names is in its first language's file, and every line there is
named, there or in PIP. The menu fonts have every letter of every language. The build checks the files themselves. A
name may be put together: "wind." .. n names all of wind."""

import argparse
import json
import pathlib
import re
import sys

PIP = "apps/wake_velocity/wake_village_pilot.c"  # Says the lines that begin with "wheel."
NAME = re.compile(r'"([a-z][a-z0-9_]*(?:\.[a-z0-9_]+)*\.?)"')
LINE = re.compile(r"^([a-z][a-z0-9_.]*)\s*(?:\[\d+\])?\s*=", re.M)


def problems(lua, first):
    lua = re.sub(r"--[^\n]*", "", lua)
    lines = set(LINE.findall(first))
    groups = {name.split(".")[0] for name in lines if "." in name}
    named = set(NAME.findall(lua))
    starts = tuple(name for name in named if name.endswith("."))
    for name in sorted(named - lines):
        if name.endswith("."):
            if not any(line.startswith(name) for line in lines):
                yield f"no line begins with {name}"
        elif "." in name and name.split(".")[0] in groups:
            yield f"there is no line {name}"
    for name in sorted(lines - named):
        if not (starts and name.startswith(starts)):
            yield f"nothing names the line {name}"


def letters(root):
    """What both of the fonts that show them have."""
    return set.intersection(*(
        {chr(int(i)) for i in re.findall(r"^char id=(\d+)", (root / f).read_text("ascii"), re.M)}
        for f in ("assets/fonts/m5x7.fnt", "assets/fonts/m3x6.fnt")))


def check(root, package):
    manifest = json.loads((package / "plugin.json").read_text("utf-8"))
    languages = manifest.get("languages")
    if not languages:
        return []
    lua = "\n".join(p.read_text("utf-8") for p in sorted(package.rglob("*.lua")))
    first = (package / "texts" / f"{languages[0]}.txt").read_text("utf-8")
    if re.search(r"^wheel\.", first, re.M):
        lua += "\n".join(re.findall(r'"wheel\.[a-z]+"', (root / PIP).read_text("utf-8")))
    found = list(problems(lua, first))
    for language in languages:
        text = (package / "texts" / f"{language}.txt").read_text("utf-8")
        found += [f"the fonts have no {c!r}, of {language}.txt"
                  for c in sorted(set(text) - letters(root) - {"\n"})]
    return [f"{package.name}: {p}" for p in found]


def self_test():
    first = "a.b = One\nwind.1 [10] = north\nplain = Two\n"
    good = '-- "a.c"\nsay("a.b"); go("wind." .. n); say("plain")'
    assert not list(problems(good, first))
    assert list(problems(good + '; say("a.c")', first)) == ["there is no line a.c"]
    assert list(problems('say("a.b"); go("wind." .. n)', first)) == ["nothing names the line plain"]
    assert list(problems(good + '; go("a.x." .. n)', first)) == ["no line begins with a.x."]
    assert not list(problems(good + '; kind("place.called")', first))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=pathlib.Path, required=True)
    root = parser.parse_args().root
    self_test()
    found = [p for m in sorted((root / "plugins").glob("*/plugin.json")) for p in check(root, m.parent)]
    print("\n".join(found) if found else "plugin_texts=ok")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
