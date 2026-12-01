#!/usr/bin/env python3
"""Safely audit and clean up merged, clean, idle Git worktrees.

Defaults to a dry run: pass ``--apply`` to remove eligible worktrees, delete their
merged local branches (with ``git branch -d``), and prune stale metadata.
"""

from __future__ import annotations

import argparse
import dataclasses
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time


DEFAULT_MIN_AGE_HOURS = 24.0


@dataclasses.dataclass
class WorktreeRecord:
    path: Path
    head: str
    branch: str | None
    locked: bool = False
    prunable: bool = False
    is_main: bool = False


@dataclasses.dataclass
class WorktreePlan:
    record: WorktreeRecord
    action: str  # "remove", "prune", or "keep"
    reason: str
    size_bytes: int = 0
    age_hours: float | None = None
    newest_relpath: str | None = None
    needs_force: bool = False
    delete_branch: bool = False
    ahead_of_base: int = 0
    dirty_entries: list[str] = dataclasses.field(default_factory=list)
    ignored_build_dirs: list[str] = dataclasses.field(default_factory=list)


@dataclasses.dataclass
class TmpLeftover:
    path: Path
    action: str  # "remove" or "keep"
    reason: str
    size_bytes: int = 0
    age_hours: float = 0.0


def run_git(repo: Path, *args: str, cwd: Path | None = None) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["git", *args],
        cwd=str(cwd or repo),
        capture_output=True,
        text=True,
        check=False,
    )


def format_bytes(num_bytes: int) -> str:
    value = float(max(0, num_bytes))
    for unit in ("B", "K", "M", "G", "T"):
        if value < 1024.0 or unit == "T":
            if unit == "B":
                return f"{int(value)}B"
            return f"{value:.1f}{unit}" if value < 10.0 else f"{value:.0f}{unit}"
        value /= 1024.0
    return f"{num_bytes}B"


def format_age(age_hours: float | None) -> str:
    if age_hours is None:
        return "-"
    if age_hours < 1.0:
        return f"{max(0, int(round(age_hours * 60.0)))}m"
    if age_hours < 48.0:
        return f"{age_hours:.1f}h"
    return f"{age_hours / 24.0:.1f}d"


def resolve_repo_root(start: Path) -> Path:
    proc = run_git(start, "rev-parse", "--show-toplevel")
    if proc.returncode != 0:
        raise RuntimeError(proc.stderr.strip() or f"Not a git repository: {start}")
    return Path(proc.stdout.strip()).resolve()


def resolve_base_ref(repo: Path, requested: str | None) -> str:
    candidates = [requested] if requested else ["main", "origin/main"]
    for ref in candidates:
        if not ref:
            continue
        proc = run_git(repo, "rev-parse", "--verify", "--quiet", f"{ref}^{{commit}}")
        if proc.returncode == 0:
            return ref
    tried = ", ".join(c for c in candidates if c)
    raise RuntimeError(f"Could not resolve base ref ({tried})")


def parse_worktree_porcelain(output: str) -> list[WorktreeRecord]:
    records: list[WorktreeRecord] = []
    block: dict[str, str | bool] = {}

    def flush() -> None:
        if "worktree" not in block:
            return
        raw_branch = block.get("branch")
        branch: str | None = None
        if isinstance(raw_branch, str):
            branch = raw_branch.removeprefix("refs/heads/")
        records.append(
            WorktreeRecord(
                path=Path(str(block["worktree"])).resolve(),
                head=str(block.get("HEAD", "")),
                branch=branch,
                locked=bool(block.get("locked", False)),
                prunable=bool(block.get("prunable", False)),
                is_main=(len(records) == 0),
            )
        )

    for line in output.splitlines():
        if not line.strip():
            flush()
            block = {}
            continue
        key, _, value = line.partition(" ")
        block[key] = value if value else True
    flush()
    return records


