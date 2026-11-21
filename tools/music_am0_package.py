#!/usr/bin/env python3
"""Create an optional local AM0 native probe bundle; never publishes or deploys."""
import argparse
import hashlib
import platform
import shutil
import subprocess
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', type=Path, required=True)
    parser.add_argument('--binary', type=Path, default=Path('build/music_am0_native'))
    parser.add_argument('--output', type=Path, default=Path('build/music-am0-package'))
    args = parser.parse_args()
    architecture = platform.machine()
    if platform.system() != 'Darwin' or architecture not in ('arm64', 'x86_64'):
        parser.error('This local packaging check supports macOS only')
    library = args.sdk / f'macos/lib_{architecture}/sunvox.dylib'
    expected = {
        'arm64': 'd0b922a0c62b10b539074d805fed29864389048b56118fd8f1507c47060c62cd',
        'x86_64': 'b28df5c288cc9189ac2102020b31c1be6978bb2f1090c66e10b4f6c989bb2c74',
    }
    if hashlib.sha256(library.read_bytes()).hexdigest() != expected[architecture]:
        raise SystemExit('SDK library does not match the pinned SunVox 2.1.4d binary')
    if args.output.exists():
        raise SystemExit('Output exists; choose a new directory')
    args.output.mkdir(parents=True)
    shutil.copy2(args.binary, args.output / 'music_am0_native')
    shutil.copy2(library, args.output / 'sunvox.dylib')
    shutil.copytree(args.sdk / 'docs/license', args.output / 'sunvox-license')
    for name in ('sunvox.dylib', 'music_am0_native'):
        subprocess.run(['codesign', '--force', '--sign', '-', str(args.output / name)], check=True)
        subprocess.run(['codesign', '--verify', '--strict', str(args.output / name)], check=True)
    (args.output / 'README.txt').write_text(
        'AM0 engineering probe; not Wake Velocity or a production soundtrack.\n'
        'Powered by SunVox (modular synth & tracker)\n'
        'Copyright (c) 2008 - 2026, Alexander Zolotov <nightradio@gmail.com>, WarmPlace.ru\n'
        'See sunvox-license/ for the complete SDK and dependency notices.\n'
        'From any working directory, run using absolute package paths:\n'
        '/path/to/package/music_am0_native /path/to/package/sunvox.dylib output.wav [--device]\n'
        'Locally ad-hoc signed only: no notarization or distribution approval.\n')
    print(args.output.resolve())


if __name__ == '__main__':
    main()
