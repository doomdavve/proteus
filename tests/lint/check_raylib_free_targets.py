#!/usr/bin/env python3
"""Verify that raylib-free library and executable targets carry no direct or transitive raylib
dependency.

Checks a CMake-generated target manifest (walked from LINK_LIBRARIES, INTERFACE_LINK_LIBRARIES,
INCLUDE_DIRECTORIES, and SOURCES), source #includes, and any compiled archives/executables
present on disk when platform inspection tools (nm, otool, ldd) are available. Designed to pass
both in full builds and in bounded CI builds where unbuilt tool targets are absent on disk.

It also keeps the native game's own sources off OpenGL and raylib, and looks inside a built game for
raylib or GLFW code that a library brought in.

Run with --self-test to confirm each rule rejects a known violation.
"""

import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REQUIRED_TARGETS = (
    "proteus_boat_core",
    "proteus_boat_net",
    "proteus_boat_scenery",
    "proteus_boat_deflate",
    "proteus_plugin_data",
    "proteus_plugins",
    "proteus_work_session",
    "proteus_image",
    "proteus_bmfont",
    "proteus_scene",
    "proteus_boat_session",
    "proteus_file",
    "proteus_host_clock",
    "proteus_frame_pacer",
    "proteus_host_input",
    "proteus_sdl_shell",
    "proteus_sdl_audio",
    "proteus_boat_audio",
    "proteus_music_runtime",
    "proteus_gpu_sdl",
    "boat_server",
    "boat_bot",
    "water_atlas_bake",
    "ambient_bake",
    "boat_race_trial",
    "harbor_review",
    "boat_banking_review",
    "boat_flag_review",
    "boat_fleet_review",
    "proteus_boat_drive",
    "proteus_local_drive",
    "proteus_wake_objective",
    "wake_velocity",
    "boat_plugin_worker",
)

# Targets whose native SDL3 backend legitimately links macOS Cocoa/IOKit frameworks.
SDL_PLATFORM_TARGETS = frozenset({
    "proteus_sdl_shell",
    "proteus_sdl_audio",
    "proteus_gpu_sdl",
    "wake_velocity",
})
SDL_ALLOWED_FRAMEWORKS = frozenset({"cocoa", "iokit"})

FORBIDDEN_TARGET_NAMES = frozenset({
    "raylib",
    "raylib_static",
    "glfw",
    "glfw3",
    "rlgl",
    "proteus_render",
    "proteus_gpu",
})

FORBIDDEN_LINK_ITEM = re.compile(
    r"(?:^|[/\\:])(?:lib)?(?:raylib(?:_static)?|glfw3?)(?:\.(?:a|lib|so|dylib)(?:\.\d+)*)?$"
    r"|^-l(?:raylib|glfw3?)$"
    r"|^(?:OpenGL|Cocoa|IOKit|opengl32)$",
    re.IGNORECASE,
)

FORBIDDEN_INCLUDE_DIR = re.compile(
    r"(?:^|[/\\])(?:raylib(?:_static|-src|-build)?|glfw3?)(?:$|[/\\])",
    re.IGNORECASE,
)

FORBIDDEN_HEADER = re.compile(r"(?:^|/)(?:raylib|raymath|rlgl|glfw3)\.h$")

FORBIDDEN_SYMBOLS = re.compile(
    r"^(?:"
    r"rl[A-Z]\w*|"
    r"(?:Vector[234]|Matrix|Quaternion)\w*|"
    r"InitWindow|CloseWindow|WindowShouldClose|BeginDrawing|EndDrawing|ClearBackground|"
    r"BeginMode3D|EndMode3D|BeginTextureMode|EndTextureMode|"
    r"DrawCube|DrawText|DrawTexture|DrawTexturePro|DrawRectangle|"
    r"LoadImage|UnloadImage|ExportImage|LoadTexture|UnloadTexture|"
    r"LoadRenderTexture|UnloadRenderTexture|LoadFont|LoadFontEx|UnloadFont|"
    r"MeasureText|MeasureTextEx|CompressData|DecompressData|sinflate|"
    r"IsKeyDown|IsKeyPressed|IsMouseButtonPressed|PlaySound|InitAudioDevice|"
    r"CloseAudioDevice|SetTargetFPS"
    r")$"
)

# One function from each part of raylib (with its bundled XM decoder) and GLFW: defined inside an
# executable, they were linked in from a static library, which the undefined symbols above cannot
# show.
FORBIDDEN_DEFINED = re.compile(
    r"^(?:InitWindow|rlglInit|InitAudioDevice|LoadMusicStream|glfwInit|jar_xm_\w+)$")

