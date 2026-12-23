#!/usr/bin/env python3
"""Check the rendered lead's articulation against the original A little boat module."""
import argparse
import json
import math
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile


def chunks(path):
    raw = path.read_bytes()
    at = 12
    result = {}
    while at + 8 <= len(raw):
        size = struct.unpack_from('<I', raw, at + 4)[0]
        result[raw[at:at + 4]] = raw[at + 8:at + 8 + size]
        at += 8 + size + (size % 2)
    return result


def window(path, start, duration=.02):
    raw = chunks(path)[b'data']
    return [left for left, right in struct.iter_unpack('<ff', raw[int(start * 48000) * 8:int((start + duration) * 48000) * 8])]


def rms(values):
    return math.sqrt(sum(x*x for x in values) / len(values))


# The module's melody channel on its own, rendered by jar_xm before RE4.3a removed the module: the
# first note's level at TIMES relative to the first of them, and zero crossings a second.
TIMES = (.76, .8, .9, 1.0, 1.1, 1.2, 1.3, 1.5, 1.7)
ENVELOPE = (1, .9658, .6810, .4640, .3156, .2147, .1461, .0667, .0310)
PITCHES = ((.85, 660), (1.95, 786.7), (3.1, 880), (4.1, 780))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ('audition', 'package', 'library'):
        p.add_argument(key, type=Path)
    args = p.parse_args()
    with tempfile.TemporaryDirectory(prefix='proteus-articulation-') as directory:
        root = Path(directory)
        package = root / 'package'
        shutil.copytree(args.package, package)
        entry = package / 'main.lua'
        text = entry.read_text()
        for part in ('arpeggio', 'bass'):
            old = f'part = "{part}", gain = 1'
            assert old in text
            text = text.replace(old, f'part = "{part}", gain = 0')
        entry.write_text(text)
        subprocess.run([str(args.audition.resolve()), str(package), '--sunvox', str(args.library.resolve()),
                        '--output', str(root / 'render')], check=True, capture_output=True, text=True)
        rebuilt = root / 'render/harbour.wav'
        new = [rms(window(rebuilt, t)) for t in TIMES]
        errors = [abs(a - b/new[0]) for a, b in zip(ENVELOPE, new)]
        assert max(errors) < .06, (new, errors)
        for t, expected in PITCHES:
            samples = window(rebuilt, t, .15)
            pitch = sum(a <= 0 < b for a, b in zip(samples, samples[1:])) / .15
            assert abs(pitch - expected) < 10, (t, pitch, expected)
        assert new[-1] > new[0]*.01, 'Lead was prematurely cut into silence'
        print(f'Lead envelope max normalized error={max(errors):.4f}; four note pitches matched')


if __name__ == '__main__':
    main()
