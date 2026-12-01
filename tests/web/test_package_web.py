#!/usr/bin/env python3
"""Unit tests for tools/package_web.py v2/v3 bundle packaging and assert_no_lua gating."""

import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import check_web_wasm  # noqa: E402
import package_web  # noqa: E402


def make_wasm(strings):
    return b"\0asm\x01\0\0\0" + b"".join(strings)


def test_bundles():
    v2 = json.loads(package_web.build_plugin_bundle(ROOT / "plugins/langedrag").decode("utf-8"))
    assert v2["format"] == "wake-velocity-plugin" and v2["version"] == 2
    assert "assets" not in v2 and v2["modules"] == {}

    for pkg in ("plugins/music-audition", "plugins/music-fjords", "docs/examples/music-v1"):
        pkg_dir = ROOT / pkg
        raw = package_web.build_plugin_bundle(pkg_dir)
        v3 = json.loads(raw.decode("utf-8"))
        assert v3["format"] == "wake-velocity-plugin" and v3["version"] == 3
        assert len(v3["assets"]) == 1
        asset = v3["assets"][0]
        assert asset["id"] == "instruments" and asset["encoding"] == "utf8"
        assert asset["text"] == (pkg_dir / "bank.json").read_text(encoding="utf-8")

    node = shutil.which("node")
    if node:
        script = (
            "const fs = require('node:fs');"
            "const {decode, encode, bundle} = require('./web/plugin_author.js');"
            "const b = JSON.parse(fs.readFileSync(process.argv[1], 'utf8'));"
            "const d = decode(encode(b));"
            "if (d.version !== 3 || d.assets.length !== 1) process.exit(1);"
        )
        with tempfile.TemporaryDirectory(prefix="pkg-web-node-") as tmp:
            v3_path = Path(tmp) / "v3.json"
            v3_path.write_bytes(package_web.build_plugin_bundle(ROOT / "plugins/music-audition"))
            subprocess.run([node, "-e", script, str(v3_path)], cwd=ROOT, check=True)

    with tempfile.TemporaryDirectory(prefix="pkg-web-bad-") as tmp:
        d = Path(tmp) / "bad"
        shutil.copytree(ROOT / "plugins/music-audition", d)
        # Hash mismatch
        bank = d / "bank.json"
        original = bank.read_bytes()
        bank.write_bytes(original[:-1] + b"\n" if original[-1:] != b"\n" else original[:-1] + b" ")
        try:
            package_web.build_plugin_bundle(d)
            raise AssertionError("expected hash mismatch failure")
        except ValueError as err:
            assert "SHA-256" in str(err) or "size" in str(err)
        # Symlink asset
        real = d / "real.json"
        real.write_bytes(original)
        bank.unlink()
        bank.symlink_to(real)
        try:
            package_web.build_plugin_bundle(d)
            raise AssertionError("expected symlink failure")
        except ValueError as err:
            assert "regular file" in str(err)
        # Unsafe Windows device stem
        bank.unlink()
        con = d / "con.json"
        con.write_bytes(original)
        manifest = json.loads((d / "plugin.json").read_text(encoding="utf-8"))
        manifest["assets"][0]["path"] = "con.json"
        (d / "plugin.json").write_text(json.dumps(manifest), encoding="utf-8")
        try:
            package_web.build_plugin_bundle(d)
            raise AssertionError("expected unsafe path failure")
        except ValueError as err:
            assert "Unsafe asset path" in str(err)


