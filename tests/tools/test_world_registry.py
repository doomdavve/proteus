#!/usr/bin/env python3
"""The packages' registered worlds: tools/world_registry.py and the two package recipes."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_world_pack import pack, tiny  # noqa: E402
import world_registry as registry  # noqa: E402

LINE = "a | KIRKVIK | worlds/a.pack | THE FIRST\n"


class RegistryTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.assets, self.build = self.root / "assets", self.root / "build"
        (self.assets / "worlds").mkdir(parents=True)
        self.build.mkdir()
        self.cache("")
        self.bytes = pack.write_bytes(tiny())
        (self.assets / "worlds/a.pack").write_bytes(self.bytes)
        self.write(LINE)

    def cache(self, bake):
        (self.build / "CMakeCache.txt").write_text(
            f"A:PATH=x\nPROTEUS_ARCHIPELAGO_BAKE_DIR:PATH={bake}\nB:PATH=y\n")

    def write(self, text):
        (self.assets / registry.REGISTRY).write_text(text)

    def install(self, output=None):
        return registry.install(self.build, output, self.assets)

    def refused(self, text):
        output = self.root / "output"
        with self.assertRaisesRegex(registry.RegistryError, text):
            self.install(output)
        self.assertFalse(output.exists(), "nothing is copied")

    def test_installs(self):
        output = self.root / "output"
        self.assertEqual(self.install(output), ["a"])
        self.assertEqual((output / "worlds/a.pack").read_bytes(), self.bytes)
        self.assertEqual((output / registry.REGISTRY).read_text(), LINE)
        self.assertEqual(sorted(p.name for p in (output / "worlds").iterdir()),
                         ["a.pack", "worlds.txt"])

    def test_installs_atlas_sidecar(self):
        (self.assets / "worlds" / registry.SIDECAR).write_bytes(b"atlas")
        output = self.root / "output"
        self.assertEqual(self.install(output), ["a"])
        self.assertEqual((output / "worlds" / registry.SIDECAR).read_bytes(), b"atlas")

    def test_empty(self):
        for text in ("", "# none\n\n", "  # none \r\n"):
            self.write(text)
            self.assertEqual(self.install(), [])
        self.assertTrue((ROOT / "assets" / registry.REGISTRY).is_file())
        registry.read(ROOT / "assets")

    def test_bad_registry(self):
        (self.assets / registry.REGISTRY).unlink()
        self.refused("worlds.txt")
        for line in ("a", "a|A|a.pack", "a|A|a.pack|X|Y", "a|A|a.pack|X|", "a|A|a.pack|X|plugins/music-fjords|Y",
                     "a|A|a.pack|X|plugins/../x", "A|A|a.pack|X", "a||a.pack|X",
                     "a|a|a.pack|X", "a" * 24 + "|A|a.pack|X", "a|A|worlds\\a.pack|X"):
            self.write(line + "\n")
            self.refused("line 1 is not id")
        self.write("a|A|worlds/a.pack|X|plugins/music-none\n")
        self.refused("line 1: plugins/music-none is not a music package")
        self.write("a|A|worlds/a.pack|X|plugins/music-fjords\n")
        self.assertEqual(self.install(), ["a"])
        for path in ("../a.pack", "/a.pack", "worlds//a.pack", "./a.pack", "worlds/.x", "worlds/"):
            self.write(f"a|A|{path}|X\n")
            self.refused("leaves the assets directory")
        for line in ("outer|A|a.pack|X", "a|SKERRY REACH|a.pack|X", "basin-x|A|a.pack|X"):
            self.write(line)
            self.refused("built-in place")
        self.write(LINE + "b | KIRKVIK | worlds/a.pack | X")
        self.refused("line 2 repeats")
        self.write(LINE + LINE)
        self.refused("line 2 repeats")
        self.write("".join(f"a{i}|A{i}|worlds/a.pack|X\n" for i in range(9)))
        self.refused("line 9 repeats a world or is one too many")

    def test_bad_pack(self):
        path = self.assets / "worlds/a.pack"
        path.write_bytes(self.bytes[:-1] + bytes([self.bytes[-1] ^ 1]))
        self.refused("refused: ")
        path.write_bytes(b"")
        self.refused("refused: ")
        path.unlink()
        self.refused("missing")
        path.mkdir()
        self.refused("missing")

    def test_bake_directory(self):
        self.cache("/somewhere/g4b/s24")
        self.refused("water does not match")
        (self.build / "CMakeCache.txt").unlink()
        self.refused("CMakeCache")

    def test_command(self):
        command = [sys.executable, str(ROOT / "tools/world_registry.py"), "--build", self.build,
                   "--assets", self.assets, "--output", self.root / "output"]
        done = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual((done.returncode, done.stdout.strip()), (0, "world_registry: 1 worlds a"))
        (self.assets / "worlds/a.pack").unlink()
        done = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual(done.returncode, 1)
        self.assertIn("missing", done.stderr)

    def test_limits_match_the_game(self):
        header = (ROOT / "apps/wake_velocity/wake_velocity_worlds.h").read_text()
        self.assertIn(f"#define WAKE_WORLDS {registry.LIMIT} ", header)
        for (name, most, _), member in zip(registry.FIELDS, ("id", "title", "path", "description")):
            # An id has more room, for the "made/" of a made world.
            limit = f"#define WAKE_WORLDS_ID {most + 1} " if member == "id" else f"char {member}[{most + 1}];"
            self.assertIn(limit, header, name)

    def test_recipes_use_it(self):
        """Both recipes check before they make anything."""
        mac = (ROOT / "tools/macos/package.py").read_text()
        self.assertLess(mac.index("world_registry.install(build)"), mac.index("mkdir("))
        self.assertIn("world_registry.install(build, assets)", mac)
        windows = (ROOT / ".github/workflows/windows-boat.yml").read_text()
        self.assertRegex(windows, r"python tools/world_registry\.py --build build-win "
                                  r'--output "\$package/assets"\n\s+if \(\$LASTEXITCODE -ne 0\)')


if __name__ == "__main__":
    unittest.main()