FORBIDDEN_DARWIN_DYLIB = re.compile(
    r"(?:raylib|glfw|OpenGL\.framework|Cocoa\.framework|IOKit\.framework)"
)
FORBIDDEN_LINUX_SO = re.compile(
    r"\b(?:libraylib|libglfw|libGL\.|libGLX|libX11|libwayland-)"
)


# The game's own sources.
GAME_DIR = "apps/wake_velocity"
GAME_RAYLIB_HEADER = re.compile(
    r"(?:^|/)(?:raylib|raymath|rlgl|glfw3|glad|boat_raylib_types|boat_ui_canvas_rl|boat_screen"
    r"|renderer_gpu|boat_gpu)\.h$")


def strip_comments(text):
    """Drop C comments while preserving line numbers and skipping string literals."""
    pattern = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)

    def keep(match):
        token = match.group(0)
        if token.startswith('"') or token.startswith("'"):
            return token
        return "\n" * token.count("\n") + " "

    return pattern.sub(keep, text)


def expand_genex_items(item):
    """Extract candidate dependency/include items from a CMake property entry."""
    item = item.strip()
    if not item:
        return []
    if "$<" not in item:
        return [item]
    # Handle common CMake wrappers cleanly; ignore disabled $<0:...> branches.
    results = []
    idx = 0
    while idx < len(item):
        start = item.find("$<", idx)
        if start < 0:
            tail = item[idx:].strip()
            if tail:
                results.append(tail)
            break
        prefix = item[idx:start].strip()
        if prefix:
            results.append(prefix)
        depth = 0
        pos = start
        colon = -1
        while pos < len(item):
            if item.startswith("$<", pos):
                depth += 1
                pos += 2
                continue
            ch = item[pos]
            if ch == ":" and depth == 1 and colon < 0:
                colon = pos
            elif ch == ">":
                depth -= 1
                if depth == 0:
                    break
            pos += 1
        if depth != 0:
            break
        if colon >= 0:
            op = item[start + 2:colon]
            arg = item[colon + 1:pos]
            if op != "0" and op != "INSTALL_INTERFACE":
                for part in arg.split(","):
                    results.extend(expand_genex_items(part))
        idx = pos + 1
    return results


def is_forbidden_link(item, root_target=None):
    lowered = item.lower()
    if root_target in SDL_PLATFORM_TARGETS and lowered in SDL_ALLOWED_FRAMEWORKS:
        return False
    if lowered in FORBIDDEN_TARGET_NAMES:
        return True
    if FORBIDDEN_LINK_ITEM.search(item):
        return True
    return False


def relative_to_root(path_str, root):
    if not root:
        return path_str
    try:
        rel = Path(path_str).resolve().relative_to(root.resolve())
        return rel.as_posix()
    except ValueError:
        return path_str


def collect_closure(targets, root_target):
    visited = []
    seen = set()
    queue = [root_target]
    while queue:
        cur = queue.pop(0)
        if cur in seen:
            continue
        seen.add(cur)
        visited.append(cur)
        info = targets.get(cur)
        if not info:
            continue
        raw_links = list(info.get("link_libraries", [])) + list(
            info.get("interface_link_libraries", [])
        )
        for entry in raw_links:
            for item in expand_genex_items(entry):
                if item in targets and item not in seen:
                    queue.append(item)
    return visited


