#!/usr/bin/env python3
"""Offline SDL_shadercross shader compiler and manifest verifier for proteus_gpu_sdl.

Compiles single-source HLSL shaders in assets/shaders/sdl/*.{vert,frag}.hlsl into
checked-in MSL, SPIR-V, DXIL, WGSL and JSON reflection payloads under
assets/shaders/sdl/generated/, updates assets/shaders/sdl/generated/manifest.json,
and emits the metadata-only header src/render/gpu_sdl_shaders_gen.h.

WGSL, for the browser, is translated from the SPIR-V by Taint's spv2wgsl. --wgsl refreshes only
those files from the checked-in SPIR-V and needs no shadercross.

Normal CMake builds never invoke shadercross: proteus_gpu_sdl loads the checked-in
compiled binaries from assets/shaders/sdl/generated/ at runtime using the metadata in
src/render/gpu_sdl_shaders_gen.h. Run with --check (used by CTest sdl_shaders_manifest)
to verify all HLSL sources, generated binaries, reflection counts, manifest digests and
generated header match without needing a shadercross binary.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

SHADERCROSS_PIN = {
    "repo": "https://github.com/libsdl-org/SDL_shadercross",
    "commit": "45ffcfb83004651755c816c196666d0d7456ee63",
    "tarball_url": (
        "https://codeload.github.com/libsdl-org/SDL_shadercross/tar.gz/"
        "45ffcfb83004651755c816c196666d0d7456ee63"
    ),
    "tarball_sha256": "9c8b1ac4d5f69105af81ab21a5e3720c5acc2beca63a2c3b58f60b9a7f6b820a",
}

# SPIR-V to WGSL: the translator SDL_shadercross is adopting (its pull request 233). Build it with
#   cmake -S taint -B taint/build -DCMAKE_BUILD_TYPE=Release && cmake --build taint/build -t spv2wgsl
TAINT_PIN = {
    "repo": "https://github.com/taisei-project/taint",
    "commit": "f8aa8972bbcc18a1911a2201c24e6fa9d5f64f26",
}

# Fixed enum ordering for src/render/gpu_sdl_shaders_gen.h.
# Additional HLSL shaders added later append in sorted order after these if unlisted.
SHADER_ORDER = [
    "present.vert",
    "present.frag",
    "sky.vert",
    "sky.frag",
    "shadow.vert",
    "shadow.frag",
    "city.vert",
    "city.frag",
    "water.vert",
    "water.frag",
    "wake_stamp.vert",
    "wake_stamp.frag",
    "wake_crowd.vert",
    "wake_crowd.frag",
    "water_history.vert",
    "water_history.frag",
    "post.vert",
    "post.frag",
    "downsample.vert",
    "downsample.frag",
    "console_blur.vert",
    "console_blur.frag",
    "fixture.vert",
    "fixture.frag",
    "water_probe.frag",
]

TARGETS = (
    ("msl", "MSL", ".msl"),
    ("spirv", "SPIRV", ".spv"),
    ("dxil", "DXIL", ".dxil"),
    ("json", "JSON", ".json"),
)

REFLECTION_KEYS = (
    "samplers",
    "storage_textures",
    "storage_buffers",
    "uniform_buffers",
)


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    return sha256_bytes(path.read_bytes())


def discover_shaders(shader_dir: Path) -> list[tuple[str, str, Path]]:
    found: dict[str, tuple[str, Path]] = {}
    for path in sorted(shader_dir.glob("*.hlsl")):
        name = path.name
        if name.endswith(".vert.hlsl"):
            stem = name[: -len(".hlsl")]
            found[stem] = ("vertex", path)
        elif name.endswith(".frag.hlsl"):
            stem = name[: -len(".hlsl")]
            found[stem] = ("fragment", path)
        else:
            raise ValueError(
                f"Unsupported HLSL filename (expected *.vert.hlsl or *.frag.hlsl): {path}"
            )
    ordered_keys = [k for k in SHADER_ORDER if k in found]
    ordered_keys.extend(sorted(k for k in found if k not in found_set(ordered_keys)))
    return [(k, found[k][0], found[k][1]) for k in ordered_keys]


def found_set(items: list[str]) -> set[str]:
    return set(items)


def discover_includes(shader_dir: Path) -> list[Path]:
    return sorted(shader_dir.glob("*.hlsli"))


def enum_name(shader_key: str) -> str:
    return "GPU_SDL_SHADER_" + shader_key.replace(".", "_").replace("-", "_").upper()


def parse_reflection(json_path: Path) -> dict[str, int]:
    data = json.loads(json_path.read_text(encoding="utf-8"))
    refl: dict[str, int] = {}
    for key in REFLECTION_KEYS:
        val = data.get(key)
        if not isinstance(val, int) or isinstance(val, bool) or val < 0:
            raise ValueError(f"{json_path}: invalid reflection field {key}={val!r}")
        refl[key] = val
    return refl


def wrap_c_fields(prefix: str, fields: list[str], suffix: str, indent: str = "            ") -> list[str]:
    lines: list[str] = []
    current = prefix
    for idx, field in enumerate(fields):
        sep = "" if idx == 0 else ", "
        addition = f"{sep}{field}"
        is_last = idx == len(fields) - 1
        end = suffix if is_last else ""
        if len(current) + len(addition) + len(end) <= 100:
            current += addition
        else:
            lines.append(current + ",")
            current = indent + field
        if is_last:
            lines.append(current + suffix)
    return lines


def render_c_header(entries: list[dict]) -> str:
    header_lines = [
        "#ifndef PROTEUS_GPU_SDL_SHADERS_GEN_H",
        "#define PROTEUS_GPU_SDL_SHADERS_GEN_H",
        "",
        "// Generated by tools/compile_sdl_shaders.py from assets/shaders/sdl/*.hlsl.",
        "// Do not edit by hand; re-run tools/compile_sdl_shaders.py to regenerate.",
        "",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "",
        "typedef enum GpuSdlShaderId {",
    ]
    for idx, entry in enumerate(entries):
        suffix = " = 0," if idx == 0 else ","
        header_lines.append(f"    {entry['enum_id']}{suffix}")
    header_lines.extend(
        [
            "    GPU_SDL_SHADER_COUNT,",
            "} GpuSdlShaderId;",
            "",
            "typedef enum GpuSdlShaderStage {",
            "    GPU_SDL_STAGE_VERTEX = 0,",
            "    GPU_SDL_STAGE_FRAGMENT = 1,",
            "} GpuSdlShaderStage;",
            "",
            "typedef struct GpuSdlShaderBundleMeta {",
            "    const char *name;",
            "    GpuSdlShaderStage stage;",
            "    const char *msl_file;",
            "    size_t msl_size;",
            "    const char *spirv_file;",
            "    size_t spirv_size;",
            "    const char *dxil_file;",
            "    size_t dxil_size;",
            "    const char *wgsl_file;",
            "    size_t wgsl_size;",
            "    const char *msl_entrypoint;",
            "    const char *spirv_entrypoint;",
            "    const char *dxil_entrypoint;",
            "    const char *wgsl_entrypoint;",
            "    uint32_t num_samplers;",
            "    uint32_t num_storage_textures;",
            "    uint32_t num_storage_buffers;",
            "    uint32_t num_uniform_buffers;",
            "} GpuSdlShaderBundleMeta;",
            "",
            "static inline const GpuSdlShaderBundleMeta *gpu_sdl_shader_bundle_meta(GpuSdlShaderId id)",
            "{",
            "    // clang-format off",
            "    static const GpuSdlShaderBundleMeta SHADER_META[GPU_SDL_SHADER_COUNT] = {",
        ]
    )

    for entry in entries:
        key = entry["id"]
        refl = entry["reflection"]
        stage_enum = (
            "GPU_SDL_STAGE_VERTEX"
            if entry["stage"] == "vertex"
            else "GPU_SDL_STAGE_FRAGMENT"
        )
        msl_file = Path(entry["outputs"]["msl"]["path"]).name
        spv_file = Path(entry["outputs"]["spirv"]["path"]).name
        dxil_file = Path(entry["outputs"]["dxil"]["path"]).name
        wgsl_file = Path(entry["outputs"]["wgsl"]["path"]).name
        fields = [
            f'"{key}"',
            stage_enum,
            f'"{msl_file}"',
            f"{entry['outputs']['msl']['size']}u",
            f'"{spv_file}"',
            f"{entry['outputs']['spirv']['size']}u",
            f'"{dxil_file}"',
            f"{entry['outputs']['dxil']['size']}u",
            f'"{wgsl_file}"',
            f"{entry['outputs']['wgsl']['size']}u",
            f'"{entry["entrypoints"]["msl"]}"',
            f'"{entry["entrypoints"]["spirv"]}"',
            f'"{entry["entrypoints"]["dxil"]}"',
            f'"{entry["entrypoints"]["wgsl"]}"',
            f"{refl['samplers']}u",
            f"{refl['storage_textures']}u",
            f"{refl['storage_buffers']}u",
            f"{refl['uniform_buffers']}u",
        ]
        header_lines.extend(
            wrap_c_fields(f"        [{entry['enum_id']}] = {{ ", fields, " },")
        )

    header_lines.extend(
        [
            "    };",
            "    // clang-format on",
            "    if ((unsigned int)id >= (unsigned int)GPU_SDL_SHADER_COUNT) {",
            "        return NULL;",
            "    }",
            "    return &SHADER_META[id];",
            "}",
            "",
            "#endif",
            "",
        ]
    )
    return "\n".join(header_lines)


def resolve_spv2wgsl(explicit: str | None) -> str:
    for cand in (explicit, os.environ.get("PROTEUS_SPV2WGSL"), shutil.which("spv2wgsl")):
        if cand and Path(cand).is_file():
            return str(Path(cand))
    raise SystemExit(
        "spv2wgsl binary not found. Pass --spv2wgsl <path>, set PROTEUS_SPV2WGSL, or put it on PATH. "
        f"It is part of Taint: {TAINT_PIN['repo']} at {TAINT_PIN['commit']}."
    )


def translate_wgsl(spv2wgsl_bin: str, spv_path: Path, out_path: Path) -> bool:
    proc = subprocess.run([spv2wgsl_bin], input=spv_path.read_bytes(), capture_output=True)
    if proc.returncode != 0 or not proc.stdout.strip():
        print(f"spv2wgsl failed for {spv_path}:", file=sys.stderr)
        print(proc.stderr.decode("utf-8", "replace"), file=sys.stderr)
        return False
    out_path.write_bytes(proc.stdout.rstrip() + b"\n")
    return True


def output_info(root: Path, path: Path) -> dict:
    raw = path.read_bytes()
    return {
        "path": path.relative_to(root).as_posix(),
        "size": len(raw),
        "sha256": sha256_bytes(raw),
    }


def resolve_shadercross(explicit: str | None) -> str:
    candidates = [
        explicit,
        os.environ.get("PROTEUS_SHADERCROSS"),
        shutil.which("shadercross"),
    ]
    for cand in candidates:
        if cand and Path(cand).is_file():
            return str(Path(cand))
    raise SystemExit(
        "shadercross binary not found. Pass --shadercross <path>, set PROTEUS_SHADERCROSS, "
        "or put shadercross on PATH. (Use --check to verify checked-in outputs without it.)"
    )


def compile_all(root: Path, shadercross_bin: str, spv2wgsl_bin: str) -> int:
    shader_dir = root / "assets/shaders/sdl"
    gen_dir = shader_dir / "generated"
    gen_dir.mkdir(parents=True, exist_ok=True)
    header_path = root / "src/render/gpu_sdl_shaders_gen.h"
    legacy_source_path = root / "src/render/gpu_sdl_shaders_gen.c"

    shaders = discover_shaders(shader_dir)
    includes = discover_includes(shader_dir)
    if not shaders:
        print(f"no HLSL shaders found under {shader_dir}", file=sys.stderr)
        return 1

    expected_gen_files = {"manifest.json"}
    entries: list[dict] = []

    for key, stage, src_path in shaders:
        outputs: dict[str, dict] = {}
        for fmt_key, dest_flag, ext in TARGETS:
            out_path = gen_dir / f"{key}{ext}"
            expected_gen_files.add(out_path.name)
            cmd = [
                shadercross_bin,
                str(src_path),
                "-s",
                "HLSL",
                "-t",
                stage,
                "-e",
                "main",
                "-I",
                str(shader_dir),
                "-d",
                dest_flag,
                "-o",
                str(out_path),
            ]
            proc = subprocess.run(cmd, capture_output=True, text=True)
            if proc.returncode != 0:
                print(f"shadercross failed for {src_path} ({dest_flag}):", file=sys.stderr)
                if proc.stdout:
                    print(proc.stdout, file=sys.stderr)
                if proc.stderr:
                    print(proc.stderr, file=sys.stderr)
                return 1
            raw = out_path.read_bytes()
            if not raw:
                print(f"empty output produced: {out_path}", file=sys.stderr)
                return 1
            outputs[fmt_key] = output_info(root, out_path)

        wgsl_path = gen_dir / f"{key}.wgsl"
        expected_gen_files.add(wgsl_path.name)
        if not translate_wgsl(spv2wgsl_bin, gen_dir / f"{key}.spv", wgsl_path):
            return 1
        outputs["wgsl"] = output_info(root, wgsl_path)

        refl = parse_reflection(gen_dir / f"{key}.json")
        if refl["storage_textures"] != 0:
            print(
                f"{key}: unsupported storage_textures={refl['storage_textures']} (expected 0)",
                file=sys.stderr,
            )
            return 1
        entries.append(
            {
                "id": key,
                "enum_id": enum_name(key),
                "stage": stage,
                "source": src_path.relative_to(root).as_posix(),
                "source_sha256": sha256_file(src_path),
                "entrypoints": {
                    "msl": "main0",
                    "spirv": "main",
                    "dxil": "main",
                    "wgsl": "main",
                },
                "reflection": refl,
                "outputs": outputs,
            }
        )

    # Remove stale files under generated/ so manifest stays authoritative.
    for existing in gen_dir.iterdir():
        if existing.is_file() and existing.name not in expected_gen_files:
            existing.unlink()

    header_text = render_c_header(entries)
    header_bytes = header_text.encode("utf-8")
    header_path.write_bytes(header_bytes)
    if legacy_source_path.exists():
        legacy_source_path.unlink()

    manifest = {
        "schema_version": 1,
        "shadercross": SHADERCROSS_PIN,
        "taint": TAINT_PIN,
        "includes": [
            {
                "path": inc.relative_to(root).as_posix(),
                "sha256": sha256_file(inc),
            }
            for inc in includes
        ],
        "c_bundle": {
            "header": header_path.relative_to(root).as_posix(),
            "header_sha256": sha256_bytes(header_bytes),
        },
        "shaders": entries,
    }
    manifest_path = gen_dir / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    print(
        f"compiled {len(entries)} SDL_GPU shaders -> {gen_dir.relative_to(root)} "
        f"and {header_path.relative_to(root)}"
    )
    return 0


def refresh_wgsl(root: Path, spv2wgsl_bin: str) -> int:
    """Translate the checked-in SPIR-V again; every other payload stays as it is."""
    manifest_path = root / "assets/shaders/sdl/generated/manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    for entry in manifest["shaders"]:
        spv_path = root / entry["outputs"]["spirv"]["path"]
        wgsl_path = spv_path.with_suffix(".wgsl")
        if not translate_wgsl(spv2wgsl_bin, spv_path, wgsl_path):
            return 1
        entry["outputs"]["wgsl"] = output_info(root, wgsl_path)
        entry["entrypoints"]["wgsl"] = "main"
    header_path = root / manifest["c_bundle"]["header"]
    header_bytes = render_c_header(manifest["shaders"]).encode("utf-8")
    header_path.write_bytes(header_bytes)
    manifest["c_bundle"]["header_sha256"] = sha256_bytes(header_bytes)
    items = [(k, v) for k, v in manifest.items() if k != "taint"]
    items.insert(2, ("taint", TAINT_PIN))
    manifest_path.write_text(json.dumps(dict(items), indent=2) + "\n", encoding="utf-8")
    print(f"translated {len(manifest['shaders'])} shaders to WGSL")
    return 0


def check_all(root: Path) -> int:
    shader_dir = root / "assets/shaders/sdl"
    gen_dir = shader_dir / "generated"
    manifest_path = gen_dir / "manifest.json"
    problems: list[str] = []

    if not manifest_path.is_file():
        print(f"missing shader manifest: {manifest_path}", file=sys.stderr)
        return 1

    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    except Exception as exc:
        print(f"invalid JSON in {manifest_path}: {exc}", file=sys.stderr)
        return 1

    if manifest.get("schema_version") != 1:
        problems.append(f"unexpected schema_version: {manifest.get('schema_version')!r}")
    if manifest.get("shadercross") != SHADERCROSS_PIN:
        problems.append("manifest shadercross pin metadata does not match compile_sdl_shaders.py")

    if manifest.get("taint") != TAINT_PIN:
        problems.append("manifest taint pin metadata does not match compile_sdl_shaders.py")

    discovered_shaders = discover_shaders(shader_dir)
    discovered_includes = discover_includes(shader_dir)

    manifest_includes = manifest.get("includes", [])
    expected_inc_paths = [p.relative_to(root).as_posix() for p in discovered_includes]
    actual_inc_paths = [item.get("path") for item in manifest_includes]
    if actual_inc_paths != expected_inc_paths:
        problems.append(
            f"include list mismatch: manifest={actual_inc_paths} disk={expected_inc_paths}"
        )
    for item in manifest_includes:
        inc_path = root / item["path"]
        if not inc_path.is_file():
            problems.append(f"missing include: {item['path']}")
        elif sha256_file(inc_path) != item.get("sha256"):
            problems.append(f"include sha256 mismatch: {item['path']}")

    entries = manifest.get("shaders", [])
    expected_shader_ids = [s[0] for s in discovered_shaders]
    actual_shader_ids = [e.get("id") for e in entries]
    if actual_shader_ids != expected_shader_ids:
        problems.append(
            f"shader list mismatch: manifest={actual_shader_ids} disk={expected_shader_ids}"
        )

    expected_gen_files = {"manifest.json"}
    stage_by_id = {s[0]: s[1] for s in discovered_shaders}
    path_by_id = {s[0]: s[2] for s in discovered_shaders}

    for entry in entries:
        key = entry.get("id", "<missing>")
        src_path = path_by_id.get(key)
        if not src_path or not src_path.is_file():
            problems.append(f"{key}: missing HLSL source")
            continue
        if entry.get("stage") != stage_by_id[key]:
            problems.append(f"{key}: stage mismatch")
        if entry.get("enum_id") != enum_name(key):
            problems.append(f"{key}: enum_id mismatch")
        if sha256_file(src_path) != entry.get("source_sha256"):
            problems.append(f"{key}: HLSL source modified since last compile ({entry.get('source')})")

        outputs = entry.get("outputs", {})
        for fmt_key in [target[0] for target in TARGETS] + ["wgsl"]:
            info = outputs.get(fmt_key)
            if not isinstance(info, dict):
                problems.append(f"{key}: missing output entry {fmt_key}")
                continue
            out_path = root / info["path"]
            expected_gen_files.add(out_path.name)
            if not out_path.is_file():
                problems.append(f"{key}: missing generated file {info['path']}")
                continue
            raw = out_path.read_bytes()
            if len(raw) == 0 or len(raw) != info.get("size"):
                problems.append(f"{key}: size mismatch for {info['path']}")
            if sha256_bytes(raw) != info.get("sha256"):
                problems.append(f"{key}: sha256 mismatch for {info['path']}")

        json_path = gen_dir / f"{key}.json"
        if json_path.is_file():
            try:
                disk_refl = parse_reflection(json_path)
                if disk_refl != entry.get("reflection"):
                    problems.append(
                        f"{key}: reflection mismatch manifest={entry.get('reflection')} json={disk_refl}"
                    )
                if disk_refl.get("storage_textures") != 0:
                    problems.append(
                        f"{key}: storage_textures={disk_refl.get('storage_textures')} (expected 0)"
                    )
            except ValueError as exc:
                problems.append(str(exc))
        else:
            problems.append(f"{key}: missing reflection JSON {json_path.name}")

    for disk_file in sorted(gen_dir.iterdir()):
        if disk_file.is_file() and disk_file.name not in expected_gen_files:
            problems.append(f"untracked file in generated dir: {disk_file.name}")

    legacy_source = root / "src/render/gpu_sdl_shaders_gen.c"
    if legacy_source.exists():
        problems.append("legacy C shader blob still exists: src/render/gpu_sdl_shaders_gen.c")

    if not problems:
        expected_h = render_c_header(entries)
        c_bundle = manifest.get("c_bundle", {})
        if "source" in c_bundle or "source_sha256" in c_bundle:
            problems.append("manifest c_bundle still references removed source file")
        rel = c_bundle.get("header")
        if not rel:
            problems.append("manifest missing c_bundle.header")
        else:
            full = root / rel
            if not full.is_file():
                problems.append(f"missing generated C header: {rel}")
            else:
                disk_bytes = full.read_bytes()
                exp_bytes = expected_h.encode("utf-8")
                if disk_bytes != exp_bytes:
                    problems.append(f"generated C header out of sync with manifest: {rel}")
                if sha256_bytes(disk_bytes) != c_bundle.get("header_sha256"):
                    problems.append(f"manifest sha256 mismatch for {rel}")

    if problems:
        for problem in problems:
            print(f"ERROR: {problem}", file=sys.stderr)
        print("sdl_shaders_manifest=fail")
        return 1

    print(f"sdl_shaders_manifest=ok ({len(entries)} shaders)")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="Repository root directory",
    )
    parser.add_argument(
        "--shadercross",
        help="Path to the offline shadercross CLI binary (or set PROTEUS_SHADERCROSS)",
    )
    parser.add_argument(
        "--spv2wgsl",
        help="Path to Taint's spv2wgsl binary (or set PROTEUS_SPV2WGSL)",
    )
    parser.add_argument(
        "--wgsl",
        action="store_true",
        help="Only refresh the WGSL files, from the checked-in SPIR-V",
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help="Verify HLSL sources, generated payloads, C bundle and manifest without shadercross",
    )
    args = parser.parse_args()
    root = args.root.resolve()

    if args.check:
        return check_all(root)
    spv2wgsl_bin = resolve_spv2wgsl(args.spv2wgsl)
    if args.wgsl:
        return refresh_wgsl(root, spv2wgsl_bin)
    return compile_all(root, resolve_shadercross(args.shadercross), spv2wgsl_bin)


if __name__ == "__main__":
    sys.exit(main())
