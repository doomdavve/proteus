#!/usr/bin/env python3
"""Verify/extract the optional AM0 SDK. No network or changes to normal dependencies."""
import argparse
import hashlib
import zipfile
from pathlib import Path

PIN = "abe851de9d65a10e06673bf33257154591a2ff63ad2bb298488a5941cc5f4057"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path, help="Official sunvox_lib-2.1.4d.zip")
    parser.add_argument("destination", type=Path, help="New extraction directory, e.g. build/sunvox-sdk")
    args = parser.parse_args()
    if hashlib.sha256(args.archive.read_bytes()).hexdigest() != PIN:
        raise SystemExit("SDK archive does not match the pinned SunVox 2.1.4d SHA-256")
    destination = args.destination.resolve()
    if destination.exists():
        raise SystemExit("Destination already exists; choose a new directory")
    with zipfile.ZipFile(args.archive) as archive:
        for member in archive.infolist():
            relative = Path(member.filename)
            if relative.is_absolute() or ".." in relative.parts or "\\" in member.filename:
                raise SystemExit("Unsafe archive path")
            if (member.external_attr >> 16) & 0o170000 == 0o120000:
                raise SystemExit("SDK archive contains a symbolic link")
        archive.extractall(destination)
    print(destination / "sunvox_lib/sunvox_lib")


if __name__ == "__main__":
    main()
