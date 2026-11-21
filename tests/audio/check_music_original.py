#!/usr/bin/env python3
"""Compare the audition's musical note events with the accepted original XM asset."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile


def original_events(path):
    data = path.read_bytes()
    assert data[:17] == b'Extended Module: ', 'Not an XM module'
    header_size = struct.unpack_from('<I', data, 60)[0]
    length, _, channels, count, _, _, speed, bpm = struct.unpack_from('<8H', data, 64)
    assert speed == 6 and bpm == 84 and channels == 8
    orders = data[80:80 + length]
    cursor = 60 + header_size
    patterns = []
    for _ in range(count):
        size, _, rows, packed = struct.unpack_from('<IBHH', data, cursor)
        start, end = cursor + size, cursor + size + packed
        cursor = end
        pattern = []
        at = start
        for _ in range(rows):
            row = []
            for _ in range(channels):
                values = [0] * 5
                if packed:
                    first = data[at]
                    at += 1
                    if first & 0x80:
                        for field in range(5):
                            if first & (1 << field):
                                values[field] = data[at]
                                at += 1
                    else:
                        values = [first, *data[at:at + 4]]
                        at += 4
                row.append(values)
            pattern.append(row)
        assert at == end
        patterns.append(pattern)
    events = {'melody': [], 'arpeggio': [], 'bass': []}
    source_row = 0
    for order in orders:
        for row in patterns[order]:
            for channel, values in enumerate(row):
                pitch = values[0]
                if not 1 <= pitch <= 96:
                    continue
                part = 'melody' if channel == 4 else 'arpeggio' if channel in (1, 2, 3) else 'bass' if channel == 0 else None
                if part:
                    events[part].append((source_row * 24, pitch + 11))
            source_row += 1
    assert source_row == 512, 'Expected original 32 bars'
    return events


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('audition', type=Path)
    parser.add_argument('package', type=Path)
    parser.add_argument('library', type=Path)
    parser.add_argument('original', type=Path)
    args = parser.parse_args()
    expected = original_events(args.original)
    original_hash = hashlib.sha256(args.original.read_bytes()).hexdigest()
    with tempfile.TemporaryDirectory(prefix='proteus-original-music-') as directory:
        subprocess.run([str(args.audition.resolve()), str(args.package.resolve()),
                        '--sunvox', str(args.library.resolve()), '--output', directory,
                        '--repeats', '1'], check=True, capture_output=True, text=True)
        score = json.loads((Path(directory) / 'score.json').read_text())
        report = json.loads((Path(directory) / 'report.json').read_text())
        assert score['tempo_milli_bpm'] == 84000 and score['phrase_ticks'] == 12288
        assert score['ticks_per_quarter'] == 96 and score['beats_per_bar'] == 4
        moods = {mood['id']: mood for mood in score['moods']}
        for mood in moods.values():
            melody = [(note['tick'], note['note']) for note in mood['notes'] if note['part'] == 'melody']
            assert melody == expected['melody'], 'Melody pitch/onset mismatch with original XM'
        for part in ('arpeggio', 'bass'):
            actual = [(note['tick'], note['note']) for note in moods['harbour']['notes'] if note['part'] == part]
            assert actual == expected[part], f'{part} mismatch with original XM'
        assert [tick for tick, _ in expected['arpeggio'][:3]] == [0, 24, 48]
        assert expected['melody'][0][0] == 96, 'Lead must enter one beat behind the rolled chord'
        assert [tick for tick, _ in expected['melody'][:4]] == [96, 240, 384, 528]
        assert all(0 < mood['peak'] < 1 for mood in report['moods'])
        assert abs(report['moods'][0]['program_rms'] - report['moods'][1]['program_rms']) < 1e-6
    assert hashlib.sha256(args.original.read_bytes()).hexdigest() == original_hash
    print(f"Original XM melody: {len(expected['melody'])} onsets/pitches matched in both moods; "
          f"{len(expected['arpeggio'])} arpeggio and {len(expected['bass'])} bass events matched in Harbour; "
          "one-beat lead lag preserved; source asset unchanged")


if __name__ == '__main__':
    main()
