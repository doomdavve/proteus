#!/usr/bin/env python3
"""Compare the audition's musical note events with the accepted original melody."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


# The accepted module's notes as MIDI pitches on the package's 96 ticks per beat, read from
# assets/music/a-little-boat.xm before RE4.3a removed it. A cell is two bars on one chord; the
# eight chords play twice in the 32 bars.
CELL = 768
CHORDS = ((64, 67, 69), (62, 67, 71), (64, 69, 72), (64, 67, 69),
          (64, 67, 72), (65, 69, 74), (65, 69, 72), (62, 67, 71))
BASS = (48, 55, 53, 48, 57, 53, 50, 55)  # And a fifth above, one bar later.
# Per cell, on ticks 96, 240, 384 and 528; None is a rest.
MELODY = ((76, 79, 81, 79), (74, 76, 79, None), (76, 77, 81, 77), (79, 76, 74, None),
          (79, 81, 84, 81), (77, 76, 72, None), (77, 76, 74, 72), (74, 79, 74, None),
          (76, 81, 79, 79), (74, 79, 76, None), (76, 81, 77, 77), (79, 74, 76, None),
          (79, 84, 81, 81), (77, 72, 76, None), (77, 74, 76, 72), (74, 74, 79, None))


def original_events():
    cells = range(16)
    return {
        'melody': [(cell * CELL + 96 + i * 144, pitch) for cell in cells
                   for i, pitch in enumerate(MELODY[cell]) if pitch],
        'arpeggio': [(cell * CELL + beat * 192 + i * 24, pitch) for cell in cells
                     for beat in range(4) for i, pitch in enumerate(CHORDS[cell % 8])],
        'bass': [(cell * CELL + half * 384, BASS[cell % 8] + half * 7) for cell in cells
                 for half in range(2)],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('audition', type=Path)
    parser.add_argument('package', type=Path)
    parser.add_argument('library', type=Path)
    args = parser.parse_args()
    expected = original_events()
    assert [len(expected[part]) for part in ('melody', 'arpeggio', 'bass')] == [56, 192, 32]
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
            assert melody == expected['melody'], 'Melody pitch/onset mismatch with the original'
        for part in ('arpeggio', 'bass'):
            actual = [(note['tick'], note['note']) for note in moods['harbour']['notes'] if note['part'] == part]
            assert actual == expected[part], f'{part} mismatch with the original'
        assert [tick for tick, _ in expected['arpeggio'][:3]] == [0, 24, 48]
        assert expected['melody'][0][0] == 96, 'Lead must enter one beat behind the rolled chord'
        assert [tick for tick, _ in expected['melody'][:4]] == [96, 240, 384, 528]
        assert all(0 < mood['peak'] < 1 for mood in report['moods'])
        assert abs(report['moods'][0]['program_rms'] - report['moods'][1]['program_rms']) < 1e-6
    print(f"Original melody: {len(expected['melody'])} onsets/pitches matched in both moods; "
          f"{len(expected['arpeggio'])} arpeggio and {len(expected['bass'])} bass events matched in Harbour; "
          "one-beat lead lag preserved")


if __name__ == '__main__':
    main()