def list_worktrees(repo: Path) -> list[WorktreeRecord]:
    proc = run_git(repo, "worktree", "list", "--porcelain")
    if proc.returncode != 0:
        raise RuntimeError(proc.stderr.strip() or "git worktree list failed")
    return parse_worktree_porcelain(proc.stdout)


def is_ignorable_build_entry(porcelain_line: str) -> bool:
    if not porcelain_line.startswith("?? "):
        return False
    entry = porcelain_line[3:].strip()
    if entry.startswith('"') and entry.endswith('"'):
        entry = entry[1:-1]
    if not entry.endswith("/"):
        return False
    name = entry[:-1]
    return "/" not in name and (name == "build" or name.startswith("build-"))


def scan_tree_usage_and_mtime(root: Path) -> tuple[int, float | None, str | None]:
    """Return (disk_bytes, newest_mtime, newest_relpath) under ``root``."""
    if not root.exists() and not root.is_symlink():
        return 0, None, None
    if root.is_symlink() or not root.is_dir():
        st = root.lstat()
        size = getattr(st, "st_blocks", 0) * 512 if hasattr(st, "st_blocks") else st.st_size
        return max(size, st.st_size if size == 0 else size), st.st_mtime, root.name

    total_bytes = 0
    newest_mtime: float | None = None
    newest_rel: str | None = None
    root_str = str(root)

    try:
        root_stat = root.lstat()
        newest_mtime = root_stat.st_mtime
        newest_rel = "."
    except OSError:
        pass

    for dirpath, dirnames, filenames in os.walk(root_str, followlinks=False):
        rel_dir = os.path.relpath(dirpath, root_str)
        # Skip the worktree .git pointer file/dir metadata while walking.
        if rel_dir == "." and ".git" in dirnames:
            dirnames.remove(".git")
        for filename in filenames:
            if rel_dir == "." and filename == ".git":
                continue
            full = os.path.join(dirpath, filename)
            try:
                st = os.lstat(full)
            except OSError:
                continue
            blocks = getattr(st, "st_blocks", 0)
            total_bytes += blocks * 512 if blocks > 0 else st.st_size
            if newest_mtime is None or st.st_mtime > newest_mtime:
                newest_mtime = st.st_mtime
                newest_rel = filename if rel_dir == "." else os.path.join(rel_dir, filename)
    return total_bytes, newest_mtime, newest_rel


def _path_is_within(path: Path, prefix: Path) -> bool:
    try:
        path.resolve().relative_to(prefix.resolve())
        return True
    except ValueError:
        return False


