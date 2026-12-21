#!/usr/bin/env python3
"""Checks tools/catalog.json against the tree, and ./studio against a fixture.

The catalogue checks read the real repository. The launcher checks use a temporary root and an
injected runner, so nothing is built or executed.
"""

import contextlib
import datetime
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


TODAY = datetime.date(2026, 12, 20)
TEMPLATE = "// @NAME@\nint main(void) { return 0; } // @NAME@\n"


class Prototypes(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        (self.root / "tools").mkdir()
        (self.root / "tools" / "catalog.json").write_text(json.dumps(ENTRIES))
        (self.root / "prototypes").mkdir()
        (self.root / "prototypes" / "template.c").write_text(TEMPLATE)
        self.calls = []

    def runner(self, argv, cwd=None, stdout=None):
        self.calls.append(list(argv))
        return 0

    def go(self, *argv):
        s = studio.Studio(root=self.root, run=self.runner, today=TODAY)
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = studio.main(list(argv), s)
        return code, out.getvalue(), err.getvalue()

    def proto(self, name):
        return self.root / "prototypes" / name

    def test_new_creates_source_and_readme_and_prints_the_next_command(self):
        code, out, _ = self.go("new", "foam", "Does foam read at 4x?")
        self.assertEqual(0, code)
        self.assertEqual("./studio run foam\n", out)
        self.assertEqual(TEMPLATE.replace("@NAME@", "foam"), (self.proto("foam") / "foam.c").read_text())
        self.assertEqual("# foam\n\nQuestion: Does foam read at 4x?\n\nStarted: 2026-12-20\n",
                         (self.proto("foam") / "README.md").read_text())

    def test_new_without_question_leaves_a_placeholder(self):
        self.assertEqual(0, self.go("new", "foam")[0])
        self.assertIn("Question: TODO", (self.proto("foam") / "README.md").read_text())

    def test_bad_names_are_rejected_and_nothing_is_created(self):
        for bad in ("Foam", "1foam", "foam-x", "_foam", "foam.c", "../foam", "fo am", "template"):
            code, _, err = self.go("new", bad)
            self.assertEqual(2, code, bad)
        self.assertEqual(["template.c"], sorted(p.name for p in (self.root / "prototypes").iterdir()))

    def test_new_never_overwrites_a_prototype_or_a_tool(self):
        self.go("new", "foam", "First?")
        (self.proto("foam") / "foam.c").write_text("mine")
        self.assertEqual(2, self.go("new", "foam", "Second?")[0])
        self.assertEqual("mine", (self.proto("foam") / "foam.c").read_text())
        self.assertIn("First?", (self.proto("foam") / "README.md").read_text())
        self.assertEqual(2, self.go("new", "hello")[0])  # a catalogue tool
        self.assertFalse(self.proto("hello").exists())

    def test_list_shows_question_and_age_in_days(self):
        self.go("new", "foam", "Does foam read?")
        (self.proto("foam") / "README.md").write_text(
            "# foam\n\nQuestion: Does foam read?\n\nStarted: 2026-12-10\n")
        for argv in (("list",), ("list", "prototypes")):
            code, out, _ = self.go(*argv)
            self.assertEqual(0, code)
            self.assertIn("foam", out)
            self.assertIn("Does foam read? (10d)", out)

    def test_list_tolerates_missing_and_malformed_readmes(self):
        (self.proto("nore")).mkdir()
        (self.proto("nore") / "nore.c").write_text("")
        self.proto("bad").mkdir()
        (self.proto("bad") / "bad.c").write_text("")
        (self.proto("bad") / "README.md").write_bytes(b"\xff\xfe Started: 2026-13-45\nQuestion:")
        self.proto("worse").mkdir()
        (self.proto("worse") / "worse.c").write_text("")
        (self.proto("worse") / "README.md").write_text("Started: 2026-13-45\nQuestion: Q?\n")
        (self.root / "prototypes" / "empty").mkdir()  # no .c file: not a prototype
        code, out, _ = self.go("list", "prototypes")
        self.assertEqual(0, code)
        self.assertIn("no question recorded (age unknown)", out)
        self.assertIn("bad", out)
        self.assertIn("Q? (age unknown)", out)
        self.assertNotIn("empty", out)

    def test_list_prototypes_with_none_says_so(self):
        code, out, _ = self.go("list", "prototypes")
        self.assertEqual(0, code)
        self.assertIn("No prototypes", out)

    def test_run_configures_then_builds_then_runs(self):
        self.go("new", "foam", "Q?")
        (self.root / "build").mkdir()
        (self.root / "build" / "CMakeCache.txt").write_text("")  # even when already configured
        (self.root / "build" / "prototype_foam").write_text("")
        code, _, _ = self.go("run", "foam", "--x")
        self.assertEqual(0, code)
        configure, build, run = self.calls
        # No build type: an existing build directory (say, Release) keeps its own.
        self.assertEqual(["cmake", "-S", str(self.root), "-B", str(self.root / "build")],
                         configure)
        self.assertEqual(["cmake", "--build", str(self.root / "build"), "--target",
                          "prototype_foam"], build)
        self.assertEqual([str(self.root / "build" / "prototype_foam"), "--x"], run)

    def test_failed_configure_stops_the_run(self):
        self.go("new", "foam", "Q?")
        s = studio.Studio(root=self.root, run=lambda argv, cwd=None, stdout=None: 3, today=TODAY)
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(3, studio.main(["run", "foam"], s))


ISOLATED = ("src", "apps", "tools", "tests", "plugins", "cmake")
SCANNED = {".c", ".h", ".cmake", ".txt", ".py", ".sh", ".json", ".lua"}
REFERENCE = re.compile(r"prototypes/|\bprototype_[a-z]|\bprototypes\)")
INCLUDE = re.compile(r"#\s*include\s*[\"<][^\">]*prototypes/")  # C sources: only real includes


def prototype_references(root):
    """Lines outside prototypes/ that include, link or name a prototype. Studio's own tests and
    documentation are exempt; the root CMakeLists.txt may hold exactly one add_subdirectory line."""
    found = []
    exempt = Path(root) / "tests" / "studio"
    for sub in ISOLATED:
        for path in sorted((Path(root) / sub).rglob("*")):
            if not path.is_file() or path.suffix not in SCANNED and path.name != "CMakeLists.txt":
                continue
            if exempt in path.parents or "tools/catalog.json" in path.as_posix():
                continue
            for n, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
                if (INCLUDE if path.suffix in (".c", ".h") else REFERENCE).search(line):
                    found.append("%s:%d" % (path.relative_to(root), n))
    top = Path(root) / "CMakeLists.txt"
    for n, line in enumerate(top.read_text(encoding="utf-8").splitlines(), 1):
        if REFERENCE.search(line) and line.strip() != "add_subdirectory(prototypes)":
            found.append("CMakeLists.txt:%d" % n)
    return found


class Isolation(unittest.TestCase):
    def test_nothing_depends_on_prototypes(self):
        self.assertEqual([], prototype_references(ROOT))
        top = (ROOT / "CMakeLists.txt").read_text()
        self.assertEqual(1, top.count("add_subdirectory(prototypes)"))

    def test_the_check_finds_a_planted_violation(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for sub in ISOLATED:
                (root / sub).mkdir()
            (root / "CMakeLists.txt").write_text("add_subdirectory(prototypes)\n")
            self.assertEqual([], prototype_references(root))
            (root / "src" / "a.c").write_text('#include "prototypes/foam/foam.h"\n')
            (root / "tools" / "CMakeLists.txt").write_text("target_link_libraries(x prototype_foam)\n")
            (root / "CMakeLists.txt").write_text(
                "add_subdirectory(prototypes)\nadd_dependencies(all prototype_foam)\n")
            self.assertEqual(["src/a.c:1", "tools/CMakeLists.txt:1", "CMakeLists.txt:2"],
                             prototype_references(root))


if __name__ == "__main__":
    unittest.main()
