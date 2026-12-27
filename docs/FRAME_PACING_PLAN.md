# Lofoten presentation investigation

P1 exports per-frame diagnostics for the [live baseline](BOATING_PERFORMANCE.md#lofoten-frame-pacing--2026-12-27).
P2 found high acquisition time and mixed costs in the slowest frames under tracing.
Open question — how does the timing change without tracing and across presentation modes?
Done when timing contracts, trace evidence or limitations, controlled comparisons and verification are recorded.
Next task is P3. This investigation defers pacing changes, the wake redo and Lofoten scenery review.

- [x] P1 Export separate HUD, acquisition, composition, submission, wait and pacer timings.
- [x] P2 Record and inspect Metal System Trace for uncapped high HDR.
- [ ] P3 Compare visible uncapped high HDR, uncapped low, 120 FPS and sync.
- [ ] P4 Full verification and close into the performance guide.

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
reported a 1280×800 Metal window, sync off and a 120 Hz monitor. Capture with

```sh
xcrun xctrace record --template 'Metal System Trace' --output build-rel/p2.trace --launch -- ./build-rel/wake_velocity --no-audio --world lofoten --resolution high --hdr on --fps uncapped --demo --frames 1800 --visible-performance-report build/logs/p2-high
```

All 1,800 CSV rows were focused and active. Interval 1 took 105.76 ms at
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