def check_manifest(manifest, root, nm=None, require_built=False, verbose=True):
    problems = []
    targets = manifest.get("targets", {})
    missing = [name for name in REQUIRED_TARGETS if name not in targets]
    for name in missing:
        problems.append(f"manifest: missing required raylib-free target {name}")
    if missing:
        return problems

    checked_sources = set()
    built_count = 0
    skipped_unbuilt = 0

    for root_target in REQUIRED_TARGETS:
        closure = collect_closure(targets, root_target)
        for dep in closure:
            if dep in FORBIDDEN_TARGET_NAMES:
                problems.append(f"{root_target}: depends on forbidden target {dep}")
            info = targets.get(dep)
            if not info:
                continue
            for prop_name in ("link_libraries", "interface_link_libraries"):
                for entry in info.get(prop_name, []):
                    for item in expand_genex_items(entry):
                        if is_forbidden_link(item, root_target):
                            problems.append(
                                f"{root_target}: {dep} {prop_name} references {item}"
                            )
            for inc in info.get("include_directories", []):
                for item in expand_genex_items(inc):
                    rel_inc = relative_to_root(item, root)
                    if FORBIDDEN_INCLUDE_DIR.search(rel_inc):
                        problems.append(
                            f"{root_target}: {dep} include_directories references {rel_inc}"
                        )
            for src in info.get("sources", []):
                if src in checked_sources:
                    continue
                checked_sources.add(src)
                src_path = Path(src)
                if not src_path.is_absolute() and root:
                    src_path = root / src_path
                if not src_path.is_file() or src_path.suffix not in {".c", ".h"}:
                    continue
                text = strip_comments(src_path.read_text(encoding="utf-8", errors="replace"))
                for line_no, line in enumerate(text.splitlines(), 1):
                    match = re.match(r'\s*#\s*include\s*[<"]([^>"]+)[>"]', line)
                    if match and FORBIDDEN_HEADER.search(match.group(1)):
                        rel_src = relative_to_root(str(src_path), root)
                        problems.append(
                            f"{root_target}: {rel_src}:{line_no}: includes {match.group(1)}"
                        )

        root_info = targets[root_target]
        artifact = root_info.get("artifact", "")
        if not artifact:
            if require_built:
                problems.append(f"{root_target}: missing artifact path in manifest")
            continue
        artifact_path = Path(artifact)
        if not artifact_path.is_file():
            if require_built:
                problems.append(f"{root_target}: built artifact missing on disk: {artifact}")
            else:
                skipped_unbuilt += 1
            continue

        built_count += 1
        problems.extend(check_artifact(root_target, root_info.get("type", ""), artifact_path, nm))

    if verbose:
        print(
            f"targets: {len(REQUIRED_TARGETS)} checked "
            f"({built_count} built artifacts inspected, {skipped_unbuilt} unbuilt skipped)"
        )
    return problems


def check_game_sources(root):
    """No OpenGL or raylib header in the native game."""
    problems = []
    for path in sorted((root / GAME_DIR).glob("*.[ch]")):
        if path.stem.endswith("_web"):
            continue
        text = strip_comments(path.read_text(encoding="utf-8", errors="replace"))
        for line_no, line in enumerate(text.splitlines(), 1):
            match = re.match(r'\s*#\s*include\s*[<"]([^>"]+)[>"]', line)
            if not match:
                continue
            if GAME_RAYLIB_HEADER.search(match.group(1)):
                problems.append(f"{GAME_DIR}/{path.name}:{line_no}: includes {match.group(1)}")
    return problems


def nm_command_works(nm):
    if not nm:
        return False
    if isinstance(nm, (list, tuple)):
        return bool(nm)
    return Path(nm).is_file() or shutil.which(nm) is not None


def nm_symbols(nm, options, artifact_path):
    cmd = [nm] if isinstance(nm, str) else list(nm)
    result = subprocess.run([*cmd, *options, str(artifact_path)], check=True,
                            capture_output=True, text=True)
    for line in result.stdout.splitlines():
        fields = line.split()
        if not fields or line.endswith(":"):
            continue
        sym = fields[-1].split("@")[0]
        yield sym[1:] if sys.platform == "darwin" and sym.startswith("_") else sym


def check_artifact(target_name, target_type, artifact_path, nm):
    problems = []
    if nm_command_works(nm):
        for sym in nm_symbols(nm, ["-u"], artifact_path):
            if FORBIDDEN_SYMBOLS.match(sym):
                problems.append(f"{target_name}: {artifact_path.name} references {sym}")
        if target_type == "EXECUTABLE":
            for sym in nm_symbols(nm, [], artifact_path):
                if FORBIDDEN_DEFINED.match(sym):
                    problems.append(f"{target_name}: {artifact_path.name} contains {sym}")
    if target_type == "EXECUTABLE":
        if sys.platform == "darwin" and shutil.which("otool"):
            out = subprocess.run(["otool", "-L", str(artifact_path)], check=True,
                                 capture_output=True, text=True).stdout
            for line in out.splitlines()[1:]:
                match = FORBIDDEN_DARWIN_DYLIB.search(line)
                if match and target_name in SDL_PLATFORM_TARGETS and (
                        match.group(0).split(".")[0].lower() in SDL_ALLOWED_FRAMEWORKS):
                    continue
                if match:
                    problems.append(
                        f"{target_name}: {artifact_path.name} links {line.strip()}"
                    )
        elif sys.platform.startswith("linux") and shutil.which("ldd"):
            proc = subprocess.run(["ldd", str(artifact_path)], check=False,
                                  capture_output=True, text=True)
            if proc.returncode == 0:
                for line in proc.stdout.splitlines():
                    if FORBIDDEN_LINUX_SO.search(line):
                        problems.append(
                            f"{target_name}: {artifact_path.name} links {line.strip()}"
                        )
    return problems


