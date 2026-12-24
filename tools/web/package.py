#!/usr/bin/env python3
"""Package a browser build of wake_velocity as a versioned site ZIP."""

import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import zipfile

SCRIPTS = ("downloads.js", "shell.js", "rooms.js")
FILES = (*SCRIPTS, "sound_worklet.js", "sunvox.js", "sunvox.wasm", "wake_velocity.js",
         "wake_velocity.wasm", "wake_velocity.data", "licenses.txt")


def git(*args):
    root = Path(__file__).resolve().parents[2]
    return subprocess.check_output(("git", "-C", str(root), *args), text=True).strip()


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"index.html should have one {old}")
    return text.replace(old, new)


def site(build, servers, identity):
    """The site's files by path. All but the page itself are in a directory named after their
    contents, so that a browser never mixes two versions and may keep them for good."""
    files = {name: (build / name).read_bytes() for name in FILES}
    downloads = re.findall(r'^  "([^"]+)": (\d+),$', files["downloads.js"].decode(), re.M)
    if not downloads:
        raise ValueError("downloads.js lists no files")
    for name, size in downloads:
        files[f"assets/{name}"] = (build / "assets" / name).read_bytes()
        if len(files[f"assets/{name}"]) != int(size):
            raise ValueError(f"assets/{name} is not {size} bytes; configure the build again")
    digest = hashlib.sha256()
    for name in sorted(files):
        digest.update(f"{name}\0{len(files[name])}\0".encode() + files[name])
    directory = digest.hexdigest()[:12]
    page = (build / "index.html").read_text()
    if re.findall(r'<script src="([^"]+)"', page) != list(SCRIPTS):
        raise ValueError("index.html loads other scripts than the package holds")
    page = replace_once(page, '<meta charset="utf-8">\n',
                        f'<meta charset="utf-8">\n<base href="{directory}/">\n')
    result = {f"{directory}/{name}": data for name, data in files.items()}
    if servers:
        page = replace_once(page, '<meta name="servers" content="servers.json">',
                            f'<meta name="servers" content="{servers}">')
    else:
        result["servers.json"] = (build / "servers.json").read_bytes()
    result["index.html"] = page.encode()
    result["build.txt"] = identity.encode()
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=Path("build-web"))
    parser.add_argument("--output-dir", type=Path, default=Path("build-web/package"))
    parser.add_argument("--version", default="dev", help="Release tag or development build identity")
    parser.add_argument("--servers", default="", help="https URL of the public server list "
                        "(default: servers.json beside the page)")
    args = parser.parse_args()
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._+-]*", args.version):
        parser.error("version must be a filename-safe tag or build identity")
    if args.servers and not re.fullmatch(r"https://[A-Za-z0-9./_-]+", args.servers):
        parser.error("--servers must be a plain https URL")
    identity = (f"Version: {args.version}\nCommit: {git('rev-parse', 'HEAD')}\n"
                f"Uncommitted changes: {bool(git('status', '--porcelain'))}\n")
    try:
        files = site(args.build_dir, args.servers, identity)
    except (OSError, ValueError) as error:
        raise SystemExit(f"Refusing to package: {error}")
    name = f"wake_velocity-{args.version}-web"
    args.output_dir.mkdir(parents=True, exist_ok=True)
    archive = args.output_dir / f"{name}.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as package:
        for path in sorted(files):
            # Fixed times and modes: the same files give the same archive.
            entry = zipfile.ZipInfo(f"{name}/{path}", (1980, 1, 1, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            package.writestr(entry, files[path])
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    archive.with_suffix(".zip.sha256").write_text(f"{digest}  {archive.name}\n")
    print(archive)


if __name__ == "__main__":
    main()
