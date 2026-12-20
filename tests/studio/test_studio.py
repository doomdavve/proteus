#!/usr/bin/env python3
"""Checks tools/catalog.json against the tree, and ./studio against a fixture.

The catalogue checks read the real repository. The launcher checks use a temporary root and an
injected runner, so nothing is built or executed.
"""

import contextlib
import importlib.machinery
import importlib.util
import io
import json
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CATALOG = ROOT / "tools" / "catalog.json"

loader = importlib.machinery.SourceFileLoader("studio", str(ROOT / "studio"))
spec = importlib.util.spec_from_loader("studio", loader)
studio = importlib.util.module_from_spec(spec)
loader.exec_module(studio)

FIELDS = {"name", "group", "path", "about", "target", "doc", "until", "manual"}
REQUIRED = {"name", "group", "path", "about"}


def tracked_tool_files():
    if shutil.which("git") is None:
        return None
    result = subprocess.run(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "tools"],
        cwd=ROOT, capture_output=True, text=True)
    return set(result.stdout.split()) if result.returncode == 0 else None


def cmake_text():
    files = [ROOT / "CMakeLists.txt"]
    for sub in ("tools", "apps", "cmake", "tests", "src"):
        files += list((ROOT / sub).rglob("CMakeLists.txt")) + list((ROOT / sub).rglob("*.cmake"))
    return "\n".join(f.read_text(encoding="utf-8") for f in files)


