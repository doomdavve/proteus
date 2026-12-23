"""River and stress benchmark report contract for boat_water_review --benchmark.

--options checks argument and output-path rejection without a graphics context. The GPU run
checks row counts, warmup exclusion, recomputed percentiles, finite values, route completion and
final-state parity with the existing --check controller. The stress scenario is display-free
through --stress-state and must report the same fleet state and saturated wake counts in its
benchmark run. Timing thresholds are deliberately not asserted.
"""
import concurrent.futures
import csv
import json
import math
import pathlib
import subprocess
import sys
import tempfile

exe = sys.argv[1]
options_only = '--options' in sys.argv[2:]
WARMUP = 120
STRESS_WARMUP = 120
STRESS_FRAMES = 1020
STATS = ('simulation_ms', 'render_submit_ms', 'present_ms', 'frame_ms', 'frame_interval_ms',
         'app_submissions', 'app_instances', 'scene_triangles', 'wake_stamp_pieces',
         'wake_stamp_outside', 'water_history_substeps')


def run(*args):
    return subprocess.run([exe, *map(str, args)], capture_output=True, text=True)


def final_state(stdout):
    lines = [line for line in stdout.splitlines() if line.startswith('final_state ')]
    assert len(lines) == 1, stdout
    return lines[0][len('final_state '):]


def stress_state(stdout):
    lines = [line for line in stdout.splitlines() if line.startswith('stress_state ')]
    assert len(lines) == 1, stdout
    return lines[0][len('stress_state '):]