def plan_worktrees(
    repo: Path,
    *,
    base_ref: str,
    now: float,
    min_age_hours: float = DEFAULT_MIN_AGE_HOURS,
    allow_untracked_build_dirs: bool = True,
    delete_branches: bool = True,
    path_prefix: Path | None = None,
    current_cwd: Path | None = None,
) -> list[WorktreePlan]:
    records = list_worktrees(repo)
    resolved_cwd = (current_cwd or Path.cwd()).resolve()
    plans: list[WorktreePlan] = []

    for rec in records:
        if rec.is_main:
            continue

        if path_prefix is not None and not _path_is_within(rec.path, path_prefix):
            plans.append(
                WorktreePlan(
                    record=rec,
                    action="keep",
                    reason=f"outside --path-prefix ({path_prefix})",
                )
            )
            continue

        if rec.locked:
            plans.append(WorktreePlan(record=rec, action="keep", reason="locked"))
            continue

        if rec.prunable or not rec.path.exists():
            plans.append(
                WorktreePlan(
                    record=rec,
                    action="prune",
                    reason="missing on disk (prunable)",
                )
            )
            continue

        if _path_is_within(resolved_cwd, rec.path):
            plans.append(
                WorktreePlan(
                    record=rec,
                    action="keep",
                    reason="current working directory",
                )
            )
            continue

        size_bytes, newest_mtime, newest_rel = scan_tree_usage_and_mtime(rec.path)
        age_hours = None if newest_mtime is None else max(0.0, (now - newest_mtime) / 3600.0)

        # Merge check against base_ref.
        anc = run_git(repo, "merge-base", "--is-ancestor", rec.head, base_ref)
        is_merged = anc.returncode == 0
        ahead = 0
        if not is_merged:
            rev = run_git(repo, "rev-list", "--left-right", "--count", f"{base_ref}...{rec.head}")
            if rev.returncode == 0:
                parts = rev.stdout.strip().split()
                if len(parts) == 2 and parts[1].isdigit():
                    ahead = int(parts[1])

        # Cleanliness check.
        status = run_git(repo, "status", "--porcelain", "--untracked-files=normal", cwd=rec.path)
        dirty_entries: list[str] = []
        ignored_builds: list[str] = []
        if status.returncode != 0:
            dirty_entries.append(f"git status failed: {status.stderr.strip()}")
        else:
            for line in status.stdout.splitlines():
                if not line.strip():
                    continue
                if allow_untracked_build_dirs and is_ignorable_build_entry(line):
                    ignored_builds.append(line[3:].strip())
                else:
                    dirty_entries.append(line)

        reasons: list[str] = []
        if not is_merged:
            reasons.append(f"unmerged ({ahead} ahead of {base_ref})")
        if dirty_entries:
            reasons.append(f"dirty ({len(dirty_entries)} changes)")
        if age_hours is not None and age_hours < min_age_hours:
            reasons.append(f"recent ({format_age(age_hours)} < {format_age(min_age_hours)})")

        if reasons:
            plans.append(
                WorktreePlan(
                    record=rec,
                    action="keep",
                    reason="; ".join(reasons),
                    size_bytes=size_bytes,
                    age_hours=age_hours,
                    newest_relpath=newest_rel,
                    ahead_of_base=ahead,
                    dirty_entries=dirty_entries,
                    ignored_build_dirs=ignored_builds,
                )
            )
            continue

        note = f"merged into {base_ref}"
        if ignored_builds:
            note += f"; untracked build dirs ({len(ignored_builds)})"
        plans.append(
            WorktreePlan(
                record=rec,
                action="remove",
                reason=note,
                size_bytes=size_bytes,
                age_hours=age_hours,
                newest_relpath=newest_rel,
                needs_force=bool(ignored_builds),
                delete_branch=(delete_branches and rec.branch is not None),
                ignored_build_dirs=ignored_builds,
            )
        )

    return plans


def plan_tmp_leftovers(
    repo: Path,
    *,
    tmp_dir: Path,
    name_prefix: str,
    now: float,
    min_age_hours: float = DEFAULT_MIN_AGE_HOURS,
) -> list[TmpLeftover]:
    registered = {rec.path.resolve() for rec in list_worktrees(repo)}
    resolved_tmp = tmp_dir.resolve()
    if not resolved_tmp.is_dir():
        return []

    leftovers: list[TmpLeftover] = []
    for entry in sorted(resolved_tmp.iterdir(), key=lambda p: p.name):
        if not entry.name.startswith(name_prefix):
            continue
        resolved = entry.resolve()
        if resolved in registered:
            continue
        size_bytes, newest_mtime, _ = scan_tree_usage_and_mtime(entry)
        if newest_mtime is None:
            try:
                newest_mtime = entry.lstat().st_mtime
            except OSError:
                continue
        age_hours = max(0.0, (now - newest_mtime) / 3600.0)
        if age_hours < min_age_hours:
            leftovers.append(
                TmpLeftover(
                    path=entry,
                    action="keep",
                    reason=f"recent ({format_age(age_hours)} < {format_age(min_age_hours)})",
                    size_bytes=size_bytes,
                    age_hours=age_hours,
                )
            )
        else:
            leftovers.append(
                TmpLeftover(
                    path=entry,
                    action="remove",
                    reason="unregistered tmp leftover",
                    size_bytes=size_bytes,
                    age_hours=age_hours,
                )
            )
    return leftovers