def make_clean_manifest(root):
    clean_c = root / "src/core/clean.c"
    clean_c.parent.mkdir(parents=True, exist_ok=True)
    clean_c.write_text('#include "core/boat_math.h"\n// #include "raylib.h"\n', encoding="utf-8")
    targets = {}
    for name in REQUIRED_TARGETS:
        targets[name] = {
            "type": "EXECUTABLE" if name in {
                "boat_server", "boat_bot", "water_atlas_bake", "ambient_bake",
                "boat_race_trial", "harbor_review", "boat_banking_review",
                "boat_flag_review", "boat_fleet_review",
            } else "STATIC_LIBRARY",
            "link_libraries": ["proteus_boat_core"] if name != "proteus_boat_core" else [],
            "interface_link_libraries": ["$<LINK_ONLY:proteus_json>"]
            if name == "proteus_plugin_data" else [],
            "include_directories": [str(root / "src")],
            "sources": [str(clean_c)] if name == "proteus_boat_core" else [],
            "artifact": str(root / "build" / f"missing_{name}"),
        }
    targets["proteus_json"] = {
        "type": "STATIC_LIBRARY",
        "link_libraries": [],
        "interface_link_libraries": [],
        "include_directories": [str(root / "src")],
        "sources": [],
    }
    return {"targets": targets}