def percentiles(report, rows, name, start):
    values = sorted(float(row[name]) for row in rows[start:] if row[name])
    stats = report[name]
    if not values:
        assert stats is None, name
        return
    n = len(values)
    assert stats['samples'] == n, name
    for key, index in (('p50', (n - 1) * 50 // 100), ('p95', (n - 1) * 95 // 100),
                       ('p99', (n - 1) * 99 // 100), ('max', n - 1)):
        assert stats[key] == values[index], (name, key)
    assert abs(stats['mean'] - sum(values) / n) <= 1e-4 * max(1, values[-1]), name


with tempfile.TemporaryDirectory() as directory:
    root = pathlib.Path(directory)
    rejected = [
        ['--aa', 'off'],
        ['--benchmark', root / 'x'],
        ['--benchmark', root / 'x', '--aa', '2x2'],
        ['--benchmark', root / 'x', '--aa', 'off', '--check'],
        ['--benchmark', root / 'x', '--aa', 'off', '--check-gpu'],
        ['--benchmark', root / 'x', '--aa', 'off', '--check-gpu-lifecycle'],
        ['--benchmark', root / 'x', '--aa', 'off', '--output', root / 'out'],
        ['--benchmark', root / 'x', '--aa', 'off', '--sequence'],
        ['--benchmark', root / 'x', '--aa', 'off', '--renderer', 'cpu'],
        ['--benchmark', root / 'x', '--aa', 'off', '--scenario', 'none'],
        ['--scenario', 'outer'],
        ['--check', '--scenario', 'stress'],
        ['--check', '--scenario', 'outer', '--aa', 'off'],
        ['--benchmark', '', '--aa', 'off'],
        ['--benchmark', f'{root}/', '--aa', 'off'],
        ['--benchmark', 'x' * 4001, '--aa', 'off'],
        ['--aa', 'off', '--benchmark'],
        ['--visible', '--pacing', 'vsync'],
        ['--benchmark', root / 'x', '--aa', 'off', '--pacing', 'vsync'],
        ['--benchmark', root / 'x', '--aa', 'off', '--visible', '--pacing', 'fast'],
        ['--stress-state', '--waves'],
        ['--stress-state', '--benchmark', root / 'x'],
    ]
    for args in rejected:
        result = run(*args)
        assert result.returncode != 0, args
    # Unusable prefixes fail before a window opens and leave no partial report.
    assert run('--benchmark', root / 'missing' / 'r', '--aa', 'off').returncode != 0
    (root / 'blocked.json').mkdir()
    assert run('--benchmark', root / 'blocked', '--aa', 'off').returncode != 0
    assert not (root / 'blocked.csv').exists()
    # The stress fixture runs without a window or graphics context.
    state_result = run('--stress-state')
    assert state_result.returncode == 0, state_result.stderr
    expected_stress = stress_state(state_result.stdout)
    assert 'hash=' in expected_stress and 'wake_live=128' in expected_stress
    assert 'traffic_live=128' in expected_stress
    if options_only:
        print('river benchmark option and output-path rejection pass')
        sys.exit(0)

    check = run('--check', '--waves')
    assert check.returncode == 0, check.stderr
    expected_state = final_state(check.stdout)
    prefix = root / 'waves-off'
    stress = root / 'stress-off'
    # No timing is asserted, so the two runs may share the GPU.
    with concurrent.futures.ThreadPoolExecutor() as pool:
        bench = ('--renderer', 'sdl', '--aa', 'off', '--waves', '--benchmark')
        river_run = pool.submit(run, *bench, prefix)
        stress_run = pool.submit(run, *bench, stress, '--scenario', 'stress')
        result, stress_result = river_run.result(), stress_run.result()
    assert result.returncode == 0, result.stderr
    assert stress_result.returncode == 0, stress_result.stderr
    report = json.loads(prefix.with_suffix('.json').read_text())
    with prefix.with_suffix('.csv').open() as stream:
        rows = list(csv.DictReader(stream))

    assert report['schema_revision'] == 8 and report['mode'] == 'benchmark'
    assert report['scenario'] == 'river-review' and report['route'] == 'river-review'
    assert report['renderer'] == 'sdl' and report['aa'] == 'off'
    assert report['preset'] == 'waves' and report['window'] == 'hidden'
    assert report['pacing'] == 'unpaced'
    assert report['internal_resolution'] == [320, 200]
    assert report['build'] and report['platform']
    assert report['sdl_driver'] and report['sdl_driver'] in report['gl_renderer']
    assert report['tick_hz'] == 120 and report['ticks_per_frame'] == 2
    assert report['run_completed'] is True and report['route_completed'] is True
    assert report['destination'] == 5
    assert report['final_state'] == expected_state == final_state(result.stdout)
    # The SDL renderer has no GPU timer.
    assert report['gpu_timer'] is None and report['gpu_ms'] is None

    frames = report['frames']
    assert len(rows) == frames and report['warmup_frames'] == WARMUP
    assert report['measured_frames'] == frames - WARMUP > 0
    previous_end = 0
    for i, row in enumerate(rows):
        assert int(row['frame']) == i and int(row['warmup']) == (i < WARMUP)
        first, end, ticks = int(row['first_tick']), int(row['end_tick']), int(row['ticks'])
        assert first == previous_end and end - first == ticks
        # Frame 0 draws the initial pose; the last frame may end on an odd arrival tick.
        assert ticks == (0 if i == 0 else 2) or (i == frames - 1 and ticks == 1)
        previous_end = end
        for key in ('x', 'z', 'heading', 'simulation_ms', 'render_submit_ms', 'present_ms',
                    'frame_ms'):
            assert math.isfinite(float(row[key])), (i, key)
        for key in ('simulation_ms', 'render_submit_ms', 'present_ms', 'frame_ms'):
            assert float(row[key]) >= 0, (i, key)
        parts = sum(float(row[key]) for key in ('simulation_ms', 'render_submit_ms',
                                                 'present_ms'))
        assert abs(parts - float(row['frame_ms'])) < 1e-3 + 1e-5 * parts, i
        assert (row['frame_interval_ms'] == '') == (i == 0)
        if row['frame_interval_ms']:
            value = float(row['frame_interval_ms'])
            assert math.isfinite(value) and value >= 0, i
        assert row['gpu_ms'] == '', i
        for key in ('app_submissions', 'app_instances', 'scene_triangles'):
            assert int(row[key]) > 0, (i, key)
        assert int(row['wake_stamp_pieces']) == 0, i
    assert previous_end == report['total_ticks'] == int(expected_state.split()[0][5:])
    assert report['warmup_end_tick'] == int(rows[WARMUP - 1]['end_tick'])

    for name in STATS:
        percentiles(report, rows, name, WARMUP)
    assert report['simulation_ms']['samples'] == len(rows[WARMUP:])

    # Stress: four fleet emitters and a saturated traffic pool. Display-free state and the
    # benchmark's final state must match exactly.
    stress_report = json.loads(stress.with_suffix('.json').read_text())
    with stress.with_suffix('.csv').open() as stream:
        stress_rows = list(csv.DictReader(stream))
    assert stress_report['schema_revision'] == 8
    assert stress_report['scenario'] == 'stress-basin' and stress_report['route'] == 'stress-basin'
    assert stress_report['run_completed'] is True and stress_report['route_completed'] is False
    assert stress_report['final_state'] == expected_stress == final_state(stress_result.stdout)
    assert stress_report['frames'] == STRESS_FRAMES == len(stress_rows)
    assert stress_report['warmup_frames'] == STRESS_WARMUP
    assert stress_report['measured_frames'] == STRESS_FRAMES - STRESS_WARMUP
    for i, row in enumerate(stress_rows):
        for key in ('simulation_ms', 'render_submit_ms', 'present_ms', 'frame_ms'):
            assert math.isfinite(float(row[key])) and float(row[key]) >= 0, (i, key)
        assert int(row['wake_stamp_pieces']) > 0, i
    for name in STATS:
        percentiles(stress_report, stress_rows, name, STRESS_WARMUP)
    # Each two-tick frame is one 60 Hz history substep after the first frame's reset and
    # 60-substep pre-roll; the stress fixture never jumps, rewinds or teleports.
    assert int(stress_rows[0]['water_history_substeps']) == 60
    assert all(int(row['water_history_substeps']) == 1 for row in stress_rows[1:])
print('river benchmark rows, warmup, percentiles, route completion and final-state parity pass; '
      'stress fixture state and saturated wake counts match')