def apply_plans(
    repo: Path,
    plans: list[WorktreePlan],
    leftovers: list[TmpLeftover],
    *,
    prune_missing: bool = True,
) -> list[str]:
    errors: list[str] = []

    for plan in plans:
        if plan.action != "remove":
            continue
        args = ["worktree", "remove"]
        if plan.needs_force:
            args.append("--force")
        args.append(str(plan.record.path))
        proc = run_git(repo, *args)
        if proc.returncode != 0:
            errors.append(f"worktree remove {plan.record.path}: {proc.stderr.strip()}")
            continue
        if plan.delete_branch and plan.record.branch:
            bproc = run_git(repo, "branch", "-d", plan.record.branch)
            if bproc.returncode != 0:
                errors.append(f"branch -d {plan.record.branch}: {bproc.stderr.strip()}")

    if prune_missing and any(p.action == "prune" for p in plans):
        pproc = run_git(repo, "worktree", "prune")
        if pproc.returncode != 0:
            errors.append(f"worktree prune: {pproc.stderr.strip()}")

    for item in leftovers:
        if item.action != "remove":
            continue
        try:
            if item.path.is_dir() and not item.path.is_symlink():
                shutil.rmtree(item.path)
            else:
                item.path.unlink()
        except OSError as exc:
            errors.append(f"remove {item.path}: {exc}")

    return errors


def render_report(
    plans: list[WorktreePlan],
    leftovers: list[TmpLeftover],
    *,
    applied: bool,
    errors: list[str],
) -> str:
    lines: list[str] = []
    reclaim_bytes = sum(p.size_bytes for p in plans if p.action == "remove") + sum(
        item.size_bytes for item in leftovers if item.action == "remove"
    )

    sections = [
        ("REMOVE", [p for p in plans if p.action == "remove"]),
        ("PRUNE", [p for p in plans if p.action == "prune"]),
        ("KEEP", [p for p in plans if p.action == "keep"]),
    ]
    for title, group in sections:
        if not group:
            continue
        lines.append(f"{title} ({len(group)}):")
        for plan in group:
            branch = plan.record.branch or "(detached)"
            extra = " [delete branch]" if plan.delete_branch else ""
            lines.append(
                f"  {plan.record.path}  [{branch}]  "
                f"{format_bytes(plan.size_bytes):>6}  age={format_age(plan.age_hours):>5}  "
                f"{plan.reason}{extra}"
            )

    if leftovers:
        rem = [i for i in leftovers if i.action == "remove"]
        kept = [i for i in leftovers if i.action == "keep"]
        if rem:
            lines.append(f"TMP REMOVE ({len(rem)}):")
            for item in rem:
                lines.append(
                    f"  {item.path}  {format_bytes(item.size_bytes):>6}  "
                    f"age={format_age(item.age_hours):>5}  {item.reason}"
                )
        if kept:
            lines.append(f"TMP KEEP ({len(kept)}):")
            for item in kept:
                lines.append(
                    f"  {item.path}  {format_bytes(item.size_bytes):>6}  "
                    f"age={format_age(item.age_hours):>5}  {item.reason}"
                )

    if not plans and not leftovers:
        lines.append("No secondary worktrees found.")

    verb = "Reclaimed" if applied else "Reclaimable"
    lines.append(f"{verb}: {format_bytes(reclaim_bytes)}")
    if not applied and (
        any(p.action in ("remove", "prune") for p in plans)
        or any(i.action == "remove" for i in leftovers)
    ):
        lines.append("Dry run only; pass --apply to execute.")

    for err in errors:
        lines.append(f"ERROR: {err}")
    return "\n".join(lines)