def self_test():
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary) / "proteus-raylib-m2"
        root.mkdir(parents=True)
        # Clean manifest passes even when worktree dir name contains "raylib" and artifacts are
        # unbuilt (matching CI --target ci builds).
        manifest = make_clean_manifest(root)
        problems = check_manifest(manifest, root, verbose=False)
        assert not problems, problems

        # Missing target is caught.
        missing = make_clean_manifest(root)
        del missing["targets"]["ambient_bake"]
        assert check_manifest(missing, root, verbose=False), "missing target not caught"

        # Direct raylib link on a library is caught.
        direct = make_clean_manifest(root)
        direct["targets"]["proteus_boat_core"]["link_libraries"].append("raylib")
        assert check_manifest(direct, root, verbose=False), "direct raylib link not caught"

        # SDL3 platform frameworks are permitted on proteus_sdl_shell, not on core targets.
        sdl_ok = make_clean_manifest(root)
        sdl_ok["targets"]["SDL3-static"] = {
            "type": "STATIC_LIBRARY",
            "link_libraries": ["$<LINK_LIBRARY:FRAMEWORK,Cocoa>", "$<LINK_LIBRARY:FRAMEWORK,IOKit>"],
            "interface_link_libraries": [],
            "include_directories": [],
            "sources": [],
        }
        sdl_ok["targets"]["proteus_sdl_shell"]["link_libraries"] = ["SDL3-static"]
        assert not check_manifest(sdl_ok, root, verbose=False), "SDL3 frameworks falsely flagged"

        sdl_core_leak = make_clean_manifest(root)
        sdl_core_leak["targets"]["proteus_boat_core"]["link_libraries"].append(
            "$<LINK_LIBRARY:FRAMEWORK,Cocoa>"
        )
        assert check_manifest(sdl_core_leak, root, verbose=False), "Cocoa on core not caught"

        sdl_raylib_leak = make_clean_manifest(root)
        sdl_raylib_leak["targets"]["proteus_sdl_shell"]["link_libraries"].append("raylib")
        assert check_manifest(sdl_raylib_leak, root, verbose=False), "raylib on sdl_shell not caught"

        # Generator-expression wrapped raylib link is caught.
        genex = make_clean_manifest(root)
        genex["targets"]["proteus_plugin_data"]["interface_link_libraries"].append(
            "$<LINK_ONLY:raylib>"
        )
        assert check_manifest(genex, root, verbose=False), "genex raylib link not caught"

        # Disabled $<0:raylib> is ignored.
        disabled = make_clean_manifest(root)
        disabled["targets"]["proteus_boat_core"]["link_libraries"].append("$<0:raylib>")
        assert not check_manifest(disabled, root, verbose=False), "disabled $<0:raylib> falsely flagged"

        # Transitive raylib link through another library is caught.
        transitive = make_clean_manifest(root)
        transitive["targets"]["helper_lib"] = {
            "type": "STATIC_LIBRARY",
            "link_libraries": ["proteus_render"],
            "interface_link_libraries": ["proteus_render"],
            "include_directories": [],
            "sources": [],
        }
        transitive["targets"]["proteus_render"] = {
            "type": "STATIC_LIBRARY",
            "link_libraries": ["raylib"],
            "interface_link_libraries": ["raylib"],
            "include_directories": [],
            "sources": [],
        }
        transitive["targets"]["boat_server"]["link_libraries"].append("helper_lib")
        assert check_manifest(transitive, root, verbose=False), "transitive raylib link not caught"

        # Raylib include directory is caught.
        inc_leak = make_clean_manifest(root)
        inc_leak["targets"]["water_atlas_bake"]["include_directories"].append(
            str(root / "build/_deps/raylib-src/src")
        )
        assert check_manifest(inc_leak, root, verbose=False), "raylib include_directories not caught"

        # Source include of raylib.h / raymath.h / rlgl.h is caught.
        for hdr in ("raylib.h", "raymath.h", "rlgl.h"):
            bad_src = root / "src/core/bad.c"
            bad_src.write_text(f'#include "{hdr}"\n', encoding="utf-8")
            src_leak = make_clean_manifest(root)
            src_leak["targets"]["proteus_boat_core"]["sources"].append(str(bad_src))
            assert check_manifest(src_leak, root, verbose=False), f"source include {hdr} not caught"

        # Archive/binary symbol leak is caught when nm is available.
        fake_nm = root / "fake_nm.py"
        fake_nm.write_text(
            "import sys\n"
            "for line in open(sys.argv[-1]):\n"
            "    print(f'                 U {line.strip()}')\n",
            encoding="utf-8",
        )
        prefix = "_" if sys.platform == "darwin" else ""
        clean_art = root / "build/libproteus_boat_core.a"
        clean_art.parent.mkdir(parents=True, exist_ok=True)
        clean_art.write_text(f"{prefix}sinf\n{prefix}memcpy\n", encoding="utf-8")
        assert not check_artifact(
            "proteus_boat_core", "STATIC_LIBRARY", clean_art, [sys.executable, str(fake_nm)]
        )
        for sym in ("Vector3Add", "InitWindow", "CompressData", "sinflate", "rlBegin"):
            bad_art = root / f"build/bad_{sym}.a"
            bad_art.write_text(f"{prefix}{sym}\n", encoding="utf-8")
            assert check_artifact(
                "proteus_boat_core", "STATIC_LIBRARY", bad_art, [sys.executable, str(fake_nm)]
            ), sym

        linked = root / "build/linked"
        linked.write_text(f"{prefix}SDL_Init\n{prefix}jar_xm_reset\n", encoding="utf-8")
        found = [sym for sym in nm_symbols([sys.executable, str(fake_nm)], [], linked)
                 if FORBIDDEN_DEFINED.match(sym)]
        assert found == ["jar_xm_reset"], found

        # The game's sources: no raylib, except the browser's.
        game = root / GAME_DIR
        game.mkdir(parents=True)
        (game / "wake_velocity.c").write_text('#include "audio/boat_audio.h"\n', encoding="utf-8")
        (game / "wake_velocity_app_web.c").write_text('#include "raylib.h"\n', encoding="utf-8")
        assert not check_game_sources(root), "game sources falsely flagged"
        for name, hdr in (("wake_velocity.c", "render/renderer_gpu.h"),
                          ("wake_velocity.c", "external/glad.h"), ("boat_title.c", "raylib.h"),
                          ("wake_velocity_music.h", "raylib.h"),
                          ("wake_velocity_music.c", "render/boat_gpu.h")):
            (game / name).write_text(f'#include "{hdr}"\n', encoding="utf-8")
            assert len(check_game_sources(root)) == 1, f"{name} including {hdr} not caught"
            (game / name).unlink()

    print("raylib_free_targets self-test=ok")
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=Path("."))
    parser.add_argument("--manifest", type=Path)
    parser.add_argument("--artifacts", type=Path)
    parser.add_argument("--nm")
    parser.add_argument("--require-built", action="store_true")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()

    if args.self_test:
        return 0 if self_test() else 1
    if not args.manifest:
        parser.error("--manifest is required unless --self-test is given")
    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    if args.artifacts and args.artifacts.is_file():
        artifacts = json.loads(args.artifacts.read_text(encoding="utf-8"))
        for name, path in artifacts.items():
            if name in manifest.get("targets", {}):
                manifest["targets"][name]["artifact"] = path
    problems = check_manifest(
        manifest, args.root.resolve(), nm=args.nm, require_built=args.require_built
    )
    problems += check_game_sources(args.root.resolve())
    for problem in problems:
        print(problem)
    print("raylib_free_targets=" + ("fail" if problems else "ok"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