class Catalogue(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = CATALOG.read_text(encoding="utf-8")
        cls.entries = json.loads(cls.text)

    def test_every_tool_file_is_listed_once(self):
        files = tracked_tool_files()
        if files is None:
            self.skipTest("git is not available")
        paths = [e["path"] for e in self.entries if e["path"].startswith("tools/")]
        self.assertEqual([], sorted(p for p in set(paths) if paths.count(p) > 1), "listed twice")
        self.assertEqual([], sorted(files - set(paths)), "files under tools/ missing from the catalogue")
        self.assertEqual([], sorted(set(paths) - files), "catalogue paths that git does not know")

    def test_paths_exist(self):
        for e in self.entries:
            self.assertTrue((ROOT / e["path"]).is_file(), e["path"])
            if "doc" in e:
                self.assertTrue((ROOT / e["doc"].split("#")[0]).is_file(), e["doc"])

    def test_names_unique_and_fields_valid(self):
        names = [e["name"] for e in self.entries]
        self.assertEqual(len(names), len(set(names)))
        for e in self.entries:
            self.assertEqual(set(), REQUIRED - set(e), e["name"])
            self.assertEqual(set(), set(e) - FIELDS, e["name"])
            self.assertIn(e["group"], studio.GROUPS, e["name"])
            self.assertTrue(e["about"].endswith("."), e["name"])
            self.assertTrue(all(isinstance(v, str) and v for v in e.values()), e["name"])

    def test_one_entry_per_line_in_order(self):
        lines = self.text.splitlines()
        self.assertEqual(["[", "]"], [lines[0], lines[-1]])
        body = lines[1:-1]
        self.assertEqual(len(self.entries), len(body))
        for i, line in enumerate(body):
            expected = "," if i < len(body) - 1 else ""
            self.assertTrue(line.endswith("}" + expected), line[:60])
            json.loads(line.rstrip(","))
        keys = [(studio.GROUPS.index(e["group"]), e["name"]) for e in self.entries]
        self.assertEqual(sorted(keys), keys, "sort by group, then name")

    def test_release_tools_are_manual(self):
        for e in self.entries:
            if e["group"] == "release":
                self.assertIn("manual", e, e["name"])

    def test_targets_are_defined_in_cmake(self):
        defined = set(re.findall(r"add_executable\(\s*([\w$@{}]+)", cmake_text()))
        for e in self.entries:
            if "target" in e:
                self.assertIn(e["target"], defined, e["name"])

    def test_apps_group_holds_the_apps(self):
        apps = {e["name"]: e["path"] for e in self.entries if e["group"] == "apps"}
        self.assertEqual({"cargo_sandbox", "dance_study", "wake_study"}, set(apps))
        self.assertTrue(all(p.startswith("apps/") for p in apps.values()))


ENTRIES = [
    {"name": "hello", "group": "dev", "path": "tools/hello.py", "about": "Prints."},
    {"name": "prog", "group": "review", "path": "tools/prog.c", "about": "A program.",
     "target": "prog"},
    {"name": "ship", "group": "release", "path": "tools/ship.py", "about": "Ships.",
     "doc": "docs/RELEASES.md", "manual": "it publishes"},
    {"name": "helper", "group": "support", "path": "tools/helper.py", "about": "Imported."},
]


class Launcher(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        (self.root / "tools").mkdir()
        (self.root / "tools" / "catalog.json").write_text(json.dumps(ENTRIES))
        self.calls = []
        self.codes = {}  # first argv word -> exit code; default 0

    def runner(self, argv, cwd=None, stdout=None):
        self.calls.append((list(argv), cwd))
        kind = "cmake" if argv[0] == "cmake" else "tool"
        return self.codes.get(kind, 0)

    def go(self, *argv, built=False):
        if built:
            (self.root / "build").mkdir(exist_ok=True)
            (self.root / "build" / "CMakeCache.txt").write_text("")
            (self.root / "build" / "prog").write_text("")
        s = studio.Studio(root=self.root, run=self.runner)
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = studio.main(list(argv), s)
        return code, out.getvalue(), err.getvalue()

    def test_python_tool_gets_arguments_verbatim_from_the_root(self):
        code, _, _ = self.go("run", "hello", "--help", "-x", "a b")
        self.assertEqual(0, code)
        argv, cwd = self.calls[-1]
        self.assertEqual([sys.executable, str(self.root / "tools/hello.py"), "--help", "-x", "a b"],
                         argv)
        self.assertEqual(str(self.root), cwd)

    def test_tool_exit_code_passes_through(self):
        self.codes["tool"] = 7
        self.assertEqual(7, self.go("run", "hello")[0])

    def test_unconfigured_build_dir_is_configured_then_target_built(self):
        code, _, err = self.go("run", "prog")
        self.assertEqual(1, code)  # the fake build produced no binary: nothing is executed
        self.assertIn("not built", err)
        configure, build = (c[0] for c in self.calls)
        self.assertEqual(["cmake", "-S", str(self.root)], configure[:3])
        self.assertIn("-DCMAKE_BUILD_TYPE=Debug", configure)
        self.assertEqual(["cmake", "--build", str(self.root / "build"), "--target", "prog"], build)

    def test_configured_target_is_built_then_run_with_arguments(self):
        code, _, _ = self.go("run", "prog", "--check", built=True)
        self.assertEqual(0, code)
        build, run = (c[0] for c in self.calls)
        self.assertEqual(["cmake", "--build"], build[:2])
        self.assertEqual([str(self.root / "build" / "prog"), "--check"], run)

    def test_build_failure_stops_the_run(self):
        self.codes["cmake"] = 2
        code, _, err = self.go("run", "prog", built=True)
        self.assertEqual(2, code)
        self.assertEqual(1, len(self.calls))
        self.assertIn("failed", err)

    def test_manual_tool_is_refused_and_nothing_runs(self):
        code, _, err = self.go("run", "ship", "--now")
        self.assertEqual(1, code)
        self.assertEqual([], self.calls)
        self.assertIn("it publishes", err)
        self.assertIn("docs/RELEASES.md", err)

    def test_support_file_is_not_a_command(self):
        self.assertEqual(2, self.go("run", "helper")[0])
        self.assertEqual([], self.calls)

    def test_unknown_name_suggests_close_matches(self):
        code, _, err = self.go("run", "helo")
        self.assertEqual(2, code)
        self.assertIn("hello", err)
        self.assertEqual([], self.calls)

    def test_list_groups_and_hides_support(self):
        code, out, _ = self.go("list")
        self.assertEqual(0, code)
        self.assertIn("hello", out)
        self.assertIn("[manual]", out)
        self.assertNotIn("helper", out)
        self.assertIn("helper", self.go("list", "support")[1])
        self.assertEqual(2, self.go("list", "nonesuch")[0])

    def test_build_only_builds(self):
        code, _, _ = self.go("build", "prog", built=True)
        self.assertEqual(0, code)
        self.assertEqual(1, len(self.calls))

    def test_build_dir_option_before_command(self):
        s = studio.Studio(root=self.root, build_dir="elsewhere", run=self.runner)
        self.assertEqual(self.root / "elsewhere", s.build_dir)
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(2, studio.main(["run"], s))


if __name__ == "__main__":
    unittest.main()
