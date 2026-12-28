# Lofoten presentation investigation

Complete. The [performance guide](BOATING_PERFORMANCE.md#lofoten-frame-pacing--2026-12-27)
summarizes the findings and the [command line guide](COMMAND_LINE.md#rendering-captures-and-profiling)
owns the report contract. The live spikes remain unexplained.
Done when the timing contract, trace evidence, comparisons, limitations and verification are recorded.
The [Metal wait comparison](BOATING_PERFORMANCE.md#metal-presentation-strategy--2026-12-27) found shorter tails at a fixed view.
Next compare both strategies in isolated live drives and check input latency.
Pacing changes, the wake redo and Lofoten scenery review remain deferred.

- [x] P1 Export separate HUD, acquisition, composition, submission, wait and pacer timings.
- [x] P2 Record and inspect Metal System Trace for uncapped high HDR.
- [x] P3 Compare visible uncapped high HDR, uncapped low, 120 FPS and sync.
- [x] P4 Full verification and close into the performance guide.

## P1 verification — 2026-12-27

The macOS Release build and targeted CTests `boat_capture`, `performance_analyzer`,
`module_includes` and `test_time` passed. The visible run below exported 120 rows
with the [six CPU timings](COMMAND_LINE.md#rendering-captures-and-profiling).
The sum never exceeded the presentation total by more than 0.001 ms.
This checks instrumentation only. GPU execution and display cadence remain unverified.

```sh
./build-rel/wake_velocity --no-audio --world lofoten --resolution high --hdr on --fps uncapped --demo --frames 120 --visible-performance-report build/logs/p1-visible
```

## P2 Metal System Trace — 2026-12-27

On macOS 26.7.3, M1 Max, the P1 Release build (manifest `f3ee25ca-dirty`)
reported a 1280×800 Metal window, sync requested off and a 120 Hz monitor. Capture with

```sh
xcrun xctrace record --template 'Metal System Trace' --output build-rel/p2.trace --launch -- ./build-rel/wake_velocity --no-audio --world lofoten --resolution high --hdr on --fps uncapped --demo --frames 1800 --visible-performance-report build/logs/p2-high
```

All 1,800 CSV rows were active. Here and in P3, `--frames` sets logical focus
even when the window is in the background. Interval 1 took 105.76 ms at
startup. After dropping the first 120 frame pairs, frames 120–1798 and
intervals 121–1799 gave a mean of 8.34 ms, nearest-rank p95 of 9.30 ms and
p99 of 10.48 ms. Of 1,679 intervals, 859 exceeded 1/120 s and none reached
1/60 s. For those 859, the preceding frames averaged 5.73 ms in presentation,
including 5.32 ms acquisition, 0.07 ms HUD, 0.12 ms composition, 0.10 ms final
submission, 0.11 ms swapchain wait and under 0.001 ms pacing.

Among the 17 longest intervals, the largest measured stage was scene submission
nine times, acquisition six times, final submission once and swapchain wait
once. The longest interval (14.96 ms, work in sample 1008) included 5.64 ms
final submission, 4.57 ms acquisition and 4.08 ms scene submission.

The trace also contained 2,021 present requests from another Wake Velocity
process, so GPU contention is possible. Filtering `ca-client-present-request`
to the launched PID yielded 1,800 distinct command buffers. For requests
120–1798 in order, the union of active `metal-gpu-intervals` per buffer
averaged 5.19 ms (p99 7.68 ms, max 10.37 ms). Three exceeded 1/120 s.
Request to `metal-command-buffer-completed` averaged 5.25 ms. These GPU
and CPU measurements can overlap. The drawable wait and displayed surface
tables were empty. The trace cannot establish why acquisition took so long,
whether scan-outs were missed or what caused the live spikes.

## P3 Visible runs without tracing — 2026-12-27

The five runs used Release `7fe71d60` on the P2 Mac. To repeat them, vary
resolution, HDR, FPS and output suffix in table order, starting with

```sh
./build-rel/wake_velocity --no-audio --world lofoten --resolution high --hdr on --fps uncapped --demo --frames 1800 --visible-performance-report build/logs/p3-high
```

All 1,800 samples per run were active. The analysis uses P2's
pairing and nearest-rank percentiles (1,679 pairs per run). Times are in ms.
Counts use unrounded thresholds in seconds.

| Run | RES | HDR | FPS | Mean | p95 | p99 | Max | >1/120 | ≥1/60 |
| --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| high | high | on | uncapped | 8.34 | 9.24 | 9.73 | 12.70 | 833 | 0 |
| low | low | off | uncapped | 8.34 | 9.32 | 9.70 | 11.19 | 865 | 0 |
| 120 | high | on | 120 | 8.34 | 9.19 | 9.64 | 12.33 | 838 | 0 |
| sync | high | on | sync | 8.35 | 9.38 | 9.82 | 12.46 | 881 | 0 |
| repeat | high | on | uncapped | 8.36 | 9.41 | 10.92 | 13.19 | 842 | 0 |

For intervals over 1/120 s, these are preceding-frame means in ms.
The last column counts which stage took longest in the 17 longest
intervals overall (scene submission / acquisition / swapchain wait).

| Run | Scene submission | Present total | Acquisition | Pacer | Tail counts |
| --- | ---: | ---: | ---: | ---: | ---: |
| high | 3.23 | 4.93 | 4.57 | <0.01 | 9 / 5 / 3 |
| low | 2.94 | 5.20 | 4.89 | <0.01 | 7 / 10 / 0 |
| 120 | 2.76 | 5.35 | 4.74 | 0.27 | 11 / 6 / 0 |
| sync | 2.38 | 5.90 | 5.56 | <0.01 | 11 / 6 / 0 |
| repeat | 3.20 | 5.04 | 4.59 | <0.01 | 13 / 2 / 2 |

In intervals over 1/120 s, acquisition accounted for most presentation time.
Scene submission was often the largest individual cost in the longest intervals.
The repeat's 13.19 ms maximum (work in sample 1674) included 5.10 ms scene
submission, 2.28 ms acquisition and 4.97 ms swapchain wait.

Even uncapped runs averaged close to one 120 Hz period, far from the live
archive's 3.52 ms mean. The repeat shifted p99 more than changing modes
did in the first four runs. Low also changed the window to 960×600 and
scene to 320×200 from 1280×800 each. The CLI has no independent window size
override. Another Wake Velocity process (PID 97887) remained open during
testing. The runs cannot isolate HDR, GPU contention or tracing overhead.
There are no GPU or scan-out timings in these reports, and the scripted
runs did not reproduce the live cadence.

## P4 Verification — 2026-12-27

On macOS arm64, `cmake --build build -j 8` (Debug) and
`cmake --build build-rel -j 8` (Release) passed. The Debug suite
`ctest --preset full` passed 701/701 with local socket access in 101.86 s,
including `boat_capture`, `performance_analyzer` and `frame_pacer`.

Across all 10,920 P1–P3 rows, the six timings were finite and nonnegative.
Their sum never exceeded `present_ms` by more than 0.001 ms. Code review
confirmed that visible reports keep normal pacing. Uncapped play sets the
pacer period to zero and retains both SDL swapchain calls.

Two eight-frame silent Release demos on Metal produced readable hidden and
visible ZIP reports. With `--frame-capture`, the last visible sample recorded
zero acquisition, submission and swapchain wait while retaining PNG readback
in the total. The visible report rejected `--screenshot` with exit code 1.

These checks cover scripted exports. Live F4 key handling, physical display
cadence and the cause of the original spikes remain unverified.