def build_json_payload(
    plans: list[WorktreePlan],
    leftovers: list[TmpLeftover],
    *,
    applied: bool,
    errors: list[str],
) -> dict[str, object]:
    return {
        "applied": applied,
        "worktrees": [
            {
                "path": str(p.record.path),
                "branch": p.record.branch,
                "head": p.record.head,
                "action": p.action,
                "reason": p.reason,
                "size_bytes": p.size_bytes,
                "age_hours": p.age_hours,
                "needs_force": p.needs_force,
                "delete_branch": p.delete_branch,
            }
            for p in plans
        ],
        "tmp_leftovers": [
            {
                "path": str(item.path),
                "action": item.action,
                "reason": item.reason,
                "size_bytes": item.size_bytes,
                "age_hours": item.age_hours,
            }
            for item in leftovers
        ],
        "errors": errors,
    }


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Audit and clean up merged, clean, idle Git worktrees (dry-run by default)."
    )
    parser.add_argument(
        "--repo",
        type=Path,
        default=Path.cwd(),
        help="Path inside the Git repository (default: current working directory).",
    )
    parser.add_argument(
        "--base",
        default=None,
        help="Base ref to check ancestry against (default: main, falling back to origin/main).",
    )
    parser.add_argument(
        "--min-age-hours",
        type=float,
        default=DEFAULT_MIN_AGE_HOURS,
        help=f"Minimum idle age in hours before removal (default: {DEFAULT_MIN_AGE_HOURS}).",
    )
    parser.add_argument(
        "--path-prefix",
        type=Path,
        default=None,
        help="Only consider worktrees under this directory (e.g. /tmp).",
    )
    parser.add_argument(
        "--strict-clean",
        action="store_true",
        help="Treat untracked build/ and build-*/ directories as dirty.",
    )
    parser.add_argument(
        "--keep-branches",
        action="store_true",
        help="Do not delete merged local branches after removing their worktrees.",
    )
    parser.add_argument(
        "--clean-tmp",
        action="store_true",
        help="Also scan --tmp-dir for unregistered <prefix>* leftovers older than --min-age-hours.",
    )
    default_tmp = Path("/tmp") if Path("/tmp").is_dir() else Path(tempfile.gettempdir())
    parser.add_argument(
        "--tmp-dir",
        type=Path,
        default=default_tmp,
        help=f"Directory to scan with --clean-tmp (default: {default_tmp}).",
    )
    parser.add_argument(
        "--tmp-prefix",
        default=None,
        help="Filename prefix for --clean-tmp (default: '<repo-name>-').",
    )
    parser.add_argument(
        "--apply",
        action="store_true",
        help="Execute removals instead of printing a dry-run report.",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        dest="json_output",
        help="Emit machine-readable JSON.",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None, *, now: float | None = None) -> int:
    args = parse_args(argv)
    clock_now = time.time() if now is None else now
    try:
        repo = resolve_repo_root(args.repo)
        base_ref = resolve_base_ref(repo, args.base)
    except RuntimeError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2

    plans = plan_worktrees(
        repo,
        base_ref=base_ref,
        now=clock_now,
        min_age_hours=args.min_age_hours,
        allow_untracked_build_dirs=not args.strict_clean,
        delete_branches=not args.keep_branches,
        path_prefix=args.path_prefix,
    )

    leftovers: list[TmpLeftover] = []
    if args.clean_tmp:
        primary = next((r.path for r in list_worktrees(repo) if r.is_main), repo)
        prefix = args.tmp_prefix if args.tmp_prefix is not None else f"{primary.name}-"
        leftovers = plan_tmp_leftovers(
            repo,
            tmp_dir=args.tmp_dir,
            name_prefix=prefix,
            now=clock_now,
            min_age_hours=args.min_age_hours,
        )

    errors: list[str] = []
    if args.apply:
        errors = apply_plans(
            repo,
            plans,
            leftovers,
            prune_missing=(args.path_prefix is None),
        )

    if args.json_output:
        print(json.dumps(build_json_payload(plans, leftovers, applied=args.apply, errors=errors), indent=2))
    else:
        print(render_report(plans, leftovers, applied=args.apply, errors=errors))

    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
