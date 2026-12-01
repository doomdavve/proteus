#!/usr/bin/env python3
"""Tests for tools/worktree_gc.py using temporary local Git repositories and a fixed clock."""

from __future__ import annotations

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import worktree_gc as gc


NOW = 1_800_000_000.0
HOUR = 3600.0


def set_tree_mtime(path: Path, timestamp: float) -> None:
    if path.is_file() or path.is_symlink():
        os.utime(path, (timestamp, timestamp))
        return
    for dirpath, dirnames, filenames in os.walk(path, topdown=False):
        for name in filenames:
            p = os.path.join(dirpath, name)
            if not os.path.islink(p):
                os.utime(p, (timestamp, timestamp))
        for name in dirnames:
            p = os.path.join(dirpath, name)
            if not os.path.islink(p):
                os.utime(p, (timestamp, timestamp))
    os.utime(path, (timestamp, timestamp))


class WorktreeGcTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve()
        self.repo = self.root / "proteus"
        self.repo.mkdir()
        self.wt_dir = self.root / "wt"
        self.wt_dir.mkdir()

        self.git("init", "-b", "main")
        self.git("config", "user.name", "GC Test")
        self.git("config", "user.email", "gc@example.invalid")
        self.git("config", "commit.gpgsign", "false")
        (self.repo / "README.md").write_text("hello\n")
        self.git("add", "README.md")
        self.git("commit", "-m", "initial")

    def git(self, *args: str, cwd: Path | None = None) -> str:
        proc = subprocess.run(
            ["git", *args],
            cwd=str(cwd or self.repo),
            capture_output=True,
            text=True,
            check=False,
        )
        if proc.returncode != 0:
            raise AssertionError(f"git {' '.join(args)} failed: {proc.stderr}")
        return proc.stdout.strip()

    def add_worktree(self, name: str, branch: str | None = None, *, detached: bool = False) -> Path:
        dest = self.wt_dir / name
        if detached:
            self.git("worktree", "add", "--detach", str(dest), "main")
        else:
            assert branch is not None
            self.git("worktree", "add", "-b", branch, str(dest), "main")
        return dest

    def test_dry_run_and_apply_for_merged_idle_worktree(self) -> None:
        wt = self.add_worktree("proteus-done", "feat/done")
        set_tree_mtime(wt, NOW - 48 * HOUR)

        plans = gc.plan_worktrees(self.repo, base_ref="main", now=NOW, min_age_hours=24.0)
        self.assertEqual(len(plans), 1)
        self.assertEqual(plans[0].action, "remove")
        self.assertTrue(plans[0].delete_branch)
        self.assertFalse(plans[0].needs_force)
        self.assertTrue(wt.exists())

        errors = gc.apply_plans(self.repo, plans, [])
        self.assertEqual(errors, [])
        self.assertFalse(wt.exists())
        branches = self.git("branch", "--list", "feat/done")
        self.assertEqual(branches, "")

    def test_keeps_recent_dirty_unmerged_and_locked_worktrees(self) -> None:
        wt_recent = self.add_worktree("proteus-recent", "feat/recent")
        set_tree_mtime(wt_recent, NOW - 2 * HOUR)

        wt_dirty = self.add_worktree("proteus-dirty", "feat/dirty")
        (wt_dirty / "README.md").write_text("modified\n")
        set_tree_mtime(wt_dirty, NOW - 48 * HOUR)

        wt_unmerged = self.add_worktree("proteus-unmerged", "feat/unmerged")
        (wt_unmerged / "new.txt").write_text("wip\n")
        self.git("add", "new.txt", cwd=wt_unmerged)
        self.git("commit", "-m", "wip commit", cwd=wt_unmerged)
        set_tree_mtime(wt_unmerged, NOW - 48 * HOUR)

        wt_locked = self.add_worktree("proteus-locked", "feat/locked")
        set_tree_mtime(wt_locked, NOW - 48 * HOUR)
        self.git("worktree", "lock", str(wt_locked))

        plans = {
            p.record.path: p
            for p in gc.plan_worktrees(self.repo, base_ref="main", now=NOW, min_age_hours=24.0)
        }
        self.assertEqual(plans[wt_recent].action, "keep")
        self.assertIn("recent", plans[wt_recent].reason)
        self.assertEqual(plans[wt_dirty].action, "keep")
        self.assertIn("dirty", plans[wt_dirty].reason)
        self.assertEqual(plans[wt_unmerged].action, "keep")
        self.assertIn("unmerged (1 ahead of main)", plans[wt_unmerged].reason)
        self.assertEqual(plans[wt_locked].action, "keep")
        self.assertEqual(plans[wt_locked].reason, "locked")

    def test_untracked_build_dirs_allowed_by_default_and_blocked_in_strict_mode(self) -> None:
        wt = self.add_worktree("proteus-build", "feat/build")
        (wt / "build-review").mkdir()
        (wt / "build-review" / "artifact.bin").write_bytes(b"12345")
        set_tree_mtime(wt, NOW - 48 * HOUR)

        default_plans = gc.plan_worktrees(self.repo, base_ref="main", now=NOW, min_age_hours=24.0)
        self.assertEqual(default_plans[0].action, "remove")
        self.assertTrue(default_plans[0].needs_force)

        strict_plans = gc.plan_worktrees(
            self.repo,
            base_ref="main",
            now=NOW,
            min_age_hours=24.0,
            allow_untracked_build_dirs=False,
        )
        self.assertEqual(strict_plans[0].action, "keep")
        self.assertIn("dirty", strict_plans[0].reason)

        errors = gc.apply_plans(self.repo, default_plans, [])
        self.assertEqual(errors, [])
        self.assertFalse(wt.exists())

    def test_detached_and_prunable_worktrees(self) -> None:
        wt_detached = self.add_worktree("proteus-detached", detached=True)
        set_tree_mtime(wt_detached, NOW - 48 * HOUR)

        wt_gone = self.add_worktree("proteus-gone", "feat/gone")
        shutil.rmtree(wt_gone)

        plans = {
            p.record.path: p
            for p in gc.plan_worktrees(self.repo, base_ref="main", now=NOW, min_age_hours=24.0)
        }
        self.assertEqual(plans[wt_detached].action, "remove")
        self.assertFalse(plans[wt_detached].delete_branch)
        self.assertEqual(plans[wt_gone].action, "prune")

        errors = gc.apply_plans(self.repo, list(plans.values()), [])
        self.assertEqual(errors, [])
        self.assertEqual(len(gc.list_worktrees(self.repo)), 1)

    def test_path_prefix_and_current_working_directory_guard(self) -> None:
        other_dir = self.root / "other"
        other_dir.mkdir()
        wt_in = self.add_worktree("proteus-in", "feat/in")
        wt_out = other_dir / "proteus-out"
        self.git("worktree", "add", "-b", "feat/out", str(wt_out), "main")
        set_tree_mtime(wt_in, NOW - 48 * HOUR)
        set_tree_mtime(wt_out, NOW - 48 * HOUR)

        plans = {
            p.record.path: p
            for p in gc.plan_worktrees(
                self.repo,
                base_ref="main",
                now=NOW,
                min_age_hours=24.0,
                path_prefix=self.wt_dir,
            )
        }
        self.assertEqual(plans[wt_in].action, "remove")
        self.assertEqual(plans[wt_out].action, "keep")
        self.assertIn("outside --path-prefix", plans[wt_out].reason)

        cwd_plans = {
            p.record.path: p
            for p in gc.plan_worktrees(
                self.repo,
                base_ref="main",
                now=NOW,
                min_age_hours=24.0,
                current_cwd=wt_in,
            )
        }
        self.assertEqual(cwd_plans[wt_in].action, "keep")
        self.assertEqual(cwd_plans[wt_in].reason, "current working directory")

    def test_tmp_leftovers_and_cli_json(self) -> None:
        wt = self.add_worktree("proteus-registered", "feat/reg")
        set_tree_mtime(wt, NOW - 48 * HOUR)

        old_log = self.wt_dir / "proteus-old.log"
        old_log.write_text("old\n")
        set_tree_mtime(old_log, NOW - 48 * HOUR)

        fresh_log = self.wt_dir / "proteus-fresh.log"
        fresh_log.write_text("fresh\n")
        set_tree_mtime(fresh_log, NOW - 1 * HOUR)

        unrelated = self.wt_dir / "other-tool.log"
        unrelated.write_text("ignore\n")
        set_tree_mtime(unrelated, NOW - 48 * HOUR)

        leftovers = {
            item.path: item
            for item in gc.plan_tmp_leftovers(
                self.repo,
                tmp_dir=self.wt_dir,
                name_prefix="proteus-",
                now=NOW,
                min_age_hours=24.0,
            )
        }
        self.assertNotIn(wt, leftovers)
        self.assertNotIn(unrelated, leftovers)
        self.assertEqual(leftovers[old_log].action, "remove")
        self.assertEqual(leftovers[fresh_log].action, "keep")

        # Exercise main() CLI in dry-run JSON mode and then --apply.
        import io
        from contextlib import redirect_stdout

        buf = io.StringIO()
        with redirect_stdout(buf):
            rc = gc.main(
                [
                    "--repo",
                    str(self.repo),
                    "--min-age-hours",
                    "24",
                    "--clean-tmp",
                    "--tmp-dir",
                    str(self.wt_dir),
                    "--json",
                ],
                now=NOW,
            )
        self.assertEqual(rc, 0)
        payload = json.loads(buf.getvalue())
        self.assertFalse(payload["applied"])
        self.assertEqual(len(payload["worktrees"]), 1)
        self.assertEqual(payload["worktrees"][0]["action"], "remove")
        self.assertTrue(old_log.exists())

        buf = io.StringIO()
        with redirect_stdout(buf):
            rc = gc.main(
                [
                    "--repo",
                    str(self.repo),
                    "--min-age-hours",
                    "24",
                    "--clean-tmp",
                    "--tmp-dir",
                    str(self.wt_dir),
                    "--apply",
                ],
                now=NOW,
            )
        self.assertEqual(rc, 0)
        self.assertFalse(wt.exists())
        self.assertFalse(old_log.exists())
        self.assertTrue(fresh_log.exists())
        self.assertTrue(unrelated.exists())


if __name__ == "__main__":
    unittest.main()