def test_package_web_main():
    with tempfile.TemporaryDirectory(prefix="pkg-web-site-") as tmp:
        build_dir = Path(tmp) / "build"
        build_dir.mkdir()
        (build_dir / "wake_velocity.js").write_text("// game\n", encoding="utf-8")
        (build_dir / "wake_velocity.data").write_bytes(b"data")
        (build_dir / "wake_velocity.wasm").write_bytes(make_wasm([b"clean game"]))
        (build_dir / "plugin_stage.js").write_text("// worker\n", encoding="utf-8")
        (build_dir / "plugin_stage.wasm").write_bytes(make_wasm(check_web_wasm.LUA_STRINGS))
        raylib_lic = build_dir / "raylib-LICENSE.txt"
        lua_lic = build_dir / "lua-LICENSE.txt"
        raylib_lic.write_text("raylib\n", encoding="utf-8")
        lua_lic.write_text("lua\n", encoding="utf-8")
        argv = sys.argv
        try:
            sys.argv = [
                "package_web.py", "--build-dir", str(build_dir),
                "--raylib-license", str(raylib_lic), "--lua-license", str(lua_lic),
                "--version", "test-v3",
            ]
            package_web.main()
        finally:
            sys.argv = argv
        site = build_dir / "site"
        assert (site / "index.html").is_file()
        worker_text = (ROOT / "web/plugin_worker.js").read_bytes()
        worker_digest = hashlib.sha256(worker_text).hexdigest()[:16]
        assert (site / f"plugin_worker-{worker_digest}.js").is_file()
        bridge_text = (ROOT / "web/music_bridge.js").read_bytes()
        bridge_digest = hashlib.sha256(bridge_text).hexdigest()[:16]
        assert (site / f"music_bridge-{bridge_digest}.js").is_file()
        assert not (site / "sunvox").exists()
        assert not (site / "licenses/sunvox").exists()
        index_text = (site / "index.html").read_text(encoding="utf-8")
        marker = "const webFiles = "
        start = index_text.index(marker) + len(marker)
        end = index_text.index(";\n", start)
        web_files = json.loads(index_text[start:end])
        assert web_files["music_bridge.js"] == f"music_bridge-{bridge_digest}.js"
        assert "sunvox.js" not in web_files and "sunvox.wasm" not in web_files
        examples = list(site.glob("plugin_example-*.json"))
        assert len(examples) == 1
        assert json.loads(examples[0].read_text(encoding="utf-8"))["version"] == 2

        # Optional --sunvox-sdk packaging copies SunVox JS/Wasm and all 4 notice files.
        sdk_dir = Path(tmp) / "sunvox-sdk"
        (sdk_dir / "js/lib").mkdir(parents=True)
        (sdk_dir / "docs/license").mkdir(parents=True)
        (sdk_dir / "js/lib/sunvox.js").write_text("// sunvox\n", encoding="utf-8")
        (sdk_dir / "js/lib/sunvox.wasm").write_bytes(make_wasm([b"sunvox"]))
        (sdk_dir / "js/lib/sunvox_lib_loader.js").write_text("// loader\n", encoding="utf-8")
        for lic in package_web.SUNVOX_LICENSE_FILES:
            (sdk_dir / "docs/license" / lic).write_text(f"notice {lic}\n", encoding="utf-8")
        try:
            sys.argv = [
                "package_web.py", "--build-dir", str(build_dir),
                "--raylib-license", str(raylib_lic), "--lua-license", str(lua_lic),
                "--sunvox-sdk", str(sdk_dir), "--version", "test-v3-sunvox",
            ]
            package_web.main()
        finally:
            sys.argv = argv
        assert (site / "sunvox/sunvox.js").is_file()
        assert (site / "sunvox/sunvox.wasm").is_file()
        assert (site / "sunvox/sunvox_lib_loader.js").is_file()
        for lic in package_web.SUNVOX_LICENSE_FILES:
            assert (site / "licenses/sunvox" / lic).is_file()
        index_sv = (site / "index.html").read_text(encoding="utf-8")
        start_sv = index_sv.index(marker) + len(marker)
        end_sv = index_sv.index(";\n", start_sv)
        web_files_sv = json.loads(index_sv[start_sv:end_sv])
        assert web_files_sv["sunvox.js"] == "sunvox/sunvox.js"
        assert web_files_sv["sunvox.wasm"] == "sunvox/sunvox.wasm"
        assert web_files_sv["sunvox_lib_loader.js"] == "sunvox/sunvox_lib_loader.js"
        assert web_files_sv["music_bridge.js"] == f"music_bridge-{bridge_digest}.js"

        # Re-running without --sunvox-sdk removes stale SunVox artifacts.
        try:
            sys.argv = [
                "package_web.py", "--build-dir", str(build_dir),
                "--raylib-license", str(raylib_lic), "--lua-license", str(lua_lic),
                "--version", "test-v3-clean",
            ]
            package_web.main()
        finally:
            sys.argv = argv
        assert not (site / "sunvox").exists()
        assert not (site / "licenses/sunvox").exists()

        # Positive check that assert_no_lua rejects Lua strings in wake_velocity.wasm.
        (build_dir / "wake_velocity.wasm").write_bytes(make_wasm([b"Lua 5.4"]))
        try:
            check_web_wasm.assert_no_lua(build_dir / "wake_velocity.wasm",
                                         build_dir / "plugin_stage.wasm")
            raise AssertionError("expected assert_no_lua failure")
        except SystemExit:
            pass


def main():
    test_bundles()
    test_package_web_main()
    print("web_package_bundle=ok")


if __name__ == "__main__":
    main()
