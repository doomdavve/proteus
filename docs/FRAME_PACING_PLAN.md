# Lofoten presentation investigation

P1 exports per-frame diagnostics for the [live baseline](BOATING_PERFORMANCE.md#lofoten-frame-pacing--2026-12-27).
Open question — where does time go on frames above the display budget?
Done when timing contracts, trace evidence or limitations, controlled comparisons and verification are recorded.
Next task is P2. This investigation defers pacing changes, the wake redo and Lofoten scenery review.

- [x] P1 Export separate HUD, acquisition, composition, submission, wait and pacer timings.
- [ ] P2 Record and inspect Metal System Trace for uncapped high HDR.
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
