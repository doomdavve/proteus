#!/usr/bin/env python3
"""Check generated instrument PCM and rendered lead articulation against the original XM."""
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


def xm_samples(path):
    raw = path.read_bytes()
    at = 60 + struct.unpack_from('<I', raw, 60)[0]
    for _ in range(struct.unpack_from('<H', raw, 70)[0]):
        size, _, _, packed = struct.unpack_from('<IBHH', raw, at)
        at += size + packed
    samples = []
    for _ in range(3):
        header = at + struct.unpack_from('<I', raw, at)[0]
        size = struct.unpack_from('<I', raw, header)[0]
        data = raw[header + 40:header + 40 + size]
        value = 0
        decoded = []
        for delta, in struct.iter_unpack('<h', data):
            value = (value + delta + 32768) % 65536 - 32768
            decoded.append(value)
        samples.append(decoded)
        at = header + 40 + size
    return samples


def window(path, start, duration=.02):
    raw = chunks(path)[b'data']
    return [left for left, right in struct.iter_unpack('<ff', raw[int(start * 48000) * 8:int((start + duration) * 48000) * 8])]


def rms(values):
    return math.sqrt(sum(x*x for x in values) / len(values))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ('reference', 'audition', 'package', 'library', 'original'):
        p.add_argument(key, type=Path)
    args = p.parse_args()
    with tempfile.TemporaryDirectory(prefix='proteus-articulation-') as directory:
        root = Path(directory)
        subprocess.run([str(args.reference.resolve()), str(args.original.resolve()), str(root)], check=True)
        for name, original in zip(('keys', 'hum', 'bass'), xm_samples(args.original)):
            regenerated = [x[0] for x in struct.iter_unpack('<h', chunks(root / f'{name}.wav')[b'data'])]
            assert len(regenerated) == len(original) == 66150
            assert max(abs(a-b) for a,b in zip(original, regenerated)) <= 1, name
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
        original = root / 'original-melody.wav'
        rebuilt = root / 'render/harbour.wav'
        times = (.76, .8, .9, 1.0, 1.1, 1.2, 1.3, 1.5, 1.7)
        ref = [rms(window(original, t)) for t in times]
        new = [rms(window(rebuilt, t)) for t in times]
        errors = [abs(a/ref[0] - b/new[0]) for a,b in zip(ref,new)]
        assert max(errors) < .06, (ref, new, errors)
        for t in (.85, 1.95, 3.1, 4.1):
            pitches=[]
            for file in (original, rebuilt):
                samples=window(file,t,.15)
                pitches.append(sum(a<=0<b for a,b in zip(samples,samples[1:]))/.15)
            assert abs(pitches[0]-pitches[1])<10, pitches
        assert new[-1] > new[0]*.01, 'Lead was prematurely cut into silence'
        print(f'Original PCM recipes match within 1 LSB; lead envelope max normalized error={max(errors):.4f}; four note pitches matched')


if __name__ == '__main__':
    main()
