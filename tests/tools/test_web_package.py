#!/usr/bin/env python3
"""The browser package's layout, from a small made-up build."""
from pathlib import Path
import re
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/web"))
import package  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
URL = "https://rooms.example/servers.json"


class WebPackage(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.build = Path(temporary.name)
        for name in package.FILES:
            (self.build / name).write_text(name)
        (self.build / "downloads.js").write_text('var DOWNLOADS = {\n  "maps/a.bin": 3,\n};\n')
        (self.build / "assets/maps").mkdir(parents=True)
        (self.build / "assets/maps/a.bin").write_text("abc")
        (self.build / "servers.json").write_text("{}")
        (self.build / "index.html").write_text((ROOT / "web/index.html").read_text())

    def site(self, servers=""):
        files = package.site(self.build, servers, "Version: v1\n")
        return files, re.search(r'<base href="([0-9a-f]{12})/">', files["index.html"].decode())[1]

    def test_files_are_named_after_their_contents(self):
        files, directory = self.site()
        outside = {name for name in files if not name.startswith(f"{directory}/")}
        self.assertEqual(outside, {"index.html", "build.txt", "servers.json"})
        self.assertEqual(files[f"{directory}/assets/maps/a.bin"], b"abc")
        for script in package.SCRIPTS:
            self.assertIn(f"{directory}/{script}", files)
        self.assertEqual(self.site()[1], directory)
        (self.build / "assets/maps/a.bin").write_text("abd")
        self.assertNotEqual(self.site()[1], directory)

    def test_public_server_list(self):
        files, _ = self.site(URL)
        self.assertIn(f'<meta name="servers" content="{URL}">', files["index.html"].decode())
        self.assertNotIn("servers.json", files)

    def test_incomplete_builds_are_refused(self):
        (self.build / "assets/maps/a.bin").write_text("ab")
        with self.assertRaisesRegex(ValueError, "not 3 bytes"):
            self.site()
        (self.build / "rooms.js").unlink()
        with self.assertRaises(FileNotFoundError):
            self.site()


if __name__ == "__main__":
    unittest.main()
