#!/usr/bin/env python3
"""Build the AM0 audio-only spike against an existing Emscripten raylib build."""
import argparse
import hashlib
import shutil
import subprocess
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('--sdk', type=Path, required=True, help='SunVox directory containing js/lib')
parser.add_argument('--raylib', type=Path, required=True,
                    help='Emscripten raylib output containing include/ and libraylib.a')
parser.add_argument('--emcc', default='emcc')
parser.add_argument('--output', type=Path, default=Path('build/music-am0-web'))
args = parser.parse_args()
root = Path(__file__).resolve().parent.parent
args.output.mkdir(parents=True, exist_ok=True)
# Exact web files from official sunvox_lib-2.1.4d.zip, archive SHA-256:
# abe851de9d65a10e06673bf33257154591a2ff63ad2bb298488a5941cc5f4057
pinned = {
    'sunvox.js': 'f088ccca15c2310e583def8b22557181429289d9da68c08546dbb828241c964e',
    'sunvox.wasm': '3c27c364ff4045519fd8d57831ebf7bdc148628a3e2f60b0797ad920f9a785c1',
    'sunvox_lib_loader.js': '057ccc9d89c80d53432c661dab4441508176be6a85685995eac73b9bc70febbd',
}
for name, expected in pinned.items():
    source = args.sdk / 'js/lib' / name
    if hashlib.sha256(source.read_bytes()).hexdigest() != expected:
        raise SystemExit(f'{source}: does not match pinned SunVox 2.1.4d SDK')
    shutil.copy2(source, args.output / name)
shutil.copytree(args.sdk / 'docs/license', args.output / 'sunvox-license', dirs_exist_ok=True)
shutil.copy2(root / 'tools/music_am0_web.html', args.output / 'index.html')
shutil.copy2(root / 'tools/music_am0_web_capacity.html', args.output / 'capacity.html')
subprocess.run([args.emcc, str(root / 'tools/music_am0_web.c'),
                str(args.raylib / 'libraylib.a'), '-I' + str(args.raylib / 'include'),
                '-Os', '-sASYNCIFY', '-sALLOW_MEMORY_GROWTH=1', '-sENVIRONMENT=web',
                '-sUSE_GLFW=3', '-o', str(args.output / 'music_am0_web.js')], check=True)
