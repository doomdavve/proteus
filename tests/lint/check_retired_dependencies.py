#!/usr/bin/env python3
"""Keep raylib and its OpenGL and GLFW layer out of the project, and Emscripten in the browser files.

RE5 removed them (docs/RAYLIB_EXIT_PLAN.md). This checks C includes and platform macros, and names
in the CMake files. Comments may still mention them. The browser build (docs/BROWSER_CLIENT_PLAN.md)
may use Emscripten in C files named web_* or *_web and in the CMake files that select them.
"""

import argparse
import re
import sys
import tempfile
from pathlib import Path

DIRECTORIES = ("src", "apps", "tools", "tests", "prototypes", "cmake")
INCLUDE = re.compile(
    r'^\s*#\s*include\s*[<"](?:[^">]*/)?((?:raylib|raymath|rlgl|glad|glfw3|emscripten|html5)\.h)[>"]')
BROWSER = re.compile(r"emscripten|html5|^EM_", re.IGNORECASE)
BROWSER_CMAKE = re.compile(r"CMakeLists\.txt|(?:src|apps)/\w+/CMakeLists\.txt|cmake/(?:Sdl3|SunVox|Web)\.cmake")
MACRO = re.compile(r"\b(__EMSCRIPTEN__|EM_(?:ASM|JS|ASYNC_JS)\w*)\b")
CMAKE = re.compile(r"\b(raylib|glfw\w*|OpenGL|opengl32|EMSCRIPTEN)\b", re.IGNORECASE)


def strip_comments(text):
    """Blank C comments, keeping line numbers and string literals."""
    pattern = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"', re.S)
    return pattern.sub(lambda m: m.group() if m.group().startswith('"')
                       else "\n" * m.group().count("\n") + " ", text)


def check(root):
    problems = []
    paths = [root / "CMakeLists.txt"]
    for directory in DIRECTORIES:
        paths += sorted((root / directory).rglob("*"))
    for path in paths:
        cmake = path.name == "CMakeLists.txt" or path.suffix == ".cmake"
        if not path.is_file() or not (cmake or path.suffix in (".c", ".h", ".m")):
            continue
        text = path.read_text(encoding="utf-8")
        text = re.sub(r"#[^\n]*", "", text) if cmake else strip_comments(text)
        for number, line in enumerate(text.splitlines(), 1):
            match = CMAKE.search(line) if cmake else INCLUDE.search(line) or MACRO.search(line)
            name = path.relative_to(root).as_posix()
            browser = (BROWSER_CMAKE.fullmatch(name) if cmake
                       else path.stem.startswith("web_") or path.stem.endswith("_web"))
            if match and not (browser and BROWSER.search(match.group(1))):
                problems.append(f"{path.relative_to(root)}:{number}: uses {match.group(1)}")
    return problems


def self_test():
    rejected = (("src/a.c", '#include "raylib.h"\n'), ("src/a.h", "#include <GLFW/glfw3.h>\n"),
                ("apps/a.c", "#ifdef __EMSCRIPTEN__\n#endif\n"),
                ("tools/CMakeLists.txt", "target_link_libraries(a PRIVATE raylib)\n"),
                ("tests/CMakeLists.txt", "if(EMSCRIPTEN)\nendif()\n"),
                ("cmake/A.cmake", "if(EMSCRIPTEN)\nendif()\n"),
                ("src/a_web.c", '#include "raylib.h"\n'),
                ("CMakeLists.txt", "option(GLFW_BUILD_X11 \"\" ON)\n"))
    accepted = (("src/a_web.c", "#include <emscripten.h>\n"),
                ("src/a/CMakeLists.txt", "if(EMSCRIPTEN)\nendif()\n"),
                ("CMakeLists.txt", "if(EMSCRIPTEN)\nendif()\n"),
                ("src/a.c", '// raylib.h\n#include "core/boat.h"\n'),
                ("CMakeLists.txt", "# raylib is gone\nproject(a)\n"))
    for name, text in rejected + accepted:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
            if bool(check(Path(temporary))) != ((name, text) in rejected):
                print(f"retired_dependencies self-test failed: {name}: {text!r}", file=sys.stderr)
                return 1
    print("retired_dependencies self-test=ok")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=Path("."))
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    problems = check(args.root)
    print("\n".join(problems) if problems else "retired_dependencies=ok")
    return bool(problems)


if __name__ == "__main__":
    sys.exit(main())
